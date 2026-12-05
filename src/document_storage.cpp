#include "i18n.h"
#include "document.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QSet>

namespace Hon {
static bool fail(QString *error, const QString &message) { if (error) *error = message; return false; }

static bool relativeAsset(const QString &path) {
    return !path.isEmpty() && !QDir::isAbsolutePath(path) && !path.contains('\\') &&
        !path.contains(':') && !path.split('/').contains("..") && path.startsWith("assets/");
}
bool validate(const QJsonObject &doc, QString *error) {
    const QSet<QString> rootKeys{"version","title","pageSize","pages","header","footer","assets","masterStartPage","firstPageSide"};
    for (auto it=doc.begin(); it!=doc.end(); ++it) if (!rootKeys.contains(it.key())) return fail(error,"Unknown document field: " + it.key());
    if (doc["version"].toInt(-1)<1 || doc["version"].toInt(-1)>5 || doc["pageSize"].toString()!="A4" || !doc["title"].isString()) return fail(error,"Expected version 1–5, title and A4 pageSize");
    if (!doc["pages"].isArray() || doc["pages"].toArray().isEmpty() || doc["pages"].toArray().size()>500) return fail(error,"Expected 1–500 pages");
    if(doc.contains("masterStartPage") && (!doc["masterStartPage"].isDouble() || doc["masterStartPage"].toDouble()<1 || doc["masterStartPage"].toDouble()>500)) return fail(error,"Invalid master start page");
    if(doc.contains("firstPageSide") && !QStringList{"left","right"}.contains(doc["firstPageSide"].toString())) return fail(error,"Invalid first page side");
    if(doc.contains("assets")) {
        if(!doc["assets"].isArray() || doc["assets"].toArray().size()>2000) return fail(error,"Invalid asset gallery");
        QSet<QString> sources;
        for(auto item:doc["assets"].toArray()) {
            auto asset=item.toObject();
            for(auto it=asset.begin();it!=asset.end();++it) if(!QSet<QString>{"source","name","category","tags"}.contains(it.key())) return fail(error,"Unknown gallery metadata");
            if(!asset["name"].isString() || !relativeAsset(asset["source"].toString()) || sources.contains(asset["source"].toString())) return fail(error,"Invalid gallery asset");
            if(asset.contains("category") && !asset["category"].isString()) return fail(error,"Invalid asset category");
            if(asset.contains("tags")) { if(!asset["tags"].isArray() || asset["tags"].toArray().size()>40) return fail(error,"Invalid asset tags"); for(auto tag:asset["tags"].toArray()) if(!tag.isString()) return fail(error,"Invalid asset keyword"); }
            sources.insert(asset["source"].toString());
        }
    }
    QSet<QString> ids;
    const QSet<QString> frameKeys{"id","type","x","y","width","height","text","fontFamily","fontSize","lineHeight","color","bold","italic","align","source","fit","floatImage","floatSide","floatWidth","underline","strikeOut","highlight","background","spans","writingMode","padding","illustration","borderColor","borderWidth","borderRadius","asset","language","lineNumbers","filename","wrap"};
    auto allPages=doc["pages"].toArray();
    for(auto region:{"header","footer"}) if(doc.contains(region)) {
        if(!doc[region].isArray()) return fail(error,"Header/footer must be arrays");
        allPages.append(QJsonObject{{"id",QString("__")+region},{"frames",doc[region]}});
    }
    for (auto pv : allPages) {
        auto page = pv.toObject();
        for (auto it=page.begin(); it!=page.end(); ++it) if (it.key()!="id" && it.key()!="frames" && it.key()!="title") return fail(error,"Unknown page field");
        if (page.contains("title") && (!page["title"].isString() || page["title"].toString().size()>200)) return fail(error,"Invalid page title");
        const auto id=page["id"].toString();
        if (id.isEmpty() || ids.contains(id)) return fail(error,"IDs must be unique and nonempty");
        ids.insert(id);
        if (!page["frames"].isArray() || page["frames"].toArray().size()>500) return fail(error,"Expected at most 500 frames per page");
        for (auto fv:page["frames"].toArray()) {
            auto f=fv.toObject(); auto fid=f["id"].toString();
            if (fid.isEmpty() || ids.contains(fid)) return fail(error,"IDs must be unique and nonempty");
            ids.insert(fid);
            for (auto it=f.begin(); it!=f.end(); ++it) if (!frameKeys.contains(it.key())) return fail(error,"Unknown frame field: " + it.key());
            for (auto key:{"x","y","width","height"}) if (!f[key].isDouble() || !std::isfinite(f[key].toDouble())) return fail(error,"Invalid frame geometry");
            double x=f["x"].toDouble(), y=f["y"].toDouble(), w=f["width"].toDouble(), h=f["height"].toDouble();
            if(x<0 || y<0 || w<5 || h<5 || x+w>210.001 || y+h>297.001) return fail(error,"Frame must fit inside A4 (minimum size 5 mm)");
            auto type=f["type"].toString();
            if(f.contains("background") && !QColor(f["background"].toString()).isValid()) return fail(error,"Invalid frame background");
            if(f.contains("borderColor") && !QColor(f["borderColor"].toString()).isValid()) return fail(error,"Invalid border color");
            if(f.contains("borderWidth") && (!f["borderWidth"].isDouble() || !std::isfinite(f["borderWidth"].toDouble()) || f["borderWidth"].toDouble()<0 || f["borderWidth"].toDouble()>3)) return fail(error,"Border width must be 0–3 mm");
            if(f.contains("borderRadius") && (!f["borderRadius"].isDouble() || !std::isfinite(f["borderRadius"].toDouble()) || f["borderRadius"].toDouble()<0 || f["borderRadius"].toDouble()>50)) return fail(error,"Border radius must be 0–50 mm");
            if(type!="text" && type!="image" && type!="illustration" && type!="vector" && type!="code") return fail(error,"Unknown frame type");
            if(type=="vector" && !hasVectorAsset(f["asset"].toString())) return fail(error,"Unknown vector asset");
            if(type=="vector" && f.contains("color") && !QColor(f["color"].toString()).isValid()) return fail(error,"Invalid vector color");
            if(type=="code") {
                for(auto key:{"lineNumbers","wrap"}) if(f.contains(key) && !f[key].isBool()) return fail(error,"Invalid code option");
                if(f.contains("filename") && (!f["filename"].isString() || f["filename"].toString().size()>200)) return fail(error,"Invalid code filename");
                if(f.contains("language") && !QStringList{"plain","javascript","typescript","python","cpp","rust","json","shell","diff"}.contains(f["language"].toString())) return fail(error,"Unknown code language");
                if(f.contains("floatImage") || f.value("writingMode")=="vertical-rl") return fail(error,"Code requires horizontal text without a floating image");
            }
            if(type=="illustration" && (!QStringList{"cat","rabbit","plant"}.contains(f["illustration"].toString()) || (f.contains("color") && !QColor(f["color"].toString()).isValid()))) return fail(error,"Invalid illustration");
            if(type=="image" && !relativeAsset(f["source"].toString())) return fail(error,"Image must use an assets/ relative path");
            if(f.contains("fit") && !QStringList{"contain","cover"}.contains(f["fit"].toString())) return fail(error,"Invalid image fit");
            if(type=="text" || type=="code") {
                if(f.contains("writingMode") && !QStringList{"horizontal-tb","vertical-rl"}.contains(f["writingMode"].toString())) return fail(error,"Invalid writing mode");
                if(f.contains("padding") && (!f["padding"].isDouble() || f["padding"].toDouble()<0 || f["padding"].toDouble()*2+1>std::min(w,h))) return fail(error,"Invalid text padding");
                if(f["writingMode"].toString()=="vertical-rl" && f.contains("floatImage")) return fail(error,"Vertical text does not support floating images");
                if(!f["text"].isString() || f["text"].toString().size()>1000000) return fail(error,"Invalid text");
                for(auto key:{"fontSize","lineHeight","floatWidth"}) if(f.contains(key) && !f[key].isDouble()) return fail(error,"Invalid text style number");
                if(f["fontSize"].toDouble(11)<4 || f["fontSize"].toDouble(11)>144 || f["lineHeight"].toDouble(1.65)<1 || f["lineHeight"].toDouble(1.65)>3) return fail(error,"Font size or line height out of range");
                if(f.contains("color") && !QColor(f["color"].toString()).isValid()) return fail(error,"Invalid color");
                for(auto key:{"bold","italic","underline","strikeOut"}) if(f.contains(key) && !f[key].isBool()) return fail(error,"Invalid boolean style");
                if(f.contains("highlight") && !QColor(f["highlight"].toString()).isValid()) return fail(error,"Invalid highlight color");
                if(f.contains("spans")) {
                    if(!f["spans"].isArray() || f["spans"].toArray().size()>10000) return fail(error,"Invalid spans");
                    int previousEnd=0; const QString content=f["text"].toString();
                    for(auto sv:f["spans"].toArray()) {
                        auto span=sv.toObject();
                        const QSet<QString> allowed{"start","length","bold","italic","underline","strikeOut","color","highlight"};
                        for(auto it=span.begin();it!=span.end();++it) if(!allowed.contains(it.key())) return fail(error,"Unknown span field");
                        int start=span["start"].toInt(-1), length=span["length"].toInt(-1);
                        if(start<previousEnd || length<1 || start>content.size() || length>content.size()-start) return fail(error,"Spans must be ordered, non-overlapping UTF-16 ranges");
                        auto splitsSurrogate=[&](int pos){return pos>0 && pos<content.size() && content[pos].isLowSurrogate() && content[pos-1].isHighSurrogate();};
                        if(splitsSurrogate(start) || splitsSurrogate(start+length)) return fail(error,"Span splits a Unicode character");
                        for(auto key:{"bold","italic","underline","strikeOut"}) if(span.contains(key) && !span[key].isBool()) return fail(error,"Invalid span boolean");
                        for(auto key:{"color","highlight"}) if(span.contains(key) && !QColor(span[key].toString()).isValid()) return fail(error,"Invalid span color");
                        previousEnd=start+length;
                    }
                }
                if(f.contains("fontFamily") && !f["fontFamily"].isString()) return fail(error,"Invalid font family");
                if(f.contains("align") && !QStringList{"left","center","right","justify"}.contains(f["align"].toString())) return fail(error,"Invalid alignment");
                if(f.contains("floatImage")) {
                    if(!relativeAsset(f["floatImage"].toString()) || !QStringList{"left","right"}.contains(f["floatSide"].toString("right"))) return fail(error,"Invalid floating image");
                    if(f["floatWidth"].toDouble(30)<5 || f["floatWidth"].toDouble(30)>w-2*f["padding"].toDouble()-5) return fail(error,"Floating image is too wide");
                }
            }
        }
    }
    return true;
}
QString revision(const QByteArray &bytes) { return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()); }
bool read(const QString &path,QJsonObject *doc,QString *rev,QString *error) {
    QFile f(path); if(!f.open(QIODevice::ReadOnly)) return fail(error,f.errorString());
    if(f.size()>32*1024*1024) return fail(error,"Document exceeds 32 MiB");
    auto bytes=f.readAll(); QJsonParseError pe; auto parsed=QJsonDocument::fromJson(bytes,&pe);
    if(pe.error!=QJsonParseError::NoError || !parsed.isObject()) return fail(error,"Invalid JSON: " + pe.errorString());
    if(!validate(parsed.object(),error)) return false;
    *doc=parsed.object(); if(rev) *rev=revision(bytes); return true;
}
bool save(const QString &path,const QJsonObject &doc,const QString &expectedRevision,QString *newRevision,QString *error) {
    if(!validate(doc,error)) return false;
    QLockFile lock(path+".lock"); if(!lock.tryLock()) return fail(error,"Another process is saving this document");
    if(QFile::exists(path)) {
        QFile old(path); if(!old.open(QIODevice::ReadOnly)) return fail(error,old.errorString());
        if(expectedRevision.isEmpty() || revision(old.readAll())!=expectedRevision) return fail(error,Hon::msg("editor.externalModified"));
    } else if(!expectedRevision.isEmpty()) return fail(error,"Document was removed externally");
    QSaveFile file(path); if(!file.open(QIODevice::WriteOnly)) return fail(error,file.errorString());
    auto bytes=QJsonDocument(doc).toJson(QJsonDocument::Indented);
    if(file.write(bytes)!=bytes.size() || !file.commit()) return fail(error,file.errorString());
    if(newRevision) *newRevision=revision(bytes); return true;
}
QString assetPath(const QString &root,const QString &relative) {
    if(!relativeAsset(relative)) return {};
    auto canonicalRoot=QFileInfo(root).canonicalFilePath();
    auto candidate=QFileInfo(QDir(root).filePath(relative)).canonicalFilePath();
    if(canonicalRoot.isEmpty() || !candidate.startsWith(canonicalRoot + '/')) return {};
    return candidate;
}
QString importImage(const QString &source,const QString &root,QString *error) {
    QImageReader reader(source); auto size=reader.size();
    if(!reader.canRead() || !size.isValid() || qint64(size.width())*size.height()>64000000) { fail(error,"Unsupported image or image larger than 64 megapixels"); return {}; }
    QFile f(source); if(!f.open(QIODevice::ReadOnly) || f.size()>64*1024*1024) { fail(error,"Cannot read image (maximum 64 MiB)"); return {}; }
    auto bytes=f.readAll(); QString ext=QString::fromLatin1(reader.format()).toLower();
    if(!QStringList{"png","jpeg","jpg","webp","bmp"}.contains(ext)) { fail(error,"Use PNG, JPEG, WebP or BMP"); return {}; }
    QString relative="assets/"+revision(bytes)+'.'+ext;
    if(!QDir(root).mkpath("assets")) { fail(error,"Cannot create assets directory"); return {}; }
    // Do not write through a directory symlink outside the project.
    if(!QFileInfo(QDir(root).filePath("assets")).canonicalFilePath().startsWith(QFileInfo(root).canonicalFilePath()+'/')) { fail(error,"assets must be inside the project"); return {}; }
    QString dest=QDir(root).filePath(relative);
    if(QFile::exists(dest)) {
        QFile existing(dest);
        if(assetPath(root,relative).isEmpty() || !existing.open(QIODevice::ReadOnly) || revision(existing.readAll())!=revision(bytes)) { fail(error,"Asset collision"); return {}; }
        return relative;
    }
    QSaveFile out(dest); if(!out.open(QIODevice::WriteOnly) || out.write(bytes)!=bytes.size() || !out.commit()) { fail(error,"Cannot save image"); return {}; }
    return relative;
}
} // namespace Hon
