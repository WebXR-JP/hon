#include "i18n.h"
#include "imagegenerator.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QUuid>

namespace {
constexpr qsizetype MaxResponseBytes = 24 * 1024 * 1024;
constexpr qsizetype MaxImageBytes = 16 * 1024 * 1024;
const QUrl Endpoint(QStringLiteral("https://api.openai.com/v1/images/generations"));

bool validPng(const QByteArray &bytes) {
    if (bytes.isEmpty() || bytes.size()>MaxImageBytes) return false;
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) return false;
    QImageReader reader(&buffer,"png");
    const auto size=reader.size();
    return reader.canRead() && size.isValid() && size.width()<=4096 && size.height()<=4096
        && qint64(size.width())*size.height()<=16777216 && !reader.read().isNull();
}
}

ImageGenerator::ImageGenerator(QObject *parent,QNetworkAccessManager *network,int timeoutMs)
    : QObject(parent),m_network(network ? network : new QNetworkAccessManager(this)) {
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(qMax(1,timeoutMs));
    connect(&m_timeout,&QTimer::timeout,this,[this] {
        if (!m_reply) return;
        m_timedOut=true;
        m_reply->abort();
    });
}

bool ImageGenerator::failStart(const QString &message) {
    m_error=message;
    emit changed();
    return false;
}

bool ImageGenerator::start(const QString &prompt,const QString &size,const QString &apiKey) {
    if (busy()) return false;
    const auto text=prompt.trimmed();
    if (text.isEmpty() || text.size()>10000) return failStart(Hon::msg("imageGen.error.promptLength"));
    if (!QStringList{"1024x1024","1536x1024","1024x1536"}.contains(size))
        return failStart(Hon::msg("imageGen.error.size"));
    const auto keyText=(apiKey.isEmpty() ? qEnvironmentVariable("OPENAI_API_KEY") : apiKey).trimmed();
    const auto key=keyText.toLatin1();
    if (key.isEmpty() || key.size()>1024) return failStart(Hon::msg("imageGen.error.keyMissing"));
    if (QString::fromLatin1(key)!=keyText) return failStart(Hon::msg("imageGen.error.keyFormat"));
    for (const auto c : key) if (c<33 || c>126)
        return failStart(Hon::msg("imageGen.error.keyFormat"));
    if (!m_directory.isValid()) return failStart(Hon::msg("imageGen.error.tempDir"));

    QNetworkRequest request(Endpoint);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader,QStringLiteral("application/json"));
    request.setRawHeader("Authorization",QByteArray("Bearer ")+key);
    const QByteArray body=QJsonDocument(QJsonObject{{"model","gpt-image-2.5-flare"},{"prompt",text},
        {"size",size},{"quality","medium"},{"output_format","png"},{"n",1}}).toJson(QJsonDocument::Compact);
    m_response.clear(); m_error.clear(); m_resultPath.clear();
    m_canceled=false; m_timedOut=false; m_tooLarge=false;
    m_reply=m_network->post(request,body);
    m_reply->setReadBufferSize(MaxResponseBytes+1);
    connect(m_reply,&QNetworkReply::readyRead,this,&ImageGenerator::readResponse);
    connect(m_reply,&QNetworkReply::finished,this,&ImageGenerator::complete);
    m_timeout.start();
    emit changed();
    return true;
}

void ImageGenerator::cancel() {
    if (!m_reply) return;
    m_canceled=true;
    m_reply->abort();
}

bool ImageGenerator::saveResult(const QUrl &destination) {
    if (m_resultPath.isEmpty()) return failStart(Hon::msg("imageGen.error.nothingToSave"));
    const auto path=destination.toLocalFile();
    if (!destination.isLocalFile() || destination.hasQuery() || destination.hasFragment()
            || !QDir::isAbsolutePath(path) || !path.endsWith(".png",Qt::CaseInsensitive))
        return failStart(Hon::msg("imageGen.error.chooseLocalPng"));
    QFile source(m_resultPath);
    if (!source.open(QIODevice::ReadOnly) || source.size()>MaxImageBytes)
        return failStart(Hon::msg("imageGen.error.unreadable"));
    const auto bytes=source.readAll();
    if (source.error()!=QFileDevice::NoError || !validPng(bytes))
        return failStart(Hon::msg("imageGen.error.unreadable"));
    QFile output(path);
    // NewOnly gives atomic create-if-absent semantics, including for symlinks.
    if (!output.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return failStart(Hon::msg("imageGen.error.cannotSaveExisting"));
    if (output.write(bytes)!=bytes.size() || !output.flush()) {
        output.close(); output.remove();
        return failStart(Hon::msg("imageGen.error.cannotSave"));
    }
    output.close();
    m_error.clear(); emit changed();
    return true;
}

void ImageGenerator::readResponse() {
    if (!m_reply) return;
    const auto available=m_reply->bytesAvailable();
    if (available>MaxResponseBytes-m_response.size()) {
        m_tooLarge=true;
        m_reply->abort();
        return;
    }
    m_response.append(m_reply->readAll());
}

void ImageGenerator::complete() {
    if (!m_reply) return;
    auto *reply=m_reply.data();
    m_timeout.stop();
    if (!m_canceled && !m_timedOut && !m_tooLarge) {
        if (reply->bytesAvailable()>MaxResponseBytes-m_response.size()) m_tooLarge=true;
        else m_response.append(reply->readAll());
    }
    const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto networkError=reply->error();
    m_reply.clear();
    reply->deleteLater();
    if (m_canceled) m_error=Hon::msg("imageGen.error.canceled");
    else if (m_timedOut) m_error=Hon::msg("imageGen.error.timeout");
    else if (m_tooLarge) m_error=Hon::msg("imageGen.error.tooLarge");
    else if (status<200 || status>=300) m_error=status
        ? Hon::msg("imageGen.error.http").arg(status)
        : Hon::msg("imageGen.error.connect");
    else if (networkError!=QNetworkReply::NoError) m_error=Hon::msg("imageGen.error.network");
    else {
        QJsonParseError parseError;
        const auto document=QJsonDocument::fromJson(m_response,&parseError);
        const auto data=document.object().value("data").toArray();
        const auto encoded=data.isEmpty() ? QByteArray() : data.first().toObject().value("b64_json").toString().toLatin1();
        const auto decoded=QByteArray::fromBase64Encoding(encoded,QByteArray::AbortOnBase64DecodingErrors);
        if (parseError.error!=QJsonParseError::NoError || !decoded || decoded.decoded.isEmpty() || decoded.decoded.size()>MaxImageBytes) {
            m_error=Hon::msg("imageGen.error.invalidImage");
        } else {
            if (!validPng(decoded.decoded)) {
                m_error=Hon::msg("imageGen.error.unreadable");
            } else {
                const auto path=m_directory.filePath(QUuid::createUuid().toString(QUuid::WithoutBraces)+".png");
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) || file.write(decoded.decoded)!=decoded.decoded.size() || !file.commit())
                    m_error=Hon::msg("imageGen.error.tempSave");
                else m_resultPath=path;
            }
        }
    }
    m_response.clear();
    emit changed();
    emit finished(m_error.isEmpty());
}
