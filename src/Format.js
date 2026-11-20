.pragma library

function invalid(value) {
    return value === undefined || value === null || isNaN(value) || value < 0
}

function bytes(value, digits) {
    if (invalid(value))
        return "—"
    var units = ["B", "KB", "MB", "GB", "TB", "PB"]
    var size = Number(value)
    var unit = 0
    while (size >= 1024 && unit < units.length - 1) {
        size /= 1024
        ++unit
    }
    if (digits === undefined)
        digits = size >= 100 ? 0 : size >= 10 ? 1 : 2
    return Number(size).toLocaleString(Qt.locale(), 'f', digits) + " " + units[unit]
}

function bytesShort(value) {
    if (invalid(value))
        return "—"
    var units = ["B", "K", "M", "G", "T"]
    var size = Number(value)
    var unit = 0
    while (size >= 1024 && unit < units.length - 1) {
        size /= 1024
        ++unit
    }
    return Number(size).toLocaleString(Qt.locale(), 'f', size >= 100 ? 0 : 1) + units[unit]
}

function rate(value, bits, digits) {
    if (invalid(value))
        return "—"
    if (bits) {
        var bps = Number(value) * 8
        var bunits = ["b/s", "Kb/s", "Mb/s", "Gb/s", "Tb/s"]
        var bunit = 0
        while (bps >= 1000 && bunit < bunits.length - 1) {
            bps /= 1000
            ++bunit
        }
        if (digits === undefined)
            digits = bps >= 100 ? 0 : 1
        return Number(bps).toLocaleString(Qt.locale(), 'f', digits) + " " + bunits[bunit]
    }
    return bytes(value, digits) + "/s"
}

function percent(value, digits) {
    if (invalid(value))
        return "—"
    return Number(value).toLocaleString(Qt.locale(), 'f', digits === undefined ? 1 : digits) + "%"
}

function number(value, digits) {
    if (invalid(value))
        return "—"
    return Number(value).toLocaleString(Qt.locale(), 'f', digits === undefined ? 1 : digits)
}

function duration(seconds) {
    if (invalid(seconds))
        return "—"
    var total = Math.floor(seconds)
    var days = Math.floor(total / 86400)
    var hours = Math.floor((total % 86400) / 3600)
    var minutes = Math.floor((total % 3600) / 60)
    if (days > 0)
        return days + "d " + hours + "h"
    if (hours > 0)
        return hours + "h " + minutes + "m"
    if (minutes > 0)
        return minutes + "m " + (total % 60) + "s"
    return total + "s"
}

function clock(milliseconds) {
    if (!milliseconds)
        return "—"
    return new Date(milliseconds).toLocaleTimeString(Qt.locale(), "HH:mm")
}

function dateTime(milliseconds) {
    if (!milliseconds)
        return "—"
    return new Date(milliseconds).toLocaleString(Qt.locale(), "MM-dd HH:mm:ss")
}

function shortDate(milliseconds) {
    if (!milliseconds)
        return ""
    return new Date(milliseconds).toLocaleDateString(Qt.locale(), "MM-dd")
}

function combine(first, second) {
    var length = Math.max(first ? first.length : 0, second ? second.length : 0)
    var result = []
    for (var i = 0; i < length; ++i)
        result.push((first && first.length > i ? Number(first[i]) : 0)
                    + (second && second.length > i ? Number(second[i]) : 0))
    return result
}

function sum(values) {
    var total = 0
    for (var i = 0; values && i < values.length; ++i)
        total += Number(values[i]) || 0
    return total
}

function maxOf(values) {
    var maximum = 0
    for (var i = 0; values && i < values.length; ++i)
        maximum = Math.max(maximum, Number(values[i]) || 0)
    return maximum
}

function stateName(code) {
    switch (code) {
    case "R": return qsTr("Running")
    case "S": return qsTr("Sleeping")
    case "D": return qsTr("Disk wait")
    case "Z": return qsTr("Zombie")
    case "T":
    case "t": return qsTr("Suspended")
    case "I": return qsTr("Idle")
    case "X": return qsTr("Dead")
    default: return code || "—"
    }
}

function socketState(state) {
    switch (state) {
    case "LISTEN": return qsTr("Listening")
    case "ESTAB": return qsTr("Connected")
    case "UNCONN": return qsTr("Unconnected")
    case "TIME-WAIT": return qsTr("Time wait")
    case "CLOSE-WAIT": return qsTr("Close wait")
    case "SYN-SENT": return qsTr("Syn sent")
    case "SYN-RECV": return qsTr("Syn received")
    case "FIN-WAIT-1":
    case "FIN-WAIT-2": return qsTr("Fin wait")
    case "LAST-ACK": return qsTr("Last ack")
    case "CLOSING": return qsTr("Closing")
    default: return state || "—"
    }
}

function niceName(nice) {
    switch (nice) {
    case -20: return qsTr("Realtime")
    case -10: return qsTr("High")
    case -5: return qsTr("Above normal")
    case 0: return qsTr("Normal")
    case 5: return qsTr("Below normal")
    case 10: return qsTr("Low")
    case 19: return qsTr("Idle")
    default: return qsTr("Nice %1").arg(nice)
    }
}

function serviceState(state) {
    switch (state) {
    case "active": return qsTr("active")
    case "inactive": return qsTr("inactive")
    case "failed": return qsTr("failed")
    case "activating": return qsTr("activating")
    case "deactivating": return qsTr("deactivating")
    default: return state || "—"
    }
}

function unitFileState(state) {
    switch (state) {
    case "enabled": return qsTr("enabled")
    case "disabled": return qsTr("disabled")
    case "static": return qsTr("static")
    default: return state || "—"
    }
}

function categoryName(category) {
    switch (category) {
    case 0: return qsTr("Applications")
    case 1: return qsTr("Background processes")
    case 2: return qsTr("System processes")
    default: return ""
    }
}

function categoryColor(category) {
    switch (category) {
    case 0: return "#4cc2ff"
    case 1: return "#f28cb8"
    default: return "#9aabbf"
    }
}
