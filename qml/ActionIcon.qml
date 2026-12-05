import QtQuick

// Original vector geometry; no font glyph or platform icon theme dependency.
Canvas {
    id: icon
    property string name: ""
    property color tint: "#514b5e"
    implicitWidth: 18
    implicitHeight: 18
    onNameChanged: requestPaint()
    onTintChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var c = getContext("2d");
        c.reset();
        c.scale(width / 24, height / 24);
        c.strokeStyle = tint;
        c.lineWidth = 1.8;
        c.lineCap = "round";
        c.lineJoin = "round";
        function line(points) {
            c.beginPath(); c.moveTo(points[0], points[1]);
            for (var i = 2; i < points.length; i += 2) c.lineTo(points[i], points[i + 1]);
            c.stroke();
        }
        function box(x, y, w, h) { c.strokeRect(x, y, w, h); }
        switch (name) {
        case "save":
            line([4,3,17,3,21,7,21,21,3,21,3,3,4,3]);
            box(7,3,9,6); box(7,14,10,7); break;
        case "file":
            line([14,3,14,9,20,9,14,3,4,3,4,21,20,21,20,9]); break;
        case "open":
            line([3,18,3,6,9,6,11,8,20,8]);
            line([3,20,7,11,22,11,18,20,3,20]); break;
        case "export":
            line([4,14,4,21,20,21,20,14]);
            line([12,16,12,3]); line([7,8,12,3,17,8]); break;
        case "search":
            c.beginPath(); c.arc(10,10,6,0,Math.PI*2); c.stroke();
            line([15,15,21,21]); break;
        case "undo":
        case "redo":
            if (name === "redo") { c.translate(24,0); c.scale(-1,1); }
            line([8,4,3,9,8,14]);
            c.beginPath(); c.moveTo(3,9); c.lineTo(14,9); c.bezierCurveTo(23,9,23,20,14,20); c.stroke(); break;
        case "add": line([12,4,12,20]); line([4,12,20,12]); break;
        case "settings":
            line([5,3,5,21]); line([12,3,12,21]); line([19,3,19,21]);
            box(3,7,4,4); box(10,14,4,4); box(17,5,4,4); break;
        case "fit":
            line([3,9,3,3,9,3]); line([15,3,21,3,21,9]);
            line([21,15,21,21,15,21]); line([9,21,3,21,3,15]); break;
        }
    }
}
