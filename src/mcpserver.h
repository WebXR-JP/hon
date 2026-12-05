#pragma once
#include "editor.h"
#include <QTcpServer>
#include <QTcpSocket>

class McpServer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(QString endpoint READ endpoint NOTIFY changed)
    Q_PROPERTY(QString configuration READ configuration NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit McpServer(Editor *editor,QObject *parent=nullptr);
    ~McpServer() override { stop(); }
    bool running() const { return m_server.isListening(); }
    QString endpoint() const;
    QString configuration() const;
    QString error() const { return m_error; }
    Q_INVOKABLE bool start(int port=39177);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void copyConfiguration();
    QJsonValue dispatch(const QJsonValue &request);
signals:
    void changed();
private:
    void receive(QTcpSocket *socket);
    void respond(QTcpSocket *socket,int status,const QByteArray &body={});
    QJsonObject call(const QString &name,const QJsonObject &args);
    Editor *m_editor;
    QTcpServer m_server;
    QString m_token,m_error;
    QList<QTcpSocket*> m_sockets;
};
