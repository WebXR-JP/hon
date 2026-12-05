#include "editor.h"
#include "mcpserver.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QtTest>

class EditorTest : public QObject {
    Q_OBJECT
private slots:
    void pageNavigationKeepsDocumentAndThumbnails() {
        Editor editor;
        const auto document=editor.document();
        const auto revision=editor.liveRevision();
        const auto previews=editor.previewRevision();
        const auto pages=editor.pages();
        const auto dirty=editor.dirty();
        QSignalSpy changes(&editor,&Editor::changed);
        QSignalSpy navigation(&editor,&Editor::pageChanged);
        QSignalSpy views(&editor,&Editor::viewChanged);
        editor.select(0);
        editor.setPage(1);
        QCOMPARE(editor.page(),1);
        QCOMPARE(editor.selection(),-1);
        QCOMPARE(editor.frames(),document["pages"].toArray()[1].toObject()["frames"].toArray().toVariantList());
        QCOMPARE(navigation.count(),1); QCOMPARE(views.count(),1); QCOMPARE(changes.count(),0);
        editor.setPage(1); editor.setPage(-1); editor.setPage(editor.pageCount());
        QCOMPARE(navigation.count(),1);
        for(int i=0;i<20;++i) editor.setPage(i%editor.pageCount());
        QCOMPARE(changes.count(),0);
        QCOMPARE(editor.document(),document); QCOMPARE(editor.liveRevision(),revision);
        QCOMPARE(editor.previewRevision(),previews); QCOMPARE(editor.pages(),pages); QCOMPARE(editor.dirty(),dirty);
        QVERIFY(!editor.canUndo());
        editor.addText();
        QVERIFY(changes.count()>0); QVERIFY(editor.previewRevision()>previews);
        QVERIFY(editor.canUndo());
    }
    void livePreviewsAndRoundedFrames() {
        Editor editor; editor.newDocument("blank"); editor.addText(); editor.updateText("");
        editor.setField("x",20); editor.setField("y",20); editor.setField("width",40); editor.setField("height",40);
        editor.setField("background","#ff0000"); editor.setField("borderRadius",10);
        McpServer server(&editor);
        auto call=[&](QString name,QJsonObject args=QJsonObject{}) {
            return server.dispatch(QJsonObject{{"jsonrpc","2.0"},{"id",1},{"method","tools/call"},{"params",QJsonObject{{"name",name},{"arguments",args}}}}).toObject()["result"].toObject();
        };
        auto decode=[](QJsonObject result) {
            return QImage::fromData(QByteArray::fromBase64(result["content"].toArray()[1].toObject()["data"].toString().toLatin1()),"PNG");
        };
        const auto doc=editor.document(); const auto revision=editor.liveRevision(); const auto selection=editor.selection();
        auto preview=call("preview_page",{{"dpi",72},{"expectedRevision",revision}});
        QVERIFY(!preview["isError"].toBool()); auto image=decode(preview); QVERIFY(!image.isNull());
        const double mm=72.0/25.4;
        QCOMPARE(image.pixelColor(qRound(40*mm),qRound(40*mm)),QColor(Qt::red));
        QCOMPARE(image.pixelColor(qRound(21*mm),qRound(21*mm)),QColor(Qt::white));
        QCOMPARE(editor.document(),doc); QCOMPARE(editor.liveRevision(),revision); QCOMPARE(editor.selection(),selection); QVERIFY(editor.dirty());
        QVERIFY(call("preview_page",{{"page",99}})["isError"].toBool());
        QVERIFY(call("preview_page",{{"dpi",600}})["isError"].toBool());
        editor.setField("background","#0000ff");
        QVERIFY(call("preview_page",{{"expectedRevision",revision}})["isError"].toBool());
        QCOMPARE(decode(call("preview_page",{{"dpi",72}})).pixelColor(qRound(40*mm),qRound(40*mm)),QColor(Qt::blue));
        editor.updateText(QString(1000,'W')); editor.setField("height",5);
        auto overflow=call("preview_page"); QVERIFY(!overflow["isError"].toBool());
        QVERIFY(!overflow["structuredContent"].toObject()["warnings"].toArray().isEmpty());
        QTemporaryDir dir; QImage source(320,160,QImage::Format_RGB32); source.fill(Qt::green);
        auto path=dir.filePath("source.png"); QVERIFY(source.save(path)); QString error;
        QVERIFY(editor.placeImage(path,20,80,&error)); auto ref=editor.selected()["source"].toString();
        auto asset=call("preview_image",{{"source",ref},{"maxDimension",128}}); QVERIFY(!asset["isError"].toBool());
        QCOMPARE(decode(asset).size(),QSize(128,64)); QCOMPARE(decode(asset).pixelColor(40,30),QColor(Qt::green));
        QCOMPARE(decode(call("preview_image",{{"source",ref}})).size(),source.size());
        QVERIFY(call("preview_image",{{"source","assets/unreferenced.png"}})["isError"].toBool());
        QVERIFY(call("preview_image",{{"source","../source.png"}})["isError"].toBool());
        editor.select(0); editor.setField("borderRadius",-1); QCOMPARE(editor.selected()["borderRadius"].toInt(),10);
        editor.setField("borderRadius",2); editor.undo(); QCOMPARE(editor.selected()["borderRadius"].toInt(),10);
    }
    void partialFormattingAndEdits() {
        Editor editor; editor.newDocument("blank"); editor.addText(); editor.updateText(QStringLiteral("日本語の文章"));
        editor.formatRange(0,3,"bold",true); editor.formatRange(1,4,"highlight","#fff2a8");
        auto frame=QJsonObject::fromVariantMap(editor.selected());
        QString error; QVERIFY2(Hon::validate(editor.document(),&error),qPrintable(error));
        auto doc=Hon::textDocument(frame,editor.root()); QTextCursor c(doc.get());
        c.setPosition(1); c.setPosition(2,QTextCursor::KeepAnchor);
        QVERIFY(c.charFormat().fontWeight()>=QFont::Bold); QCOMPARE(c.charFormat().background().color(),QColor("#fff2a8"));
        c.setPosition(4); c.setPosition(5,QTextCursor::KeepAnchor); QVERIFY(c.charFormat().fontWeight()<QFont::Bold);
        editor.updateText(QStringLiteral("日あ本語の文章")); QVERIFY(editor.rangeStyle(2)["bold"].toBool()); QCOMPARE(editor.rangeStyle(2)["highlight"].toString(),QString("#fff2a8"));
        editor.formatRange(1,3,"clear",true); QVERIFY(!editor.rangeStyle(2).contains("highlight"));
        editor.undo(); editor.select(0); QCOMPARE(editor.rangeStyle(2)["highlight"].toString(),QString("#fff2a8"));
        editor.updateText(QStringLiteral("本語")); QVERIFY2(Hon::validate(editor.document(),&error),qPrintable(error));
        editor.updateText(QString::fromUtf8("A😀B")); editor.formatRange(1,3,"italic",true);
        editor.updateText(QString::fromUtf8("A😁B")); QVERIFY2(Hon::validate(editor.document(),&error),qPrintable(error));
        editor.updateText(QString::fromUtf8("A😀B"));
        auto before=editor.document(); editor.formatRange(1,2,"bold",true); QCOMPARE(editor.document(),before); // no split surrogate
    }
    void sharedRegionsClipboardAndSaveAs() {
        QTemporaryDir root; QTemporaryDir copy; Editor editor; editor.newDocument("blank"); editor.addPage("blank");
        editor.setScope("header"); editor.addText(); editor.updateText(QStringLiteral("共通タイトル")); editor.setField("background","#eeeecc");
        QImage im(16,12,QImage::Format_RGB32); im.fill(Qt::red); QGuiApplication::clipboard()->setImage(im); editor.pasteImage();
        QCOMPARE(editor.frames().size(),2); const auto image=editor.selected()["source"].toString(); QVERIFY(!Hon::assetPath(editor.root(),image).isEmpty());
        editor.setScope("footer"); editor.addText(); editor.updateText(QStringLiteral("著者名"));
        editor.setPage(0); QCOMPARE(editor.frames().size(),1); // same shared footer
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(root.filePath("book.hon.json"))));
        QVERIFY(QFile::exists(root.filePath(image)));
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(copy.filePath("copy.hon.json"))));
        QVERIFY(QFile::exists(copy.filePath(image)));
        Editor loaded; QVERIFY(loaded.open(QUrl::fromLocalFile(copy.filePath("copy.hon.json")))); QCOMPARE(loaded.document(),editor.document());
        QString error; QVERIFY2(Hon::exportPdf(copy.filePath("book.pdf"),editor.document(),editor.root(),&error),qPrintable(error));
        QVERIFY2(Hon::exportPng(copy.filePath("page2.png"),editor.document(),1,editor.root(),72,&error),qPrintable(error));
        auto master=editor.document()["header"].toArray().first().toObject(); auto text=Hon::textDocument(master,editor.root()); QCOMPARE(text->toPlainText(),QStringLiteral("共通タイトル"));
    }
    void saveAsCopiesAllImageReferencesAndPreservesStateOnFailure() {
        QTemporaryDir input, first, second, failed;
        QImage image(16,12,QImage::Format_RGB32);
        const auto makeImage=[&](const QString &name, const QColor &color) {
            image.fill(color);
            const auto path=input.filePath(name);
            return image.save(path) ? path : QString();
        };
        const auto pageImage=makeImage("page.png",Qt::red);
        const auto floatImage=makeImage("float.png",Qt::green);
        const auto galleryImage=makeImage("gallery.png",Qt::blue);
        QVERIFY(!pageImage.isEmpty()); QVERIFY(!floatImage.isEmpty()); QVERIFY(!galleryImage.isEmpty());

        Editor editor; editor.newDocument("blank");
        editor.addImage(QUrl::fromLocalFile(pageImage),false);
        const auto pageRef=editor.selected()["source"].toString();
        editor.addText(); editor.addImage(QUrl::fromLocalFile(floatImage),true);
        QVERIFY2(editor.selected().contains("floatImage"),qPrintable(editor.status()));
        const auto floatRef=editor.selected()["floatImage"].toString();
        editor.importAssets({QUrl::fromLocalFile(galleryImage)});
        const auto galleryRef=editor.document()["assets"].toArray().last().toObject()["source"].toString();
        QVERIFY(!pageRef.isEmpty()); QVERIFY(!floatRef.isEmpty()); QVERIFY(!galleryRef.isEmpty());
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(first.filePath("first.hon.json"))));
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(second.filePath("second.hon.json"))));
        for(const auto &ref : {pageRef,floatRef,galleryRef}) QVERIFY(QFile::exists(second.filePath(ref)));

        const auto document=editor.document(); const auto path=editor.filePath();
        QVERIFY(QFile::remove(second.filePath(floatRef)));
        QVERIFY(!editor.saveAs(QUrl::fromLocalFile(failed.filePath("failed.hon.json"))));
        QCOMPARE(editor.document(),document); QCOMPARE(editor.filePath(),path);
        QVERIFY(!QFile::exists(failed.filePath("failed.hon.json")));
    }
    void replaceImagePreservesLayoutAndCopiesAssets() {
        QTemporaryDir input, first, second;
        QImage image(16,12,QImage::Format_RGB32);
        image.fill(Qt::red); const auto oldPath=input.filePath("old.png"); QVERIFY(image.save(oldPath));
        image.fill(Qt::blue); const auto newPath=input.filePath("new.png"); QVERIFY(image.save(newPath));

        Editor editor; editor.newDocument("blank");
        editor.addImage(QUrl::fromLocalFile(oldPath),false);
        editor.setField("x",32); editor.setField("y",44);
        editor.setField("width",75); editor.setField("height",55);
        editor.setField("fit","cover"); editor.setField("borderRadius",3);
        const auto beforeFrame=editor.selected();
        editor.addPage("blank"); editor.addText();
        const auto selected=editor.selected();
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(first.filePath("first.hon.json"))));
        const auto before=editor.document(); const auto oldRevision=editor.liveRevision();
        QString error;
        QVERIFY2(editor.replaceImageAt(0,"page",0,QUrl::fromLocalFile(newPath),&error),qPrintable(error));
        QCOMPARE(editor.page(),1); QCOMPARE(editor.scope(),QString("page")); QCOMPARE(editor.selected(),selected);
        const auto after=editor.document();
        auto frame=after["pages"].toArray()[0].toObject()["frames"].toArray()[0].toObject().toVariantMap();
        const auto newRef=frame.take("source").toString();
        auto oldFrame=beforeFrame; oldFrame.remove("source"); QCOMPARE(frame,oldFrame);
        QVERIFY(newRef.startsWith("assets/"));
        bool inGallery=false;
        for(const auto &asset:after.value("assets").toArray())
            if(asset.toObject().value("source").toString()==newRef) inGallery=true;
        QVERIFY(inGallery);
        QVERIFY(QFile::exists(first.filePath(newRef)));
        QVERIFY(editor.liveRevision()!=oldRevision);
        QCOMPARE(QImage(first.filePath(newRef)).pixelColor(0,0),QColor(Qt::blue));
        editor.undo(); QCOMPARE(editor.document(),before); QCOMPARE(editor.selected(),selected);
        editor.redo(); QCOMPARE(editor.document(),after); QCOMPARE(editor.selected(),selected);

        error.clear(); QVERIFY(!editor.replaceImageAt(0,"page",0,QUrl::fromLocalFile(input.filePath("missing.png")),&error));
        QVERIFY(!error.isEmpty()); QCOMPARE(editor.document(),after);
        error.clear(); QVERIFY(!editor.replaceImageAt(1,"page",0,QUrl::fromLocalFile(newPath),&error));
        QVERIFY(!error.isEmpty()); QCOMPARE(editor.document(),after);
        QVERIFY(!editor.replaceSelectedImage(QUrl::fromLocalFile(newPath)));
        QCOMPARE(editor.document(),after);

        QVERIFY(editor.save());
        Editor reloaded; QVERIFY(reloaded.openPath(first.filePath("first.hon.json")));
        QCOMPARE(reloaded.document(),after);
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(second.filePath("second.hon.json"))));
        QVERIFY(QFile::exists(second.filePath(newRef)));
        Editor copied; QVERIFY(copied.openPath(second.filePath("second.hon.json")));
        QCOMPARE(copied.document(),after);
    }
    void pageRemoval() {        Editor editor; editor.newDocument("blank"); editor.addPage("blank"); editor.addPage("guide");
        QCOMPARE(editor.pageCount(),3); editor.setPage(1);
        editor.removePage(); QCOMPARE(editor.pageCount(),2); QCOMPARE(editor.page(),1);
        editor.undo(); QCOMPARE(editor.pageCount(),3);
        editor.redo(); QCOMPARE(editor.pageCount(),2);
        editor.setPage(0); editor.removePage(); QCOMPARE(editor.pageCount(),1);
        editor.removePage(); QCOMPARE(editor.pageCount(),1); // last page is kept
        QString error; QVERIFY2(Hon::validate(editor.document(),&error),qPrintable(error));
    }
    void frameToolsPresetsAndFlags() {
        Editor editor; editor.newDocument("blank"); editor.addText();
        editor.updateText(QString(1000,QChar(0x3042)));
        editor.setField("height", 5);
        auto flags = editor.frameFlags();
        QCOMPARE(flags.size(), 1);
        QVERIFY(flags[0].toMap()["overflow"].toBool());
        QVERIFY(!flags[0].toMap()["missing"].toBool());
        editor.applyPreset("heading");
        QCOMPARE(editor.selected()["fontSize"].toInt(), 22);
        QVERIFY(editor.selected()["bold"].toBool());
        const auto before = QJsonObject::fromVariantMap(editor.selected());
        const double x0 = before["x"].toDouble(), y0 = before["y"].toDouble();
        editor.duplicateFrame();
        QCOMPARE(editor.frames().size(), 2); QCOMPARE(editor.selection(), 1);
        auto copy = QJsonObject::fromVariantMap(editor.selected());
        QVERIFY(copy["id"].toString() != before["id"].toString());
        QCOMPARE(copy["text"].toString(), before["text"].toString());
        QVERIFY(copy["x"].toDouble() >= x0 && copy["y"].toDouble() >= y0);
        editor.nudge(-1000, -1000);
        auto moved = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(moved["x"].toDouble(), 0.0); QCOMPARE(moved["y"].toDouble(), 0.0);
        editor.undo(); QCOMPARE(editor.frames().size(), 2); // undo nudge keeps the copy
        editor.undo(); QCOMPARE(editor.frames().size(), 1);
        QString error; QVERIFY2(Hon::validate(editor.document(), &error), qPrintable(error));
        QCOMPARE(editor.templates(), Hon::templateNames());
        for(auto name : Hon::templateNames()) {
            editor.newDocument(name);
            QVERIFY2(Hon::validate(editor.document(), &error), qPrintable(name + ": " + error));
        }
    }
    void pageAndDocTools() {
        Editor editor; editor.newDocument("blank"); editor.addText();
        editor.updateText(QStringLiteral("Hello world, hello Hon"));
        auto hits = editor.search("hello");
        QCOMPARE(hits.size(), 1); QCOMPARE(hits[0].toMap()["count"].toInt(), 2);
        QCOMPARE(hits[0].toMap()["page"].toInt(), 0);
        QCOMPARE(editor.replaceAll("hello", "hi"), 2);
        QCOMPARE(editor.replaceAll("missing", "x"), 0);
        editor.setSnapEnabled(true); QVERIFY(editor.snapEnabled());
        editor.moveFrame(0, 12, 13);
        auto f = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(f["x"].toDouble(), 10.0); QCOMPARE(f["y"].toDouble(), 15.0);
        editor.nudge(1,0); editor.nudge(0,1);
        f = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(f["x"].toDouble(),11.0); QCOMPARE(f["y"].toDouble(),16.0);
        editor.nudge(5,0); f = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(f["x"].toDouble(),16.0);
        editor.undo(); QCOMPARE(editor.selected()["x"].toDouble(),11.0);
        editor.setSnapEnabled(false);
        editor.alignSelected("right");
        f = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(f["x"].toDouble(), 188 - f["width"].toDouble());
        editor.alignSelected("bottom");
        f = QJsonObject::fromVariantMap(editor.selected());
        QCOMPARE(f["y"].toDouble(), 271 - f["height"].toDouble());
        QCOMPARE(editor.pageCount(), 1);
        editor.duplicatePage(); QCOMPARE(editor.pageCount(), 2); QCOMPARE(editor.page(), 1);
        editor.movePage(-1); QCOMPARE(editor.page(), 0);
        editor.movePage(-1); QCOMPARE(editor.page(), 0);
        auto stats = editor.bookStats();
        QCOMPARE(stats["pages"].toInt(), 2); QVERIFY(stats["chars"].toInt() > 0);
        QTemporaryDir dir; auto path = dir.filePath("r.hon.json");
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(path)));
        QVERIFY(editor.recentFiles().contains(path));
        QVERIFY(editor.openPath(path));
        QString error; QVERIFY2(Hon::validate(editor.document(), &error), qPrintable(error));
    }
    void layoutPresetsAreAtomicAndPreserveContent() {
        Editor editor; editor.newDocument("blank"); editor.addText();
        editor.updateText(QStringLiteral("本文と書式を残す"));
        editor.formatRange(0,2,"bold",true);
        editor.setSnapEnabled(true);
        const auto original=editor.document();
        const auto originalFrame=editor.selected();
        editor.layoutSelected("left");
        auto frame=editor.selected();
        QCOMPARE(frame["x"].toDouble(),22.0); QCOMPARE(frame["width"].toDouble(),80.0);
        QCOMPARE(frame["y"],originalFrame["y"]); QCOMPARE(frame["height"],originalFrame["height"]);
        QCOMPARE(frame["text"],originalFrame["text"]); QCOMPARE(frame["spans"],originalFrame["spans"]);
        const auto left=editor.document();
        editor.undo(); QCOMPARE(editor.document(),original);
        editor.redo(); QCOMPARE(editor.document(),left);
        editor.layoutSelected("right");
        frame=editor.selected(); QCOMPARE(frame["x"].toDouble(),108.0); QCOMPARE(frame["width"].toDouble(),80.0);
        editor.layoutSelected("full");
        frame=editor.selected(); QCOMPARE(frame["x"].toDouble(),22.0); QCOMPARE(frame["width"].toDouble(),166.0);
        const auto full=editor.document();
        editor.layoutSelected("unknown"); QCOMPARE(editor.document(),full);
        QTemporaryDir dir; const auto path=dir.filePath("layout.hon.json");
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(path)));
        Editor loaded; QVERIFY(loaded.openPath(path)); QCOMPARE(loaded.document(),full);
        editor.select(-1); const auto before=editor.document();
        editor.layoutSelected("left"); QCOMPARE(editor.document(),before);
    }
    void nudgingPreservesGuidePrecision() {
        Editor editor; editor.newDocument("blank"); editor.addText();
        editor.moveFrameExact(editor.selection(),65.65,80.05);
        editor.setSnapEnabled(true);
        editor.nudge(0,1);
        QVERIFY(qAbs(editor.selected()["x"].toDouble()-65.65)<1e-9);
        QVERIFY(qAbs(editor.selected()["y"].toDouble()-81.05)<1e-9);
        editor.undo();
        QVERIFY(qAbs(editor.selected()["x"].toDouble()-65.65)<1e-9);
        QVERIFY(qAbs(editor.selected()["y"].toDouble()-80.05)<1e-9);
    }
    void layoutPresetsRejectFramesThatCannotFit() {
        Editor editor; editor.newDocument("blank"); editor.addText();
        editor.setField("height",100); QCOMPARE(editor.selected()["height"].toDouble(),100.0);
        QVERIFY(!editor.selected().contains("padding"));
        editor.setField("padding",40); QCOMPARE(editor.selected()["padding"].toDouble(),40.0);
        auto before=editor.document(); editor.layoutSelected("left");
        QCOMPARE(editor.document(),before); QVERIFY(editor.status().contains(QStringLiteral("余白")));
        editor.setField("padding",0);
        QTemporaryDir dir; QImage image(8,8,QImage::Format_RGB32); image.fill(Qt::red);
        const auto imagePath=dir.filePath("image.png"); QVERIFY(image.save(imagePath));
        editor.addImage(QUrl::fromLocalFile(imagePath),true);
        editor.setField("floatWidth",90);
        QCOMPARE(editor.selected()["floatWidth"].toDouble(),90.0);
        before=editor.document(); editor.layoutSelected("right");
        QCOMPARE(editor.document(),before); QVERIFY(editor.status().contains(QStringLiteral("回り込み画像")));
        editor.layoutSelected("full");
        QCOMPARE(editor.selected()["width"].toDouble(),166.0);
        QCOMPARE(editor.selected()["floatWidth"].toDouble(),90.0);
        QString error; QVERIFY2(Hon::validate(editor.document(),&error),qPrintable(error));
    }
    void embeddedMcpUsesLiveEditorAndUndo() {
        Editor editor; McpServer server(&editor);
        auto request=[&](QString name,QJsonObject args=QJsonObject{}) {
            return server.dispatch(QJsonObject{{"jsonrpc","2.0"},{"id",1},{"method","tools/call"},{"params",QJsonObject{{"name",name},{"arguments",args}}}}).toObject();
        };
        auto unwrap=[](QJsonObject response) { return QJsonDocument::fromJson(response["result"].toObject()["content"].toArray()[0].toObject()["text"].toString().toUtf8()).object(); };
        auto first=unwrap(request("get_document")); auto doc=first["document"].toObject(); doc["title"]="From MCP";
        auto revision=first["revision"].toString(); auto response=request("set_document",{{"document",doc},{"expectedRevision",revision}});
        QVERIFY2(!response["result"].toObject()["isError"].toBool(),QJsonDocument(response).toJson(QJsonDocument::Compact).constData()); QCOMPARE(editor.document()["title"].toString(),QString("From MCP")); QVERIFY(editor.dirty());
        QVERIFY(request("set_document",{{"document",doc},{"expectedRevision",revision}})["result"].toObject()["isError"].toBool());
        editor.undo(); QVERIFY(editor.document()["title"]!="From MCP");
        editor.addText(); editor.updateText("GUI unsaved text"); QCOMPARE(unwrap(request("get_document"))["document"].toObject(),editor.document());
        auto sameDocRevision=editor.liveRevision(); editor.newDocument("blank");
        QVERIFY(request("set_document",{{"document",doc},{"expectedRevision",sameDocRevision}})["result"].toObject()["isError"].toBool());
    }
};
QTEST_MAIN(EditorTest)
#include "editor_test.moc"
