#include "editor.h"
#include "i18n.h"
#include "mcpserver.h"
#include <QSaveFile>
#include "pageitem.h"
#include "qmlhost.h"
#include <QDir>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QLibrary>
#include <QTimer>
#include <QQuickStyle>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QPainter>
#include <functional>
#include <utility>

class HonApplication : public QGuiApplication {
public:
    using QGuiApplication::QGuiApplication;
    void setFileOpenHandler(std::function<void(const QUrl &)> handler) {
        m_fileOpenHandler=std::move(handler);
        const auto pending=std::exchange(m_pendingFiles, {});
        for(const auto &url:pending) m_fileOpenHandler(url);
    }
protected:
    bool event(QEvent *event) override {
        if(event->type()==QEvent::FileOpen) {
            const auto url=static_cast<QFileOpenEvent *>(event)->url();
            if(url.isLocalFile()) {
                // Finder can deliver the request before the QML window exists.
                if(m_fileOpenHandler) m_fileOpenHandler(url);
                else m_pendingFiles.append(url);
                event->accept();
                return true;
            }
        }
        return QGuiApplication::event(event);
    }
private:
    std::function<void(const QUrl &)> m_fileOpenHandler;
    QList<QUrl> m_pendingFiles;
};

#ifndef Q_OS_MACOS
// True when the Vulkan loader finds a usable driver. QVulkanInstance is only
// declared when the Vulkan headers are installed at build time, so this asks
// the loader directly; the declarations follow the stable Vulkan C ABI.
static bool vulkanAvailable() {
#ifdef Q_OS_WIN
#define HON_VKAPI __stdcall
    QLibrary loader(QStringLiteral("vulkan-1"));
#else
#define HON_VKAPI
    QLibrary loader(QStringLiteral("vulkan"), 1);
#endif
    struct InstanceCreateInfo {
        qint32 type=1; // VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO
        const void *next=nullptr;
        quint32 flags=0;
        const void *applicationInfo=nullptr;
        quint32 layerCount=0;
        const char *const *layers=nullptr;
        quint32 extensionCount=0;
        const char *const *extensions=nullptr;
    } info;
    using Create=qint32 (HON_VKAPI *)(const InstanceCreateInfo *, const void *, void **);
    using Devices=qint32 (HON_VKAPI *)(void *, quint32 *, void **);
    using Destroy=void (HON_VKAPI *)(void *, const void *);
#undef HON_VKAPI
    const auto create=reinterpret_cast<Create>(loader.resolve("vkCreateInstance"));
    const auto devices=reinterpret_cast<Devices>(loader.resolve("vkEnumeratePhysicalDevices"));
    const auto destroy=reinterpret_cast<Destroy>(loader.resolve("vkDestroyInstance"));
    if(!create || !devices || !destroy) return false;
    void *instance=nullptr;
    if(create(&info, nullptr, &instance)!=0) return false;
    quint32 count=0;
    const bool found=devices(instance, &count, nullptr)==0 && count>0;
    destroy(instance, nullptr);
    return found;
}
#endif

int main(int argc,char **argv) {
    QQuickStyle::setStyle("Basic");
    QQuickWindow::setTextRenderType(QQuickWindow::QtTextRendering);
    HonApplication app(argc,argv);
    QFont uiFont(Hon::defaultFont()); uiFont.setPixelSize(13); uiFont.setHintingPreference(QFont::PreferNoHinting); uiFont.setStyleStrategy(QFont::PreferAntialias); app.setFont(uiFont);
    QCoreApplication::setApplicationName("hon");
    QCoreApplication::setOrganizationName("hon");
    // Use macOS's native Metal backend and prefer Vulkan on Windows/Linux.
    // Explicit Qt overrides also support remote desktops and headless rendering.
    if(qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND") && qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND")) {
#ifdef Q_OS_MACOS
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Metal);
#else
        // Virtual machines, remote desktops and old drivers have no Vulkan.
        // Requesting it there leaves the window blank, so check first and
        // otherwise keep Qt's default backend (Direct3D or OpenGL).
        if(vulkanAvailable()) QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
        else qInfo("hon: Vulkan is unavailable; using the default graphics backend");
#endif
    }
    qmlRegisterType<PageItem>("Hon",1,0,"PageCanvas");
    qmlRegisterUncreatableType<Editor>("Hon",1,0,"Editor","Created by the application");
    const auto args=app.arguments();
    const int libraryOption=args.indexOf("--library");
    if(libraryOption>=0) {
        if(libraryOption+1>=args.size() || !QDir(args[libraryOption+1]).exists()) { qCritical("Usage: hon --library <directory>"); return 2; }
        qputenv("HON_LIBRARY_PATH",QDir(args[libraryOption+1]).absolutePath().toUtf8());
    }
    // --i18n reads text from a directory instead of the embedded files;
    // --lang selects <language>.json. HON_I18N_PATH and HON_LANG do the same.
    const int i18nOption=args.indexOf("--i18n");
    if(i18nOption>=0) {
        if(i18nOption+1>=args.size() || !QDir(args[i18nOption+1]).exists()) { qCritical("Usage: hon --i18n <directory>"); return 2; }
        qputenv("HON_I18N_PATH",QDir(args[i18nOption+1]).absolutePath().toUtf8());
    }
    const int langOption=args.indexOf("--lang");
    if(langOption>=0 && langOption+1>=args.size()) { qCritical("Usage: hon --lang <language>"); return 2; }
    Hon::setLanguage(langOption>=0?args[langOption+1]:QString());
    if(args.contains("--check-i18n")) {
        // Lists the keys each translation still lacks. Japanese is the reference.
        int missing=0;
        for(const auto &name:Hon::languages()) for(const auto &key:Hon::missingMessages(name)) { qInfo("%s: %s",qPrintable(name),qPrintable(key)); ++missing; }
        qInfo("hon: %d language(s), %d missing text(s)",int(Hon::languages().size()),missing);
        return missing?1:0;
    }
    Editor editor;
    const auto initialRevision=editor.liveRevision();
    const int checkLayout=args.indexOf("--check-layout");
    if(checkLayout>=0) {
        if(checkLayout+1>=args.size()) { qCritical("Usage: hon --check-layout <book.hon.json>"); return 2; }
        QJsonObject doc; QString error;
        const auto path=QFileInfo(args[checkLayout+1]).absoluteFilePath();
        if(!Hon::read(path,&doc,nullptr,&error)) { qCritical("%s",qPrintable(error)); return 2; }
        const auto report=Hon::layoutReport(doc,QFileInfo(path).absolutePath());
        const auto data=QJsonDocument(report).toJson(QJsonDocument::Indented);
        QFile output; if(!output.open(stdout,QIODevice::WriteOnly)) return 2;
        output.write(data); output.flush();
        return report["valid"].toBool()?0:1;
    }
    const int catalogOption=args.indexOf("--export-catalog");
    if(catalogOption>=0 && catalogOption+1<args.size()) {
        QDir dir{args[catalogOption+1]}; if(!dir.mkpath("thumbnails")) return 2;
        QString markdown="# 技術書テンプレートカタログ\n\n`hon --export-catalog docs/templates` で自動生成。誌面は編集可能な枠として配置されます。\n\n| プレビュー | 用途 | カテゴリ | 説明 |\n|---|---|---|---|\n";
        QJsonArray catalog;
        for(const auto &value:Hon::templateCatalog()) {
            const auto item=value.toMap(); const auto id=item["id"].toString();
            auto doc=Hon::makeTemplate(id); QTemporaryDir assets; QString error;
            if(doc.isEmpty() || !Hon::validate(doc,&error)) { qCritical("%s: %s",qPrintable(id),qPrintable(error)); return 2; }
            if(!Hon::installTemplateAssets(&doc,assets.path(),&error)) { qCritical("%s: %s",qPrintable(id),qPrintable(error)); return 2; }
            const auto issues=Hon::warnings(doc,assets.path());
            if(!issues.isEmpty()) { qCritical("%s: %s",qPrintable(id),qPrintable(issues.join('\n'))); return 2; }
            QImage image(397,561,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white);
            QPainter painter(&image); painter.scale(image.width()/(210*Hon::mm),image.height()/(297*Hon::mm));
            Hon::paintPage(&painter,doc,0,assets.path()); painter.end();
            if(!image.save(dir.filePath("thumbnails/"+id+".png"))) return 2;
            auto metadata=QJsonObject::fromVariantMap(item); metadata["thumbnail"]="thumbnails/"+id+".png"; metadata["pages"]=doc["pages"].toArray().size(); catalog.append(metadata);
            auto escape=[](QString s) { return s.replace('|',"\\|").replace('\n',' '); };
            markdown+=QString("| ![%1](thumbnails/%2.png) | **%1** (`%2`) | %3 | %4 |\n").arg(escape(item["title"].toString()),id,escape(item["category"].toString()),escape(item["description"].toString()));
        }
        QSaveFile md(dir.filePath("README.md")); if(!md.open(QIODevice::WriteOnly)) return 2; md.write(markdown.toUtf8()); if(!md.commit()) return 2;
        QSaveFile json(dir.filePath("catalog.json")); if(!json.open(QIODevice::WriteOnly)) return 2; json.write(QJsonDocument(catalog).toJson(QJsonDocument::Indented)); if(!json.commit()) return 2;
        qInfo("Catalog exported: %lld templates",static_cast<long long>(catalog.size())); return 0;
    }
    const int definitions=args.indexOf("--export-definitions");
    if(definitions>=0 && definitions+1<args.size()) {
        QDir dir{args[definitions+1]}; if(!dir.mkpath(".")) return 2;
        for(const auto &value:Hon::templateCatalog()) {
            const auto item=value.toMap(); const auto id=item["id"].toString();
            QJsonObject definition{{"id",id},{"name",item["title"].toString()},
                {"category",item["category"].toString()},{"description",item["description"].toString()},
                {"pageSize","A4"},{"thumbnail","auto"},{"document",Hon::makeTemplate(id)}};
            QSaveFile file(dir.filePath(id+".json")); if(!file.open(QIODevice::WriteOnly)) return 2;
            file.write(QJsonDocument(definition).toJson(QJsonDocument::Indented)); if(!file.commit()) return 2;
        }
        return 0;
    }
    if(args.size()>1 && !args[1].startsWith("--")) editor.open(QUrl::fromLocalFile(args[1]));
    const int templateOption=args.indexOf("--template");
    if(templateOption>=0) {
        if(templateOption+1>=args.size() || !Hon::templateNames().contains(args[templateOption+1])) {
            qCritical("Usage: hon --template <template-id>"); return 2;
        }
        editor.newDocument(args[templateOption+1]);
    }
    const int pageOption=args.indexOf("--page");
    if(pageOption>=0 && pageOption+1<args.size()) editor.setPage(args[pageOption+1].toInt()-1);
    // Produce the authored book and printable pages with the same native renderer.
    const int exportBook=args.indexOf("--export-book");
    if(exportBook>=0) {
        if(exportBook+1>=args.size() || args[exportBook+1].startsWith("--")) return 2;
        QDir destination{QDir(args[exportBook+1]).absolutePath()};
        if(!destination.mkpath(".")) return 2;
        if(!editor.saveAs(QUrl::fromLocalFile(destination.filePath("book.hon.json")))) {
            qCritical("%s",qPrintable(editor.status())); return 2;
        }
        QString error;
        if(!Hon::exportPdf(destination.filePath("book.pdf"),editor.document(),editor.root(),&error)) {
            qCritical("%s",qPrintable(error)); return 2;
        }
        if(args.contains("--page-images")) for(int i=0;i<editor.pageCount();++i) {
            if(!Hon::exportPng(destination.filePath(QString("page-%1.png").arg(i+1,2,10,QChar('0'))),editor.document(),i,editor.root(),120,&error)) {
                qCritical("%s",qPrintable(error)); return 2;
            }
        }
        qInfo("Book exported: %s",qPrintable(destination.absolutePath())); return 0;
    }
    McpServer mcp(&editor);
    if(args.contains("--mcp")) {
        int port=39177, option=args.indexOf("--mcp-port");
        if(option>=0 && option+1<args.size()) { bool ok=false; port=args[option+1].toInt(&ok); if(!ok) return 2; }
        if(!mcp.start(port)) return 2;
        int config=args.indexOf("--mcp-config");
        if(config>=0 && config+1<args.size()) {
            QSaveFile file(args[config+1]); if(!file.open(QIODevice::WriteOnly)) return 2;
            file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
            file.write(mcp.configuration().toUtf8()); if(!file.commit()) return 2;
        }
    }
    QString qmlDirectory;
    const int hotReload=args.indexOf("--hot-reload");
    if(hotReload>=0) {
        qputenv("QML_DISABLE_DISK_CACHE","1");
        if(hotReload+1>=args.size() || args[hotReload+1].startsWith("--")) {
            qCritical("Usage: hon --hot-reload <qml-directory>");
            return 2;
        }
        qmlDirectory=QDir(args[hotReload+1]).absolutePath();
        if(!QFileInfo::exists(QDir(qmlDirectory).filePath("Main.qml"))) {
            qCritical("Main.qml not found in hot reload directory");
            return 2;
        }
        qInfo("hon: watching QML in %s",qPrintable(qmlDirectory));
    }
    QmlHost ui(&editor,&mcp,qmlDirectory);
    if(!ui.load()) return 1;
    app.setFileOpenHandler([&ui,&editor,initialRevision](const QUrl &url) {
        // Resolve the current window so Finder requests also survive hot reload.
        auto window=ui.window();
        if(!window) return;
        const bool replaceInitialDocument=editor.filePath().isEmpty() && editor.liveRevision()==initialRevision;
        QMetaObject::invokeMethod(window,"openDocument",Q_ARG(QVariant,QVariant::fromValue(url)),
                                  Q_ARG(QVariant,QVariant(replaceInitialDocument)));
        if(window->windowState()==Qt::WindowMinimized) window->showNormal();
        window->requestActivate();
    });
    if(args.contains("--spread")) ui.window()->setProperty("spreadView",true);
    if(args.contains("--proof")) ui.window()->setProperty("cleanPreview",true);
    if(args.contains("--materials")) ui.window()->setProperty("libraryTab",1);
    const int frameOption=args.indexOf("--frame");
    if(frameOption>=0 && frameOption+1<args.size()) editor.select(args[frameOption+1].toInt());
    else if(args.contains("--capture") && editor.frames().size()>1) editor.select(1);
    // CI smoke capture; no implicit fallback to another graphics API.
    int capture=args.indexOf("--capture");
    if(capture>=0 && capture+1<args.size()) QTimer::singleShot(1800,&app,[&app,&ui,args,capture]{ auto window=ui.window(); app.exit(window && window->grabWindow().save(args[capture+1])?0:2); });
    return app.exec();
}
