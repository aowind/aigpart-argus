import QtQuick

Canvas {
    id: root

    property var points: []
    property color lineColor: theme.accent
    property color areaColor: Qt.rgba(lineColor.r, lineColor.g, lineColor.b, 0.16)
    property real maxValue: 0
    property real lineWidth: 1.5

    onPointsChanged: requestPaint()
    onMaxValueChanged: requestPaint()
    onLineColorChanged: requestPaint()
    onAreaColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    Connections {
        target: theme
        function onChanged() { root.requestPaint() }
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        const values = points || []
        if (values.length < 2)
            return

        const top = 2
        const bottom = height - 2
        let high = maxValue
        if (high <= 0) {
            for (let i = 0; i < values.length; ++i)
                high = Math.max(high, Number(values[i]) || 0)
        }
        if (high <= 0)
            high = 1

        const step = width / (values.length - 1)
        ctx.beginPath()
        for (let i = 0; i < values.length; ++i) {
            const ratio = Math.max(0, Math.min(1, (Number(values[i]) || 0) / high))
            const x = i * step
            const y = bottom - ratio * (bottom - top)
            if (i === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.lineWidth = lineWidth
        ctx.strokeStyle = lineColor
        ctx.lineJoin = "round"
        ctx.lineCap = "round"
        ctx.stroke()

        if (areaColor.a > 0) {
            ctx.lineTo(width, bottom)
            ctx.lineTo(0, bottom)
            ctx.closePath()
            ctx.fillStyle = areaColor
            ctx.fill()
        }
    }
}
