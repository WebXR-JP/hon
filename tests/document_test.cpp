#include "document.h"
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QtTest>

class DocumentTest : public QObject {
    Q_OBJECT
private slots:
    void templatesAndOverflow() {
        QString error;
        QStringList expected{"book-tech","cover-tech","toc-tech","toc-editorial","chapter-tech","chapter-soft","body-tech","steps","video-guide"};
        auto names=Hon::templateNames();
        expected.sort(); names.sort();
        QCOMPARE(names,expected);
        QStringList catalogIds;
        for(const auto &entry:Hon::templateCatalog()) catalogIds.append(entry.toMap()["id"].toString());
        catalogIds.sort();
        QCOMPARE(catalogIds,expected);
        QTemporaryDir assets;
        for(const auto &name:names) {
            QVERIFY2(Hon::hasLibraryTemplate(name),qPrintable(name+": missing JSON definition"));
            auto doc=Hon::makeTemplate(name);
            QVERIFY2(Hon::validate(doc,&error),qPrintable(name+": "+error));
            QVERIFY2(Hon::installTemplateAssets(&doc,assets.path(),&error),qPrintable(error));
            QVERIFY2(Hon::warnings(doc,assets.path()).isEmpty(),qPrintable(name+": "+Hon::warnings(doc,assets.path()).join('\n')));
        }
        auto doc=Hon::makeTemplate("guide"); auto pages=doc["pages"].toArray(); auto p=pages[0].toObject(); auto frames=p["frames"].toArray(); auto f=frames[1].toObject();
        f["text"]=QString(10000,QChar(0x3042)); f["height"]=5; frames[1]=f; p["frames"]=frames; pages[0]=p; doc["pages"]=pages;
        QVERIFY(!Hon::warnings(doc,{}).isEmpty());
        QTemporaryDir dir;
        QVERIFY(!Hon::exportPdf(dir.filePath("clipped.pdf"),doc,dir.path(),&error));
        QVERIFY(!QFile::exists(dir.filePath("clipped.pdf")));
    }
    void roundTripAndConflict() {
        QTemporaryDir dir; QString error,rev,loadedRev; QJsonObject loaded;
        auto doc=Hon::makeTemplate("guide"); auto path=dir.filePath("book.hon.json");
        QVERIFY(Hon::save(path,doc,{},&rev,&error));
        QVERIFY(Hon::read(path,&loaded,&loadedRev,&error));
        QCOMPARE(doc,loaded); QCOMPARE(rev,loadedRev);
        QVERIFY(!Hon::save(path,doc,{},nullptr,&error));
        doc["title"]="changed";
        QVERIFY(Hon::save(path,doc,rev,&loadedRev,&error));
        QVERIFY(!Hon::save(path,loaded,rev,nullptr,&error));
        QVERIFY(Hon::read(path,&loaded,nullptr,&error)); QCOMPARE(loaded["title"].toString(),QString("changed"));
    }
    void invalidGeometryAndVersion() {
        QString error; auto doc=Hon::makeTemplate("cover"); doc["version"]=6; QVERIFY(!Hon::validate(doc,&error));
        doc=Hon::makeTemplate("cover"); auto pages=doc["pages"].toArray(); auto p=pages[0].toObject(); auto fs=p["frames"].toArray(); auto f=fs[0].toObject(); f["x"]=209; fs[0]=f; p["frames"]=fs; pages[0]=p; doc["pages"]=pages; QVERIFY(!Hon::validate(doc,&error));
        doc=Hon::makeTemplate("blank"); pages=doc["pages"].toArray(); p=pages[0].toObject(); fs=p["frames"].toArray();
        QJsonObject img{{"id","img1"},{"type","image"},{"x",20},{"y",20},{"width",50},{"height",50},{"source","assets/a.png"},{"fit","cover"}};
        fs.append(img); p["frames"]=fs; pages[0]=p; doc["pages"]=pages;
        QVERIFY2(Hon::validate(doc,&error),qPrintable(error));
        img["fit"]="stretch"; fs.removeLast(); fs.append(img); p["frames"]=fs; pages[0]=p; doc["pages"]=pages;
        QVERIFY(!Hon::validate(doc,&error));
    }
    void assetsAndExports() {
        QTemporaryDir dir; QImage image(90,60,QImage::Format_RGB32); image.fill(Qt::red); auto source=dir.filePath("original.png"); QVERIFY(image.save(source));
        QString error; auto relative=Hon::importImage(source,dir.path(),&error); QVERIFY2(!relative.isEmpty(),qPrintable(error));
        QCOMPARE(Hon::importImage(source,dir.path(),&error),relative);
        QVERIFY(Hon::assetPath(dir.path(),"assets/../../etc/passwd").isEmpty());
        QVERIFY(Hon::assetPath(dir.path(),"/etc/passwd").isEmpty());
        auto doc=Hon::makeTemplate("guide"); auto pages=doc["pages"].toArray(); auto p=pages[0].toObject(); auto fs=p["frames"].toArray(); auto f=fs[1].toObject();
        f["floatImage"]=relative; f["floatWidth"]=30; f["floatSide"]="right"; fs[1]=f; p["frames"]=fs; pages[0]=p; doc["pages"]=pages;
        QVERIFY2(Hon::exportPdf(dir.filePath("book.pdf"),doc,dir.path(),&error),qPrintable(error));
        QFile pdf(dir.filePath("book.pdf")); QVERIFY(pdf.open(QIODevice::ReadOnly)); QVERIFY(pdf.readAll().startsWith("%PDF"));
        QVERIFY2(Hon::exportPng(dir.filePath("page.png"),doc,0,dir.path(),144,&error),qPrintable(error));
        QImage result(dir.filePath("page.png")); QCOMPARE(result.size(),QSize(qRound(210/25.4*144),qRound(297/25.4*144)));
        QVERIFY(!Hon::exportPng(dir.filePath("bad.png"),doc,-1,dir.path(),144,&error));
        QVERIFY(!Hon::exportPng(dir.filePath("bad.png"),doc,0,dir.path(),10000,&error));
        QFile::remove(Hon::assetPath(dir.path(),relative)); QVERIFY(!Hon::warnings(doc,dir.path()).isEmpty());
    }
};
QTEST_MAIN(DocumentTest)
#include "document_test.moc"
