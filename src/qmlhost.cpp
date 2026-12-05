#include "i18n.h"
#include "qmlhost.h"
#include "editor.h"
#include "imagegenerator.h"
#include "mcpserver.h"
#include "pageitem.h"
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QTemporaryDir>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QJSValue>
#include <QQuickWindow>
#include <QSGRendererInterface>

static const char *graphicsApiName(QSGRendererInterface::GraphicsApi api) {
    switch(api) {
    case QSGRendererInterface::Software: return "Software";
    case QSGRendererInterface::OpenGL: return "OpenGL";
    case QSGRendererInterface::Direct3D11: return "Direct3D 11";
    case QSGRendererInterface::Vulkan: return "Vulkan";
    case QSGRendererInterface::Metal: return "Metal";
    case QSGRendererInterface::Null: return "Null";
    default: return "Unknown";
    }
}

QmlHost::QmlHost(Editor *editor, McpServer *mcp, const QString &directory, QObject *parent)
    : QObject(parent), m_editor(editor), m_mcp(mcp), m_imageGenerator(std::make_unique<ImageGenerator>()), m_directory(directory),
      m_source(directory.isEmpty() ? QUrl("qrc:/qml/Main.qml")
                                  : QUrl::fromLocalFile(QDir(directory).absoluteFilePath("Main.qml"))) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(350);
    connect(&m_debounce, &QTimer::timeout, this, &QmlHost::reload);
    const auto changed=[this](const QString &) { watch(); m_debounce.start(); };
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, changed);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, changed);
}

QmlHost::~QmlHost() = default;

QQuickWindow *QmlHost::window() const {
    return m_engine && !m_engine->rootObjects().isEmpty()
        ? qobject_cast<QQuickWindow *>(m_engine->rootObjects().first()) : nullptr;
}

bool QmlHost::load() {
    // Each generation gets distinct source URLs. Qt can otherwise reuse live
    // component types from the old engine, even after clearComponentCache().
    // Keep that engine intact until the replacement is known to be valid.
    std::unique_ptr<QTemporaryDir> snapshot;
    QUrl source=m_source;
    if (!m_directory.isEmpty()) {
        snapshot=std::make_unique<QTemporaryDir>();
        if (!snapshot->isValid()) return false;
        QDir sourceDir(m_directory), destination(snapshot->path());
        QDirIterator files(m_directory, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                           QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const auto path=files.next();
            const auto relative=sourceDir.relativeFilePath(path);
            if (files.fileInfo().isDir()) {
                if (!destination.mkpath(relative)) return false;
            } else {
                if (!destination.mkpath(QFileInfo(relative).path())
                        || !QFile::copy(path, destination.filePath(relative))) return false;
            }
        }
        source=QUrl::fromLocalFile(destination.filePath("Main.qml"));
    }
    auto next=std::make_unique<QQmlApplicationEngine>();
    next->addImageProvider("book", new BookImageProvider(m_editor));
    next->rootContext()->setContextProperty("book", m_editor);
    next->rootContext()->setContextProperty("mcp", m_mcp);
    next->rootContext()->setContextProperty("i18n", new I18n(next.get()));
    QQmlEngine::setObjectOwnership(m_imageGenerator.get(), QQmlEngine::CppOwnership);
    next->rootContext()->setContextProperty("imageGenerator", m_imageGenerator.get());
    auto previous=window();
    if (previous) {
        // Keep the replacement hidden until it has loaded successfully.
        QVariantMap properties{{"visible", false}};
        for (const char *name : {"cleanPreview", "spreadView", "inspectorTab", "libraryTab", "recentHi", "recentTx"}) {
            auto value=previous->property(name);
            // JavaScript arrays belong to their engine; transfer plain values.
            if (value.metaType()==QMetaType::fromType<QJSValue>()) value=value.value<QJSValue>().toVariant();
            properties.insert(QString::fromLatin1(name), value);
        }
        next->setInitialProperties(properties);
    }
    next->load(source);
    if (next->rootObjects().isEmpty()) return false;
    auto replacement=qobject_cast<QQuickWindow *>(next->rootObjects().first());
    if (!replacement) return false;
    connect(replacement, &QQuickWindow::sceneGraphError, this,
            [this](QQuickWindow::SceneGraphError, const QString &message) {
        m_editor->report(Hon::msg("app.graphicsInitFailed").arg(message));
    });
    connect(replacement, &QQuickWindow::sceneGraphInitialized, replacement, [replacement] {
        qInfo("hon graphics API: %s", graphicsApiName(replacement->rendererInterface()->graphicsApi()));
    }, Qt::DirectConnection);
    if (previous) {
        // The old window holds the request's target frame. It cannot safely
        // apply a late result after the QML engine and dialog are replaced.
        if (m_imageGenerator->busy()) m_imageGenerator->cancel();
        replacement->setGeometry(previous->geometry());
        replacement->setWindowState(previous->windowState());
        replacement->setVisible(true);
    }
    m_engine=std::move(next);
    m_snapshot=std::move(snapshot);
    if (previous) replacement->requestActivate();
    if (!m_directory.isEmpty()) watch();
    return true;
}

void QmlHost::watch() {
    // Watch files for in-place saves and directories for atomic replacement,
    // creation and deletion. Re-add paths dropped by QFileSystemWatcher.
    QStringList paths;
    if (QFileInfo::exists(m_directory)) paths.append(m_directory);
    const auto parent=QFileInfo(m_directory).absolutePath();
    if (QFileInfo::exists(parent)) paths.append(parent);
    QDirIterator it(m_directory, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const auto path=it.next();
        if (it.fileInfo().isDir() || it.fileInfo().suffix()=="qml" || it.fileInfo().suffix()=="js"
                || it.fileInfo().fileName()=="qmldir") paths.append(path);
    }
    // With --i18n, saving a text file refreshes the window like a QML edit.
    const QDir texts(qEnvironmentVariable("HON_I18N_PATH"));
    if (!qEnvironmentVariableIsEmpty("HON_I18N_PATH") && texts.exists()) {
        paths.append(texts.absolutePath());
        for (const auto &file : texts.entryList({"*.json"}, QDir::Files)) paths.append(texts.absoluteFilePath(file));
    }
    const auto watched=m_watcher.files()+m_watcher.directories();
    for (const auto &path : watched)
        if (!paths.contains(path)) m_watcher.removePath(path);
    for (const auto &path : paths)
        if (!watched.contains(path)) m_watcher.addPath(path);
}

void QmlHost::reload() {
    auto current=window();
    if (!current) return;
    QVariant ready;
    // Wait for IME composition to finish before replacing its text field.
    if (!QMetaObject::invokeMethod(current, "prepareHotReload", Q_RETURN_ARG(QVariant, ready))
            || !ready.toBool()) {
        m_debounce.start();
        return;
    }
    Hon::reloadMessages();
    if (load()) {
        qInfo("hon: QML reloaded");
        m_editor->report(Hon::msg("app.qmlReloaded"));
    } else {
        qWarning("hon: QML reload failed; keeping the current window");
        m_editor->report(Hon::msg("app.qmlReloadFailed"));
    }
    watch();
}
