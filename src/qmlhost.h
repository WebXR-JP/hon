#pragma once
#include <QObject>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QUrl>
#include <memory>

class Editor;
class ImageGenerator;
class McpServer;
class QQmlApplicationEngine;
class QQuickWindow;
class QTemporaryDir;

// The document, MCP server and image generator outlive every QML engine.
class QmlHost : public QObject {
public:
    QmlHost(Editor *editor, McpServer *mcp, const QString &directory, QObject *parent=nullptr);
    ~QmlHost() override;
    bool load();
    QQuickWindow *window() const;
private:
    void watch();
    void reload();
    Editor *m_editor;
    McpServer *m_mcp;
    std::unique_ptr<ImageGenerator> m_imageGenerator;
    QString m_directory;
    QUrl m_source;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    std::unique_ptr<QTemporaryDir> m_snapshot;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};
