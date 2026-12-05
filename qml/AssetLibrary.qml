import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: library

    property var categories: [i18n.t("common.all"), "説明", "基本図形", "矢印", "吹き出し", "UI", "デバイス", "Web", "プログラミング", "3D", "XR", "技術ロゴ", "教材記号", "図解", "ユーザー素材"]
    required property Item dragLayer
    required property var editor

    signal importRequested(string category)

    function entries() {
        var all = [], query = search.text.toLowerCase();
        var groups = [editor.assetCatalog, editor.blockCatalog, editor.assets];
        for (var group = 0; group < groups.length; group++) {
            for (var i = 0; i < groups[group].length; i++) {
                var item = groups[group][i];
                var category = item.category || "ユーザー素材";
                var title = item.title || item.name || item.id;
                var haystack = (title + " " + item.id + " " + item.description + " " + (item.tags || []).join(" ")).toLowerCase();
                if ((filter.currentText === i18n.t("common.all") || filter.currentText === category) && (!query || haystack.indexOf(query) >= 0)) {
                    var entry = Object.assign({}, item);
                    entry.title = title;
                    if (group === 1)
                        entry.kind = "block";
                    all.push(entry);
                }
            }
        }
        return all;
    }

    spacing: 8

    ChoiceBox {
        id: filter

        Layout.fillWidth: true
        model: library.categories
    }
    EntryField {
        id: search

        Layout.fillWidth: true
        placeholderText: i18n.t("assets.searchPlaceholder")
    }
    RowLayout {
        ActionButton {
            Layout.fillWidth: true
            text: i18n.t("assets.import")

            onClicked: library.importRequested(filter.currentText === i18n.t("common.all") ? "ユーザー素材" : filter.currentText)
        }
        ActionButton {
            text: i18n.t("assets.paste")

            onClicked: library.editor.pasteImage()
        }
    }
    Label {
        Layout.fillWidth: true
        color: "#45536b"
        font.pixelSize: 10
        text: filter.currentText === "技術ロゴ" ? i18n.t("assets.logoHint") : i18n.t("assets.placeHint")
        wrapMode: Text.Wrap
    }
    GridView {
        id: grid

        Layout.fillHeight: true
        Layout.fillWidth: true
        cellHeight: 112
        cellWidth: width / 2
        clip: true
        model: library.entries()

        ScrollBar.vertical: ScrollBar {
        }
        delegate: Item {
            required property var modelData

            height: grid.cellHeight
            width: grid.cellWidth

            Item {
                id: tile

                property string assetId: modelData.kind === "vector" || modelData.kind === "image" ? modelData.id : ""
                property string assetSource: modelData.kind === "user" ? modelData.source : ""
                property string blockId: modelData.kind === "block" ? modelData.id : ""
                property string illustration: modelData.kind === "illustration" ? modelData.id : ""

                Drag.active: tileMouse.drag.active
                Drag.hotSpot.x: width / 2
                Drag.hotSpot.y: 36
                Drag.keys: ["hon-asset", "hon-block", "hon-vector"]
                Drag.source: tile
                height: 106
                width: grid.cellWidth - 6
                z: tileMouse.drag.active ? 100 : 0

                states: State {
                    when: tileMouse.drag.active

                    ParentChange {
                        parent: library.dragLayer
                        target: tile
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    border.color: "#e1e6ef"
                    color: tileMouse.containsMouse ? "#edf3ff" : "#ffffff"
                }
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    fillMode: Image.PreserveAspectFit
                    height: 62
                    source: modelData.kind === "user" || modelData.kind === "image" ? modelData.url : modelData.kind === "vector" ? "image://book/asset/" + modelData.id : modelData.kind === "block" ? "image://book/block/" + modelData.id : modelData.kind === "illustration" ? "image://book/illustration/" + modelData.id : ""
                    sourceSize: Qt.size(180, 120)
                    visible: modelData.kind !== "external"
                    width: parent.width - 16
                    y: 8
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    color: "#2457bf"
                    font.bold: true
                    font.pixelSize: 12
                    height: 62
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.title
                    verticalAlignment: Text.AlignVCenter
                    visible: modelData.kind === "external"
                    width: parent.width - 12
                    wrapMode: Text.Wrap
                    y: 10
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    color: "#45536b"
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                    maximumLineCount: 2
                    text: modelData.kind === "external" ? i18n.t("assets.openSource") : modelData.title
                    width: parent.width - 8
                    wrapMode: Text.Wrap
                    y: 74
                }
                MouseArea {
                    id: tileMouse

                    anchors.fill: parent
                    cursorShape: modelData.kind === "external" ? Qt.PointingHandCursor : Qt.OpenHandCursor
                    drag.target: modelData.kind === "external" ? null : tile
                    hoverEnabled: true

                    onCanceled: {
                        tile.x = 0;
                        tile.y = 0;
                    }
                    onClicked: {
                        var y = library.editor.scope === "footer" ? 279 : library.editor.scope === "header" ? 10 : 60;
                        if (modelData.kind === "external")
                            Qt.openUrlExternally(modelData.url);
                        else if (tile.blockId)
                            library.editor.addBlock(tile.blockId, 22, y);
                        else if (tile.assetId)
                            library.editor.addCatalogAsset(tile.assetId, 22, y);
                        else if (tile.illustration)
                            library.editor.addIllustration(tile.illustration, 22, y);
                        else if (tile.assetSource)
                            library.editor.placeAsset(tile.assetSource, 22, y);
                    }
                    onReleased: {
                        tile.Drag.drop();
                        tile.x = 0;
                        tile.y = 0;
                    }
                }
            }
        }
    }
    Label {
        color: "#45536b"
        font.pixelSize: 11
        text: i18n.t("assets.noMatch")
        visible: grid.count === 0
    }
    DropArea {
        Layout.fillWidth: true
        implicitHeight: 28

        onDropped: function (drop) {
            if (drop.hasUrls) {
                library.editor.importAssets(drop.urls, filter.currentText === i18n.t("common.all") ? "ユーザー素材" : filter.currentText);
                drop.acceptProposedAction();
            }
        }

        Label {
            anchors.centerIn: parent
            color: "#65758b"
            font.pixelSize: 10
            text: i18n.t("assets.dropHere")
        }
    }
}
