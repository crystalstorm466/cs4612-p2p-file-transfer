import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    visible: true
    width: 420
    height: 860
    title: "P2P File Transfer"

    Material.theme: Material.System
    Material.primary: "#5F4B8B"
    Material.accent: "#7D5BA6"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Label {
            text: "Connect"
            font.pixelSize: 30
            font.bold: true
        }

        TextField {
            id: trackerIp
            Layout.fillWidth: true
            text: "127.0.0.1"
            placeholderText: "Tracker IP"
        }

        SpinBox {
            id: trackerPort
            from: 1
            to: 65535
            value: 8080
            editable: true
        }

        SpinBox {
            id: localPort
            from: 1
            to: 65535
            value: 9000
            editable: true
        }

        TextField {
            id: announceIp
            Layout.fillWidth: true
            placeholderText: "Announce IP (optional)"
        }

        Button {
            text: "Start"
            onClicked: peerWorker.start(
                trackerIp.text, trackerPort.value, localPort.value, announceIp.text)
        }

        Label {
            id: status
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Preview UI"
        }

        Connections {
            target: peerWorker

            function onStarted(ok, message) {
                status.text = message
            }

            function onStatus(message) {
                status.text = message
            }
        }

        Item { Layout.fillHeight: true }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Label {
            id: filesBox
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: files
        }

        Button {
            text: "Share"
            onClicked: peerWorker.share(path)
        }
        Button {
            text: "Refresh"
            onClicked: peerWorker.refresh()
        }

    }
}
