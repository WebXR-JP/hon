import QtQuick
import QtQuick.Controls
TextField {
    id: control
    implicitHeight: 36
    leftPadding: 10; rightPadding: 10
    selectByMouse: true
    color: "#302d3b"
    selectionColor: "#bba7d6"
    selectedTextColor: "#302d3b"
    placeholderTextColor: "#aaa4b2"
    background: Rectangle {
        radius: 7; color: "#faf8fc"
        border.color: control.activeFocus ? "#8b78bd" : "#e8e2ec"
    }
}
