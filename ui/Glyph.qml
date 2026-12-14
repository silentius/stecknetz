import QtQuick

Canvas {
    id: icon

    required property string kind
    property color ink: "#1d3140"
    implicitWidth: 24
    implicitHeight: 24

    onInkChanged: requestPaint()
    onKindChanged: requestPaint()

    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width / 24, height / 24)
        c.strokeStyle = ink
        c.fillStyle = ink
        c.lineWidth = 1.65
        c.lineCap = "round"
        c.lineJoin = "round"
        c.beginPath()
        switch (kind) {
        case "plug":
            c.moveTo(9, 3)
            c.lineTo(9, 8)
            c.moveTo(15, 3)
            c.lineTo(15, 8)
            c.moveTo(6, 8)
            c.lineTo(18, 8)
            c.lineTo(18, 11)
            c.arc(12, 11, 6, 0, Math.PI)
            c.closePath()
            c.moveTo(12, 17)
            c.lineTo(12, 21)
            break
        case "adapter":
            c.roundedRect(5, 2.5, 14, 19, 3, 3)
            c.moveTo(16.2, 10.5)
            c.arc(12, 10.5, 4.2, 0, Math.PI * 2)
            c.moveTo(10.4, 10.5)
            c.lineTo(10.6, 10.5)
            c.moveTo(13.4, 10.5)
            c.lineTo(13.6, 10.5)
            c.moveTo(11, 18)
            c.lineTo(13, 18)
            break
        case "computer":
            c.roundedRect(2.5, 4.5, 19, 12, 2, 2)
            c.moveTo(12, 16.5)
            c.lineTo(12, 20)
            c.moveTo(8, 20)
            c.lineTo(16, 20)
            break
        case "search":
            c.arc(10.5, 10.5, 5.5, 0, Math.PI * 2)
            c.moveTo(14.5, 14.5)
            c.lineTo(19, 19)
            break
        case "chevron":
            c.moveTo(7, 10)
            c.lineTo(12, 15)
            c.lineTo(17, 10)
            break
        case "network":
            c.roundedRect(9, 3, 6, 5, 1, 1)
            c.roundedRect(3, 16, 6, 5, 1, 1)
            c.roundedRect(15, 16, 6, 5, 1, 1)
            c.moveTo(12, 8)
            c.lineTo(12, 12)
            c.moveTo(6, 16)
            c.lineTo(6, 12)
            c.lineTo(18, 12)
            c.lineTo(18, 16)
            break
        case "lock":
            c.roundedRect(5, 10, 14, 11, 2, 2)
            c.moveTo(8, 10)
            c.lineTo(8, 7)
            c.arc(12, 7, 4, Math.PI, 2 * Math.PI)
            c.lineTo(16, 10)
            c.moveTo(12, 14)
            c.lineTo(12, 17)
            break
        }
        c.stroke()
    }
}
