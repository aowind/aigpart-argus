import QtQuick

// A line chart that follows a fixed number of live samples or a longer
// historical series. Everything is drawn on one canvas so a redraw costs the
// same whether the window shows one plot or a dozen.
Canvas {
    id: root

    property var values: []
    property var values2: []
    property var times: []
    property color color1: theme.accent
    property color color2: "#9aabbf"
    property real maxValue: 0
    property bool showAxis: true
    property bool fill: true
    property var valueFormatter: function(value) { return String(value) }
    property var labelFormatter: function(milliseconds) { return "" }
    property string emptyText: qsTr("Waiting for samples…")
    property int hoverIndex: -1
    property int selectedIndex: -1
    property real lineWidth: 1.8

    signal hovered(int index)
    signal clickedAt(int index)

    onValuesChanged: requestPaint()
    onValues2Changed: requestPaint()
    onTimesChanged: requestPaint()
    onColor1Changed: requestPaint()
    onColor2Changed: requestPaint()
    onMaxValueChanged: requestPaint()
    onShowAxisChanged: requestPaint()
    onFillChanged: requestPaint()
    onValueFormatterChanged: requestPaint()
    onLabelFormatterChanged: requestPaint()
    onHoverIndexChanged: requestPaint()
    onSelectedIndexChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    Connections {
        target: theme
        function onChanged() { root.requestPaint() }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onPositionChanged: function(mouse) {
            const left = root.showAxis ? 50 : 4
            const right = 10
            const count = root.values ? root.values.length : 0
            const width = root.width - left - right
            if (count < 1 || width <= 0) {
                root.hoverIndex = -1
                return
            }
            const index = Math.max(0, Math.min(count - 1,
                Math.round((mouse.x - left) / width * (count - 1))))
            if (index !== root.hoverIndex) {
                root.hoverIndex = index
                root.hovered(index)
            }
        }
        onExited: {
            root.hoverIndex = -1
            root.hovered(-1)
        }
        onClicked: function(mouse) {
            const left = root.showAxis ? 50 : 4
            const right = 10
            const count = root.values ? root.values.length : 0
            const width = root.width - left - right
            if (count < 1 || width <= 0)
                return
            const index = Math.max(0, Math.min(count - 1,
                Math.round((mouse.x - left) / width * (count - 1))))
            root.clickedAt(index)
        }
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)

        const left = showAxis ? 50 : 4
        const right = 10
        const top = 10
        const bottom = height - (showAxis ? 20 : 4)
        const plotWidth = width - left - right
        const plotHeight = bottom - top
        if (plotWidth <= 4 || plotHeight <= 4)
            return

        const series1 = values || []
        const series2 = values2 || []
        let high = maxValue
        if (high <= 0) {
            high = Math.max(1, Math.max(peak(series1), peak(series2)))
            high *= 1.08
        }

        ctx.font = "10px monospace"
        ctx.textBaseline = "middle"
        ctx.lineWidth = 1

        if (showAxis) {
            for (let line = 0; line < 4; ++line) {
                const ratio = line / 3
                const y = top + ratio * plotHeight
                ctx.beginPath()
                ctx.moveTo(left, y)
                ctx.lineTo(width - right, y)
                ctx.strokeStyle = Qt.rgba(1, 1, 1, 0.055)
                ctx.stroke()
                ctx.fillStyle = theme.palette.light_foreground
                ctx.textAlign = "right"
                ctx.fillText(valueFormatter(high * (1 - ratio)), left - 8, y)
            }
        }

        const count = Math.max(series1.length, series2.length)
        if (count === 0) {
            ctx.fillStyle = theme.palette.light_foreground
            ctx.textAlign = "center"
            ctx.fillText(emptyText, left + plotWidth / 2, top + plotHeight / 2)
            return
        }

        const step = count > 1 ? plotWidth / (count - 1) : 0
        const pointX = function(index) { return left + (count > 1 ? index * step : plotWidth / 2) }
        const pointY = function(value) {
            return bottom - Math.max(0, Math.min(1, (Number(value) || 0) / high)) * plotHeight
        }

        if (fill && series1.length > 1) {
            ctx.beginPath()
            ctx.moveTo(pointX(0), bottom)
            for (let i = 0; i < series1.length; ++i)
                ctx.lineTo(pointX(i), pointY(series1[i]))
            ctx.lineTo(pointX(series1.length - 1), bottom)
            ctx.closePath()
            const gradient = ctx.createLinearGradient(0, top, 0, bottom)
            gradient.addColorStop(0, Qt.rgba(color1.r, color1.g, color1.b, 0.22))
            gradient.addColorStop(1, Qt.rgba(color1.r, color1.g, color1.b, 0.01))
            ctx.fillStyle = gradient
            ctx.fill()
        }

        ctx.lineJoin = "round"
        ctx.lineCap = "round"
        ctx.lineWidth = lineWidth
        drawSeries(ctx, series1, pointX, pointY, color1)
        if (series2.length > 0) {
            ctx.lineWidth = lineWidth * 0.9
            drawSeries(ctx, series2, pointX, pointY, color2)
        }

        if (showAxis) {
            ctx.font = "10px monospace"
            ctx.fillStyle = theme.palette.light_foreground
            ctx.textBaseline = "alphabetic"
            const timesList = times || []
            if (timesList.length >= 2) {
                ctx.textAlign = "left"
                ctx.fillText(labelFormatter(timesList[0]), left, height - 4)
                ctx.textAlign = "center"
                ctx.fillText(labelFormatter(timesList[Math.floor(timesList.length / 2)]),
                             left + plotWidth / 2, height - 4)
                ctx.textAlign = "right"
                ctx.fillText(labelFormatter(timesList[timesList.length - 1]), width - right, height - 4)
            } else {
                ctx.textAlign = "left"
                ctx.fillText(qsTr("90s ago"), left, height - 4)
                ctx.textAlign = "center"
                ctx.fillText(qsTr("45s ago"), left + plotWidth / 2, height - 4)
                ctx.textAlign = "right"
                ctx.fillText(qsTr("now"), width - right, height - 4)
            }
        }

        if (selectedIndex >= 0 && selectedIndex < count) {
            const sx = pointX(selectedIndex)
            ctx.beginPath()
            ctx.moveTo(sx, top)
            ctx.lineTo(sx, bottom)
            ctx.strokeStyle = Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.65)
            ctx.lineWidth = 1
            ctx.stroke()
            if (selectedIndex < series2.length)
                dot(ctx, sx, pointY(series2[selectedIndex]), color2)
            if (selectedIndex < series1.length)
                dot(ctx, sx, pointY(series1[selectedIndex]), color1)
        }

        if (hoverIndex >= 0 && hoverIndex < count) {
            const x = pointX(hoverIndex)
            ctx.beginPath()
            ctx.moveTo(x, top)
            ctx.lineTo(x, bottom)
            ctx.strokeStyle = Qt.rgba(1, 1, 1, 0.18)
            ctx.lineWidth = 1
            ctx.stroke()
            if (hoverIndex < series2.length)
                dot(ctx, x, pointY(series2[hoverIndex]), color2)
            if (hoverIndex < series1.length)
                dot(ctx, x, pointY(series1[hoverIndex]), color1)
        }
    }

    function peak(series) {
        let high = 0
        for (let i = 0; i < series.length; ++i)
            high = Math.max(high, Number(series[i]) || 0)
        return high
    }

    function drawSeries(ctx, series, pointX, pointY, color) {
        if (series.length < 2)
            return
        ctx.beginPath()
        for (let i = 0; i < series.length; ++i) {
            const x = pointX(i)
            const y = pointY(series[i])
            if (i === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.strokeStyle = color
        ctx.stroke()
    }

    function dot(ctx, x, y, color) {
        ctx.beginPath()
        ctx.arc(x, y, 3, 0, Math.PI * 2)
        ctx.fillStyle = color
        ctx.fill()
    }
}
