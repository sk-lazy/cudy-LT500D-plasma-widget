import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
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
            ToolButton { text: router.paused ? "▶" : "Ⅱ"; onClicked: router.paused = !router.paused; ToolTip.text: router.paused ? "Resume polling" : "Pause polling"; ToolTip.visible: hovered }
            ToolButton { text: "↻"; enabled: !router.busy; onClicked: router.refresh(); ToolTip.text: "Refresh now"; ToolTip.visible: hovered }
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
                        opacity: index < router.bars ? 1 : 0.2
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: (router.operatorName || "—") + " · " + (router.network || "—")
                              + (router.frequency ? " · " + router.frequency : (router.band ? " " + router.band : ""))
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: (router.rsrp !== undefined && router.rsrp !== null ? "R " + router.rsrp + "dBm" : "")
                              + (router.sinr !== undefined && router.sinr !== null
                                 ? (router.rsrp !== undefined && router.rsrp !== null ? " / " : "") + "S " + router.sinr + "dB" : "")
                        font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.75)
                        horizontalAlignment: Text.AlignRight
                    }
                }
                Label {
                    text: router.quality + " signal" + (router.ip ? " · " + router.ip : "")
                    opacity: 0.75
                    font.pointSize: Math.max(8, Qt.application.font.pointSize * 0.9)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }

        Label {
            visible: router.busy
            text: "Connecting to router…"
            opacity: 0.65
            Layout.fillWidth: true
        }
        Label {
            visible: router.errorMessage !== ""
            text: router.errorMessage
            color: "#d64045"
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
        Label {
            text: router.paused ? "Paused" : (router.lastUpdate ? "Updated " + router.lastUpdate : "Not connected")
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
            TextField { text: router.routerUrl; onEditingFinished: router.routerUrl = text; Layout.fillWidth: true; placeholderText: "https://192.168.10.1" }
            Label { text: "Password" }
            TextField { text: router.password; onEditingFinished: router.password = text; echoMode: TextInput.Password; Layout.fillWidth: true }
            Label { text: "Login salt" }
            TextField { text: router.salt; onEditingFinished: router.salt = text; Layout.fillWidth: true; placeholderText: "Auto-discover with avahi-browse" }
            Label { text: "Cellular interface" }
            TextField { text: router.cellularInterface; onEditingFinished: router.cellularInterface = text; Layout.fillWidth: true; placeholderText: "4g" }
            Label { text: "Poll interval (ms)" }
            SpinBox { from: 1000; to: 3600000; stepSize: 500; value: router.pollIntervalMs; onValueModified: router.pollIntervalMs = value }
            Label { text: "An empty salt is discovered from the router with avahi-browse."; wrapMode: Text.Wrap; Layout.columnSpan: 2; Layout.fillWidth: true; opacity: 0.7 }
        }
    }
}
