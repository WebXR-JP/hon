import QtQuick
import QtQuick.Controls
Button {
    id: control
    property string iconName: ""
    readonly property color foreground: !control.enabled ? "#aaa4b2" : control.primary ? "#ffffff" : control.checked ? "#65508e" : "#514b5e"
    property bool primary: false
    property bool quiet: false
    hoverEnabled: true
    padding: 10
    leftPadding: 13; rightPadding: 13
    implicitHeight: 34
    implicitWidth: Math.max(36, contentItem.implicitWidth + leftPadding + rightPadding)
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
        radius: 7
        color: control.primary ? (control.down ? "#695095" : control.hovered ? "#8064ad" : "#75599f")
             : control.checked ? "#ece5f6" : control.down ? "#eae5ef" : control.hovered ? "#f1edf5" : control.quiet ? "transparent" : "#ffffff"
        border.width: control.primary || control.quiet ? 0 : 1
        border.color: control.activeFocus ? "#8b78bd" : "#e2dce8"
        opacity: control.enabled ? 1 : 0.55
    }
}
