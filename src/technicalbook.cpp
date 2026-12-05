#include "document.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QHash>
#include <QSet>
#include <QUuid>

// Referencing the initializer keeps the resource object in static-library links.
static void initializeBookResources() {
    static const bool initialized=[] { Q_INIT_RESOURCE(technical_book); return true; }();
    Q_UNUSED(initialized);
}

namespace Hon {
QJsonObject makeTechnicalTemplate(const QString &name) {
    initializeBookResources();
    QFile file(":/book/book.hon.json");
    if (!file.open(QIODevice::ReadOnly)) return {};
    auto doc=QJsonDocument::fromJson(file.readAll()).object();
    auto pages=doc["pages"].toArray();
    const QHash<QString,int> singlePages{{"cover-tech",0},{"toc-tech",2},{"chapter-tech",4},{"body-tech",9}};
    if (singlePages.contains(name)) {
        pages=QJsonArray{pages[singlePages[name]]};
        doc["masterStartPage"]=name=="cover-tech"?2:1;
    }
    auto freshFrames=[](QJsonArray frames) {
        for (int i=0;i<frames.size();++i) {
            auto f=frames[i].toObject();
            f["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);
            if (f["type"]=="text") f["fontFamily"]=defaultFont();
            frames[i]=f;
        }
        return frames;
    };
    for (int i=0;i<pages.size();++i) {
        auto p=pages[i].toObject(); p["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);
        p["frames"]=freshFrames(p["frames"].toArray()); pages[i]=p;
    }
    doc["pages"]=pages;
    for (auto region:{"header","footer"}) doc[region]=freshFrames(doc[region].toArray());
    QSet<QString> used;
    for (const auto &p:pages) for (const auto &f:p.toObject()["frames"].toArray())
        if (f.toObject()["type"]=="image") used.insert(f.toObject()["source"].toString());
    QJsonArray gallery;
    for (const auto &asset:doc["assets"].toArray()) if (used.contains(asset.toObject()["source"].toString())) gallery.append(asset);
    doc["assets"]=gallery;
    return doc;
}

bool installTemplateAssets(QJsonObject *doc,const QString &root,QString *error) {
    initializeBookResources();
    QHash<QString,QString> imported;
    auto gallery=doc->value("assets").toArray();
    QSet<QString> known;
    for(auto asset:gallery) known.insert(asset.toObject()["source"].toString());
    auto collect=[&](const QJsonArray &frames) {
        for(auto value:frames) { const auto f=value.toObject(); for(auto key:{"source","floatImage"}) {
            const auto source=f.value(key).toString();
            if(!source.isEmpty() && !known.contains(source)) { gallery.append(QJsonObject{{"source",source},{"name",QFileInfo(source).baseName()}}); known.insert(source); }
        } }
    };
    for(auto page:doc->value("pages").toArray()) collect(page.toObject()["frames"].toArray());
    collect(doc->value("header").toArray()); collect(doc->value("footer").toArray());
    for (int i=0;i<gallery.size();++i) {
        auto asset=gallery[i].toObject(); const auto source=asset["source"].toString();
        const auto registered=libraryAssetSource(source);
        const auto path=registered.isEmpty()?":/book/"+source:registered;
        if (!QFile::exists(path)) continue;
        const auto relative=importImage(path,root,error);
        if (relative.isEmpty()) return false;
        imported.insert(source,relative); asset["source"]=relative; gallery[i]=asset;
    }
    if (imported.isEmpty()) return true;
    (*doc)["assets"]=gallery;
    auto rewrite=[&](QJsonArray fs) {
        for (int j=0;j<fs.size();++j) {
            auto f=fs[j].toObject();
            for(auto key:{"source","floatImage"}) {
                const auto source=f.value(key).toString();
                if(imported.contains(source)) f[key]=imported[source];
            }
            fs[j]=f;
        }
        return fs;
    };
    auto pages=doc->value("pages").toArray();
    for (int i=0;i<pages.size();++i) {
        auto p=pages[i].toObject(); p["frames"]=rewrite(p["frames"].toArray()); pages[i]=p;
    }
    (*doc)["pages"]=pages;
    for(auto region:{"header","footer"}) if(doc->contains(region)) (*doc)[region]=rewrite((*doc)[region].toArray());
    return true;
}
}
