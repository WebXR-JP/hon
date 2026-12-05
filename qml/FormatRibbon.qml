import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Rectangle {
    id: ribbon

    required property var editor
    property bool hasFrame: editor.selection >= 0
    property bool hasText: hasFrame && (selected.type === "text" || selected.type === "code")
    property var selected: editor.selected
    property int selectionEnd: 0
    property int selectionStart: 0
    property var textStyle: hasText && selectionEnd > selectionStart ? editor.rangeStyle(selectionStart, selectionEnd) : selected

    signal beforeChange
    signal textStyleRequested(string key, var value)

    function chooseColor(key, initial) {
        colors.field = key;
        colors.frameId = selected.id || "";
        colors.selectedColor = initial || "#142239";
        colors.open();
    }
    function field(key, value) {
        beforeChange();
        editor.setField(key, value);
    }

    color: "#f6f8fc"
    implicitHeight: 120

    ColorDialog {
        id: colors

        property string field
        property string frameId

        options: ColorDialog.ShowAlphaChannel
        title: field === "color" ? i18n.t("format.textColorTitle") : field === "background" ? i18n.t("format.fillTitle") : i18n.t("format.borderColorTitle")

        onAccepted: {
            if (ribbon.selected.id !== frameId)
                return;
            if (field === "color" && ribbon.hasText)
                ribbon.textStyleRequested(field, selectedColor.toString());
            else
                ribbon.field(field, selectedColor.toString());
        }
    }
    Flickable {
        anchors.fill: parent
        anchors.margins: 12
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        contentHeight: height
        contentWidth: groups.implicitWidth
        flickableDirection: Flickable.HorizontalFlick

        ScrollBar.horizontal: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        RowLayout {
            id: groups

            spacing: 18

            ColumnLayout {
                enabled: ribbon.hasFrame
                spacing: 6

                RowLayout {
                    ChoiceBox {
                        Layout.preferredWidth: 224
                        ToolTip.text: i18n.t("format.fontsTip")
                        ToolTip.visible: hovered
                        currentIndex: model.indexOf(ribbon.selected.fontFamily || ribbon.editor.defaultFont)
                        displayText: currentIndex >= 0 ? currentText : i18n.t("format.fontFallback", ribbon.selected.fontFamily || ribbon.editor.defaultFont)
                        enabled: ribbon.hasText
                        implicitHeight: 32
                        model: ribbon.editor.fonts

                        onActivated: ribbon.field("fontFamily", currentText)
                    }
                    EntryField {
                        Layout.preferredWidth: 62
                        ToolTip.text: i18n.t("format.fontSizeTip")
                        ToolTip.visible: hovered
                        enabled: ribbon.hasText
                        implicitHeight: 32
                        text: ribbon.selected.fontSize || 11

                        validator: DoubleValidator {
                            bottom: 4
                            locale: "C"
                            top: 144
                        }

                        onEditingFinished: ribbon.field("fontSize", Number(text))
                    }
                    Label {
                        color: "#45536b"
                        text: "pt"
                    }
                    ActionButton {
                        enabled: ribbon.selected.type !== "image"
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 32
                        text: ribbon.hasText ? i18n.t("format.textColor") : i18n.t("format.figureColor")

                        onClicked: ribbon.chooseColor("color", ribbon.textStyle.color || ribbon.selected.color)
                    }
                }
                RowLayout {
                    enabled: ribbon.hasText
                    spacing: 4

                    Repeater {
                        model: [
                            {
                                key: "bold",
                                label: "B",
                                tip: i18n.t("common.bold")
                            },
                            {
                                key: "italic",
                                label: "I",
                                tip: i18n.t("common.italic")
                            },
                            {
                                key: "underline",
                                label: "U",
                                tip: i18n.t("common.underline")
                            },
                            {
                                key: "strikeOut",
                                label: "S",
                                tip: i18n.t("common.strikethrough")
                            }
                        ]

                        delegate: ActionButton {
                            required property var modelData

                            ToolTip.text: modelData.tip
                            ToolTip.visible: hovered
                            checkable: true
                            checked: ribbon.textStyle[modelData.key] === true
                            focusPolicy: Qt.NoFocus
                            font.bold: modelData.key === "bold"
                            font.italic: modelData.key === "italic"
                            font.strikeout: modelData.key === "strikeOut"
                            font.underline: modelData.key === "underline"
                            implicitHeight: 32
                            implicitWidth: 34
                            text: modelData.label

                            onClicked: ribbon.textStyleRequested(modelData.key, checked)
                        }
                    }
                    ChoiceBox {
                        Layout.preferredWidth: 114
                        implicitHeight: 32
                        model: i18n.list("format.presets")

                        onActivated: {
                            if (currentIndex > 0) {
                                ribbon.beforeChange();
                                ribbon.editor.applyPreset(["", "heading", "body", "caption", "memo"][currentIndex]);
                            }
                            currentIndex = 0;
                        }
                    }
                    ActionButton {
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 32
                        text: i18n.t("format.shrinkToFit")

                        onClicked: {
                            ribbon.beforeChange();
                            ribbon.editor.fitText();
                        }
                    }
                }
                Label {
                    color: "#45536b"
                    font.pixelSize: 10
                    text: ribbon.selectionEnd > ribbon.selectionStart ? i18n.t("format.groupTextSelection") : i18n.t("format.groupText")
                }
            }
            Rectangle {
                Layout.preferredHeight: 90
                Layout.preferredWidth: 1
                color: "#d9e0ed"
            }
            ColumnLayout {
                enabled: ribbon.hasText
                spacing: 6

                RowLayout {
                    ChoiceBox {
                        Layout.preferredWidth: 134
                        currentIndex: Math.max(0, ["left", "center", "right", "justify"].indexOf(ribbon.selected.align))
                        implicitHeight: 32
                        model: ribbon.selected.writingMode === "vertical-rl" ? i18n.list("format.alignVertical") : i18n.list("format.alignHorizontal")

                        onActivated: ribbon.field("align", ["left", "center", "right", "justify"][currentIndex])
                    }
                    ChoiceBox {
                        Layout.preferredWidth: 136
                        currentIndex: ribbon.selected.writingMode === "vertical-rl" ? 1 : 0
                        enabled: ribbon.selected.type !== "code"
                        implicitHeight: 32
                        model: i18n.list("format.writingModes")

                        onActivated: ribbon.field("writingMode", currentIndex === 1 ? "vertical-rl" : "horizontal-tb")
                    }
                }
                RowLayout {
                    Label {
                        font.pixelSize: 11
                        text: i18n.t("format.lineHeight")
                    }
                    EntryField {
                        Layout.preferredWidth: 60
                        implicitHeight: 32
                        text: ribbon.selected.lineHeight || 1.75

                        validator: DoubleValidator {
                            bottom: 1
                            locale: "C"
                            top: 3
                        }

                        onEditingFinished: ribbon.field("lineHeight", Number(text))
                    }
                    Label {
                        font.pixelSize: 11
                        text: i18n.t("format.padding")
                    }
                    EntryField {
                        Layout.preferredWidth: 60
                        implicitHeight: 32
                        text: ribbon.selected.padding || 0

                        validator: DoubleValidator {
                            bottom: 0
                            locale: "C"
                            top: 30
                        }

                        onEditingFinished: ribbon.field("padding", Number(text))
                    }
                    Label {
                        font.pixelSize: 11
                        text: "mm"
                    }
                }
                Label {
                    color: "#45536b"
                    font.pixelSize: 10
                    text: i18n.t("format.groupParagraph")
                }
            }
            Rectangle {
                Layout.preferredHeight: 90
                Layout.preferredWidth: 1
                color: "#d9e0ed"
            }
            ColumnLayout {
                enabled: ribbon.hasFrame
                spacing: 6

                RowLayout {
                    spacing: 5

                    Repeater {
                        model: [
                            {
                                key: "x",
                                label: "X"
                            },
                            {
                                key: "y",
                                label: "Y"
                            },
                            {
                                key: "width",
                                label: i18n.t("format.width")
                            },
                            {
                                key: "height",
                                label: i18n.t("format.height")
                            }
                        ]

                        delegate: RowLayout {
                            required property var modelData

                            spacing: 3

                            Label {
                                font.pixelSize: 11
                                text: modelData.label
                            }
                            EntryField {
                                Layout.preferredWidth: 51
                                ToolTip.text: modelData.label + " (mm)"
                                ToolTip.visible: hovered
                                implicitHeight: 32
                                text: ribbon.selected[modelData.key] === undefined ? "" : Number(ribbon.selected[modelData.key]).toFixed(1)

                                validator: DoubleValidator {
                                    bottom: 0
                                    locale: "C"
                                    top: 297
                                }

                                onEditingFinished: ribbon.field(modelData.key, Number(text))
                            }
                        }
                    }
                }
                RowLayout {
                    spacing: 4

                    ActionButton {
                        implicitHeight: 32
                        text: i18n.t("format.fill")

                        onClicked: ribbon.chooseColor("background", ribbon.selected.background || "#ffffff")
                    }
                    ActionButton {
                        ToolTip.text: i18n.t("format.transparentTip")
                        ToolTip.visible: hovered
                        implicitHeight: 32
                        text: i18n.t("format.transparent")

                        onClicked: ribbon.field("background", "transparent")
                    }
                    ActionButton {
                        implicitHeight: 32
                        text: i18n.t("format.border")

                        onClicked: ribbon.chooseColor("borderColor", ribbon.selected.borderColor || "#142239")
                    }
                    ChoiceBox {
                        Layout.preferredWidth: 90
                        currentIndex: Math.max(0, [0, 0.2, 0.5, 1, 2].indexOf(ribbon.selected.borderWidth || 0))
                        implicitHeight: 32
                        model: i18n.list("format.borderWidths")

                        onActivated: ribbon.field("borderWidth", [0, 0.2, 0.5, 1, 2][currentIndex])
                    }
                    ChoiceBox {
                        Layout.preferredWidth: 96
                        currentIndex: Math.max(0, [0, 1, 2, 3, 5, 50].indexOf(ribbon.selected.borderRadius || 0))
                        implicitHeight: 32
                        model: i18n.list("format.cornerRadii")
                        onActivated: ribbon.field("borderRadius", [0, 1, 2, 3, 5, 50][currentIndex])
                    }
                    ActionButton {
                        implicitHeight: 32
                        text: i18n.t("format.arrange")

                        onClicked: placement.open()

                        Menu {
                            id: placement

                            MenuItem {
                                text: i18n.t("format.fitBodyWidth")

                                onTriggered: {
                                    ribbon.beforeChange();
                                    ribbon.editor.layoutSelected("full");
                                }
                            }
                            MenuItem {
                                text: i18n.t("format.fitLeftColumn")

                                onTriggered: {
                                    ribbon.beforeChange();
                                    ribbon.editor.layoutSelected("left");
                                }
                            }
                            MenuItem {
                                text: i18n.t("format.fitRightColumn")

                                onTriggered: {
                                    ribbon.beforeChange();
                                    ribbon.editor.layoutSelected("right");
                                }
                            }
                            MenuSeparator {
                            }
                            MenuItem {
                                text: i18n.t("format.alignLeft")

                                onTriggered: ribbon.editor.alignSelected("left")
                            }
                            MenuItem {
                                text: i18n.t("format.alignCenterH")

                                onTriggered: ribbon.editor.alignSelected("hcenter")
                            }
                            MenuItem {
                                text: i18n.t("format.alignRight")

                                onTriggered: ribbon.editor.alignSelected("right")
                            }
                            MenuSeparator {
                            }
                            MenuItem {
                                text: i18n.t("format.alignTop")

                                onTriggered: ribbon.editor.alignSelected("top")
                            }
                            MenuItem {
                                text: i18n.t("format.alignCenterV")

                                onTriggered: ribbon.editor.alignSelected("vcenter")
                            }
                            MenuItem {
                                text: i18n.t("format.alignBottom")

                                onTriggered: ribbon.editor.alignSelected("bottom")
                            }
                            MenuSeparator {
                            }
                            MenuItem {
                                text: i18n.t("format.bringFront")

                                onTriggered: ribbon.editor.moveLayer(true)
                            }
                            MenuItem {
                                text: i18n.t("format.sendBack")

                                onTriggered: ribbon.editor.moveLayer(false)
                            }
                        }
                    }
                }
                Label {
                    color: "#45536b"
                    font.pixelSize: 10
                    text: i18n.t("format.groupArrange")
                }
            }
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        color: "#d9e0ed"
        height: 1
        width: parent.width
    }
}
