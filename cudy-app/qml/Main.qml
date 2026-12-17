import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    property var routerModel: router
    readonly property string routerTitle: {
        const model = window.routerModel.routerModel;
        const firmware = window.routerModel.firmwareVersion;
        if (!model && !firmware) return "Cudy Router";
        const brandedModel = model && !model.toLowerCase().startsWith("cudy") ? "Cudy " + model : model;
        return (brandedModel || "Cudy Router") + (firmware ? " · FW " + firmware : "");
    }
    width: 430
    height: 300
    minimumWidth: 340
    minimumHeight: 250
    visible: true
    title: "LTE Signal"
    color: palette.window

    Component.onCompleted: {
        const savedSize = window.routerModel.windowSize();
        width = savedSize.width;
        height = savedSize.height;
    }
    onWidthChanged: window.routerModel.saveWindowSize(width, height)
    onHeightChanged: window.routerModel.saveWindowSize(width, height)

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            Label { text: window.routerTitle; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
            ToolButton { text: window.routerModel.paused ? "▶" : "Ⅱ"; onClicked: window.routerModel.paused = !window.routerModel.paused; ToolTip.text: window.routerModel.paused ? "Resume polling" : "Pause polling"; ToolTip.visible: hovered }
            ToolButton { text: "↻"; enabled: !window.routerModel.busy; onClicked: window.routerModel.refresh(); ToolTip.text: "Refresh now"; ToolTip.visible: hovered }
            ToolButton { text: "⚙"; onClicked: settings.open(); ToolTip.text: "Settings"; ToolTip.visible: hovered }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 18
            Row {
                spacing: 3
                Repeater {
                    model: 4
                    Rectangle {
                        required property int index
                        width: 7
                        height: 12 + index * 6
                        anchors.bottom: parent.bottom
                        color: window.palette.text
                        opacity: index < window.routerModel.bars ? 1 : 0.2
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: (window.routerModel.operatorName || "—") + " · " + (window.routerModel.network || "—")
                              + (window.routerModel.frequency ? " · " + window.routerModel.frequency : (window.routerModel.band ? " " + window.routerModel.band : ""))
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                Label {
                    text: window.routerModel.quality + " signal" + (window.routerModel.ip ? " · " + window.routerModel.ip : "")
                    opacity: 0.75
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.9)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            ColumnLayout {
                Layout.preferredWidth: 105
                Layout.maximumWidth: 130
                Layout.alignment: Qt.AlignVCenter
                Label {
                    text: "RSRP"
                    color: window.routerModel.rsrpColor
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.9)
                }
                Label {
                    text: window.routerModel.rsrp !== undefined && window.routerModel.rsrp !== null
                          ? window.routerModel.rsrp + " dBm" : "N/A"
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 1.6)
                }
                Label {
                    text: "SINR"
                    color: window.routerModel.sinrColor
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.9)
                }
                Label {
                    text: window.routerModel.sinr !== undefined && window.routerModel.sinr !== null
                          ? window.routerModel.sinr + " dB" : "N/A"
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 1.6)
                }
            }

            Canvas {
                id: signalHistory
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 180
                Layout.minimumHeight: 125

                function scaledRange(key, fallbackMin, fallbackMax, minimumSpan) {
                    let lo = Infinity;
                    let hi = -Infinity;
                    const samples = window.routerModel.history;
                    for (let i = 0; i < samples.length; ++i) {
                        const value = samples[i][key];
                        if (value === null || value === undefined || !isFinite(value)) continue;
                        lo = Math.min(lo, Number(value));
                        hi = Math.max(hi, Number(value));
                    }
                    if (!isFinite(lo) || !isFinite(hi)) return { min: fallbackMin, max: fallbackMax };
                    let span = Math.max(hi - lo, minimumSpan);
                    const center = (hi + lo) / 2;
                    span *= 1.2;
                    return { min: center - span / 2, max: center + span / 2 };
                }

                function drawSeries(ctx, samples, key, color, range, left, top, plotWidth, plotHeight, startTime, endTime, fillOnly) {
                    let segment = [];
                    function drawSegment(points) {
                        if (points.length === 0) return;
                        const coordinates = [];
                        for (let j = 0; j < points.length; ++j) {
                            const point = points[j];
                            const x = left + Math.max(0, Math.min(1, (point.time - startTime) / (endTime - startTime))) * plotWidth;
                            const y = top + (1 - (Number(point[key]) - range.min) / (range.max - range.min)) * plotHeight;
                            coordinates.push({ x: x, y: y });
                        }

                        if (fillOnly) {
                            ctx.beginPath();
                            ctx.moveTo(coordinates[0].x, top + plotHeight);
                            for (let j = 0; j < coordinates.length; ++j)
                                ctx.lineTo(coordinates[j].x, coordinates[j].y);
                            ctx.lineTo(coordinates[coordinates.length - 1].x, top + plotHeight);
                            ctx.closePath();
                            ctx.fillStyle = color;
                            ctx.globalAlpha = 0.16;
                            ctx.fill();
                        } else {
                            ctx.beginPath();
                            ctx.moveTo(coordinates[0].x, coordinates[0].y);
                            for (let j = 1; j < coordinates.length; ++j)
                                ctx.lineTo(coordinates[j].x, coordinates[j].y);
                            ctx.strokeStyle = color;
                            ctx.lineWidth = 1.5;
                            ctx.globalAlpha = 1;
                            ctx.stroke();
                        }
                    }

                    for (let i = 0; i < samples.length; ++i) {
                        const point = samples[i];
                        const value = point[key];
                        if (value === null || value === undefined || !isFinite(value)) {
                            drawSegment(segment);
                            segment = [];
                            continue;
                        }
                        segment.push(point);
                    }
                    drawSegment(segment);
                }

                onPaint: {
                    const ctx = getContext("2d");
                    ctx.clearRect(0, 0, width, height);

                    const left = 38;
                    const right = width - 38;
                    const top = 20;
                    const bottom = height - 23;
                    const plotWidth = right - left;
                    const plotHeight = bottom - top;
                    if (plotWidth <= 0 || plotHeight <= 0) return;

                    const samples = window.routerModel.history;
                    const now = samples.length ? samples[samples.length - 1].time : Date.now();
                    const endTime = now;
                    const startTime = endTime - 10 * 60 * 1000;
                    const rsrpRange = scaledRange("rsrp", -120, -60, 12);
                    const sinrRange = scaledRange("sinr", -10, 30, 8);

                    drawSeries(ctx, samples, "rsrp", window.routerModel.rsrpColor, rsrpRange,
                               left, top, plotWidth, plotHeight, startTime, endTime, true);
                    drawSeries(ctx, samples, "sinr", window.routerModel.sinrColor, sinrRange,
                               left, top, plotWidth, plotHeight, startTime, endTime, true);

                    ctx.font = "10px sans-serif";
                    ctx.textBaseline = "middle";
                    ctx.lineWidth = 1;
                    ctx.strokeStyle = "#808080";
                    ctx.globalAlpha = 0.3;
                    for (let column = 0; column <= 5; ++column) {
                        const x = left + plotWidth * column / 5;
                        ctx.beginPath();
                        for (let y = top; y < bottom; y += 6) {
                            ctx.moveTo(x, y);
                            ctx.lineTo(x, Math.min(y + 2.5, bottom));
                        }
                        ctx.stroke();
                    }
                    for (let tick = 0; tick <= 4; ++tick) {
                        const y = top + plotHeight * tick / 4;
                        const rsrpValue = rsrpRange.max - (rsrpRange.max - rsrpRange.min) * tick / 4;
                        const sinrValue = sinrRange.max - (sinrRange.max - sinrRange.min) * tick / 4;
                        ctx.beginPath();
                        for (let x = left; x < right; x += 6) {
                            ctx.moveTo(x, y);
                            ctx.lineTo(Math.min(x + 2.5, right), y);
                        }
                        ctx.globalAlpha = 0.3;
                        ctx.stroke();
                        ctx.globalAlpha = 0.85;
                        ctx.fillStyle = window.routerModel.rsrpColor;
                        ctx.textAlign = "right";
                        ctx.fillText(Math.round(rsrpValue), left - 5, y);
                        ctx.fillStyle = window.routerModel.sinrColor;
                        ctx.textAlign = "left";
                        ctx.fillText(Math.round(sinrValue), right + 5, y);
                    }
                    ctx.globalAlpha = 1;
                    drawSeries(ctx, samples, "rsrp", window.routerModel.rsrpColor, rsrpRange,
                               left, top, plotWidth, plotHeight, startTime, endTime, false);
                    drawSeries(ctx, samples, "sinr", window.routerModel.sinrColor, sinrRange,
                               left, top, plotWidth, plotHeight, startTime, endTime, false);

                    ctx.fillStyle = window.palette.mid;
                    ctx.font = "9px sans-serif";
                    ctx.textAlign = "left";
                    ctx.textBaseline = "bottom";
                    ctx.fillText("−10 min", left, height - 2);
                    ctx.textAlign = "right";
                    ctx.fillText("now", right, height - 2);
                }

                Connections {
                    target: window.routerModel
                    function onHistoryChanged() { signalHistory.requestPaint(); }
                    function onSettingsChanged() { signalHistory.requestPaint(); }
                }
                Component.onCompleted: requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
            }
        }
        Label {
            visible: window.routerModel.errorMessage !== ""
            text: window.routerModel.errorMessage
            color: "#d64045"
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: window.routerModel.paused ? "Paused" : (window.routerModel.lastUpdate ? "Updated " + window.routerModel.lastUpdate : "Not connected")
                opacity: 0.6
                font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.85)
                Layout.fillWidth: true
            }
            BusyIndicator {
                running: window.routerModel.busy
                opacity: running ? 1 : 0
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            }
        }
    }

    Dialog {
        id: settings
        title: "Router settings"
        modal: true
        standardButtons: Dialog.Close
        width: Math.min(window.width - 32, 440)
        x: (window.width - width) / 2
        y: (window.height - height) / 2
        contentItem: ScrollView {
            id: settingsScroll
            clip: true
            implicitWidth: Math.min(window.width - 64, 408)
            implicitHeight: Math.min(settingsForm.implicitHeight + 6, window.height * 0.65)
            contentWidth: availableWidth
            contentHeight: settingsForm.implicitHeight + 6

            GridLayout {
                id: settingsForm
                x: 5
                y: 3
                width: settingsScroll.availableWidth - x*2
                columns: 2
                columnSpacing: 12
                rowSpacing: 8

                Label { text: "Router URL" }
                TextField { text: window.routerModel.routerUrl; onEditingFinished: window.routerModel.routerUrl = text; Layout.fillWidth: true; placeholderText: "https://192.168.10.1" }
                Label { text: "Password" }
                TextField { text: window.routerModel.password; onEditingFinished: window.routerModel.password = text; echoMode: TextInput.Password; Layout.fillWidth: true }
                Label { text: "Login salt" }
                TextField { text: window.routerModel.salt; onEditingFinished: window.routerModel.salt = text; Layout.fillWidth: true; placeholderText: "Auto-discover with avahi-browse" }
                Label { text: "Cellular interface" }
                TextField { text: window.routerModel.cellularInterface; onEditingFinished: window.routerModel.cellularInterface = text; Layout.fillWidth: true; placeholderText: "4g" }
                Label { text: "Poll interval (ms)" }
                SpinBox { from: 1000; to: 3600000; stepSize: 500; value: window.routerModel.pollIntervalMs; onValueModified: window.routerModel.pollIntervalMs = value }
                Label { text: "RSRP graph color" }
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        text: window.routerModel.rsrpColor
                        placeholderText: "#e6b800"
                        Layout.fillWidth: true
                        onEditingFinished: {
                            window.routerModel.rsrpColor = text;
                            text = window.routerModel.rsrpColor;
                        }
                    }
                    Rectangle {
                        implicitWidth: 22
                        implicitHeight: 22
                        radius: 3
                        color: window.routerModel.rsrpColor
                        border.color: window.palette.mid
                        border.width: 1
                    }
                }
                Label { text: "SINR graph color" }
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        text: window.routerModel.sinrColor
                        placeholderText: "#3396ff"
                        Layout.fillWidth: true
                        onEditingFinished: {
                            window.routerModel.sinrColor = text;
                            text = window.routerModel.sinrColor;
                        }
                    }
                    Rectangle {
                        implicitWidth: 22
                        implicitHeight: 22
                        radius: 3
                        color: window.routerModel.sinrColor
                        border.color: window.palette.mid
                        border.width: 1
                    }
                }
                Label { text: "An empty salt is discovered from the router with avahi-browse."; wrapMode: Text.Wrap; Layout.columnSpan: 2; Layout.fillWidth: true; opacity: 0.7 }
            }
        }
    }
}
