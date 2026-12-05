#include "document.h"
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainterPath>
#include <QSet>
#include <QRegularExpression>
#include <QUuid>

static void initializeLibraryResources() {
    static const bool initialized=[] { Q_INIT_RESOURCE(authoring_library); return true; }();
    Q_UNUSED(initialized);
}

namespace Hon {
namespace {
struct Library {
    QMap<QString,QJsonObject> templates, blocks, assets;
    QMap<QString,QString> sources;
    Library() {
        initializeLibraryResources();
        QStringList roots{":/library"};
        const auto custom=qEnvironmentVariable("HON_LIBRARY_PATH");
        if(!custom.isEmpty()) roots.append(QDir(custom).absolutePath());
        for(const auto &root:roots) {
            for(const auto &kind:{"templates","blocks","assets"}) {
                QDirIterator it(root+'/'+kind,QStringList{"*.json"},QDir::Files,QDirIterator::Subdirectories);
                while(it.hasNext()) {
                    QFile file(it.next()); if(!file.open(QIODevice::ReadOnly)) continue;
                    QJsonParseError error; const auto parsed=QJsonDocument::fromJson(file.readAll(),&error);
                    if(error.error!=QJsonParseError::NoError) { qWarning("Invalid library JSON %s: %s",qPrintable(file.fileName()),qPrintable(error.errorString())); continue; }
                    QJsonArray entries=parsed.isArray()?parsed.array():QJsonArray{parsed.object()};
                    for(auto value:entries) {
                        auto entry=value.toObject(); const auto id=entry["id"].toString();
                        if(!QRegularExpression("^[a-z0-9][a-z0-9-]{0,79}$").match(id).hasMatch()) { qWarning("Invalid library id in %s",qPrintable(file.fileName())); continue; }
                        entry["_root"]=root; entry["_file"]=file.fileName();
                        if(QString(kind)=="templates") templates[id]=entry;
                        else if(QString(kind)=="blocks") blocks[id]=entry;
                        else assets[id]=entry;
                        for(auto asset:entry["assets"].toArray()) {
                            const auto a=asset.toObject();
                            const auto relative=a["source"].toString();
                            const auto path=a["path"].toString(relative);
                            sources[relative]=path.startsWith(":/")?path:QDir(root).filePath(path);
                        }
                    }
                }
            }
        }
    }
};
Library &library() { static Library value; return value; }
QString freshId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QJsonArray freshFrames(QJsonArray frames) {
    for(int i=0;i<frames.size();++i) {
        auto f=frames[i].toObject(); f["id"]=freshId();
        if(f["type"]=="text" || f["type"]=="code") {
            const auto family=f.value("fontFamily").toString();
            if(family=="@serif") f["fontFamily"]=defaultFont(true);
            else if(family=="@mono" || (family.isEmpty() && f["type"]=="code")) f["fontFamily"]=codeFont();
            else if(family=="@sans" || family.isEmpty()) f["fontFamily"]=defaultFont();
        }
        frames[i]=f;
    }
    return frames;
}
QVariantMap metadata(const QJsonObject &entry) {
    return {{"id",entry["id"].toString()},{"title",entry["name"].toString()},
        {"category",entry["category"].toString()},{"description",entry["description"].toString()},
        {"tags",entry["tags"].toArray().toVariantList()},{"kind",entry["kind"].toString()},
        {"url",entry["url"].toString()},{"source",entry["source"].toString()},{"license",entry["license"].toString()}};
}
}
QVariantList libraryTemplateCatalog() { QVariantList out; for(const auto &e:library().templates) out.append(metadata(e)); return out; }
QVariantList blockCatalog() { QVariantList out; for(const auto &e:library().blocks) out.append(metadata(e)); return out; }
QVariantList assetCatalog() {
    QVariantList out;
    for(const auto &e:library().assets) {
        auto item=metadata(e);
        if(e["kind"]=="image") {
            const auto path=library().sources.value(e["source"].toString());
            item["url"]=path.startsWith(":/")?"qrc"+path:QUrl::fromLocalFile(path).toString();
        }
        out.append(item);
    }
    return out;
}
QString libraryAssetSource(const QString &relative) { return library().sources.value(relative); }
bool hasLibraryTemplate(const QString &name) { return library().templates.contains(name); }
bool hasVectorAsset(const QString &name) { return library().assets.value(name)["kind"]=="vector"; }
QJsonObject makeLibraryTemplate(const QString &name) {
    const auto entry=library().templates.value(name); if(entry.isEmpty()) return {};
    auto doc=entry["document"].toObject();
    if(entry.contains("documentSource")) {
        const auto source=entry["documentSource"].toString();
        QFile file(source.startsWith(":/")?source:QDir(entry["_root"].toString()).filePath(source));
        if(!file.open(QIODevice::ReadOnly)) { qWarning("Cannot open template source: %s",qPrintable(file.fileName())); return {}; }
        doc=QJsonDocument::fromJson(file.readAll()).object();
    }
    if(doc.isEmpty()) return {};
    auto pages=doc["pages"].toArray();
    if(entry.contains("pageSelection")) {
        QJsonArray selected;
        for(auto index:entry["pageSelection"].toArray()) if(index.toInt()>=0 && index.toInt()<pages.size()) selected.append(pages[index.toInt()]);
        pages=selected; doc["masterStartPage"]=entry["masterStartPage"].toInt(1);
    }
    QSet<QString> used;
    for(int i=0;i<pages.size();++i) {
        auto page=pages[i].toObject(); page["id"]=freshId(); page["frames"]=freshFrames(page["frames"].toArray());
        for(auto f:page["frames"].toArray()) for(auto key:{"source","floatImage"})
            if(f.toObject().contains(key)) used.insert(f.toObject()[key].toString());
        pages[i]=page;
    }
    doc["pages"]=pages;
    for(auto region:{"header","footer"}) {
        doc[region]=freshFrames(doc[region].toArray());
        for(auto f:doc[region].toArray()) for(auto key:{"source","floatImage"})
            if(f.toObject().contains(key)) used.insert(f.toObject()[key].toString());
    }
    QJsonArray assets;
    for(auto a:doc["assets"].toArray()) if(used.remove(a.toObject()["source"].toString())) assets.append(a);
    for(const auto &source:used) assets.append(QJsonObject{{"source",source},{"name",QFileInfo(source).baseName()}});
    doc["assets"]=assets;
    QString error;
    if(!validate(doc,&error)) { qWarning("Invalid template %s: %s",qPrintable(name),qPrintable(error)); return {}; }
    return doc;
}
QJsonArray makeBlock(const QString &name) { return freshFrames(library().blocks.value(name)["frames"].toArray()); }

void paintVectorAsset(QPainter *p,const QRectF &rect,const QString &name,const QColor &color) {
    const auto entry=library().assets.value(name); if(entry["kind"]!="vector") return;
    const double scale=std::min(rect.width(),rect.height())/100;
    p->save();
    if(entry["stretch"].toBool()) { p->translate(rect.topLeft()); p->scale(rect.width()/100,rect.height()/100); }
    else { p->translate(rect.center()-QPointF(50*scale,50*scale)); p->scale(scale,scale); }
    p->setRenderHint(QPainter::Antialiasing);
    for(auto value:entry["paths"].toArray()) {
        const auto part=value.toObject(); QPainterPath path;
        for(auto command:part["commands"].toArray()) {
            const auto c=command.toArray(); if(c.isEmpty()) continue; const auto op=c[0].toString();
            if(op=="M" && c.size()==3) path.moveTo(c[1].toDouble(),c[2].toDouble());
            else if(op=="L" && c.size()==3) path.lineTo(c[1].toDouble(),c[2].toDouble());
            else if(op=="C" && c.size()==7) path.cubicTo(c[1].toDouble(),c[2].toDouble(),c[3].toDouble(),c[4].toDouble(),c[5].toDouble(),c[6].toDouble());
            else if(op=="Q" && c.size()==5) path.quadTo(c[1].toDouble(),c[2].toDouble(),c[3].toDouble(),c[4].toDouble());
            else if(op=="E" && c.size()==5) path.addEllipse(c[1].toDouble(),c[2].toDouble(),c[3].toDouble(),c[4].toDouble());
            else if(op=="R" && c.size()==5) path.addRect(c[1].toDouble(),c[2].toDouble(),c[3].toDouble(),c[4].toDouble());
            else if(op=="Z") path.closeSubpath();
        }
        auto resolve=[&](QString value) { return value=="currentColor"?color:QColor(value); };
        const auto fill=part["fill"].toString("none");
        p->setBrush(fill=="none"?QBrush(Qt::NoBrush):QBrush(resolve(fill)));
        const auto stroke=part["stroke"].toString("currentColor");
        p->setPen(stroke=="none"?QPen(Qt::NoPen):QPen(resolve(stroke),part["width"].toDouble(2.5),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p->drawPath(path);
    }
    p->restore();
}
}
