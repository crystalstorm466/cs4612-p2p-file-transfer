import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    width: 420
    height: 700
    title: "P2P File Transfer"

    property bool connected: false
    property bool connecting: false
    property var sharedFiles: []

    Material.theme: Material.System
    Material.primary: "#5F4B8B"
    Material.accent: "#7D5BA6"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Label {
            text: "Connect to tracker"
            font.pixelSize: 28
            font.bold: true
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Run the tracker on your desktop, then enter that computer's LAN IP address here. Do not use 127.0.0.1 on your phone."
        }

        TextField {
            id: trackerIp
            Layout.fillWidth: true
            placeholderText: "Tracker IP address"
            inputMethodHints: Qt.ImhFormattedNumbersOnly
        }

        SpinBox {
            id: trackerPort
            Layout.fillWidth: true
            from: 1
            to: 65535
            value: 8080
            editable: true
            ToolTip.visible: hovered
            ToolTip.text: "Tracker server port"
        }

        SpinBox {
            id: localPort
            Layout.fillWidth: true
            from: 1
            to: 65535
            value: 9000
            editable: true
            ToolTip.visible: hovered
            ToolTip.text: "Port this phone listens on for peer connections"
        }

        TextField {
            id: announceIp
            Layout.fillWidth: true
            placeholderText: "Announce IP (optional)"
        }

        RowLayout {
            Layout.fillWidth: true

            Button {
                text: "Start"
                enabled: !window.connected && !window.connecting
                onClicked: {
                    const address = trackerIp.text.trim()
                    if (address.length === 0) {
                        status.text = "Enter the tracker's IP address."
                        return
                    }
                    window.connecting = true
                    status.text = "Connecting to tracker..."
                    peerController.start(address, trackerPort.value,
                                     localPort.value, announceIp.text.trim())
                }
            }

            Button {
                text: "Stop"
                enabled: window.connected
                onClicked: {
                    status.text = "Stopping..."
                    peerController.stop()
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true

            Button {
                text: "Browse Files"
                onClicked: {

                    peerController.browse();

                    window.connecting = true

                }
            }

            Button {
                text: "Stop"
                enabled: window.connected
                onClicked: {
                    status.text = "Stopping..."
                    peerController.stop()
                }
            }
        }

        Label {
            id: status
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Not connected"
        }

        Button {
            text: "Refresh tracker file list"
            enabled: window.connected
            onClicked: {
                status.text = "Requesting file list..."
                peerController.refresh()
            }
        }

        Label {
            text: "Files announced to the tracker"
            font.bold: true
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: window.sharedFiles

            delegate: Label {
                required property string modelData
                width: ListView.view.width
                text: modelData
                elide: Text.ElideRight
                padding: 8
            }
        }

        Item { Layout.fillHeight: true }
    }

    Connections {
        target: peerController

        function onStarted(ok, message) {
            window.connecting = false
            window.connected = ok
            status.text = message
        }

        function onStatus(message) {
            status.text = message
        }

        function onFileList(files) {
            window.sharedFiles = files
            status.text = files.length === 0
                ? "Connected; the tracker has no files announced."
                : "Loaded " + files.length + " file(s) from the tracker."
        }

        function onError(message) {
            status.text = message
        }
    }
}
