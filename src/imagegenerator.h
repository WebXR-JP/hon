#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

// One user-initiated generation at a time. Credentials are never persisted.
class ImageGenerator : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString resultPath READ resultPath NOTIFY changed)
    Q_PROPERTY(QUrl resultUrl READ resultUrl NOTIFY changed)
public:
    explicit ImageGenerator(QObject *parent=nullptr, QNetworkAccessManager *network=nullptr,int timeoutMs=180000);
    bool busy() const { return !m_reply.isNull(); }
    QString error() const { return m_error; }
    QString resultPath() const { return m_resultPath; }
    QUrl resultUrl() const { return m_resultPath.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_resultPath); }
    Q_INVOKABLE bool start(const QString &prompt,const QString &size,const QString &apiKey);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool saveResult(const QUrl &destination);
signals:
    void changed();
    void finished(bool success);
private:
    void readResponse();
    void complete();
    bool failStart(const QString &message);
    QNetworkAccessManager *m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_timeout;
    QTemporaryDir m_directory;
    QByteArray m_response;
    QString m_error;
    QString m_resultPath;
    bool m_canceled=false;
    bool m_timedOut=false;
    bool m_tooLarge=false;
};
