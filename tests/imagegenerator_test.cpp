#include "imagegenerator.h"
#include "i18n.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <cstring>

class FakeReply : public QNetworkReply {
public:
    FakeReply(const QNetworkRequest &request,const QByteArray &data,int status,QObject *parent)
        : QNetworkReply(parent),m_data(data) {
        setRequest(request); setUrl(request.url()); setOperation(QNetworkAccessManager::PostOperation);
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute,status);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    void abort() override {
        if (isFinished()) return;
        setError(QNetworkReply::OperationCanceledError,"canceled");
        setFinished(true); emit finished();
    }
    qint64 bytesAvailable() const override { return m_data.size()-m_offset+QNetworkReply::bytesAvailable(); }
    void deliver() {
        if (isFinished()) return;
        emit readyRead();
        if (isFinished()) return;
        setFinished(true); emit finished();
    }
protected:
    qint64 readData(char *out,qint64 maxlen) override {
        const auto n=qMin<qint64>(maxlen,m_data.size()-m_offset);
        if (n<=0) return -1;
        memcpy(out,m_data.constData()+m_offset,size_t(n)); m_offset+=n; return n;
    }
private:
    QByteArray m_data;
    qint64 m_offset=0;
};

class FakeNetwork : public QNetworkAccessManager {
public:
    QByteArray payload;
    int status=200;
    QNetworkRequest lastRequest;
    QByteArray lastBody;
    FakeReply *reply=nullptr;
protected:
    QNetworkReply *createRequest(Operation op,const QNetworkRequest &request,QIODevice *outgoing) override {
        Q_ASSERT(op==PostOperation);
        lastRequest=request; lastBody=outgoing->readAll();
        reply=new FakeReply(request,payload,status,this);
        return reply;
    }
};

static QByteArray jsonImage() {
    QImage image(4,3,QImage::Format_RGB32); image.fill(Qt::green);
    QByteArray png; QBuffer output(&png); output.open(QIODevice::WriteOnly); image.save(&output,"PNG");
    return QJsonDocument(QJsonObject{{"data",QJsonArray{QJsonObject{{"b64_json",QString::fromLatin1(png.toBase64())}}}}}).toJson();
}

class ImageGeneratorTest : public QObject {
    Q_OBJECT
private slots:
    void succeedsAndKeepsSecretOutOfResult() {
        FakeNetwork network; network.payload=jsonImage();
        ImageGenerator generator(nullptr,&network);
        QSignalSpy finished(&generator,&ImageGenerator::finished);
        QVERIFY(generator.start("小さな植物","1536x1024","secret-key"));
        QVERIFY(generator.busy());
        QCOMPARE(network.lastRequest.url(),QUrl("https://api.openai.com/v1/images/generations"));
        QCOMPARE(network.lastRequest.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),int(QNetworkRequest::ManualRedirectPolicy));
        QCOMPARE(network.lastRequest.rawHeader("Authorization"),QByteArray("Bearer secret-key"));
        const auto body=QJsonDocument::fromJson(network.lastBody).object();
        QCOMPARE(body.value("model").toString(),QString("gpt-image-2.5-flare"));
        QCOMPARE(body.value("size").toString(),QString("1536x1024"));
        QVERIFY(!network.lastBody.contains("secret-key"));
        network.reply->deliver();
        QCOMPARE(finished.size(),1); QVERIFY(finished.first().first().toBool());
        QVERIFY(!generator.busy()); QVERIFY(generator.error().isEmpty());
        QVERIFY(QFile::exists(generator.resultPath()));
        QCOMPARE(generator.resultUrl(),QUrl::fromLocalFile(generator.resultPath()));
        QCOMPARE(QImage(generator.resultPath()).size(),QSize(4,3));
    }
    void rejectsInvalidInputAndResponse() {
        FakeNetwork network; ImageGenerator generator(nullptr,&network);
        QVERIFY(!generator.start(" ","1024x1024","key"));
        QVERIFY(!generator.start("plant","bad-size","key"));
        QVERIFY(!generator.start("plant","1024x1024","bad\nkey"));
        QVERIFY(!network.reply);
        QSignalSpy finished(&generator,&ImageGenerator::finished);
        network.status=401; network.payload="secret server error";
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QVERIFY(!finished.takeFirst().first().toBool());
        QVERIFY(generator.error().contains("401")); QVERIFY(!generator.error().contains("secret"));
        network.status=302; network.payload=jsonImage();
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QVERIFY(!finished.takeFirst().first().toBool()); QVERIFY(generator.resultPath().isEmpty());
        QVERIFY(generator.error().contains("302"));
        network.status=200; network.payload="{\"data\":[{\"b64_json\":\"!!!\"}]}";
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QVERIFY(!finished.takeFirst().first().toBool()); QVERIFY(generator.resultPath().isEmpty());
        network.payload="{\"data\":[{\"b64_json\":\"dGV4dA==\"}]}";
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QVERIFY(!finished.takeFirst().first().toBool()); QVERIFY(generator.resultPath().isEmpty());
    }
    void cancelsTimesOutAndLimitsResponse() {
        FakeNetwork network; ImageGenerator generator(nullptr,&network,20);
        QSignalSpy finished(&generator,&ImageGenerator::finished);
        QVERIFY(generator.start("plant","1024x1024","key"));
        QVERIFY(!generator.start("again","1024x1024","key"));
        generator.cancel(); QCOMPARE(finished.size(),1); QVERIFY(!finished.takeFirst().first().toBool());
        QVERIFY(!generator.busy()); QCOMPARE(generator.error(),Hon::msg("imageGen.error.canceled"));
        QVERIFY(generator.start("plant","1024x1024","key"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,1000);
        QVERIFY(!finished.takeFirst().first().toBool()); QCOMPARE(generator.error(),Hon::msg("imageGen.error.timeout"));
        network.payload=QByteArray(24*1024*1024+1,'a');
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QCOMPARE(finished.size(),1); QVERIFY(!finished.takeFirst().first().toBool());
        QVERIFY(generator.resultPath().isEmpty()); QCOMPARE(generator.error(),Hon::msg("imageGen.error.tooLarge"));
    }
    void savesResultOnlyToANewLocalPng() {
        FakeNetwork network; network.payload=jsonImage();
        ImageGenerator generator(nullptr,&network); QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path=dir.filePath("generated.png");
        QVERIFY(!generator.saveResult(QUrl::fromLocalFile(path)));
        QVERIFY(generator.start("plant","1024x1024","key")); network.reply->deliver();
        QVERIFY(!generator.saveResult(QUrl("https://example.com/generated.png")));
        QVERIFY(!generator.saveResult(QUrl::fromLocalFile(dir.filePath("bad.jpg"))));
        QVERIFY(!generator.saveResult(QUrl("file:relative.png")));
        QVERIFY(generator.saveResult(QUrl::fromLocalFile(path)));
        QCOMPARE(QImage(path).size(),QSize(4,3));
        QFile prior(path); QVERIFY(prior.open(QIODevice::ReadOnly)); const auto bytes=prior.readAll(); prior.close();
        QVERIFY(!generator.saveResult(QUrl::fromLocalFile(path)));
        QVERIFY(prior.open(QIODevice::ReadOnly)); QCOMPARE(prior.readAll(),bytes); prior.close();
        QFile result(generator.resultPath()); QVERIFY(result.open(QIODevice::WriteOnly|QIODevice::Truncate));
        QCOMPARE(result.write("bad"),3); result.close();
        const auto badPath=dir.filePath("corrupt.png");
        QVERIFY(!generator.saveResult(QUrl::fromLocalFile(badPath))); QVERIFY(!QFile::exists(badPath));
    }
};
QTEST_GUILESS_MAIN(ImageGeneratorTest)
#include "imagegenerator_test.moc"
