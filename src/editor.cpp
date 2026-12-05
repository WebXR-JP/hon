#include "i18n.h"
#include "editor.h"
#include "editorassets.h"
#include "layoutguide.h"
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QKeySequence>
#include <QImage>
#include <QSettings>
#include <cmath>
#include <QJsonArray>
#include <QUuid>
#include <algorithm>
#include <QClipboard>
#include <QFile>
#include <QMimeData>
#include <QJsonDocument>
#include <QImageReader>
#include <QSet>

static QString uniqueId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
static double snapRound(bool snap,double v) { return snap?std::round(v/5)*5:std::round(v*10)/10; }
Editor::Editor(QObject *parent):QObject(parent),m_doc(Hon::makeTemplate("book-tech")),m_identity(uniqueId()) {
    QString assetError;
    if(!Hon::installTemplateAssets(&m_doc,root(),&assetError)) m_status=assetError;
    m_dirty=true;
    connect(this,&Editor::changed,this,[this]{
        ++m_previewRevision;
        emit pageChanged();
        emit viewChanged();
        emit selectionChanged();
    });
    connect(&m_watcher,&QFileSystemWatcher::directoryChanged,this,[this] {
        QJsonObject doc; QString rev,error;
        if(!Hon::read(m_path,&doc,&rev,&error)) { report(error); return; }
        if(rev==m_revision) return;
        if(m_dirty) { report(Hon::msg("editor.externalChangeDirty")); return; }
        m_doc=doc; m_revision=rev; m_page=std::min(m_page,pageCount()-1); m_selection=-1; m_undo.clear(); m_redo.clear(); report(Hon::msg("editor.externalChangeLoaded"));
    });
}
QString Editor::root() const { return m_path.isEmpty()?m_assets.path():QFileInfo(m_path).absolutePath(); }
int Editor::pageCount() const { return m_doc["pages"].toArray().size(); }
QJsonArray Editor::currentFrames() const { return m_scope=="page"?m_doc["pages"].toArray()[m_page].toObject()["frames"].toArray():m_doc[m_scope].toArray(); }
QVariantList Editor::frames() const { return currentFrames().toVariantList(); }
void Editor::setScope(const QString &scope) {
    if(!QStringList{"page","header","footer"}.contains(scope)) return;
    if(m_scope==scope) return;
    m_textEditTimer.invalidate();
    m_scope=scope; m_selection=-1; emit changed();
}
QString Editor::liveRevision() const { return Hon::revision(m_identity.toUtf8()+QJsonDocument(m_doc).toJson(QJsonDocument::Compact)); }
bool Editor::replaceDocument(const QJsonObject &doc,const QString &expected,QString *error) {
    if(expected!=liveRevision()) { *error="The editor changed. Read get_document again before updating."; return false; }
    if(!Hon::validate(doc,error)) return false;
    auto replacement=doc;
    if(!Hon::installTemplateAssets(&replacement,root(),error)) return false;
    m_page=std::min(m_page,int(doc["pages"].toArray().size())-1); m_selection=-1; commit(replacement); return true;
}
QVariantMap Editor::selected() const { auto fs=frames(); return m_selection>=0 && m_selection<fs.size()?fs[m_selection].toMap():QVariantMap{}; }
QStringList Editor::issues() const {
    if(m_issuesDoc!=m_doc || m_issuesRoot!=root()) { m_issuesDoc=m_doc; m_issuesRoot=root(); m_issues=Hon::warnings(m_doc,root()); }
    return m_issues;
}
QVariantList Editor::frameFlags() const {
    if(m_flagsDoc==m_doc && m_flagsRoot==root() && m_flagsScope==m_scope && m_flagsPage==m_page) return m_flags;
    QVariantList out;
    for(auto fv:currentFrames()) {
        auto f=fv.toObject(); bool overflow=false,missing=false;
        if(f["type"]=="code") { overflow=Hon::codeOverflows(f,root()); }
        else if(f["type"]=="text") {
            overflow=Hon::textOverflows(Hon::resolvedFrame(f,m_doc,m_page),root());
            if(f.contains("floatImage") && QImage(Hon::assetPath(root(),f["floatImage"].toString())).isNull()) missing=true;
        } else if(f["type"]=="image" && QImage(Hon::assetPath(root(),f["source"].toString())).isNull()) {
            missing=true;
        }
        out.append(QVariantMap{{"overflow",overflow},{"missing",missing}});
    }
    m_flagsDoc=m_doc; m_flagsRoot=root(); m_flagsScope=m_scope; m_flagsPage=m_page; m_flags=out;
    return out;
}
QStringList Editor::fonts() const {
    auto fonts=Hon::bundledFonts();
    for(const auto &family:QFontDatabase::families()) if(!fonts.contains(family)) fonts.append(family);
    return fonts;
}
QString Editor::shortcutText(int standardKey) const {
    // Shortcut.nativeText does not expose the sequences list in Qt 6.5/6.8.
    return QKeySequence(static_cast<QKeySequence::StandardKey>(standardKey)).toString(QKeySequence::NativeText);
}
QStringList Editor::templates() const { return Hon::templateNames(); }
void Editor::report(const QString &s) { m_status=s; emit changed(); }
void Editor::setPage(int p) {
    if(p<0 || p>=pageCount() || p==m_page) return;
    m_textEditTimer.invalidate();
    m_page=p; m_selection=-1;
    // Navigation does not change the document or invalidate every thumbnail.
    emit pageChanged();
    emit viewChanged();
    emit selectionChanged();
}
void Editor::select(int index) { const int next=index>=0 && index<currentFrames().size()?index:-1; if(next==m_selection) return; m_textEditTimer.invalidate(); m_selection=next; emit selectionChanged(); }
void Editor::watch() {
    auto paths=m_watcher.directories(); if(!paths.isEmpty()) m_watcher.removePaths(paths);
    if(!m_path.isEmpty()) m_watcher.addPath(root());
}
void Editor::newDocument(const QString &name) {
    auto doc=Hon::makeTemplate(name);
    if(doc.isEmpty()) { report(Hon::msg("editor.templateLoadFailed")); return; }
    m_doc=doc; m_identity=uniqueId(); m_scope="page"; m_path.clear(); m_revision.clear(); m_page=0; m_selection=-1;
    QString assetError;
    const bool assetsOk=Hon::installTemplateAssets(&m_doc,root(),&assetError);
    m_undo.clear(); m_redo.clear(); m_dirty=true; watch(); report(assetsOk?Hon::msg("editor.createdFromTemplate"):assetError);
}
bool Editor::open(const QUrl &url) {
    QString path=url.toLocalFile(),rev,error; QJsonObject doc;
    if(!Hon::read(path,&doc,&rev,&error)) { report(error); return false; }
    m_doc=doc; m_identity=uniqueId(); m_scope="page"; m_path=path; m_revision=rev; m_page=0; m_selection=-1; m_dirty=false; m_undo.clear(); m_redo.clear(); watch(); pushRecent(path); report(Hon::msg("editor.opened")); return true;
}
bool Editor::saveAs(const QUrl &url) {
    QString path=url.toLocalFile(); if(path.isEmpty()) return false;
    if(!path.endsWith(".hon.json",Qt::CaseInsensitive)) path+=".hon.json";
    if(QFileInfo(path).absoluteFilePath()==QFileInfo(m_path).absoluteFilePath()) return save();
    if(QFile::exists(path)) { report(Hon::msg("editor.cannotOverwrite")); return false; }
    QString newRoot=QFileInfo(path).absolutePath(),error,rev;
    auto copy=m_doc;
    if(!EditorAssets::copyForSaveAs(&copy,root(),newRoot,&error)) { report(error); return false; }
    if(!Hon::save(path,copy,{},&rev,&error)) { report(error); return false; }
    m_doc=copy; m_path=path; m_revision=rev; m_dirty=false; m_undo.clear(); m_redo.clear(); watch(); pushRecent(path); report(Hon::msg("editor.saved")); return true;
}
bool Editor::save() {
    m_textEditTimer.invalidate();
    if(m_path.isEmpty()) { report(Hon::msg("editor.chooseSavePath")); return false; }
    QString rev,error;
    if(!Hon::save(m_path,m_doc,m_revision,&rev,&error)) { report(error); return false; }
    m_revision=rev; m_dirty=false; report(Hon::msg("editor.saved")); return true;
}
void Editor::commit(const QJsonObject &doc) {
    QString error; if(!Hon::validate(doc,&error)) { report(error); return; }
    if(doc==m_doc) return;
    if(!m_mergingText) {
        m_textEditTimer.invalidate();
        m_undo.append(m_doc); if(m_undo.size()>100) m_undo.removeFirst();
    }
    m_redo.clear(); m_doc=doc; m_dirty=true; m_status.clear(); emit changed();
}
void Editor::commitFrames(const QJsonArray &frames,const QJsonArray &gallery) {
    auto doc=m_doc; doc["version"]=5;
    if(!gallery.isEmpty()) doc["assets"]=gallery;
    if(m_scope=="page") {
        auto pages=doc["pages"].toArray(); auto page=pages[m_page].toObject(); page["frames"]=frames; pages[m_page]=page; doc["pages"]=pages;
    } else doc[m_scope]=frames;
    commit(doc);
}
void Editor::commitFrame(int index,const QJsonObject &frame) {
    auto fs=currentFrames(); if(index<0 || index>=fs.size()) return;
    fs[index]=frame; commitFrames(fs);
}
void Editor::setField(const QString &key,const QVariant &value) {
    if(m_selection<0) return;
    if(key=="text") { updateText(value.toString()); return; }
    auto frame=QJsonObject::fromVariantMap(selected());
    if(key=="width" || key=="height") { resizeFrame(m_selection,key=="width"?value.toDouble():frame["width"].toDouble(),key=="height"?value.toDouble():frame["height"].toDouble()); return; }
    if(key=="x" || key=="y") { moveFrame(m_selection,key=="x"?value.toDouble():frame["x"].toDouble(),key=="y"?value.toDouble():frame["y"].toDouble()); return; }
    if(key=="writingMode" && value.toString()=="vertical-rl") { frame.remove("floatImage"); frame.remove("floatSide"); frame.remove("floatWidth"); if(frame["align"]=="justify") frame["align"]="left"; }
    frame[key]=QJsonValue::fromVariant(value); commitFrame(m_selection,frame);
}
void Editor::moveFrame(int index,double x,double y) {
    if(index<0 || index>=frames().size()) return;
    auto f=QJsonObject::fromVariantMap(frames()[index].toMap());
    f["x"]=std::round(std::clamp(snapRound(m_snap,x),0.0,210-f["width"].toDouble())*10)/10;
    f["y"]=std::round(std::clamp(snapRound(m_snap,y),0.0,297-f["height"].toDouble())*10)/10; commitFrame(index,f);
}
QVariantMap Editor::layoutPosition(int index,double x,double y,double toleranceX,double toleranceY) const {
    return LayoutGuide::position(currentFrames(),index,x,y,toleranceX,toleranceY,m_snap);
}
void Editor::moveFrameExact(int index,double x,double y) {
    auto fs=currentFrames();
    if(index<0 || index>=fs.size() || !std::isfinite(x) || !std::isfinite(y)) return;
    auto f=fs[index].toObject();
    f["x"]=std::clamp(x,0.0,std::max(0.0,210-f.value("width").toDouble()));
    f["y"]=std::clamp(y,0.0,std::max(0.0,297-f.value("height").toDouble()));
    commitFrame(index,f);
}
void Editor::nudge(double dx,double dy) {
    if(m_selection<0 || m_selection>=frames().size()) return;
    auto f=QJsonObject::fromVariantMap(selected());
    // Arrow keys move by the requested amount even when pointer snapping is on.
    f["x"]=std::clamp(f.value("x").toDouble()+dx,0.0,std::max(0.0,210-f.value("width").toDouble()));
    f["y"]=std::clamp(f.value("y").toDouble()+dy,0.0,std::max(0.0,297-f.value("height").toDouble()));
    commitFrame(m_selection,f);
}
void Editor::duplicateFrame() {
    if(m_selection<0 || m_selection>=frames().size()) return;
    auto fs=currentFrames(); auto f=fs[m_selection].toObject(); f["id"]=uniqueId();
    f["x"]=std::round(std::clamp(f["x"].toDouble()+6,0.0,210-f["width"].toDouble())*10)/10;
    f["y"]=std::round(std::clamp(f["y"].toDouble()+6,0.0,297-f["height"].toDouble())*10)/10;
    fs.append(f); commitFrames(fs); select(fs.size()-1);
}
void Editor::applyPreset(const QString &name) {
    if(m_selection<0) return;
    auto f=QJsonObject::fromVariantMap(selected()); if(f["type"]!="text" && f["type"]!="code") return;
    if(name=="heading") { f["fontSize"]=22; f["bold"]=true; f["lineHeight"]=1.4; }
    else if(name=="body") { f["fontSize"]=11; f["bold"]=false; f["lineHeight"]=1.8; f["color"]="#263138"; }
    else if(name=="caption") { f["fontSize"]=9; f["color"]="#627468"; f["lineHeight"]=1.5; }
    else if(name=="memo") { f["fontSize"]=10; f["background"]="#f2f5ec"; f["color"]="#3b5044"; }
    else return;
    commitFrame(m_selection,f);
}
void Editor::setSnapEnabled(bool on) { if(m_snap==on) return; m_snap=on; emit changed(); }
void Editor::alignSelected(const QString &mode) {
    if(m_selection<0) return;
    auto f=QJsonObject::fromVariantMap(selected());
    double x=f["x"].toDouble(),y=f["y"].toDouble(),w=f["width"].toDouble(),h=f["height"].toDouble();
    if(mode=="left") x=22; else if(mode=="hcenter") x=(210-w)/2; else if(mode=="right") x=188-w;
    else if(mode=="top") y=m_scope=="header"?10:m_scope=="footer"?279:26; else if(mode=="vcenter") y=(297-h)/2; else if(mode=="bottom") y=271-h;
    else return;
    x=std::clamp(x,0.0,210-w); y=std::clamp(y,0.0,297-h);
    f["x"]=std::round(x*10)/10; f["y"]=std::round(y*10)/10; commitFrame(m_selection,f);
}
void Editor::layoutSelected(const QString &mode) {
    if(m_selection<0) return;
    double x=22, width=166;
    if(mode=="left") width=80;
    else if(mode=="right") { x=108; width=80; }
    else if(mode!="full") return;

    auto frame=QJsonObject::fromVariantMap(selected());
    const QString type=frame.value("type").toString();
    if(type=="text" || type=="code") {
        const double padding=frame.value("padding").toDouble();
        if(2*padding+1>width) {
            report(Hon::msg("editor.columnPaddingTooLarge")); return;
        }
        if(frame.contains("floatImage") && frame.value("floatWidth").toDouble(30)>width-2*padding-5) {
            report(Hon::msg("editor.columnFloatTooLarge")); return;
        }
    }
    frame["x"]=x; frame["width"]=width;
    commitFrame(m_selection,frame);
}
QVariantList Editor::search(const QString &query) const {
    QVariantList out; if(query.isEmpty()) return out;
    auto countIn=[&](const QString &text) {
        int count=0,pos=0;
        while((pos=text.indexOf(query,pos,Qt::CaseInsensitive))>=0) { ++count; pos+=query.size(); }
        return count;
    };
    auto pages=m_doc["pages"].toArray();
    for(int p=0;p<pages.size();++p) {
        auto fs=pages[p].toObject()["frames"].toArray();
        for(int i=0;i<fs.size();++i) {
            int count=countIn(fs[i].toObject()["text"].toString());
            if(count>0) out.append(QVariantMap{{"scope","page"},{"page",p},{"frame",i},{"count",count}});
        }
    }
    for(auto region:{"header","footer"}) if(m_doc.contains(region)) {
        auto fs=m_doc[region].toArray();
        for(int i=0;i<fs.size();++i) {
            int count=countIn(fs[i].toObject()["text"].toString());
            if(count>0) out.append(QVariantMap{{"scope",QString(region)},{"page",m_page},{"frame",i},{"count",count}});
        }
    }
    return out;
}
int Editor::replaceAll(const QString &query,const QString &repl) {
    if(query.isEmpty()) return 0;
    auto doc=m_doc; int total=0;
    auto replaceFrames=[&](QJsonArray frames) {
        for(int i=0;i<frames.size();++i) {
            auto f=frames[i].toObject(); auto text=f["text"].toString(); if(text.isEmpty()) continue;
            int count=text.count(query,Qt::CaseInsensitive);
            if(count>0) { f["text"]=QString(text).replace(query,repl,Qt::CaseInsensitive); f.remove("spans"); total+=count; frames[i]=f; }
        }
        return frames;
    };
    auto pages=doc["pages"].toArray();
    for(int p=0;p<pages.size();++p) { auto page=pages[p].toObject(); page["frames"]=replaceFrames(page["frames"].toArray()); pages[p]=page; }
    doc["pages"]=pages;
    for(auto region:{"header","footer"}) if(doc.contains(region)) doc[region]=replaceFrames(doc[region].toArray());
    if(total==0) { report(Hon::msg("search.notFound")); return 0; }
    commit(doc); report(Hon::msg("search.replaced").arg(total)); return total;
}
void Editor::duplicatePage() {
    auto pages=m_doc["pages"].toArray(); if(m_page<0 || m_page>=pages.size()) return;
    auto page=pages[m_page].toObject(); page["id"]=uniqueId();
    auto fs=page["frames"].toArray();
    for(int i=0;i<fs.size();++i) { auto f=fs[i].toObject(); f["id"]=uniqueId(); fs[i]=f; }
    page["frames"]=fs; pages.insert(m_page+1,page);
    auto doc=m_doc; doc["pages"]=pages; commit(doc); setPage(m_page+1);
}
void Editor::movePage(int delta) {
    auto pages=m_doc["pages"].toArray(); int target=m_page+delta;
    if(target<0 || target>=pages.size()) return;
    auto current=pages[m_page]; pages[m_page]=pages[target]; pages[target]=current;
    auto doc=m_doc; doc["pages"]=pages; commit(doc); setPage(target);
}
QVariantMap Editor::bookStats() const {
    int frames=0,chars=0,images=0;
    auto countFrames=[&](const QJsonArray &fs) {
        for(auto fv:fs) {
            auto f=fv.toObject(); ++frames;
            chars+=f["text"].toString().size();
            if(f["type"]=="image") ++images;
            if(f.contains("floatImage")) ++images;
        }
    };
    for(auto pv:m_doc["pages"].toArray()) countFrames(pv.toObject()["frames"].toArray());
    for(auto region:{"header","footer"}) if(m_doc.contains(region)) countFrames(m_doc[region].toArray());
    return {{"pages",pageCount()},{"frames",frames},{"chars",chars},{"images",images},{"warnings",issues().size()}};
}
QStringList Editor::recentFiles() {
    QSettings settings; auto stored=settings.value("recent/files").toStringList();
    for(const auto &p: stored) if(!m_recent.contains(p)) m_recent.append(p);
    m_recent.erase(std::remove_if(m_recent.begin(),m_recent.end(),[](const QString &p){ return !QFile::exists(p); }),m_recent.end());
    while(m_recent.size()>8) m_recent.removeLast();
    if(m_recent!=stored) settings.setValue("recent/files",m_recent);
    return m_recent;
}
void Editor::pushRecent(const QString &path) {
    if(path.isEmpty()) return;
    m_recent.removeAll(path); m_recent.prepend(path);
    while(m_recent.size()>8) m_recent.removeLast();
    QSettings settings; settings.setValue("recent/files",m_recent);
}
bool Editor::openPath(const QString &path) { return open(QUrl::fromLocalFile(path)); }
void Editor::addText() {
    auto fs=currentFrames();
    const bool master=m_scope!="page";
    fs.append(QJsonObject{{"id",uniqueId()},{"type","text"},{"x",20},{"y",m_scope=="header"?10:m_scope=="footer"?279:54},{"width",master?170:130},{"height",master?8:70},{"text",m_scope=="header"?Hon::msg("common.header"):m_scope=="footer"?Hon::msg("common.footer"):Hon::msg("content.newText")},{"fontSize",master?9:11},{"lineHeight",1.65},{"fontFamily",Hon::defaultFont()}});
    commitFrames(fs); select(fs.size()-1);
}
void Editor::addCode() {
    if(m_scope!="page") { report(Hon::msg("editor.codeOnBodyPage")); return; }
    auto fs=currentFrames();
    fs.append(QJsonObject{{"id",uniqueId()},{"type","code"},{"x",22},{"y",60},{"width",166},{"height",110},
        {"text","const position = { x: 0, y: 1, z: 0 };\nconsole.log(position);"},
        {"fontFamily",Hon::codeFont()},{"fontSize",9.5},{"lineHeight",1.4},{"padding",4},
        {"color","#142239"},{"background","#f1f4f8"},{"language","javascript"},{"filename","example.js"},{"lineNumbers",true},{"wrap",true}});
    commitFrames(fs); select(fs.size()-1);
}
void Editor::copyCode() {
    if(selected()["type"]=="code") { QGuiApplication::clipboard()->setText(selected()["text"].toString()); report(Hon::msg("editor.codeCopied")); }
}
void Editor::addBlock(const QString &id,double x,double y) {
    if(m_scope!="page") { report(Hon::msg("editor.blockOnBodyPage")); return; }
    auto block=Hon::makeBlock(id); if(block.isEmpty()) return;
    double w=0,h=0; for(auto v:block) { auto f=v.toObject(); w=std::max(w,f["x"].toDouble()+f["width"].toDouble()); h=std::max(h,f["y"].toDouble()+f["height"].toDouble()); }
    x=std::clamp(x,0.0,std::max(0.0,210-w)); y=std::clamp(y,0.0,std::max(0.0,297-h));
    auto fs=currentFrames();
    if(fs.size()+block.size()>500) return;
    auto gallery=m_doc.value("assets").toArray(); QString error;
    if(!EditorAssets::installBlockImages(&block,root(),&gallery,&error)) { report(error); return; }
    for(auto v:block) { auto f=v.toObject(); f["x"]=f["x"].toDouble()+x; f["y"]=f["y"].toDouble()+y; fs.append(f); }
    commitFrames(fs,gallery); select(fs.size()-block.size()+1);
}
void Editor::addCatalogAsset(const QString &id,double x,double y) {
    for(const auto &entry:Hon::assetCatalog()) {
        const auto asset=entry.toMap();
        if(asset["id"]==id && asset["kind"]=="image") {
            QString error;
            if(!placeImage(Hon::libraryAssetSource(asset["source"].toString()),x,y,&error)) report(error);
            return;
        }
    }
    if(!Hon::hasVectorAsset(id)) return;
    const double size=m_scope=="page"?28:14;
    auto fs=currentFrames(); fs.append(QJsonObject{{"id",uniqueId()},{"type","vector"},{"asset",id},
        {"x",std::clamp(x,0.0,210-size)},{"y",std::clamp(y,0.0,297-size)},{"width",size},{"height",size},{"color","#2457bf"}});
    commitFrames(fs); select(fs.size()-1);
}
void Editor::addPage(const QString &name) {
    auto source=Hon::makeTemplate(name); QString error;
    if(!Hon::installTemplateAssets(&source,root(),&error)) { report(error); return; }
    auto added=source["pages"].toArray(); auto pages=m_doc["pages"].toArray();
    int first=m_page+1;
    const bool alignSpread=added.size()==2 && source["firstPageSide"]=="left" && first%2!=(firstPageSide()=="left"?0:1);
    if(added.isEmpty() || pages.size()+added.size()+(alignSpread?1:0)>500) { report(Hon::msg("editor.pageLimit")); return; }
    if(alignSpread) { pages.insert(first,QJsonObject{{"id",uniqueId()},{"frames",QJsonArray{}},{"title",Hon::msg("content.spreadBlankTitle")}}); ++first; }
    for(int i=0;i<added.size();++i) {
        auto p=added[i].toObject(); p["id"]=uniqueId(); auto fs=p["frames"].toArray();
        for(int j=0;j<fs.size();++j) { auto f=fs[j].toObject(); f["id"]=uniqueId(); fs[j]=f; }
        p["frames"]=fs; pages.insert(first+i,p);
    }
    auto doc=m_doc;
    auto gallery=doc["assets"].toArray(); QSet<QString> known;
    for(auto a:gallery) known.insert(a.toObject()["source"].toString());
    for(auto a:source["assets"].toArray()) if(!known.contains(a.toObject()["source"].toString())) gallery.append(a);
    doc["assets"]=gallery; doc["version"]=5; doc["pages"]=pages; commit(doc); setScope("page"); setPage(first);
    if(alignSpread) report(Hon::msg("editor.spreadBlankAdded"));
}
void Editor::removeFrame() {
    if(m_selection<0) return;
    auto fs=currentFrames(); fs.removeAt(m_selection); m_selection=-1; commitFrames(fs);
}
void Editor::removePage() {
    if(pageCount()<=1) { report(Hon::msg("editor.lastPage")); return; }
    auto pages=m_doc["pages"].toArray(); pages.removeAt(m_page);
    auto doc=m_doc; doc["pages"]=pages; m_page=std::min(m_page,static_cast<int>(pages.size())-1); m_selection=-1; commit(doc);
}
void Editor::moveLayer(bool forward) {
    auto fs=currentFrames(); int target=m_selection+(forward?1:-1);
    if(m_selection<0 || target<0 || target>=fs.size()) return;
    auto frame=fs.takeAt(m_selection); fs.insert(target,frame); m_selection=target; commitFrames(fs);
}
void Editor::undo() {
    m_textEditTimer.invalidate();
    if(m_undo.isEmpty()) return;
    const auto id=selected()["id"].toString(); m_redo.append(m_doc); m_doc=m_undo.takeLast(); m_page=std::min(m_page,pageCount()-1); m_selection=-1;
    const auto fs=currentFrames(); for(int i=0;i<fs.size();++i) if(fs[i].toObject()["id"]==id) { m_selection=i; break; }
    m_dirty=true; emit changed();
}
void Editor::redo() {
    m_textEditTimer.invalidate();
    if(m_redo.isEmpty()) return;
    const auto id=selected()["id"].toString(); m_undo.append(m_doc); m_doc=m_redo.takeLast(); m_page=std::min(m_page,pageCount()-1); m_selection=-1;
    const auto fs=currentFrames(); for(int i=0;i<fs.size();++i) if(fs[i].toObject()["id"]==id) { m_selection=i; break; }
    m_dirty=true; emit changed();
}
void Editor::addImage(const QUrl &url,bool floating,double x,double y) {
    if(floating && (m_selection<0 || selected()["type"]!="text" || selected()["writingMode"]=="vertical-rl")) { report(Hon::msg("editor.selectTextFrame")); return; }
    QString error; auto relative=Hon::importImage(url.toLocalFile(),root(),&error); if(relative.isEmpty()) { report(error); return; }
    auto gallery=m_doc.value("assets").toArray(); bool known=false;
    for(auto item:gallery) if(item.toObject()["source"]==relative) { known=true; break; }
    if(!known && gallery.size()<2000) gallery.append(QJsonObject{{"source",relative},{"name",QFileInfo(url.toLocalFile()).fileName()}});
    if(floating) {
        auto f=QJsonObject::fromVariantMap(selected());
        const double availableWidth=f.value("width").toDouble()-2*f.value("padding").toDouble();
        if(availableWidth<10) { report(Hon::msg("editor.floatNeedsWidth")); return; }
        f["floatImage"]=relative; f["floatSide"]="right"; f["floatWidth"]=std::max(5.0,std::min(35.0,availableWidth-5));
        auto fs=currentFrames(); fs[m_selection]=f; commitFrames(fs,gallery); return;
    }
    auto fs=currentFrames();
    const bool master=m_scope!="page";
    QImageReader reader(Hon::assetPath(root(),relative)); const auto size=reader.size();
    const double w=master?22:100, h=std::clamp(w*size.height()/std::max(1,size.width()),5.0,master?16.0:190.0);
    fs.append(QJsonObject{{"id",uniqueId()},{"type","image"},{"x",std::clamp(x<0?22:x,0.0,210-w)},{"y",std::clamp(y<0?(m_scope=="header"?5:m_scope=="footer"?275:70):y,0.0,297-h)},{"width",w},{"height",h},{"source",relative}});
    commitFrames(fs,gallery); select(fs.size()-1);
}
bool Editor::replaceImageAt(int page,const QString &scope,int index,const QUrl &url,QString *error) {
    if(page<0 || page>=pageCount() || !QStringList{"page","header","footer"}.contains(scope)) {
        *error=Hon::msg("image.invalidTarget"); return false;
    }
    auto doc=m_doc; auto pages=doc.value("pages").toArray();
    auto targetPage=pages[page].toObject();
    auto fs=scope=="page"?targetPage.value("frames").toArray():doc.value(scope).toArray();
    if(index<0 || index>=fs.size() || fs[index].toObject().value("type")!="image") {
        *error=Hon::msg("image.replaceFrameMissing"); return false;
    }
    if(!url.isLocalFile()) { *error=Hon::msg("image.chooseLocal"); return false; }
    const QString relative=Hon::importImage(url.toLocalFile(),root(),error);
    if(relative.isEmpty()) return false;
    auto gallery=doc.value("assets").toArray();
    bool known=false;
    for(const auto &item:gallery) if(item.toObject().value("source")==relative) { known=true; break; }
    if(!known && gallery.size()<2000)
        gallery.append(QJsonObject{{"source",relative},{"name",QFileInfo(url.toLocalFile()).fileName()}});
    auto frame=fs[index].toObject(); frame["source"]=relative; fs[index]=frame;
    if(scope=="page") { targetPage["frames"]=fs; pages[page]=targetPage; doc["pages"]=pages; }
    else doc[scope]=fs;
    if(!gallery.isEmpty()) doc["assets"]=gallery;
    doc["version"]=5;
    if(!Hon::validate(doc,error)) return false;
    commit(doc);
    return true;
}
bool Editor::replaceSelectedImage(const QUrl &url) {
    QString error;
    if(replaceImageAt(m_page,m_scope,m_selection,url,&error)) return true;
    report(error); return false;
}
bool Editor::placeImage(const QString &source,double x,double y,QString *error) {
    if(currentFrames().size()>=500) { *error="Too many frames"; return false; }
    const auto before=currentFrames().size();
    addImage(QUrl::fromLocalFile(source),false,x,y);
    if(currentFrames().size()==before) { *error=m_status; return false; }
    return true;
}
void Editor::pasteImage() {
    const QMimeData *mime=QGuiApplication::clipboard()->mimeData();
    if(mime->hasImage()) {
        QImage image=qvariant_cast<QImage>(mime->imageData());
        const QString path=m_assets.filePath("clipboard.png");
        if(image.isNull() || !image.save(path,"PNG")) { report(Hon::msg("image.pasteFailed")); return; }
        addImage(QUrl::fromLocalFile(path),false);
    } else if(mime->hasUrls()) {
        for(auto url:mime->urls()) if(url.isLocalFile()) addImage(url,false);
    } else report(Hon::msg("image.clipboardEmpty"));
}
void Editor::dropImages(const QVariantList &urls,double x,double y) {
    for(auto value:urls) {
        const QUrl url=value.toUrl(); if(!url.isLocalFile()) continue;
        QString error; if(!placeImage(url.toLocalFile(),x,y,&error)) report(error);
        x+=3; y+=3;
    }
}
void Editor::removeFloat() { if(m_selection<0) return; auto f=QJsonObject::fromVariantMap(selected()); f.remove("floatImage"); f.remove("floatSide"); f.remove("floatWidth"); commitFrame(m_selection,f); }
bool Editor::exportFile(const QUrl &url,bool pdf) {
    QString path=url.toLocalFile(),error; auto suffix=pdf?QString(".pdf"):QString(".png"); if(!path.endsWith(suffix,Qt::CaseInsensitive)) path+=suffix;
    bool ok=pdf?Hon::exportPdf(path,m_doc,root(),&error):Hon::exportPng(path,m_doc,m_page,root(),300,&error);
    report(ok?Hon::msg("editor.exported").arg(path):error); return ok;
}

static QJsonObject spanStyle(QJsonObject span) { span.remove("start"); span.remove("length"); return span; }
static QJsonArray normalizeSpans(QList<QJsonObject> spans) {
    std::sort(spans.begin(),spans.end(),[](const auto &a,const auto &b){return a["start"].toInt()<b["start"].toInt();});
    QJsonArray result;
    for(auto span:spans) {
        if(span["length"].toInt()<=0 || spanStyle(span).isEmpty()) continue;
        if(!result.isEmpty()) {
            auto prev=result.last().toObject();
            if(prev["start"].toInt()+prev["length"].toInt()==span["start"].toInt() && spanStyle(prev)==spanStyle(span)) {
                prev["length"]=prev["length"].toInt()+span["length"].toInt(); result[result.size()-1]=prev; continue;
            }
        }
        result.append(span);
    }
    return result;
}
QVariantMap Editor::rangeStyle(int position) const {
    auto frame=QJsonObject::fromVariantMap(selected());
    QJsonObject style;
    for(auto key:{"bold","italic","underline","strikeOut","color","highlight"}) if(frame.contains(key)) style[key]=frame[key];
    for(auto sv:frame["spans"].toArray()) { auto s=sv.toObject(); if(position>=s["start"].toInt() && position<s["start"].toInt()+s["length"].toInt()) { auto props=spanStyle(s); for(auto it=props.begin();it!=props.end();++it) style[it.key()]=it.value(); break; } }
    return style.toVariantMap();
}
void Editor::formatRange(int start,int end,const QString &key,const QVariant &value) {
    auto f=QJsonObject::fromVariantMap(selected()); if(f["type"]!="text" && f["type"]!="code") return;
    if(!QStringList{"bold","italic","underline","strikeOut","color","highlight","clear"}.contains(key)) return;
    int length=f["text"].toString().size(); start=std::clamp(start,0,length); end=std::clamp(end,0,length);
    if(start>=end) { report(Hon::msg("style.selectTextFirst")); return; }
    QList<int> boundaries{0,length,start,end}; auto old=f["spans"].toArray();
    for(auto sv:old) { auto span=sv.toObject(); boundaries<<span["start"].toInt()<<span["start"].toInt()+span["length"].toInt(); }
    std::sort(boundaries.begin(),boundaries.end()); boundaries.erase(std::unique(boundaries.begin(),boundaries.end()),boundaries.end());
    QList<QJsonObject> result;
    int spanIndex=0;
    for(int i=0;i+1<boundaries.size();++i) {
        int a=boundaries[i],b=boundaries[i+1]; QJsonObject style;
        while(spanIndex<old.size() && old[spanIndex].toObject()["start"].toInt()+old[spanIndex].toObject()["length"].toInt()<=a) ++spanIndex;
        if(spanIndex<old.size() && old[spanIndex].toObject()["start"].toInt()<=a) style=spanStyle(old[spanIndex].toObject());
        if(a>=start && b<=end) { if(key=="clear") style={}; else style[key]=QJsonValue::fromVariant(value); }
        style["start"]=a; style["length"]=b-a; result.append(style);
    }
    f["spans"]=normalizeSpans(result); commitFrame(m_selection,f);
}
void Editor::updateText(const QString &text,bool groupTyping) {
    if(m_selection<0) return;
    auto f=QJsonObject::fromVariantMap(selected()); if(f["type"]!="text" && f["type"]!="code") return;
    const auto old=f["text"].toString(); if(text==old) return;
    int prefix=0,suffix=0;
    while(prefix<old.size() && prefix<text.size() && old[prefix]==text[prefix]) ++prefix;
    if(prefix>0 && prefix<old.size() && old[prefix].isLowSurrogate()) --prefix;
    while(suffix<old.size()-prefix && suffix<text.size()-prefix && old[old.size()-suffix-1]==text[text.size()-suffix-1]) ++suffix;
    if(suffix>0 && old[old.size()-suffix].isLowSurrogate()) --suffix;
    const int oldEnd=old.size()-suffix, inserted=text.size()-prefix-suffix, delta=text.size()-old.size();
    QList<QJsonObject> result; QJsonObject inherited;
    for(auto sv:f["spans"].toArray()) {
        auto span=sv.toObject(); int a=span["start"].toInt(),b=a+span["length"].toInt();
        if((prefix>0 && a<prefix && b>=prefix) || (prefix==0 && a==0)) inherited=spanStyle(span);
        if(a<prefix) { auto left=span; left["length"]=std::min(b,prefix)-a; result.append(left); }
        if(b>oldEnd) { auto right=span; int begin=std::max(a,oldEnd); right["start"]=begin+delta; right["length"]=b-begin; result.append(right); }
    }
    if(inserted>0 && !inherited.isEmpty()) { inherited["start"]=prefix; inherited["length"]=inserted; result.append(inherited); }
    const auto id=f["id"].toString();
    // A short uninterrupted typing burst is one undo step; other edits end it.
    m_mergingText=groupTyping && !m_undo.isEmpty() && m_redo.isEmpty() && m_textEditId==id
        && m_textEditTimer.isValid() && m_textEditTimer.elapsed()<1000;
    f["text"]=text; f["spans"]=normalizeSpans(result); commitFrame(m_selection,f);
    m_mergingText=false; m_textEditId=id;
    if(groupTyping) m_textEditTimer.start(); else m_textEditTimer.invalidate();
}

void Editor::setTitle(const QString &title) {
    if(title.trimmed().isEmpty()) return;
    auto doc=m_doc; doc["title"]=title.trimmed(); commit(doc);
}
void Editor::setMasterStartPage(int page) {
    auto doc=m_doc; doc["version"]=5; doc["masterStartPage"]=std::clamp(page,1,500); commit(doc);
}
QVariantList Editor::pages() const {
    QVariantList result;
    int index=0;
    for(auto pv:m_doc["pages"].toArray()) {
        QString title=pv.toObject()["title"].toString();
        for(auto fv:pv.toObject()["frames"].toArray()) {
            if(!pv.toObject()["title"].toString().isEmpty()) break;
            auto f=fv.toObject(); auto content=f["text"].toString().trimmed();
            if(content.isEmpty()) continue;
            if(title.isEmpty()) title=content.section('\n',0,0);
            if(f["fontSize"].toDouble()>=18 && !content.at(0).isDigit()) { title=content.section('\n',0,0); break; }
        }
        result.append(QVariantMap{{"index",index++},{"title",title.isEmpty()?Hon::msg("content.blankTitle"):title.left(32)}});
    }
    return result;
}
QVariantList Editor::assets() const {
    QVariantList result; QSet<QString> seen;
    auto append=[&](const QString &source,const QString &name,const QString &category=QStringLiteral("ユーザー素材"),const QVariantList &tags=QVariantList{}) {
        if(source.isEmpty() || seen.contains(source)) return;
        seen.insert(source); const auto path=Hon::assetPath(root(),source); QImageReader reader(path); auto size=reader.size();
        result.append(QVariantMap{{"source",source},{"name",name},{"title",name},{"category",category},{"tags",tags},{"kind","user"},{"url",QUrl::fromLocalFile(path)},{"width",size.width()},{"height",size.height()}});
    };
    for(auto value:m_doc["assets"].toArray()) { auto a=value.toObject(); append(a["source"].toString(),a["name"].toString(),a["category"].toString(QStringLiteral("ユーザー素材")),a["tags"].toArray().toVariantList()); }
    auto frames=[&](const QJsonArray &fs) { for(auto fv:fs) { auto f=fv.toObject(); for(auto key:{"source","floatImage"}) if(f.contains(key)) append(f[key].toString(),Hon::msg("content.imageName").arg(seen.size()+1)); } };
    for(auto pv:m_doc["pages"].toArray()) frames(pv.toObject()["frames"].toArray());
    for(auto region:{"header","footer"}) frames(m_doc[region].toArray());
    return result;
}
void Editor::importAssets(const QVariantList &urls,const QString &category) {
    auto gallery=m_doc["assets"].toArray(); QStringList errors;
    for(auto value:urls) {
        const QUrl url=value.toUrl(); if(!url.isLocalFile()) continue;
        if(gallery.size()>=2000) { errors.append(Hon::msg("image.galleryLimit")); break; }
        QString error; const auto source=Hon::importImage(url.toLocalFile(),root(),&error);
        if(source.isEmpty()) { errors.append(error); continue; }
        bool found=false;
        for(auto item:gallery) if(item.toObject()["source"]==source) { found=true; break; }
        if(!found) gallery.append(QJsonObject{{"source",source},{"name",QFileInfo(url.toLocalFile()).fileName()},{"category",category}});
    }
    auto doc=m_doc; doc["version"]=5; doc["assets"]=gallery; commit(doc);
    report(errors.isEmpty()?Hon::msg("image.addedToGallery"):errors.join('\n'));
}
void Editor::placeAsset(const QString &source,double x,double y) {
    const auto path=Hon::assetPath(root(),source);
    if(path.isEmpty()) { report(Hon::msg("image.notFound")); return; }
    QString error; if(!placeImage(path,x,y,&error)) report(error);
}
void Editor::addIllustration(const QString &name,double x,double y) {
    if(!QStringList{"cat","rabbit","plant"}.contains(name) || currentFrames().size()>=500) return;
    const double size=m_scope=="page"?42:14;
    auto fs=currentFrames();
    fs.append(QJsonObject{{"id",uniqueId()},{"type","illustration"},{"illustration",name},{"color","#8b78bd"},
                         {"x",std::clamp(x,0.0,210-size)},{"y",std::clamp(y,0.0,297-size)},{"width",size},{"height",size}});
    commitFrames(fs); select(fs.size()-1);
}
void Editor::resizeFrame(int index,double width,double height) {
    auto fs=currentFrames(); if(index<0 || index>=fs.size() || !std::isfinite(width) || !std::isfinite(height)) return;
    auto f=fs[index].toObject(); const double padding=f.value("padding").toDouble(); const double minSize=std::max(5.0,2*padding+1);
    f["width"]=std::clamp(snapRound(m_snap,width),f.contains("floatImage")?std::max(minSize,2*padding+10):minSize,210-f["x"].toDouble());
    f["height"]=std::clamp(snapRound(m_snap,height),minSize,297-f["y"].toDouble());
    if(f.contains("floatWidth")) f["floatWidth"]=std::max(5.0,std::min(f["floatWidth"].toDouble(),f["width"].toDouble()-2*padding-5));
    commitFrame(index,f);
}
void Editor::fitText() {
    auto f=QJsonObject::fromVariantMap(selected()); if(f["type"]!="text" && f["type"]!="code") return;
    auto overflows=[&] { return f["type"]=="code"?Hon::codeOverflows(f,root()):Hon::textOverflows(Hon::resolvedFrame(f,m_doc,m_page),root()); };
    double low=8,high=f["fontSize"].toDouble(11);
    if(high<low || !overflows()) { report(Hon::msg("fit.alreadyFits")); return; }
    f["fontSize"]=low;
    if(overflows()) { report(Hon::msg("fit.tooSmall")); return; }
    for(int i=0;i<12;++i) {
        const double mid=(low+high)/2; f["fontSize"]=mid;
        if(overflows()) high=mid; else low=mid;
    }
    f["fontSize"]=std::floor(low*4)/4; commitFrame(m_selection,f);
    report(Hon::msg("fit.adjusted").arg(f["fontSize"].toDouble()));
}
void Editor::applyMasterPreset(const QString &name) {
    auto frame=[&](double x,double y,double w,const QString &text,const QString &align) {
        return QJsonObject{{"id",uniqueId()},{"type","text"},{"x",x},{"y",y},{"width",w},{"height",8},
                           {"text",text},{"fontSize",8.5},{"fontFamily",Hon::defaultFont()},{"color","#45536b"},{"lineHeight",1.4},{"align",align}};
    };
    auto doc=m_doc; doc["version"]=5; doc["masterStartPage"]=2;
    doc["header"]=QJsonArray{frame(22,10,166,"{title}","left")};
    doc["footer"]=QJsonArray{frame(22,279,166,"{page}",name=="outer"?"right":"center")};
    commit(doc); setScope("footer");
    report(Hon::msg("editor.runningHeadPlaced"));
}
void Editor::generateToc() {
    auto titles=pages(); QList<QVariantMap> entries;
    for(const auto &value:titles) {
        auto entry=value.toMap(); const auto title=entry["title"].toString();
        if(entry["index"].toInt()==m_page || entry["index"].toInt()==0 || title==Hon::msg("content.blankTitle") || title.startsWith(Hon::msg("content.tocTitle"))) continue;
        entries.append(entry);
    }
    if(entries.isEmpty()) { report(Hon::msg("toc.needHeadings")); return; }
    const int extra=(entries.size()-1)/11;
    if(pageCount()+extra>500) { report(Hon::msg("toc.pageLimit")); return; }
    auto ps=m_doc["pages"].toArray();
    for(int group=0;group<=extra;++group) {
        auto page=Hon::makeTemplate("toc-editorial")["pages"].toArray()[0].toObject();
        QJsonArray fs;
        auto heading=page["frames"].toArray()[0].toObject(); heading["text"]=group==0?Hon::msg("content.tocTitle"):Hon::msg("content.tocContinued"); fs.append(heading);
        for(int row=0;row<11 && group*11+row<entries.size();++row) {
            auto entry=entries[group*11+row]; const int original=entry["index"].toInt();
            const int number=original+1+(original>m_page?extra:0);
            QJsonObject title{{"id",uniqueId()},{"type","text"},{"x",22},{"y",62+row*18},{"width",142},{"height",12},{"text",entry["title"].toString()},{"fontSize",11},{"fontFamily",Hon::defaultFont()},{"lineHeight",1.4}};
            auto num=title; num["id"]=uniqueId(); num["x"]=172; num["width"]=16; num["text"]=QString::number(number); num["align"]="right"; num["color"]="#8b78bd";
            fs.append(title); fs.append(num);
        }
        page["frames"]=fs;
        if(group==0) { page["id"]=ps[m_page].toObject()["id"]; ps[m_page]=page; }
        else ps.insert(m_page+group,page);
    }
    auto doc=m_doc; doc["version"]=5; doc["pages"]=ps; m_scope="page"; m_selection=-1; commit(doc);
    report(Hon::msg("toc.created"));
}
