#include "editor.h"
#include "i18n.h"
#include "mcpserver.h"
#include "pageitem.h"
#include "qmlhost.h"
#include <QFile>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

class FakeImageGenerator : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QUrl resultUrl READ resultUrl NOTIFY changed)
public:
    explicit FakeImageGenerator(QObject *parent=nullptr):QObject(parent) {}
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QUrl resultUrl() const { return m_result; }
    Q_INVOKABLE bool start(const QString &prompt,const QString &size,const QString &key) {
        if (m_rejectNext) { m_rejectNext=false; m_error=QStringLiteral("入力エラー"); emit changed(); return false; }
        m_prompt=prompt; m_size=size; m_key=key; m_error.clear(); m_busy=true; emit changed(); return true;
    }
    Q_INVOKABLE void cancel() { m_busy=false; m_error=QStringLiteral("中止しました"); emit changed(); emit finished(false); }
    Q_INVOKABLE bool saveResult(const QUrl &destination) { return QFile::copy(m_result.toLocalFile(),destination.toLocalFile()); }
    void succeed(const QUrl &url) { m_result=url; m_busy=false; emit changed(); emit finished(true); }
    void fail() { m_error=QStringLiteral("生成できません"); m_busy=false; emit changed(); emit finished(false); }
    QString m_prompt, m_size, m_key;
    bool m_rejectNext=false;
signals:
    void changed();
    void finished(bool success);
private:
    bool m_busy=false;
    QString m_error;
    QUrl m_result;
};

class NavigationTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Basic");
        qmlRegisterType<PageItem>("Hon",1,0,"PageCanvas");
        qmlRegisterUncreatableType<Editor>("Hon",1,0,"Editor","Created by the application");
    }
    void imageReplacementRejectsChangedSelection() {
        QTemporaryDir dir;
        QImage image(16,12,QImage::Format_RGB32); image.fill(Qt::red);
        const auto path=dir.filePath("original.png"); QVERIFY(image.save(path));
        Editor editor; editor.newDocument("blank");
        editor.addImage(QUrl::fromLocalFile(path),false);
        editor.addText(); editor.select(0);
        const auto before=editor.document();

        McpServer mcp(&editor);
        QmlHost ui(&editor,&mcp,HON_QML_DIRECTORY);
        QVERIFY(ui.load());
        auto window=ui.window();
        window->resize(1600,1200);
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        auto evaluate=[&](const QString &source) {
            QQmlExpression expression(qmlContext(window),window,source);
            const auto result=expression.evaluate();
            if(expression.hasError()) QTest::qFail(qPrintable(expression.error().toString()),__FILE__,__LINE__);
            return result;
        };
        QObject *button=nullptr;
        for(auto object : window->findChildren<QObject *>()) {
            if(object->property("text").toString()==QStringLiteral("画像を差し替える")
                    && object->property("visible").toBool()) { button=object; break; }
        }
        QVERIFY(button);
        QVERIFY(QMetaObject::invokeMethod(button,"clicked",Qt::DirectConnection));
        QTRY_VERIFY(evaluate("replaceImageDialog.visible").toBool());
        editor.select(1);
        evaluate("replaceImageDialog.accepted()");
        QCOMPARE(editor.document(),before);
        QVERIFY(editor.status().contains(QStringLiteral("選び直して")));
        evaluate("replaceImageDialog.close()");
    }
    void imageGenerationDialogGuardsTargetAndClearsInput() {
        QTemporaryDir dir;
        QImage image(16,12,QImage::Format_RGB32); image.fill(Qt::red);
        const auto path=dir.filePath("original.png"); QVERIFY(image.save(path));
        Editor editor; editor.newDocument("blank");
        editor.addImage(QUrl::fromLocalFile(path),false);
        editor.addText(); editor.select(0);
        const auto before=editor.document();
        McpServer mcp(&editor); QmlHost ui(&editor,&mcp,HON_QML_DIRECTORY);
        QVERIFY(ui.load()); auto window=ui.window();
        auto *generator=new FakeImageGenerator(&ui);
        qmlContext(window)->engine()->rootContext()->setContextProperty("imageGenerator",generator);
        window->requestActivate(); QTRY_VERIFY(window->isActive());
        auto evaluate=[&](const QString &source) {
            QQmlExpression expression(qmlContext(window),window,source);
            const auto result=expression.evaluate();
            if(expression.hasError()) QTest::qFail(qPrintable(expression.error().toString()),__FILE__,__LINE__);
            return result;
        };
        QObject *button=nullptr;
        for(auto object:window->findChildren<QObject *>()) {
            if(object->property("text").toString()==QStringLiteral("画像を生成して差し替える")
                    && object->property("visible").toBool()) { button=object; break; }
        }
        QVERIFY(button); QVERIFY(QMetaObject::invokeMethod(button,"clicked",Qt::DirectConnection));
        QTRY_VERIFY(evaluate("generateImageDialog.visible").toBool());
        QVERIFY(evaluate("generationKey.echoMode === TextInput.Password").toBool());
        evaluate("generationKey.text = 'test-key'; generationPrompt.text = 'A simple illustration';"
                 "generateImageDialog.frameId = book.selected.id;"
                 "generateImageDialog.scopeAtStart = book.scope;"
                 "generateImageDialog.pageAtStart = book.page;"
                 "generateImageDialog.revisionAtStart = book.previewRevision");
        editor.select(1);
        // Simulate a completed request after the user selected a different frame.
        generator->succeed(QUrl::fromLocalFile(path));
        QCOMPARE(editor.document(),before);
        QVERIFY(evaluate("generateImageDialog.feedback").toString().contains(Hon::msg("imageGen.notApplied")));
        evaluate("generateImageDialog.close()");
        QTRY_VERIFY(!evaluate("generateImageDialog.visible").toBool());
        QCOMPARE(evaluate("generationKey.text").toString(),QString());
        QCOMPARE(evaluate("generationPrompt.text").toString(),QString());
        editor.select(0);
        QVERIFY(QMetaObject::invokeMethod(button,"clicked",Qt::DirectConnection));
        QTRY_VERIFY(evaluate("generateImageDialog.visible").toBool());
        QVERIFY(evaluate("generateImageDialog.replaceExisting").toBool());
        evaluate("generationPrompt.text = 'A different image'; generationStartButton.clicked()");
        QVERIFY(generator->busy());
        image.fill(Qt::blue); const auto second=dir.filePath("generated.png"); QVERIFY(image.save(second));
        const auto oldFrame=editor.selected();
        generator->succeed(QUrl::fromLocalFile(second));
        QVERIFY(!evaluate("generateImageDialog.visible").toBool());
        QCOMPARE(editor.selected()["x"],oldFrame["x"]); QCOMPARE(editor.selected()["width"],oldFrame["width"]);
        QVERIFY(editor.selected()["source"]!=oldFrame["source"]);
        editor.undo(); QCOMPARE(editor.document(),before);
    }
    void imageGenerationCanInsertAndHandlesChangesAndFailure() {
        QTemporaryDir dir; QImage image(16,12,QImage::Format_RGB32); image.fill(Qt::green);
        const auto path=dir.filePath("generated.png"); QVERIFY(image.save(path));
        Editor editor; editor.newDocument("blank");
        McpServer mcp(&editor); QmlHost ui(&editor,&mcp,HON_QML_DIRECTORY);
        QVERIFY(ui.load()); auto window=ui.window();
        auto *generator=new FakeImageGenerator(&ui);
        qmlContext(window)->engine()->rootContext()->setContextProperty("imageGenerator",generator);
        auto evaluate=[&](const QString &source) {
            QQmlExpression expression(qmlContext(window),window,source);
            const auto result=expression.evaluate();
            if(expression.hasError()) QTest::qFail(qPrintable(expression.error().toString()),__FILE__,__LINE__);
            return result;
        };
        evaluate("generationInsertMenuItem.triggered()");
        QTRY_VERIFY(evaluate("generateImageDialog.visible").toBool());
        QVERIFY(!evaluate("generateImageDialog.replaceExisting").toBool());
        evaluate("generationPrompt.text = 'A garden'; generationKey.text = 'test-key'; generationStartButton.clicked()");
        QVERIFY(generator->busy()); QCOMPARE(generator->m_prompt,QString("A garden"));
        QCOMPARE(generator->m_size,QString("1536x1024"));
        QCOMPARE(evaluate("generationKey.text").toString(),QString());
        const auto before=editor.document();
        generator->succeed(QUrl::fromLocalFile(path));
        QCOMPARE(editor.frames().size(),1); QCOMPARE(editor.selected()["type"].toString(),QString("image"));
        QVERIFY(!evaluate("generateImageDialog.visible").toBool());
        editor.undo(); QCOMPARE(editor.document(),before);

        evaluate("generationInsertMenuItem.triggered(); generationPrompt.text = 'Another'; generationStartButton.clicked()");
        QVERIFY(generator->busy());
        editor.addText(); const auto changed=editor.document();
        generator->succeed(QUrl::fromLocalFile(path));
        QCOMPARE(editor.document(),changed);
        QVERIFY(evaluate("generateImageDialog.feedback").toString().contains(Hon::msg("imageGen.notApplied")));
        QVERIFY(evaluate("generationSaveButton.visible").toBool());
        generator->m_rejectNext=true;
        evaluate("generationStartButton.clicked()");
        QVERIFY(evaluate("generationSaveButton.visible").toBool());
        QCOMPARE(evaluate("generateImageDialog.feedback").toString(),QStringLiteral("入力エラー"));
        const auto saved=dir.filePath("saved-result.png");
        qmlContext(window)->engine()->rootContext()->setContextProperty("savedResultUrl",QUrl::fromLocalFile(saved));
        evaluate("saveGeneratedImageDialog.selectedFile = savedResultUrl; saveGeneratedImageDialog.accepted()");
        QVERIFY(QFile::exists(saved));
        QVERIFY(evaluate("generateImageDialog.feedback").toString().contains(QStringLiteral("保存しました")));
        evaluate("generateImageDialog.close()");

        evaluate("generationInsertMenuItem.triggered(); generationPrompt.text = 'Third'; generationStartButton.clicked()");
        QVERIFY(generator->busy()); generator->fail();
        QCOMPARE(evaluate("generateImageDialog.feedback").toString(),QStringLiteral("生成できません"));
        evaluate("generationStartButton.clicked()"); QVERIFY(generator->busy());
        evaluate("generationCancelButton.clicked()"); QVERIFY(!generator->busy());
        QVERIFY(evaluate("generateImageDialog.feedback").toString().contains(QStringLiteral("中止")));
        evaluate("generateImageDialog.close()");
    }
    void dragAlignmentAndKeyboardWithGrid() {
        Editor editor;
        editor.newDocument("blank");
        editor.addText();
        editor.setField("width",30); editor.setField("height",20);
        editor.setField("x",30); editor.setField("y",60);
        editor.addText();
        editor.setField("width",30); editor.setField("height",20);
        editor.setField("x",80); editor.setField("y",100);
        editor.select(0);

        McpServer mcp(&editor);
        QmlHost ui(&editor,&mcp,HON_QML_DIRECTORY);
        QVERIFY(ui.load());
        auto window=ui.window();
        window->resize(1600,1200);
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        auto evaluate=[&](const QString &source) {
            QQmlExpression expression(qmlContext(window),window,source);
            const auto result=expression.evaluate();
            if(expression.hasError()) QTest::qFail(qPrintable(expression.error().toString()),__FILE__,__LINE__);
            return result;
        };
        evaluate("window.layoutTools = true; window.fitPage()");
        QTest::qWait(300);
        const auto point=[&](double x,double y) {
            return evaluate(QString("paper.mapToItem(null, %1 / 210 * paper.width, %2 / 297 * paper.height)").arg(x).arg(y)).toPointF().toPoint();
        };
        const auto before=editor.document();
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,point(45,70));
        QTest::mouseMove(window,point(94.5,70),30);
        QTRY_VERIFY(evaluate("typeof paper.previewFrame.guideX === 'number'").toBool());
        QCOMPARE(evaluate("paper.previewFrame.guideX").toDouble(),80.0);
        QCOMPARE(evaluate("paper.previewFrame.x").toDouble(),80.0);
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,point(94.5,70));
        QCOMPARE(editor.selected()["x"].toDouble(),80.0);
        QVERIFY(evaluate("typeof paper.previewFrame.guideX === 'undefined'").toBool());
        editor.undo();
        QCOMPARE(editor.document(),before);

        editor.select(0);
        editor.setSnapEnabled(true);
        evaluate("paper.forceActiveFocus()");
        QTest::keyClick(window,Qt::Key_Right);
        QCOMPARE(editor.selected()["x"].toDouble(),31.0);
        editor.undo();
        QCOMPARE(editor.document(),before);

        // Exercise the actual QML menu action and its editor binding.
        QObject *rightColumn=nullptr;
        for(auto object : window->findChildren<QObject *>()) {
            if(object->property("text").toString()==QStringLiteral("右の段に合わせる")
                    && object->metaObject()->indexOfSignal("triggered()")>=0) {
                rightColumn=object; break;
            }
        }
        QVERIFY(rightColumn);
        QVERIFY(QMetaObject::invokeMethod(rightColumn,"triggered",Qt::DirectConnection));
        QCOMPARE(editor.selected()["x"].toDouble(),108.0);
        QCOMPARE(editor.selected()["width"].toDouble(),80.0);
        editor.undo();
        QCOMPARE(editor.document(),before);
    }
    void keyboardNavigationAndEditing() {
        Editor editor;
        editor.newDocument("blank");
        for(int i=0;i<4;++i) editor.addPage("blank");
        editor.setPage(0);
        McpServer mcp(&editor);
        QmlHost ui(&editor,&mcp,HON_QML_DIRECTORY);
        QVERIFY(ui.load());
        auto window=ui.window();
        auto evaluate=[&](const QString &source) {
            QQmlExpression expression(qmlContext(window),window,source);
            const auto result=expression.evaluate();
            if(expression.hasError()) QTest::qFail(qPrintable(expression.error().toString()),__FILE__,__LINE__);
            return result;
        };
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        evaluate("paper.forceActiveFocus()");
        const auto revision=editor.liveRevision();
        const auto previews=editor.previewRevision();
        const auto thumbnailEpoch=evaluate("window.thumbnailEpoch");
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),1);
        QTest::keyClick(window,Qt::Key_Down); QCOMPARE(editor.page(),2);
        QTest::keyClick(window,Qt::Key_Up); QCOMPARE(editor.page(),1);
        QTest::keyClick(window,Qt::Key_Left); QCOMPARE(editor.page(),0);
        QTest::keyClick(window,Qt::Key_Left); QCOMPARE(editor.page(),0);
        QCOMPARE(editor.liveRevision(),revision); QCOMPARE(editor.previewRevision(),previews);
        QTest::qWait(250);
        QCOMPARE(evaluate("window.thumbnailEpoch"),thumbnailEpoch);

        editor.addText(); editor.updateText("Editable text");
        const auto x=editor.selected()["x"].toDouble();
        QTest::keyClick(window,Qt::Key_Right);
        QCOMPARE(editor.page(),0); QCOMPARE(editor.selected()["x"].toDouble(),x+1);
        editor.undo(); editor.select(0);
        evaluate("body.forceActiveFocus(); body.cursorPosition = 0");
        QTest::keyClick(window,Qt::Key_Right);
        QCOMPARE(editor.page(),0); QCOMPARE(evaluate("body.cursorPosition").toInt(),1);
        evaluate("window.layoutTools = true; titleEntry.forceActiveFocus()");
        QVERIFY(evaluate("titleEntry.activeFocus").toBool());
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),0);

        evaluate("window.layoutTools = false; paper.forceActiveFocus()");
        QTest::keyClick(window,Qt::Key_PageDown); QCOMPARE(editor.page(),1);
        QTest::keyClick(window,Qt::Key_PageUp); QCOMPARE(editor.page(),0);
        editor.select(0);
        evaluate("window.cleanPreview = true; paper.forceActiveFocus()");
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),1);
        evaluate("window.cleanPreview = false; window.spreadView = true; window.goToPage(0)");
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),1);
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),3);
        QTest::keyClick(window,Qt::Key_Left); QCOMPARE(editor.page(),1);
        QTest::keyClick(window,Qt::Key_Left); QCOMPARE(editor.page(),0);
        evaluate("window.spreadView = false; window.goToPage(4)");
        QTest::keyClick(window,Qt::Key_Right); QCOMPARE(editor.page(),4);
        QTest::keyClick(window,Qt::Key_PageDown); QCOMPARE(editor.page(),4);
        QCOMPARE(evaluate("pageList.currentIndex").toInt(),4);
    }
};
QTEST_MAIN(NavigationTest)
#include "navigation_test.moc"
