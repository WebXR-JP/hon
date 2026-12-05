import QtQuick
import QtQuick.Controls

MenuItem {
    id: control
    property string iconName: ""
    readonly property color foreground: control.enabled ? "#302d3b" : "#aaa4b2"

    implicitHeight: 38
    leftPadding: 14
    rightPadding: 14
    contentItem: Item {
        implicitWidth: contents.implicitWidth
        implicitHeight: Math.max(18, label.implicitHeight)
        Row {
            id: contents
            anchors.verticalCenter: parent.verticalCenter
            spacing: control.iconName.length > 0 ? 7 : 0
            ActionIcon {
                width: 18; height: 18
                anchors.verticalCenter: parent.verticalCenter
                visible: control.iconName.length > 0
                name: control.iconName
                tint: control.foreground
            }
            Text {
                id: label
                text: control.text
                font: control.font
                color: control.foreground
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                renderType: Text.QtRendering
            }
        }
    }
    background: Rectangle {
        radius: 5
        color: control.enabled && (control.highlighted || control.down) ? "#ece5f6" : "transparent"
    }
}
