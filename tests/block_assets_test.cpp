#include "document.h"
#include "editor.h"
#include "editorassets.h"
#include "pageitem.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QPainter>
#include <QTemporaryDir>
#include <QtTest>

class BlockAssetsTest : public QObject {
    Q_OBJECT
private slots:
    void explanationLayoutsAreEditableAndSelfContained() {
        const QStringList ids{"visual-overview", "visual-comparison", "visual-three-steps", "visual-detail"};
        const QList<int> expectedImages{1, 2, 3, 1};
        const auto catalog=Hon::blockCatalog();
        for(int i=0;i<ids.size();++i) {
            const auto id=ids[i];
            bool found=false;
            for(const auto &entry:catalog) if(entry.toMap().value("id").toString()==id) found=true;
            QVERIFY2(found,qPrintable(id+QStringLiteral(" は素材一覧にありません")));

            Editor editor; editor.newDocument("blank");
            const auto before=editor.document();
            editor.addBlock(id,18,35);
            const auto inserted=editor.document();
            QVERIFY2(inserted!=before,qPrintable(id+QStringLiteral(" を挿入できません")));
            int images=0;
            for(const auto &value:editor.frames()) {
                const auto frame=value.toMap();
                if(frame.value("type").toString()!="image") continue;
                ++images;
                const auto source=frame.value("source").toString();
                QVERIFY2(!Hon::assetPath(editor.root(),source).isEmpty(),qPrintable(id+": "+source));
            }
            QCOMPARE(images,expectedImages[i]);
            const auto issues=Hon::warnings(inserted,editor.root());
            QVERIFY2(issues.isEmpty(),qPrintable(id+": "+issues.join("; ")));
            editor.undo(); QCOMPARE(editor.document(),before);
            editor.redo(); QCOMPARE(editor.document(),inserted);
        }
    }
    void installsBlockImagesAndPreservesUndo() {
        Editor editor; editor.newDocument("blank");
        const auto before = editor.document();
        editor.addBlock("concept-explanation", 18, 55);
        QVERIFY(editor.document() != before);
        auto frames = editor.frames();
        QString source;
        for (const auto &frame : frames) {
            const auto object = frame.toMap();
            if (object.value("type") == "image") source = object.value("source").toString();
        }
        QVERIFY(!source.isEmpty());
        QVERIFY(!Hon::assetPath(editor.root(), source).isEmpty());
        bool inGallery = false;
        for (const auto &entry : editor.document().value("assets").toArray())
            inGallery |= entry.toObject().value("source").toString() == source;
        QVERIFY(inGallery);
        const auto inserted = editor.document();
        editor.undo(); QCOMPARE(editor.document(), before);
        editor.redo(); QCOMPARE(editor.document(), inserted);
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QVERIFY(editor.saveAs(QUrl::fromLocalFile(dir.filePath("book.hon.json"))));
        QVERIFY(!Hon::assetPath(dir.path(), source).isEmpty());
        Editor reopened; QVERIFY(reopened.openPath(dir.filePath("book.hon.json")));
        QCOMPARE(reopened.document(), inserted);
        QString error;
        QVERIFY2(Hon::exportPng(dir.filePath("page.png"),reopened.document(),0,reopened.root(),72,&error),qPrintable(error));
    }
    void failedInstallDoesNotChangeFramesOrGallery() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QJsonArray frames{QJsonObject{{"type","image"},{"source","assets/missing-image.png"}}};
        QJsonArray gallery{QJsonObject{{"source","assets/existing.png"},{"name","existing"}}};
        const auto oldFrames=frames, oldGallery=gallery; QString error;
        QVERIFY(!EditorAssets::installBlockImages(&frames,dir.path(),&gallery,&error));
        QVERIFY(!error.isEmpty()); QCOMPARE(frames,oldFrames); QCOMPARE(gallery,oldGallery);
    }
    void blockPreviewIncludesItsImage() {
        Editor editor; editor.newDocument("blank");
        BookImageProvider provider(&editor);
        QSize size; const auto preview=provider.requestImage("block/concept-explanation",&size,QSize(696,116));
        QVERIFY(!preview.isNull()); QCOMPARE(preview.size(),QSize(696,116));

        // Render the same block without any assets. The image region must differ.
        QTemporaryDir empty; QVERIFY(empty.isValid());
        const auto block=Hon::makeBlock("concept-explanation");
        QJsonObject doc{{"pages",QJsonArray{QJsonObject{{"frames",block}}}}};
        QImage missing(preview.size(),QImage::Format_ARGB32_Premultiplied); missing.fill(Qt::white);
        QPainter painter(&missing); painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(4.0/Hon::mm,4.0/Hon::mm);
        Hon::paintPage(&painter,doc,0,empty.path()); painter.end();
        int differences=0;
        for(int y=12;y<104;++y) for(int x=512;x<672;++x)
            if(preview.pixel(x,y)!=missing.pixel(x,y)) ++differences;
        QVERIFY(differences > 100);
    }
};
QTEST_MAIN(BlockAssetsTest)
#include "block_assets_test.moc"
