import QtQuick
import QtQuick.Controls
ComboBox {
    id: control
    implicitHeight: 36
    leftPadding: 10; rightPadding: 30
    contentItem: Text {
        text: control.displayText; font: control.font; color: "#514b5e"
        verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
    }
    indicator: Text {
        text: "⌄"; font.pixelSize: 19; color: "#817b8f"
        x: control.width - width - 12; anchors.verticalCenter: parent.verticalCenter
    }
    background: Rectangle {
        color: "#faf8fc"; radius: 7
        border.color: control.activeFocus ? "#8b78bd" : "#e8e2ec"
    }
}
