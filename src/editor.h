#pragma once
#include "document.h"
#include <QObject>
#include <QFileSystemWatcher>
#include <QVariantMap>
#include <QUrl>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QElapsedTimer>

class Editor : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString scope READ scope WRITE setScope NOTIFY changed)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList frames READ frames NOTIFY viewChanged)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
    Q_PROPERTY(int selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(QStringList issues READ issues NOTIFY changed)
    Q_PROPERTY(QVariantList frameFlags READ frameFlags NOTIFY viewChanged)
    Q_PROPERTY(bool snapEnabled READ snapEnabled WRITE setSnapEnabled NOTIFY changed)
    Q_PROPERTY(QStringList fonts READ fonts CONSTANT)
    Q_PROPERTY(QVariantList assets READ assets NOTIFY changed)
    Q_PROPERTY(QVariantList pages READ pages NOTIFY changed)
    Q_PROPERTY(QVariantList templateCatalog READ templateCatalog CONSTANT)
    Q_PROPERTY(QVariantList assetCatalog READ assetCatalog CONSTANT)
    Q_PROPERTY(QVariantList blockCatalog READ blockCatalog CONSTANT)
    Q_PROPERTY(QString defaultFont READ defaultFont CONSTANT)
    Q_PROPERTY(QString defaultCodeFont READ defaultCodeFont CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(int previewRevision READ previewRevision NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(int masterStartPage READ masterStartPage NOTIFY changed)
    Q_PROPERTY(QString firstPageSide READ firstPageSide NOTIFY changed)
public:
    explicit Editor(QObject *parent=nullptr);
    QJsonObject document() const { return m_doc; }
    QString defaultCodeFont() const { return Hon::codeFont(); }
    QString firstPageSide() const { return m_doc["firstPageSide"].toString("right"); }
    QString root() const;
    QString scope() const { return m_scope; }
    void setScope(const QString &scope);
    QString liveRevision() const;
    bool replaceDocument(const QJsonObject &doc,const QString &expected,QString *error);
    bool placeImage(const QString &source,double x,double y,QString *error);
    Q_INVOKABLE void pasteImage();
    Q_INVOKABLE void dropImages(const QVariantList &urls,double x,double y);
    Q_INVOKABLE void formatRange(int start,int end,const QString &key,const QVariant &value);
    Q_INVOKABLE QVariantMap rangeStyle(int position) const;
    Q_INVOKABLE void updateText(const QString &text, bool groupTyping=false);
    Q_INVOKABLE void endTextEdit() { m_textEditTimer.invalidate(); }
    Q_INVOKABLE void moveLayer(bool forward);
    QVariantList assets() const;
    QVariantList assetCatalog() const { return Hon::assetCatalog(); }
    QVariantList blockCatalog() const { return Hon::blockCatalog(); }
    Q_INVOKABLE void addCatalogAsset(const QString &id, double x=22, double y=60);
    Q_INVOKABLE void addBlock(const QString &id, double x=22, double y=60);
    Q_INVOKABLE void addCode();
    Q_INVOKABLE void copyCode();
    QVariantList pages() const;
    QVariantList templateCatalog() const { return Hon::templateCatalog(); }
    QString defaultFont() const { return Hon::defaultFont(); }
    QString title() const { return m_doc["title"].toString(); }
    int previewRevision() const { return m_previewRevision; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    int masterStartPage() const { return m_doc["masterStartPage"].toInt(1); }
    Q_INVOKABLE void setTitle(const QString &title);
    Q_INVOKABLE void setMasterStartPage(int page);
    Q_INVOKABLE void importAssets(const QVariantList &urls, const QString &category=QStringLiteral("ユーザー素材"));
    Q_INVOKABLE void placeAsset(const QString &source, double x, double y);
    Q_INVOKABLE void addIllustration(const QString &name, double x=22, double y=60);
    Q_INVOKABLE void resizeFrame(int index, double width, double height);
    Q_INVOKABLE void fitText();
    Q_INVOKABLE void applyMasterPreset(const QString &name);
    Q_INVOKABLE void generateToc();
    QVariantMap selected() const;
    QVariantList frames() const;
    int page() const { return m_page; }
    void setPage(int p);
    int pageCount() const;
    int selection() const { return m_selection; }
    QString filePath() const { return m_path; }
    QString status() const { return m_status; }
    bool dirty() const { return m_dirty; }
    QStringList issues() const;
    QVariantList frameFlags() const;
    QStringList fonts() const;
    Q_INVOKABLE QString shortcutText(int standardKey) const;
    Q_INVOKABLE QStringList templates() const;
    bool snapEnabled() const { return m_snap; }
    void setSnapEnabled(bool on);
    Q_INVOKABLE void alignSelected(const QString &mode);
    Q_INVOKABLE void layoutSelected(const QString &mode);
    Q_INVOKABLE QVariantList search(const QString &query) const;
    Q_INVOKABLE int replaceAll(const QString &query, const QString &repl);
    Q_INVOKABLE void duplicatePage();
    Q_INVOKABLE void movePage(int delta);
    Q_INVOKABLE QVariantMap bookStats() const;
    Q_INVOKABLE QStringList recentFiles();
    Q_INVOKABLE bool openPath(const QString &path);
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void newDocument(const QString &name);
    Q_INVOKABLE bool open(const QUrl &url);
    Q_INVOKABLE bool saveAs(const QUrl &url);
    Q_INVOKABLE bool save();
    Q_INVOKABLE void setField(const QString &key,const QVariant &value);
    Q_INVOKABLE void moveFrame(int index,double x,double y);
    Q_INVOKABLE QVariantMap layoutPosition(int index,double x,double y,double toleranceX,double toleranceY) const;
    Q_INVOKABLE void moveFrameExact(int index,double x,double y);
    Q_INVOKABLE void nudge(double dx,double dy);
    Q_INVOKABLE void duplicateFrame();
    Q_INVOKABLE void applyPreset(const QString &name);
    Q_INVOKABLE void addText();
    Q_INVOKABLE void addPage(const QString &name);
    Q_INVOKABLE void removeFrame();
    Q_INVOKABLE void removePage();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void addImage(const QUrl &url,bool floating,double x=-1,double y=-1);
    bool replaceImageAt(int page,const QString &scope,int index,const QUrl &url,QString *error);
    Q_INVOKABLE bool replaceSelectedImage(const QUrl &url);
    Q_INVOKABLE void removeFloat();
    Q_INVOKABLE bool exportFile(const QUrl &url,bool pdf);
    Q_INVOKABLE void report(const QString &message);
    void commitFrame(int index,const QJsonObject &frame);
signals:
    void changed();
    void pageChanged();
    void viewChanged();
    void selectionChanged();
private:
    void commit(const QJsonObject &doc);
    void watch();
    QJsonArray currentFrames() const;
    void commitFrames(const QJsonArray &frames,const QJsonArray &gallery={});
    QString m_scope="page";
    QString m_identity;
    QTemporaryDir m_assets;
    QJsonObject m_doc;
    QString m_path,m_revision,m_status;
    int m_page=0,m_selection=-1;
    bool m_dirty=false;
    bool m_snap=false;
    QStringList m_recent;
    void pushRecent(const QString &path);
    QList<QJsonObject> m_undo,m_redo;
    QElapsedTimer m_textEditTimer;
    QString m_textEditId;
    bool m_mergingText=false;
    QFileSystemWatcher m_watcher;
    int m_previewRevision=0;
    mutable QJsonObject m_flagsDoc, m_issuesDoc;
    mutable QString m_flagsRoot, m_flagsScope, m_issuesRoot;
    mutable int m_flagsPage=-1;
    mutable QVariantList m_flags;
    mutable QStringList m_issues;
};
