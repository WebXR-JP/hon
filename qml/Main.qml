import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Hon 1.0

ApplicationWindow {
    id: window

    property bool layoutTools: false
    property bool smartGuides: true
    property bool historyRestoring: false
    property string historyFeedback: ""
    property bool allowClose: false
    property bool cleanPreview: false
    property var deferredAction: null
    property bool floatingImage: false
    readonly property bool hasFacingPage: spreadView && (book.page > 0 || book.firstPageSide === "left") && spreadLeft + 1 < book.pageCount
    property int inspectorTab: 0
    property int libraryTab: 0
    readonly property bool isMac: Qt.platform.os === "osx"
    readonly property string primaryModifierLabel: isMac ? "⌘" : "Ctrl"
    readonly property real pageGap: 12 * zoom.value
    property bool pdfExport: true
    property var recentHi: ["#fff2a8", "#ffd9d2", "#d8eccf", "#d7e6f5"]
    property var recentTx: ["#c74832", "#1a6fa0", "#2e7d46", "#5b4a9d"]
    property bool saveThenContinue: false
    readonly property int spreadLeft: book.firstPageSide === "left" ? Math.floor(book.page / 2) * 2 : book.page === 0 ? 0 : (book.page % 2 === 1 ? book.page : book.page - 1)
    property bool spreadView: false
    readonly property real spreadWidth: 630 * zoom.value * (hasFacingPage ? 2 : 1) + (hasFacingPage ? pageGap : 0)
    readonly property real spreadX: Math.max(40, (scroll.width - spreadWidth) / 2)
    property int thumbnailEpoch: 0
    readonly property bool pageNavigationFocus: pageList.activeFocus || (paper.activeFocus && (book.selection < 0 || cleanPreview))

    function goToPage(index) {
        if (index < 0 || index >= book.pageCount)
            return;
        finishText();
        book.page = index;
        book.select(-1);
        paper.previewFrame = ({});
        pan(0, 0);
        paper.forceActiveFocus();
    }
    function movePage(direction) {
        if (spreadView)
            moveSpread(direction);
        else
            goToPage(book.page + direction);
    }

    function finishText() {
        if (body.activeFocus && (book.selected.type === "text" || book.selected.type === "code")) {
            Qt.inputMethod.commit();
            if (!body.inputMethodComposing)
                book.updateText(body.text, true);
        }
    }
    function restoreHistory(redo) {
        finishText();
        if (redo ? !book.canRedo : !book.canUndo)
            return;
        var editing = body.activeFocus;
        var cursor = body.cursorPosition;
        historyRestoring = true;
        if (redo)
            book.redo();
        else
            book.undo();
        historyRestoring = false;
        paper.previewFrame = ({});
        if (editing && (book.selected.type === "text" || book.selected.type === "code")) {
            body.forceActiveFocus();
            body.cursorPosition = Math.min(cursor, body.length);
        }
        historyFeedback = redo ? i18n.t("history.redone") : i18n.t("history.undone");
        historyFeedbackTimer.restart();
    }
    Timer {
        id: historyFeedbackTimer
        interval: 1600
        onTriggered: window.historyFeedback = ""
    }

    function fitPage() {
        zoom.value = Math.max(zoom.from, Math.min(zoom.to, Math.min((scroll.width - 80) / (hasFacingPage ? 1272 : 630), (scroll.height - 80) / 891)));
        pan(0, 0);
    }
    function guard(action) {
        if (book.dirty) {
            deferredAction = action;
            discardDialog.open();
        } else {
            finishText();
            action();
        }
    }
    function moveSpread(direction) {
        var target = book.firstPageSide === "left" ? spreadLeft + direction * 2 : direction > 0 ? (book.page === 0 ? 1 : spreadLeft + 2) : (spreadLeft <= 1 ? 0 : spreadLeft - 2);
        goToPage(target);
    }
    function openDocument(url, replaceInitialDocument) {
        if (discardDialog.visible || saveThenContinue || saveDialog.visible) {
            book.report(i18n.t("main.finishSavePrompt"));
            return;
        }
        finishText();
        if (replaceInitialDocument && !book.canUndo && !book.canRedo && !body.inputMethodComposing)
            book.open(url);
        else
            guard(function () { book.open(url); });
    }
    function pageChars() {
        var total = 0;
        var fs = book.frames;
        for (var i = 0; i < fs.length; i++) {
            if (fs[i].text !== undefined && fs[i].text !== null)
                total += fs[i].text.length;
        }
        return total;
    }
    function paintRuler(top) {
        var cv = top ? rulerTop : rulerLeft;
        var ctx = cv.getContext("2d");
        var w = cv.width, h = cv.height;
        ctx.fillStyle = "#fbf9fd";
        ctx.fillRect(0, 0, w, h);
        ctx.strokeStyle = "#c8bfce";
        ctx.fillStyle = "#586174";
        ctx.lineWidth = 1;
        var ppm = top ? paper.width / 210 : paper.height / 297;
        if (ppm <= 0)
            return;
        var off = (top ? scroll.contentX - paper.x : scroll.contentY - paper.y) + 22;
        var len = top ? w : h;
        var startMm = Math.max(0, Math.floor((off) / ppm));
        var endMm = Math.min(top ? 210 : 297, Math.ceil((off + len) / ppm));
        ctx.font = "9px sans-serif";
        ctx.textAlign = "center";
        for (var mm = startMm; mm <= endMm; mm++) {
            var p = mm * ppm - off;
            var tick = mm % 10 === 0 ? 12 : (mm % 5 === 0 ? 8 : 4);
            ctx.beginPath();
            if (top) {
                ctx.moveTo(p, h);
                ctx.lineTo(p, h - tick);
            } else {
                ctx.moveTo(w, p);
                ctx.lineTo(w - tick, p);
            }
            ctx.stroke();
            if (mm % 10 === 0) {
                if (top)
                    ctx.fillText(mm, p, 10);
                else
                    ctx.fillText(mm, 11, p + 3);
            }
        }
    }
    function pan(x, y) {
        scroll.contentX = Math.max(0, Math.min(scroll.contentWidth - scroll.width, x));
        scroll.contentY = Math.max(0, Math.min(scroll.contentHeight - scroll.height, y));
    }
    function prepareHotReload() {
        if (body.inputMethodComposing)
            return false;
        finishText();
        return true;
    }
    function pushRecent(list, color) {
        var out = [color];
        for (var i = 0; i < list.length && out.length < 6; i++) {
            if (list[i] !== color)
                out.push(list[i]);
        }
        return out;
    }
    function runDeferred() {
        if (deferredAction) {
            var action = deferredAction;
            deferredAction = null;
            action();
        }
    }
    function snap(value) {
        return book.snapEnabled ? Math.round(value / 5) * 5 : Math.round(value * 10) / 10;
    }

    color: "#eeeaf1"
    font.family: book.defaultFont
    font.pixelSize: 13
    height: 960
    minimumHeight: 720
    minimumWidth: 1160
    palette.base: "#ffffff"
    palette.button: "#ffffff"
    palette.buttonText: "#514b5e"
    palette.highlight: "#65519c"
    palette.highlightedText: "#ffffff"
    palette.text: "#302d3b"
    palette.window: "#fbf9fd"
    palette.windowText: "#302d3b"
    title: (book.dirty ? "● " : "") + "hon — " + (book.title || i18n.t("common.untitled"))
    visible: true
    width: 1440

    footer: Rectangle {
        color: "#ffffff"
        height: 48

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16

            RowLayout {
                spacing: 4
                ActionButton {
                    objectName: "undoButton"
                    enabled: book.canUndo
                    focusPolicy: Qt.NoFocus
                    iconName: "undo"
                    text: i18n.t("common.undo")
                    ToolTip.visible: hovered
                    ToolTip.text: i18n.t("common.undo") + "  " + book.shortcutText(StandardKey.Undo)
                    onClicked: window.restoreHistory(false)
                }
                ActionButton {
                    objectName: "redoButton"
                    enabled: book.canRedo
                    focusPolicy: Qt.NoFocus
                    iconName: "redo"
                    text: i18n.t("common.redo")
                    ToolTip.visible: hovered
                    ToolTip.text: i18n.t("common.redo") + "  " + book.shortcutText(StandardKey.Redo)
                    onClicked: window.restoreHistory(true)
                }
            }
            Label {
                Layout.preferredWidth: 110
                color: "#65519c"
                font.pixelSize: 11
                text: window.historyFeedback
                opacity: text.length > 0 ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 120 } }
            }
            Label {
                Layout.fillWidth: true
                color: "#586174"
                elide: Text.ElideMiddle
                font.pixelSize: 11
                text: book.status || (book.dirty ? i18n.t("status.unsaved") : book.filePath ? i18n.t("status.saved") : i18n.t("status.noPath"))
            }
            Label {
                color: "#586174"
                font.pixelSize: 11
                text: i18n.t("status.pageOf", book.page + 1, book.pageCount)
            }
            Label {
                color: "#586174"
                font.pixelSize: 11
                text: i18n.t("status.chars", pageChars())
            }
            ActionButton {
                font.pixelSize: 11
                implicitHeight: 28
                quiet: true
                text: i18n.t("main.help")

                onClicked: helpDialog.open()
            }
        }
    }
    header: ToolBar {
        height: !window.cleanPreview && (window.layoutTools || book.selected.type === "text" || book.selected.type === "code") ? 186 : 66

        background: Rectangle {
            border.color: "#e8e2ec"
            color: "#ffffff"
        }

        RowLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 22
            anchors.rightMargin: 18
            anchors.top: parent.top
            height: 66
            spacing: 8

            Label {
                Layout.rightMargin: 16
                color: "#75599f"
                font.pixelSize: 19
                font.weight: Font.DemiBold
                text: "hon"
            }
            ActionButton {
                quiet: true
                iconName: "file"
                text: i18n.t("menu.file")
                onClicked: fileMenu.open()
                Menu {
                    id: fileMenu
                    ActionMenuItem {
                        iconName: "file"
                        text: i18n.t("menu.newBook")
                        onTriggered: {
                            templateDialog.addingPage = false;
                            templateDialog.category = i18n.t("common.all");
                            templateDialog.open();
                        }
                    }
                    ActionMenuItem {
                        iconName: "open"
                        text: i18n.t("menu.open")
                        onTriggered: window.guard(function () { openDialog.open(); })
                    }
                    ActionMenuItem {
                        iconName: "save"
                        text: i18n.t("common.save")
                        onTriggered: book.filePath ? book.save() : saveDialog.open()
                    }
                    ActionMenuItem {
                        iconName: "save"
                        text: i18n.t("menu.saveAs")
                        onTriggered: saveDialog.open()
                    }
                    MenuSeparator { }
                    ActionMenuItem {
                        text: i18n.t("menu.mcp")
                        onTriggered: mcpDialog.open()
                    }
                }
            }
            ActionButton {
                quiet: true
                iconName: "open"
                text: i18n.t("common.open")

                onClicked: openMenu.open()

                Menu {
                    id: openMenu

                    onAboutToShow: recentInst.model = book.recentFiles()

                    ActionMenuItem {
                        text: i18n.t("menu.chooseFile")

                        onTriggered: window.guard(function () {
                            openDialog.open();
                        })
                    }
                    MenuSeparator {
                        visible: recentInst.count > 0
                    }
                    Instantiator {
                        id: recentInst

                        model: []

                        delegate: ActionMenuItem {
                            required property string modelData

                            text: modelData.split(/[\\/]/).pop()

                            onTriggered: window.guard(function () {
                                book.openPath(modelData);
                            })
                        }

                        onObjectAdded: function (index, object) {
                            openMenu.insertItem(index + 2, object);
                        }
                        onObjectRemoved: function (index, object) {
                            openMenu.removeItem(object);
                        }
                    }
                }
            }
            ActionButton {
                iconName: "save"
                text: i18n.t("common.save")

                onClicked: book.filePath ? book.save() : saveDialog.open()
            }
            Item {
                Layout.fillWidth: true
            }
            Rectangle {
                Layout.preferredHeight: 24
                Layout.preferredWidth: 1
                color: "#e8e2ec"
            }
            ActionButton {
                primary: true
                iconName: "export"
                text: i18n.t("export.button")

                onClicked: exportMenu.open()

                Menu {
                    id: exportMenu

                    ActionMenuItem {
                        text: i18n.t("export.pdfBook")

                        onTriggered: {
                            window.pdfExport = true;
                            exportDialog.open();
                        }
                    }
                    ActionMenuItem {
                        text: i18n.t("export.pngPage")

                        onTriggered: {
                            window.pdfExport = false;
                            exportDialog.open();
                        }
                    }
                    MenuSeparator {
                    }
                    ActionMenuItem {
                        text: i18n.t("common.preflight")

                        onTriggered: {
                            diagDialog.refresh();
                            diagDialog.open();
                        }
                    }
                }
            }
        }
        FormatRibbon {
            anchors.bottom: parent.bottom
            editor: book
            selectionEnd: body.selectionEnd
            selectionStart: body.selectionStart
            visible: !window.cleanPreview && (window.layoutTools || book.selected.type === "text" || book.selected.type === "code")
            width: parent.width

            onBeforeChange: window.finishText()
            onTextStyleRequested: function (key, value) {
                window.finishText();
                if (body.selectionEnd > body.selectionStart) {
                    var style = {};
                    style[key] = value;
                    book.formatRange(body.selectionStart, body.selectionEnd, style);
                } else
                    book.setField(key, value);
            }
        }
    }

    Component.onCompleted: fitTimer.restart()
    onCleanPreviewChanged: fitTimer.restart()
    onClosing: function (close) {
        if (book.dirty && !allowClose) {
            close.accepted = false;
            guard(function () {
                allowClose = true;
                window.close();
            });
        }
    }
    onHasFacingPageChanged: if (spreadView)
        fitTimer.restart()

    Timer {
        id: fitTimer

        interval: 60

        onTriggered: window.fitPage()
    }
    Timer {
        id: thumbnailTimer

        interval: 220

        onTriggered: window.thumbnailEpoch = book.previewRevision
    }
    Connections {
        function onChanged() {
            thumbnailTimer.restart();
        }
        function onSelectionChanged() {
            if (book.selected.type !== "text" && window.inspectorTab === 1)
                window.inspectorTab = 0;
        }

        target: book
    }
    Dialog {
        id: discardDialog

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        title: i18n.t("dialogs.unsavedTitle")

        onAccepted: {
            if (book.filePath) {
                book.save();
                if (!book.dirty)
                    window.runDeferred();
            } else {
                window.saveThenContinue = true;
                saveDialog.open();
            }
        }
        onDiscarded: window.runDeferred()
        onRejected: window.deferredAction = null

        Label {
            text: i18n.t("dialogs.unsavedBody")
        }
    }
    Dialog {
        id: deletePageDialog

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        title: i18n.t("dialogs.deletePageTitle")

        onAccepted: book.removePage()

        Label {
            text: i18n.t("dialogs.deletePageBody")
        }
    }
    FileDialog {
        id: openDialog

        nameFilters: ["hon (*.hon.json)"]
        title: i18n.t("dialogs.openBook")

        onAccepted: book.open(selectedFile)
    }
    FileDialog {
        id: saveDialog

        defaultSuffix: "hon.json"
        fileMode: FileDialog.SaveFile
        nameFilters: ["hon (*.hon.json)"]
        title: i18n.t("dialogs.saveBook")

        onAccepted: {
            book.saveAs(selectedFile);
            if (window.saveThenContinue) {
                window.saveThenContinue = false;
                if (!book.dirty)
                    window.runDeferred();
            }
        }
        onRejected: {
            if (window.saveThenContinue) {
                window.saveThenContinue = false;
                window.deferredAction = null;
            }
        }
    }
    FileDialog {
        id: imageDialog

        nameFilters: [i18n.t("dialogs.imageFilter")]
        title: i18n.t("dialogs.chooseImage")

        onAccepted: book.addImage(selectedFile, window.floatingImage)
    }
    FileDialog {
        id: replaceImageDialog

        property string frameId: ""
        property string scopeAtOpen: ""
        property int pageAtOpen: -1
        property int revisionAtOpen: -1

        nameFilters: [i18n.t("dialogs.imageFilter")]
        title: i18n.t("dialogs.chooseReplacement")

        onAccepted: {
            // A document or selection can change while the native dialog is open.
            if (book.scope !== scopeAtOpen || book.page !== pageAtOpen
                    || book.previewRevision !== revisionAtOpen
                    || book.selected.type !== "image" || book.selected.id !== frameId) {
                book.report(i18n.t("image.replaceTargetChanged"));
                return;
            }
            book.replaceSelectedImage(selectedFile);
        }
    }
    FileDialog {
        id: saveGeneratedImageDialog

        defaultSuffix: "png"
        fileMode: FileDialog.SaveFile
        nameFilters: ["PNG (*.png)"]
        title: i18n.t("imageGen.saveTitle")
        onAccepted: {
            if (imageGenerator.saveResult(selectedFile))
                generateImageDialog.feedback = i18n.t("imageGen.saved");
            else
                generateImageDialog.feedback = imageGenerator.error;
        }
    }
    Dialog {
        id: generateImageDialog

        property bool replaceExisting: false
        property string frameId: ""
        property string scopeAtStart: ""
        property int pageAtStart: -1
        property int revisionAtStart: -1
        property string feedback: ""
        property bool hasResult: false

        anchors.centerIn: parent
        width: Math.min(560, window.width - 40)
        modal: true
        title: i18n.t("imageGen.title")
        closePolicy: Popup.NoAutoClose

        onClosed: {
            if (imageGenerator.busy)
                imageGenerator.cancel();
            generationKey.text = "";
            generationPrompt.text = "";
            feedback = "";
            hasResult = false;
        }

        ColumnLayout {
            width: parent.width
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: i18n.t("imageGen.promptLabel")
                font.bold: true
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 110
                clip: true
                TextArea {
                    id: generationPrompt
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    placeholderText: i18n.t("imageGen.promptPlaceholder")
                    enabled: !imageGenerator.busy
                    background: Rectangle {
                        radius: 7
                        color: "#faf8fc"
                        border.color: generationPrompt.activeFocus ? "#8b78bd" : "#e8e2ec"
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: i18n.t("imageGen.orientationLabel") }
                ChoiceBox {
                    id: generationSize
                    Layout.fillWidth: true
                    model: i18n.list("imageGen.orientations")
                    enabled: !imageGenerator.busy
                }
            }
            Label {
                Layout.fillWidth: true
                text: i18n.t("imageGen.keyLabel")
                wrapMode: Text.WordWrap
            }
            EntryField {
                id: generationKey
                Layout.fillWidth: true
                echoMode: TextInput.Password
                placeholderText: i18n.t("imageGen.keyPlaceholder")
                enabled: !imageGenerator.busy
            }
            Label {
                Layout.fillWidth: true
                text: i18n.t("imageGen.notice")
                wrapMode: Text.WordWrap
                color: "#625a6d"
            }
            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                running: imageGenerator.busy
                visible: running
            }
            Label {
                Layout.fillWidth: true
                visible: imageGenerator.busy || generateImageDialog.feedback.length > 0
                text: imageGenerator.busy ? i18n.t("imageGen.busy") : generateImageDialog.feedback
                wrapMode: Text.WordWrap
                color: imageGenerator.busy ? "#625a6d" : "#a04040"
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                ActionButton {
                    id: generationSaveButton
                    text: i18n.t("imageGen.saveButton")
                    visible: generateImageDialog.hasResult && !imageGenerator.busy
                    onClicked: saveGeneratedImageDialog.open()
                }
                ActionButton {
                    id: generationCancelButton
                    text: imageGenerator.busy ? i18n.t("imageGen.cancel") : i18n.t("common.close")
                    onClicked: {
                        if (imageGenerator.busy) {
                            imageGenerator.cancel();
                            generateImageDialog.feedback = i18n.t("imageGen.canceledByUser");
                        } else {
                            generateImageDialog.close();
                        }
                    }
                }
                ActionButton {
                    id: generationStartButton
                    primary: true
                    text: generateImageDialog.replaceExisting ? i18n.t("imageGen.generateReplace") : i18n.t("imageGen.generatePlace")
                    enabled: !imageGenerator.busy && generationPrompt.text.trim().length > 0
                    onClicked: {
                        window.finishText();
                        if (generateImageDialog.replaceExisting && book.selected.type !== "image") {
                            generateImageDialog.feedback = i18n.t("imageGen.reselectFrame");
                            return;
                        }
                        generateImageDialog.frameId = generateImageDialog.replaceExisting ? book.selected.id : "";
                        generateImageDialog.scopeAtStart = book.scope;
                        generateImageDialog.pageAtStart = book.page;
                        generateImageDialog.revisionAtStart = book.previewRevision;
                        generateImageDialog.feedback = "";
                        var size = ["1536x1024", "1024x1024", "1024x1536"][generationSize.currentIndex];
                        var started = imageGenerator.start(generationPrompt.text, size, generationKey.text);
                        generationKey.text = "";
                        if (started)
                            generateImageDialog.hasResult = false;
                        else
                            generateImageDialog.feedback = imageGenerator.error;
                    }
                }
            }
        }
        Connections {
            target: imageGenerator
            function onFinished(success) {
                if (!generateImageDialog.visible)
                    return;
                if (!success) {
                    generateImageDialog.feedback = imageGenerator.error;
                    return;
                }
                generateImageDialog.hasResult = true;
                if (book.scope !== generateImageDialog.scopeAtStart || book.page !== generateImageDialog.pageAtStart
                        || book.previewRevision !== generateImageDialog.revisionAtStart
                        || (generateImageDialog.replaceExisting && (book.selected.type !== "image" || book.selected.id !== generateImageDialog.frameId))) {
                    generateImageDialog.feedback = i18n.t("imageGen.notApplied");
                    return;
                }
                if (generateImageDialog.replaceExisting) {
                    if (book.replaceSelectedImage(imageGenerator.resultUrl))
                        generateImageDialog.close();
                    else
                        generateImageDialog.feedback = book.status;
                } else {
                    var frameCount = book.frames.length;
                    book.addImage(imageGenerator.resultUrl, false);
                    if (book.frames.length > frameCount)
                        generateImageDialog.close();
                    else
                        generateImageDialog.feedback = book.status;
                }
            }
        }
    }
    FileDialog {
        id: exportDialog

        defaultSuffix: window.pdfExport ? "pdf" : "png"
        fileMode: FileDialog.SaveFile
        nameFilters: window.pdfExport ? ["PDF (*.pdf)"] : ["PNG (*.png)"]
        title: window.pdfExport ? i18n.t("export.pdfTitle") : i18n.t("export.pngTitle")

        onAccepted: book.exportFile(selectedFile, window.pdfExport)
    }
    Shortcut {
        id: fitShortcut
        sequence: "Ctrl+0"

        onActivated: window.fitPage()
    }
    Shortcut {
        enabled: paper.activeFocus
        sequence: "Escape"

        onActivated: {
            paper.previewFrame = ({});
            book.select(-1);
        }
    }
    Shortcut {
        sequences: [StandardKey.Save]

        onActivated: book.filePath ? book.save() : saveDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Undo]

        onActivated: window.restoreHistory(false)
    }
    Shortcut {
        sequences: [StandardKey.Redo]

        onActivated: window.restoreHistory(true)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus
        // Linux's secondary Delete binding is Ctrl+D, used here for duplication.
        sequence: window.isMac ? "Delete" : StandardKey.Delete

        onActivated: book.removeFrame()
    }
    Shortcut {
        // The key labeled delete on a Mac notebook sends Backspace.
        enabled: window.isMac && book.selection >= 0 && paper.activeFocus
        sequence: "Backspace"

        onActivated: book.removeFrame()
    }
    Shortcut {
        id: duplicateShortcut
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Ctrl+D"

        onActivated: book.duplicateFrame()
    }
    Shortcut {
        enabled: window.pageNavigationFocus
        sequences: ["Left", "Up"]
        onActivated: window.movePage(-1)
    }
    Shortcut {
        enabled: window.pageNavigationFocus
        sequences: ["Right", "Down"]
        onActivated: window.movePage(1)
    }
    Shortcut {
        enabled: paper.activeFocus || pageList.activeFocus
        sequence: "PgUp"
        onActivated: window.movePage(-1)
    }
    Shortcut {
        enabled: paper.activeFocus || pageList.activeFocus
        sequence: "PgDown"
        onActivated: window.movePage(1)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Left"

        onActivated: book.nudge(-1, 0)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Right"

        onActivated: book.nudge(1, 0)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Up"

        onActivated: book.nudge(0, -1)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Down"

        onActivated: book.nudge(0, 1)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Shift+Left"

        onActivated: book.nudge(-5, 0)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Shift+Right"

        onActivated: book.nudge(5, 0)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Shift+Up"

        onActivated: book.nudge(0, -5)
    }
    Shortcut {
        enabled: book.selection >= 0 && paper.activeFocus && !window.cleanPreview
        sequence: "Shift+Down"

        onActivated: book.nudge(0, 5)
    }
    Shortcut {
        id: pasteImageShortcut
        sequence: "Ctrl+Shift+V"

        onActivated: book.pasteImage()
    }
    Shortcut {
        enabled: paper.activeFocus
        sequences: [StandardKey.Paste]

        onActivated: book.pasteImage()
    }
    Dialog {
        id: mcpDialog

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        title: i18n.t("mcp.title")
        width: 620

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: i18n.t("mcp.intro")
            }
            Label {
                color: "#39664e"
                text: mcp.running ? mcp.endpoint : i18n.t("mcp.stopped")
            }
            RowLayout {
                ActionButton {
                    text: mcp.running ? i18n.t("mcp.stop") : i18n.t("mcp.start")

                    onClicked: mcp.running ? mcp.stop() : mcp.start(39177)
                }
                ActionButton {
                    enabled: mcp.running
                    text: i18n.t("mcp.copyConfig")

                    onClicked: mcp.copyConfiguration()
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 220

                TextArea {
                    readOnly: true
                    selectByMouse: true
                    text: mcp.running ? mcp.configuration : i18n.t("mcp.configHint")
                    wrapMode: TextEdit.Wrap
                }
            }
            Label {
                Layout.fillWidth: true
                text: i18n.t("mcp.help")
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                color: "#a24632"
                text: mcp.error
                visible: !!mcp.error
                wrapMode: Text.Wrap
            }
        }
    }
    Dialog {
        id: searchDialog

        property var hits: []

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        title: i18n.t("search.title")
        width: 520

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            RowLayout {
                Label {
                    text: i18n.t("common.search")
                }
                EntryField {
                    id: findField

                    Layout.fillWidth: true
                    selectByMouse: true
                }
            }
            RowLayout {
                Label {
                    text: i18n.t("search.replace")
                }
                EntryField {
                    id: replaceField

                    Layout.fillWidth: true
                    selectByMouse: true
                }
            }
            RowLayout {
                ActionButton {
                    iconName: "search"
                    text: i18n.t("common.search")

                    onClicked: searchDialog.hits = book.search(findField.text)
                }
                ActionButton {
                    text: i18n.t("search.replaceAll")

                    onClicked: {
                        var n = book.replaceAll(findField.text, replaceField.text);
                        replaceInfo.text = i18n.t("search.replaced", n);
                        searchDialog.hits = book.search(findField.text);
                    }
                }
            }
            Label {
                id: replaceInfo

                color: "#627468"
                text: i18n.t("search.hits", searchDialog.hits.length)
            }
            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                clip: true
                model: searchDialog.hits

                delegate: ItemDelegate {
                    required property var modelData

                    text: i18n.t("search.hit", modelData.scope === "page" ? i18n.t("search.scopePage", modelData.page + 1) : modelData.scope === "header" ? i18n.t("common.header") : i18n.t("common.footer"), modelData.frame + 1, modelData.count)
                    width: parent ? parent.width : 0

                    onClicked: {
                        book.scope = modelData.scope;
                        book.page = modelData.page;
                        book.select(modelData.frame);
                        searchDialog.close();
                    }
                }
            }
        }
    }
    Dialog {
        id: diagDialog

        property var stats: ({})

        function refresh() {
            stats = book.bookStats();
        }

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        title: i18n.t("common.preflight")
        width: 460

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Label {
                color: "#75599f"
                font.bold: true
                font.pixelSize: 20
                text: book.issues.length === 0 ? i18n.t("preflight.ready") : i18n.t("preflight.needsFix")
            }
            Label {
                Layout.fillWidth: true
                text: i18n.t("preflight.stats", diagDialog.stats.pages || 0, diagDialog.stats.frames || 0, diagDialog.stats.chars || 0, diagDialog.stats.images || 0, diagDialog.stats.warnings || 0)
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: book.issues.join("\n") || i18n.t("preflight.clean")
                wrapMode: Text.Wrap
            }
        }
    }
    Dialog {
        id: helpDialog

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        title: i18n.t("shortcuts.title")
        width: 460

        Label {
            anchors.fill: parent
            text: [i18n.t("shortcuts.history", book.shortcutText(StandardKey.Save), book.shortcutText(StandardKey.Undo), book.shortcutText(StandardKey.Redo)),
                i18n.t("shortcuts.frames", window.isMac ? "delete / fn+delete" : book.shortcutText(StandardKey.Delete), duplicateShortcut.nativeText),
                i18n.t("shortcuts.paste", book.shortcutText(StandardKey.Paste), pasteImageShortcut.nativeText),
                i18n.t("shortcuts.navigation"),
                i18n.t("shortcuts.zoom", window.primaryModifierLabel, fitShortcut.nativeText),
                i18n.t("shortcuts.mouse")].join("\n")
            wrapMode: Text.Wrap
        }
    }
    Dialog {
        id: templateDialog

        property bool addingPage: false
        property string category: i18n.t("common.all")
        property string query: ""

        function catalog() {
            var out = [];
            var all = book.templateCatalog;
            for (var i = 0; i < all.length; ++i) {
                if (addingPage && all[i].category === "本一冊")
                    continue;
                if ((category === i18n.t("common.all") || category === all[i].category) && (!query || (all[i].title + " " + all[i].description + " " + (all[i].tags || []).join(" ")).toLowerCase().indexOf(query.toLowerCase()) >= 0))
                    out.push(all[i]);
            }
            return out;
        }
        function categories() {
            var out = [i18n.t("common.all")], all = book.templateCatalog;
            for (var i = 0; i < all.length; i++)
                if ((!addingPage || all[i].category !== "本一冊") && out.indexOf(all[i].category) < 0)
                    out.push(all[i].category);
            return out;
        }

        anchors.centerIn: parent
        height: Math.min(window.height - 100, 760)
        modal: true
        standardButtons: Dialog.Close
        title: addingPage ? i18n.t("templates.addPageTitle") : i18n.t("templates.newBookTitle")
        width: Math.min(window.width - 80, 1000)

        ColumnLayout {
            anchors.fill: parent
            spacing: 16

            Label {
                Layout.fillWidth: true
                color: "#586174"
                text: templateDialog.addingPage ? i18n.t("templates.addPageHint") : i18n.t("templates.newBookHint")
                wrapMode: Text.Wrap
            }
            EntryField {
                Layout.fillWidth: true
                placeholderText: i18n.t("templates.searchPlaceholder")

                onTextChanged: templateDialog.query = text
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: templateDialog.categories()

                    delegate: ActionButton {
                        required property string modelData

                        checkable: true
                        checked: templateDialog.category === modelData
                        text: modelData

                        onClicked: templateDialog.category = modelData
                    }
                }
            }
            GridView {
                id: templateGrid

                Layout.fillHeight: true
                Layout.fillWidth: true
                cellHeight: 282
                cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 210)))
                clip: true
                model: templateDialog.catalog()

                ScrollBar.vertical: ScrollBar {
                }
                delegate: Item {
                    required property var modelData

                    height: templateGrid.cellHeight
                    width: templateGrid.cellWidth

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 6
                        border.color: templateMouse.containsMouse ? "#bba7d6" : "#ebe5ef"
                        color: templateMouse.containsMouse ? "#f3eef9" : "#faf8fc"
                        radius: 12

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            Image {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 170
                                fillMode: Image.PreserveAspectFit
                                source: "image://book/template/" + modelData.id
                                sourceSize.height: 340
                                sourceSize.width: 240
                            }
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: true
                                text: modelData.title
                            }
                            Label {
                                Layout.fillHeight: true
                                Layout.fillWidth: true
                                color: "#586174"
                                font.pixelSize: 11
                                text: modelData.description
                                wrapMode: Text.Wrap
                            }
                        }
                        MouseArea {
                            id: templateMouse

                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true

                            onClicked: {
                                var name = modelData.id;
                                var isSpread = modelData.category === "見開き";
                                templateDialog.close();
                                if (templateDialog.addingPage) {
                                    book.addPage(name);
                                    if (isSpread)
                                        window.spreadView = true;
                                } else
                                    window.guard(function () {
                                        book.newDocument(name);
                                        if (isSpread)
                                            window.spreadView = true;
                                    });
                            }
                        }
                    }
                }
            }
        }
    }
    FileDialog {
        id: galleryDialog

        property string assetCategory: "ユーザー素材"

        fileMode: FileDialog.OpenFiles
        nameFilters: [i18n.t("dialogs.imageFilter")]
        title: i18n.t("dialogs.addToGallery")

        onAccepted: book.importAssets(selectedFiles, assetCategory)
    }
    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 226
            color: "#fbf9fd"
            visible: !window.cleanPreview

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                EntryField {
                    id: titleEntry
                    visible: window.layoutTools
                    Layout.fillWidth: true
                    selectByMouse: true
                    text: book.title

                    onEditingFinished: book.setTitle(text)
                }
                Label {
                    Layout.fillWidth: true
                    font.bold: true
                    font.pixelSize: 15
                    text: book.title || i18n.t("common.untitled")
                    wrapMode: Text.Wrap
                    visible: !window.layoutTools
                }
                RowLayout {
                    Layout.fillWidth: true

                    ActionButton {
                        Layout.fillWidth: true
                        checkable: true
                        checked: window.libraryTab === 0
                        text: i18n.t("sidebar.pages")

                        onClicked: window.libraryTab = 0
                    }
                    ActionButton {
                        Layout.fillWidth: true
                        checkable: true
                        checked: window.libraryTab === 1
                        text: i18n.t("sidebar.assets")

                        onClicked: window.libraryTab = 1
                    }
                }
                ListView {
                    id: pageList

                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    clip: true
                    currentIndex: book.page
                    keyNavigationEnabled: false
                    model: book.pages
                    spacing: 8
                    visible: window.libraryTab === 0

                    ScrollBar.vertical: ScrollBar {
                    }
                    delegate: Rectangle {
                        required property var modelData

                        border.color: book.page === modelData.index ? "#cdbbe1" : "#ebe5ef"
                        color: book.page === modelData.index ? "#ece5f6" : pageHover.containsMouse ? "#f3eef8" : "transparent"
                        height: 108
                        radius: 10
                        width: pageList.width

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 10

                            Image {
                                Layout.preferredHeight: 82
                                Layout.preferredWidth: 57
                                fillMode: Image.PreserveAspectFit
                                source: "image://book/page/" + modelData.index + "?" + window.thumbnailEpoch
                                sourceSize.height: 170
                                sourceSize.width: 120
                            }
                            ColumnLayout {
                                Layout.fillWidth: true

                                Label {
                                    color: "#65519c"
                                    font.pixelSize: 11
                                    text: String(modelData.index + 1).padStart(2, "0")
                                }
                                Label {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    font.pixelSize: 12
                                    maximumLineCount: 3
                                    text: modelData.title
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                        MouseArea {
                            id: pageHover

                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true

                            onClicked: {
                                window.goToPage(modelData.index);
                            }
                        }
                    }

                    onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
                }
                AssetLibrary {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    dragLayer: window.contentItem
                    editor: book
                    visible: window.libraryTab === 1

                    onImportRequested: function (category) {
                        galleryDialog.assetCategory = category;
                        galleryDialog.open();
                    }
                }
                ActionButton {
                    Layout.fillWidth: true
                    quiet: true
                    iconName: "settings"
                    text: i18n.t("pages.organize")
                    visible: window.libraryTab === 0
                    onClicked: pageManageMenu.open()
                    Menu {
                        id: pageManageMenu
                        ActionMenuItem {
                            text: i18n.t("pages.add")
                            onTriggered: {
                                templateDialog.addingPage = true;
                                templateDialog.category = i18n.t("common.all");
                                templateDialog.open();
                            }
                        }
                        ActionMenuItem { text: i18n.t("pages.duplicate"); onTriggered: book.duplicatePage() }
                        MenuSeparator { }
                        ActionMenuItem { text: i18n.t("pages.moveBack"); enabled: book.page > 0; onTriggered: book.movePage(-1) }
                        ActionMenuItem { text: i18n.t("pages.moveForward"); enabled: book.page < book.pageCount - 1; onTriggered: book.movePage(1) }
                        MenuSeparator { }
                        ActionMenuItem { text: i18n.t("pages.delete"); enabled: book.pageCount > 1; onTriggered: deletePageDialog.open() }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 54
                color: "#fbf9fd"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 6

                    ActionButton {
                        quiet: true
                        iconName: "add"
                        text: i18n.t("insert.menu")
                        onClicked: insertMenu.open()
                        Menu {
                            id: insertMenu
                            ActionMenuItem { text: i18n.t("insert.text"); onTriggered: book.addText() }
                            ActionMenuItem { text: i18n.t("insert.code"); onTriggered: book.addCode() }
                            ActionMenuItem { text: i18n.t("insert.assets"); onTriggered: window.libraryTab = 1 }
                            ActionMenuItem {
                                id: generationInsertMenuItem
                                text: i18n.t("insert.generate")
                                onTriggered: {
                                    generateImageDialog.replaceExisting = false;
                                    generateImageDialog.feedback = "";
                                    generateImageDialog.open();
                                }
                            }
                        }
                    }
                    ActionButton {
                        quiet: true
                        checkable: true
                        checked: window.layoutTools
                        iconName: "settings"
                        text: i18n.t("toolbar.pageSetup")
                        onClicked: window.layoutTools = checked
                    }
                    ActionButton {
                        quiet: true
                        iconName: "search"
                        text: i18n.t("common.search")

                        onClicked: searchDialog.open()
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    ActionButton {
                        quiet: true
                        iconName: "fit"
                        text: i18n.t("toolbar.fit")

                        onClicked: window.fitPage()
                    }
                    ActionButton {
                        quiet: true
                        text: "－"

                        onClicked: zoom.value = Math.max(zoom.from, zoom.value - 0.1)
                    }
                    Label {
                        Layout.preferredWidth: 42
                        color: "#586174"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        text: Math.round(zoom.value * 100) + "%"
                    }
                    Slider {
                        id: zoom

                        Layout.preferredWidth: 80
                        from: 0.25
                        stepSize: 0.01
                        to: 2.5
                        value: 0.8
                        visible: window.width > 1380
                    }
                    ActionButton {
                        quiet: true
                        text: "＋"

                        onClicked: zoom.value = Math.min(zoom.to, zoom.value + 0.1)
                    }
                    ActionButton {
                        id: gridBtn
                        visible: window.layoutTools

                        ToolTip.text: i18n.t("toolbar.guidesTip")
                        ToolTip.visible: hovered
                        checkable: true
                        text: i18n.t("toolbar.guides")
                    }
                    ActionButton {
                        checkable: true
                        checked: book.snapEnabled
                        visible: window.layoutTools
                        ToolTip.text: i18n.t("toolbar.snapTip")
                        ToolTip.visible: hovered
                        text: i18n.t("toolbar.snap")

                        onClicked: book.snapEnabled = checked
                    }
                    ActionButton {
                        checkable: true
                        checked: window.smartGuides
                        visible: window.layoutTools
                        ToolTip.text: i18n.t("toolbar.smartGuidesTip")
                        ToolTip.visible: hovered
                        text: i18n.t("toolbar.smartGuides")

                        onClicked: window.smartGuides = checked
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 10
                spacing: 6

                Repeater {
                    model: [
                        {
                            id: "page",
                            label: i18n.t("scope.page")
                        },
                        {
                            id: "header",
                            label: i18n.t("scope.header")
                        },
                        {
                            id: "footer",
                            label: i18n.t("scope.footer")
                        }
                    ]

                    delegate: ActionButton {
                        required property var modelData

                        checkable: true
                        checked: book.scope === modelData.id
                        visible: window.layoutTools || book.scope !== "page"
                        text: modelData.label

                        onClicked: {
                            window.finishText();
                            book.scope = modelData.id;
                        }
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                ActionButton {
                    ToolTip.text: i18n.t("view.spreadTip")
                    ToolTip.visible: hovered
                    checkable: true
                    checked: window.spreadView
                    text: i18n.t("view.spread")

                    onClicked: {
                        window.finishText();
                        window.spreadView = checked;
                        window.fitPage();
                    }
                }
                ActionButton {
                    ToolTip.text: window.spreadView ? i18n.t("view.prevSpread") : i18n.t("view.prevPage")
                    ToolTip.visible: hovered
                    enabled: book.page > 0
                    text: "‹"
                    onClicked: window.movePage(-1)
                }
                ActionButton {
                    ToolTip.text: window.spreadView ? i18n.t("view.nextSpread") : i18n.t("view.nextPage")
                    ToolTip.visible: hovered
                    enabled: window.spreadView ? window.spreadLeft + (book.page === 0 ? 1 : 2) < book.pageCount : book.page < book.pageCount - 1
                    text: "›"
                    onClicked: window.movePage(1)
                }
                ActionButton {
                    checkable: true
                    checked: window.cleanPreview
                    text: i18n.t("view.preview")

                    onClicked: window.cleanPreview = checked
                }
            }
            Label {
                Layout.bottomMargin: 8
                Layout.fillWidth: true
                Layout.leftMargin: 16
                color: "#586174"
                font.pixelSize: 11
                text: i18n.t("view.masterEditing")
                visible: book.scope !== "page"
                wrapMode: Text.Wrap
            }
            Item {
                id: viewport

                Layout.fillHeight: true
                Layout.fillWidth: true
                clip: true

                Flickable {
                    id: scroll

                    anchors.fill: parent
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    contentHeight: Math.max(height, paper.height + 80)
                    contentWidth: Math.max(width, window.spreadWidth + 80)
                    interactive: false

                    ScrollBar.horizontal: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    Rectangle {
                        color: "#dcd6e1"
                        height: paper.height
                        radius: 2
                        width: paper.width
                        x: paper.x + 5
                        y: paper.y + 8
                    }
                    Rectangle {
                        color: "#cbd3e0"
                        height: facingPaper.height
                        visible: window.hasFacingPage
                        width: facingPaper.width
                        x: facingPaper.x + 5
                        y: facingPaper.y + 8
                    }
                    PageCanvas {
                        id: facingPaper

                        editor: book
                        height: paper.height
                        pageIndex: book.page === window.spreadLeft ? window.spreadLeft + 1 : window.spreadLeft
                        visible: window.hasFacingPage
                        width: paper.width
                        x: window.spreadX + (book.page === window.spreadLeft ? width + window.pageGap : 0)
                        y: paper.y

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor

                            onClicked: {
                                window.finishText();
                                book.page = facingPaper.pageIndex;
                            }
                        }
                    }
                    PageCanvas {
                        id: paper

                        editor: book
                        focus: true
                        height: 297 * 3 * zoom.value
                        width: 210 * 3 * zoom.value
                        x: window.spreadX + (window.hasFacingPage && book.page !== window.spreadLeft ? width + window.pageGap : 0)
                        y: 40

                        MouseArea {
                            anchors.fill: parent

                            onClicked: {
                                window.finishText();
                                book.select(-1);
                                paper.forceActiveFocus();
                            }
                        }
                        DropArea {
                            anchors.fill: parent

                            onDropped: function (drop) {
                                var x = drop.x / paper.width * 210, y = drop.y / paper.height * 297;
                                if (drop.source && drop.source.blockId) {
                                    var block = drop.source.blockId;
                                    Qt.callLater(function () {
                                        book.addBlock(block, x, y);
                                    });
                                    drop.acceptProposedAction();
                                } else if (drop.source && drop.source.assetId) {
                                    var asset = drop.source.assetId;
                                    Qt.callLater(function () {
                                        book.addCatalogAsset(asset, x, y);
                                    });
                                    drop.acceptProposedAction();
                                } else if (drop.source && drop.source.assetSource) {
                                    var source = drop.source.assetSource;
                                    Qt.callLater(function () {
                                        book.placeAsset(source, x, y);
                                    });
                                    drop.acceptProposedAction();
                                } else if (drop.source && drop.source.illustration) {
                                    var illustration = drop.source.illustration;
                                    Qt.callLater(function () {
                                        book.addIllustration(illustration, x, y);
                                    });
                                    drop.acceptProposedAction();
                                } else if (drop.hasUrls) {
                                    var urls = drop.urls;
                                    Qt.callLater(function () {
                                        book.dropImages(urls, x, y);
                                    });
                                    drop.acceptProposedAction();
                                }
                            }

                            Rectangle {
                                anchors.fill: parent
                                border.color: "#65519c"
                                border.width: 2
                                color: "#1875599f"
                                visible: parent.containsDrag
                            }
                        }
                        Rectangle {
                            border.color: "#bba7d6"
                            color: "transparent"
                            height: 245 / 297 * paper.height
                            visible: gridBtn.checked && !window.cleanPreview
                            width: 166 / 210 * paper.width
                            x: 22 / 210 * paper.width
                            y: 26 / 297 * paper.height
                        }
                        Rectangle {
                            border.color: "#bba7d6"
                            color: "#1275599f"
                            height: 24 / 297 * paper.height
                            visible: book.scope !== "page" && !window.cleanPreview
                            width: paper.width
                            x: 0
                            y: book.scope === "header" ? 0 : 273 / 297 * paper.height
                        }
                        Canvas {
                            id: grid

                            anchors.fill: parent
                            visible: gridBtn.checked && !window.cleanPreview

                            onPaint: {
                                var ctx = getContext("2d");
                                ctx.reset();
                                ctx.strokeStyle = "rgba(117,89,159,0.12)";
                                ctx.lineWidth = 1;
                                ctx.beginPath();
                                for (var gx = 0; gx <= 210; gx += 5) {
                                    var x = gx / 210 * width;
                                    ctx.moveTo(x, 0);
                                    ctx.lineTo(x, height);
                                }
                                for (var gy = 0; gy <= 297; gy += 5) {
                                    var y = gy / 297 * height;
                                    ctx.moveTo(0, y);
                                    ctx.lineTo(width, y);
                                }
                                ctx.stroke();
                            }
                        }
                        Rectangle {
                            x: (paper.previewFrame.guideX || 0) / 210 * paper.width
                            width: 1
                            height: paper.height
                            color: "#a847bc"
                            visible: typeof paper.previewFrame.guideX === "number" && !window.cleanPreview
                            z: 3
                        }
                        Rectangle {
                            y: (paper.previewFrame.guideY || 0) / 297 * paper.height
                            width: paper.width
                            height: 1
                            color: "#a847bc"
                            visible: typeof paper.previewFrame.guideY === "number" && !window.cleanPreview
                            z: 3
                        }
                        Repeater {
                            model: book.frames

                            delegate: Rectangle {
                                id: frameBox

                                property var flags: index < book.frameFlags.length ? book.frameFlags[index] : ({})
                                required property int index
                                required property var modelData
                                property bool moving: moveMouse.dragging
                                property var preview: paper.previewFrame.index === index ? paper.previewFrame : modelData
                                property bool resizing: resizeMouse.resizing

                                ToolTip.delay: 650
                                ToolTip.text: i18n.t("canvas.frameSizeTip", Number(preview.width).toFixed(1), Number(preview.height).toFixed(1))
                                ToolTip.visible: moveMouse.containsMouse && !moving && !resizing
                                border.color: flags.overflow ? "#c8695c" : flags.missing ? "#c89a46" : "#65519c"
                                border.width: book.selection === index || moveMouse.containsMouse ? 1.5 : 0
                                color: "transparent"
                                height: preview.height / 297 * paper.height
                                visible: !window.cleanPreview
                                width: preview.width / 210 * paper.width
                                x: preview.x / 210 * paper.width
                                y: preview.y / 297 * paper.height
                                z: book.selection === index ? 1 : 0

                                Label {
                                    color: "#ffffff"
                                    font.pixelSize: 10
                                    padding: 4
                                    text: flags.overflow ? i18n.t("canvas.textOverflow") : i18n.t("image.notFound")
                                    visible: flags.overflow || flags.missing
                                    y: -22

                                    background: Rectangle {
                                        color: "#c8695c"
                                        radius: 4
                                    }
                                }
                                MouseArea {
                                    id: moveMouse

                                    property bool dragging: false
                                    property point origin
                                    property real startX
                                    property real startY

                                    anchors.fill: parent
                                    cursorShape: dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                    hoverEnabled: true
                                    preventStealing: true

                                    onCanceled: {
                                        dragging = false;
                                        paper.previewFrame = ({});
                                    }
                                    onDoubleClicked: if ((modelData.type === "text" || modelData.type === "code")) {
                                        window.inspectorTab = 0;
                                        body.forceActiveFocus();
                                        body.cursorPosition = body.length;
                                    }
                                    onPositionChanged: function (mouse) {
                                        if (!pressed)
                                            return;
                                        var end = mapToItem(paper, mouse.x, mouse.y);
                                        var dx = end.x - origin.x, dy = end.y - origin.y;
                                        if (!dragging && Math.abs(dx) + Math.abs(dy) < 4)
                                            return;
                                        dragging = true;
                                        var x = startX + dx / paper.width * 210, y = startY + dy / paper.height * 297;
                                        var position = window.smartGuides
                                                ? book.layoutPosition(index, x, y, 6 / paper.width * 210, 6 / paper.height * 297)
                                                : { x: window.snap(x), y: window.snap(y) };
                                        paper.previewFrame = {
                                            index: index,
                                            x: Math.max(0, Math.min(210 - modelData.width, position.x)),
                                            y: Math.max(0, Math.min(297 - modelData.height, position.y)),
                                            guideX: position.guideX,
                                            guideY: position.guideY,
                                            width: modelData.width,
                                            height: modelData.height
                                        };
                                    }
                                    onPressed: function (mouse) {
                                        window.finishText();
                                        book.select(index);
                                        paper.forceActiveFocus();
                                        origin = mapToItem(paper, mouse.x, mouse.y);
                                        startX = modelData.x;
                                        startY = modelData.y;
                                        dragging = false;
                                    }
                                    onReleased: {
                                        // Read the values before clearing: newer Qt hands out a live
                                        // view of the property, which is empty after the reset.
                                        var idx = index;
                                        var moved = dragging && paper.previewFrame.index === idx;
                                        var x = paper.previewFrame.x, y = paper.previewFrame.y;
                                        dragging = false;
                                        paper.previewFrame = ({});
                                        if (moved)
                                            book.moveFrameExact(idx, x, y);
                                    }
                                }
                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.bottomMargin: -5
                                    anchors.right: parent.right
                                    anchors.rightMargin: -5
                                    border.color: "#65519c"
                                    color: "#ffffff"
                                    height: 11
                                    radius: 3
                                    visible: book.selection === index
                                    width: 11

                                    MouseArea {
                                        id: resizeMouse

                                        property point origin
                                        property bool resizing: false
                                        property real startHeight
                                        property real startWidth

                                        anchors.fill: parent
                                        anchors.margins: -5
                                        cursorShape: Qt.SizeFDiagCursor
                                        preventStealing: true

                                        onCanceled: {
                                            resizing = false;
                                            paper.previewFrame = ({});
                                        }
                                        onPositionChanged: function (mouse) {
                                            if (!resizing)
                                                return;
                                            var end = mapToItem(paper, mouse.x, mouse.y), minSize = Math.max(5, 2 * (modelData.padding || 0) + 1);
                                            var w = window.snap(startWidth + (end.x - origin.x) / paper.width * 210), h = window.snap(startHeight + (end.y - origin.y) / paper.height * 297);
                                            paper.previewFrame = {
                                                index: index,
                                                x: modelData.x,
                                                y: modelData.y,
                                                width: Math.max(minSize, Math.min(210 - modelData.x, w)),
                                                height: Math.max(minSize, Math.min(297 - modelData.y, h))
                                            };
                                        }
                                        onPressed: function (mouse) {
                                            origin = mapToItem(paper, mouse.x, mouse.y);
                                            startWidth = modelData.width;
                                            startHeight = modelData.height;
                                            resizing = true;
                                        }
                                        onReleased: {
                                            var idx = index;
                                            var resized = paper.previewFrame.index === idx;
                                            var width = paper.previewFrame.width, height = paper.previewFrame.height;
                                            resizing = false;
                                            paper.previewFrame = ({});
                                            if (resized)
                                                book.resizeFrame(idx, width, height);
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            anchors.centerIn: parent
                            color: "#69758a"
                            font.pixelSize: 14
                            text: i18n.t("canvas.empty")
                            visible: book.frames.length === 0 && !window.cleanPreview
                        }
                    }
                }
                MouseArea {
                    property point contentStart
                    property point panStart

                    acceptedButtons: Qt.MiddleButton
                    anchors.fill: parent
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.ArrowCursor

                    onPositionChanged: function (mouse) {
                        if (pressed)
                            window.pan(contentStart.x - mouse.x + panStart.x, contentStart.y - mouse.y + panStart.y);
                    }
                    onPressed: function (mouse) {
                        panStart = Qt.point(mouse.x, mouse.y);
                        contentStart = Qt.point(scroll.contentX, scroll.contentY);
                    }
                    onWheel: function (wheel) {
                        if (wheel.modifiers & Qt.ControlModifier) {
                            var old = zoom.value, oldX = scroll.contentX, oldY = scroll.contentY, oldPaperX = paper.x;
                            var pageX = (oldX + wheel.x - oldPaperX) / paper.width, pageY = (oldY + wheel.y - paper.y) / paper.height;
                            zoom.value = Math.max(zoom.from, Math.min(zoom.to, old * Math.pow(1.0015, wheel.angleDelta.y)));
                            window.pan(paper.x + pageX * paper.width - wheel.x, paper.y + pageY * paper.height - wheel.y);
                        } else {
                            var pixel = wheel.pixelDelta, angle = wheel.angleDelta;
                            var dx = pixel.x !== 0 ? pixel.x : angle.x / 120 * 64, dy = pixel.y !== 0 ? pixel.y : angle.y / 120 * 64;
                            if (wheel.modifiers & Qt.ShiftModifier)
                                window.pan(scroll.contentX - (dx || dy), scroll.contentY);
                            else
                                window.pan(scroll.contentX - dx, scroll.contentY - dy);
                        }
                        wheel.accepted = true;
                    }
                }
                Canvas {
                    id: rulerTop

                    height: 22
                    visible: gridBtn.checked && !window.cleanPreview
                    width: parent.width - 22
                    x: 22

                    onPaint: window.paintRuler(true)
                    onWidthChanged: requestPaint()
                }
                Canvas {
                    id: rulerLeft

                    height: parent.height - 22
                    visible: gridBtn.checked && !window.cleanPreview
                    width: 22
                    y: 22

                    onHeightChanged: requestPaint()
                    onPaint: window.paintRuler(false)
                }
            }
            Connections {
                function onContentXChanged() {
                    rulerTop.requestPaint();
                }
                function onContentYChanged() {
                    rulerLeft.requestPaint();
                }

                target: scroll
            }
            Connections {
                function onValueChanged() {
                    rulerTop.requestPaint();
                    rulerLeft.requestPaint();
                    grid.requestPaint();
                }

                target: zoom
            }
        }
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 318
            color: "#ffffff"
            visible: !window.cleanPreview && (book.selection >= 0 || window.layoutTools || book.scope !== "page")

            ScrollView {
                id: inspectorScroll

                anchors.fill: parent
                anchors.margins: 16
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    spacing: 14
                    width: inspectorScroll.availableWidth

                    Label {
                        font.bold: true
                        font.pixelSize: 17
                        text: book.selection < 0 ? i18n.t("inspector.pageSettings") : (book.selected.type === "text" || book.selected.type === "code") ? i18n.t("inspector.writeText") : (book.selected.type === "illustration" || book.selected.type === "vector") ? i18n.t("inspector.adjustFigure") : i18n.t("inspector.adjustImage")
                    }
                    Label {
                        Layout.fillWidth: true
                        text: i18n.t("inspector.hint")
                        visible: book.selection < 0
                        wrapMode: Text.WordWrap
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        visible: book.selection < 0

                        Label {
                            font.bold: true
                            text: i18n.t("inspector.compose")
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("inspector.addFromTemplate")

                            onClicked: {
                                templateDialog.addingPage = true;
                                templateDialog.category = i18n.t("common.all");
                                templateDialog.open();
                            }
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("inspector.makeToc")

                            onClicked: tocDialog.open()
                        }
                        Label {
                            Layout.topMargin: 8
                            font.bold: true
                            text: i18n.t("inspector.runningHead")
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("inspector.headCenter")

                            onClicked: book.applyMasterPreset("center")
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("inspector.headRight")

                            onClicked: book.applyMasterPreset("outer")
                        }
                        Label {
                            Layout.fillWidth: true
                            color: "#586174"
                            font.pixelSize: 12
                            text: i18n.t("inspector.typographyTip")
                            wrapMode: Text.Wrap
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: book.scope !== "page"

                        Label {
                            color: "#586174"
                            font.pixelSize: 11
                            text: i18n.t("inspector.masterStart")
                        }
                        SpinBox {
                            from: 1
                            to: 500
                            value: book.masterStartPage

                            onValueModified: book.setMasterStartPage(value)
                        }
                        Label {
                            Layout.fillWidth: true
                            color: "#586174"
                            font.pixelSize: 11
                            text: i18n.t("inspector.placeholders")
                            wrapMode: Text.Wrap
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: book.selected.type === "code"

                        Label {
                            text: i18n.t("code.fileName")
                        }
                        EntryField {
                            Layout.fillWidth: true
                            text: book.selected.filename || ""

                            onEditingFinished: book.setField("filename", text)
                        }
                        ChoiceBox {
                            Layout.fillWidth: true
                            currentIndex: Math.max(0, model.indexOf(book.selected.language || "plain"))
                            model: ["plain", "javascript", "typescript", "python", "cpp", "rust", "json", "shell", "diff"]

                            onActivated: book.setField("language", currentText)
                        }
                        RowLayout {
                            CheckBox {
                                checked: book.selected.lineNumbers !== false
                                text: i18n.t("code.lineNumbers")

                                onClicked: book.setField("lineNumbers", checked)
                            }
                            CheckBox {
                                checked: book.selected.wrap !== false
                                text: i18n.t("code.wrap")

                                onClicked: book.setField("wrap", checked)
                            }
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("code.copy")

                            onClicked: book.copyCode()
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        visible: (book.selected.type === "text" || book.selected.type === "code")

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            visible: true

                            Label {
                                font.bold: true
                                text: i18n.t("common.text")
                            }
                            ScrollView {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 290

                                TextArea {
                                    id: body

                                    bottomPadding: 10
                                    color: "#302d3b"
                                    font.family: book.selected.type === "code" && book.fonts.indexOf(book.selected.fontFamily) < 0 ? book.defaultCodeFont : book.selected.fontFamily || book.defaultFont
                                    font.pixelSize: 15
                                    leftPadding: 10
                                    persistentSelection: true
                                    rightPadding: 10
                                    selectByMouse: true
                                    text: book.selected.text || ""
                                    topPadding: 10
                                    wrapMode: TextEdit.Wrap

                                    background: Rectangle {
                                        border.color: "#e8e2ec"
                                        color: "#faf8fc"
                                        radius: 8
                                    }

                                    onActiveFocusChanged: if (!activeFocus)
                                        book.endTextEdit()
                                    onInputMethodComposingChanged: if (!inputMethodComposing && activeFocus)
                                        book.updateText(text, true)
                                    onTextChanged: if (!window.historyRestoring && activeFocus && !inputMethodComposing && (book.selected.type === "text" || book.selected.type === "code"))
                                        book.updateText(text, true)
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                color: "#586174"
                                text: body.selectionEnd > body.selectionStart ? i18n.t("style.decorateSelection") : i18n.t("style.selectToDecorate")
                                wrapMode: Text.Wrap
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 4

                                Repeater {
                                    model: [
                                        {
                                            label: i18n.t("common.bold"),
                                            key: "bold"
                                        },
                                        {
                                            label: i18n.t("common.italic"),
                                            key: "italic"
                                        },
                                        {
                                            label: i18n.t("common.underline"),
                                            key: "underline"
                                        },
                                        {
                                            label: i18n.t("common.strikethrough"),
                                            key: "strikeOut"
                                        }
                                    ]

                                    delegate: ActionButton {
                                        required property var modelData

                                        enabled: body.selectionEnd > body.selectionStart
                                        focusPolicy: Qt.NoFocus
                                        text: modelData.label

                                        onClicked: book.formatRange(body.selectionStart, body.selectionEnd, modelData.key, !book.rangeStyle(body.selectionStart)[modelData.key])
                                    }
                                }
                                ActionButton {
                                    enabled: body.selectionEnd > body.selectionStart
                                    focusPolicy: Qt.NoFocus
                                    text: i18n.t("style.clear")

                                    onClicked: book.formatRange(body.selectionStart, body.selectionEnd, "clear", true)
                                }
                            }
                            RowLayout {
                                EntryField {
                                    id: highlightColor

                                    Layout.fillWidth: true
                                    selectByMouse: true
                                    text: "#fff2a8"
                                }
                                ActionButton {
                                    enabled: body.selectionEnd > body.selectionStart
                                    focusPolicy: Qt.NoFocus
                                    text: i18n.t("style.highlight")

                                    onClicked: {
                                        window.recentHi = window.pushRecent(window.recentHi, highlightColor.text);
                                        book.formatRange(body.selectionStart, body.selectionEnd, "highlight", highlightColor.text);
                                    }
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 4

                                Repeater {
                                    model: window.recentHi

                                    delegate: Rectangle {
                                        required property string modelData

                                        border.color: "#c8bfce"
                                        border.width: 1
                                        color: modelData
                                        height: 26
                                        radius: 4
                                        width: 26

                                        MouseArea {
                                            anchors.fill: parent

                                            onClicked: highlightColor.text = parent.modelData
                                        }
                                    }
                                }
                            }
                            RowLayout {
                                EntryField {
                                    id: selectionColor

                                    Layout.fillWidth: true
                                    selectByMouse: true
                                    text: "#c74832"
                                }
                                ActionButton {
                                    enabled: body.selectionEnd > body.selectionStart
                                    focusPolicy: Qt.NoFocus
                                    text: i18n.t("style.selectionColor")

                                    onClicked: {
                                        window.recentTx = window.pushRecent(window.recentTx, selectionColor.text);
                                        book.formatRange(body.selectionStart, body.selectionEnd, "color", selectionColor.text);
                                    }
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 4

                                Repeater {
                                    model: window.recentTx

                                    delegate: Rectangle {
                                        required property string modelData

                                        border.color: "#c8bfce"
                                        border.width: 1
                                        color: modelData
                                        height: 26
                                        radius: 4
                                        width: 26

                                        MouseArea {
                                            anchors.fill: parent

                                            onClicked: selectionColor.text = parent.modelData
                                        }
                                    }
                                }
                            }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: book.selected.type === "text" && book.selected.writingMode !== "vertical-rl"

                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("image.chooseFloat")

                            onClicked: {
                                window.floatingImage = true;
                                imageDialog.open();
                            }
                        }
                        RowLayout {
                            visible: !!book.selected.floatImage

                            ChoiceBox {
                                currentIndex: book.selected.floatSide === "left" ? 1 : 0
                                model: i18n.list("image.floatSides")

                                onActivated: book.setField("floatSide", currentIndex === 1 ? "left" : "right")
                            }
                            SpinBox {
                                from: 5
                                to: Math.max(5, (book.selected.width || 40) - 5)
                                value: book.selected.floatWidth || 30

                                onValueModified: book.setField("floatWidth", value)
                            }
                        }
                        ActionButton {
                            text: i18n.t("image.removeFloat")
                            visible: !!book.selected.floatImage

                            onClicked: book.removeFloat()
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        visible: book.selected.type === "image"

                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("image.replace")

                            onClicked: {
                                window.finishText();
                                replaceImageDialog.frameId = book.selected.id;
                                replaceImageDialog.scopeAtOpen = book.scope;
                                replaceImageDialog.pageAtOpen = book.page;
                                replaceImageDialog.revisionAtOpen = book.previewRevision;
                                replaceImageDialog.open();
                            }
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("image.generateReplace")
                            onClicked: {
                                generateImageDialog.replaceExisting = true;
                                generateImageDialog.feedback = "";
                                generateImageDialog.open();
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: i18n.t("image.replaceHint")
                            wrapMode: Text.WordWrap
                        }
                        Label {
                            text: i18n.t("image.fitLabel")
                        }
                        ChoiceBox {
                            Layout.fillWidth: true
                            currentIndex: book.selected.fit === "cover" ? 1 : 0
                            model: i18n.list("image.fitModes")

                            onActivated: book.setField("fit", currentIndex === 1 ? "cover" : "contain")
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: book.selected.type === "illustration"

                        Label {
                            font.bold: true
                            text: i18n.t("illustration.kindLabel")
                        }
                        ChoiceBox {
                            Layout.fillWidth: true
                            currentIndex: ["cat", "rabbit", "plant"].indexOf(book.selected.illustration)
                            model: i18n.list("illustration.kinds")

                            onActivated: book.setField("illustration", ["cat", "rabbit", "plant"][currentIndex])
                        }
                        RowLayout {
                            Label {
                                text: i18n.t("illustration.accent")
                            }
                            EntryField {
                                Layout.fillWidth: true
                                text: book.selected.color || "#65519c"

                                onEditingFinished: book.setField("color", text)
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            color: "#586174"
                            font.pixelSize: 11
                            text: i18n.t("illustration.hint")
                            wrapMode: Text.Wrap
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: book.selection >= 0

                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("frame.duplicate")

                            onClicked: book.duplicateFrame()
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("frame.delete")

                            onClicked: book.removeFrame()
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        color: "#a24632"
                        text: book.issues.join("\n")
                        visible: book.issues.length > 0
                        wrapMode: Text.Wrap
                    }
                    RowLayout {
                        Layout.fillWidth: true

                        ActionButton {
                            Layout.fillWidth: true
                            text: i18n.t("common.preflight")

                            onClicked: {
                                diagDialog.refresh();
                                diagDialog.open();
                            }
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            text: "？"

                            onClicked: helpDialog.open()
                        }
                    }
                }
            }
        }
    }
    Dialog {
        id: tocDialog

        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        title: i18n.t("toc.dialogTitle")

        onAccepted: book.generateToc()

        Label {
            text: i18n.t("toc.confirm")
            wrapMode: Text.Wrap
        }
    }
}
