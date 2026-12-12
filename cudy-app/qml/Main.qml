import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    property var routerModel: router
    width: 430
    height: 300
    minimumWidth: 340
    minimumHeight: 250
    visible: true
    title: "Cudy Signal"
    color: palette.window

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            Label { text: "Cudy Signal"; font.bold: true; Layout.fillWidth: true }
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
        Label {
            text: "RSRP: " + (window.routerModel.rsrp !== undefined && window.routerModel.rsrp !== null ? window.routerModel.rsrp + " dBm" : "N/A")
            font.pointSize: Math.max(8, Qt.application.font.pointSize * 1.5)
            horizontalAlignment: Text.AlignLeft
        }
        Label {
            text: "SINR: " + (window.routerModel.sinr !== undefined && window.routerModel.sinr !== null
                ?  window.routerModel.sinr + " dB" : "N/A")
            font.pointSize: Math.max(8, Qt.application.font.pointSize * 1.5)
            horizontalAlignment: Text.AlignLeft
        }
        Item { Layout.fillHeight: true }
        Label {
            visible: window.routerModel.busy
            text: "Connecting to router…"
            opacity: 0.65
            Layout.fillWidth: true
        }
        Label {
            visible: window.routerModel.errorMessage !== ""
            text: window.routerModel.errorMessage
            color: "#d64045"
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Label {
            text: window.routerModel.paused ? "Paused" : (window.routerModel.lastUpdate ? "Updated " + window.routerModel.lastUpdate : "Not connected")
            opacity: 0.6
            font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.85)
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
        contentItem: GridLayout {
            columns: 2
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
            Label { text: "An empty salt is discovered from the router with avahi-browse."; wrapMode: Text.Wrap; Layout.columnSpan: 2; Layout.fillWidth: true; opacity: 0.7 }
        }
    }
}
