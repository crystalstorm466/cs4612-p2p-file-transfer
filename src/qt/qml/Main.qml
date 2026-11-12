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

    // Material 3 Expressive Color System
    Material.theme: Material.System
    Material.primary: "#6750A4"
    Material.accent: "#D0BCFF"

    background: Rectangle {
        color: Material.theme === Material.Dark ? "#141218" : "#FEF7FF"
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        contentHeight: mainLayout.implicitHeight + 48
        clip: true

        ColumnLayout {
            id: mainLayout
            width: parent.width - 48
            x: 24
            y: 24
            spacing: 20

            // Header Section
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: "P2P Connect"
                    font.pixelSize: 32
                    font.weight: Font.Bold
                    color: Material.theme === Material.Dark ? "#EADDFF" : "#21005D"
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "Enter your desktop tracker's LAN IP address to begin sharing. Avoid 127.0.0.1 on mobile devices."
                    font.pixelSize: 14
                    color: Material.theme === Material.Dark ? "#CAC4D0" : "#49454F"
                }
            }

            // Connection Configuration Card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: configLayout.implicitHeight + 32
                color: Material.theme === Material.Dark ? "#211F26" : "#F3EDF7"
                radius: 16

                ColumnLayout {
                    id: configLayout
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    TextField {
                        id: trackerIp
                        Layout.fillWidth: true
                        placeholderText: "Tracker IP Address"
                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        SpinBox {
                            id: trackerPort
                            Layout.fillWidth: true
                            from: 1
                            to: 65535
                            value: 8080
                            editable: true
                            ToolTip.visible: hovered
                            ToolTip.text: "Tracker Server Port"
                        }

                        SpinBox {
                            id: localPort
                            Layout.fillWidth: true
                            from: 1
                            to: 65535
                            value: 9000
                            editable: true
                            ToolTip.visible: hovered
                            ToolTip.text: "Listening Port"
                        }
                    }

                    TextField {
                        id: announceIp
                        Layout.fillWidth: true
                        placeholderText: "Announce IP (Optional)"
                    }
                }
            }

            // Primary Action Buttons
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Button {
                    Layout.fillWidth: true
                    text: window.connecting ? "Connecting..." : "Start Connection"
                    enabled: !window.connected && !window.connecting
                    highlighted: true
                    onClicked: {
                        const address = trackerIp.text.trim()
                        if (address.length === 0) {
                            status.text = "Please enter the tracker's IP address."
                            return
                        }
                        window.connecting = true
                        status.text = "Connecting to tracker..."
                        peerController.start(address, trackerPort.value, localPort.value, announceIp.text.trim())
                    }
                }

                Button {
                    Layout.fillWidth: true
                    text: "Disconnect"
                    enabled: window.connected || window.connecting
                    onClicked: {
                        status.text = "Stopping..."
                        peerController.stop()
                    }
                }
            }

            // Status Banner
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: statusLayout.implicitHeight + 24
                color: window.connected ? (Material.theme === Material.Dark ? "#00513B" : "#E8F5E9") : (Material.theme === Material.Dark ? "#4A4458" : "#ECE6F0")
                radius: 12

                RowLayout {
                    id: statusLayout
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    Label {
                        id: status
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: "Not connected"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: window.connected ? (Material.theme === Material.Dark ? "#A6F4C5" : "#1B5E20") : (Material.theme === Material.Dark ? "#E6E1E5" : "#1D1B20")
                    }
                }
            }

            // File Tools and Management
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Button {
                    Layout.fillWidth: true
                    text: "Browse Files"
                    enabled: window.connected
                    onClicked: {
                        peerController.browse()
                        window.connecting = true
                    }
                }

                Button {
                    Layout.fillWidth: true
                    text: "Refresh List"
                    enabled: window.connected
                    onClicked: {
                        status.text = "Requesting file list..."
                        peerController.refresh()
                    }
                }
            }

            // File List Section Header
            Label {
                text: "Announced Files"
                font.pixelSize: 18
                font.weight: Font.Bold
                color: Material.theme === Material.Dark ? "#EADDFF" : "#21005D"
                Layout.topMargin: 8
            }

            // ListView Container Card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 200
                color: Material.theme === Material.Dark ? "#1D1B20" : "#F7F2FA"
                radius: 16
                border.color: Material.theme === Material.Dark ? "#49454F" : "#CAC4D0"
                border.width: 1

                ListView {
                    id: fileListView
                    anchors.fill: parent
                    anchors.margins: 4
                    clip: true
                    model: window.sharedFiles

                    delegate: ItemDelegate {
                        required property string modelData
                        width: fileListView.width
                        contentItem: Label {
                            text: modelData
                            elide: Text.ElideRight
                            font.pixelSize: 14
                            color: Material.theme === Material.Dark ? "#E6E1E5" : "#1D1B20"
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }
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
            window.connecting = false
            status.text = files.length === 0
            ? "Connected; the tracker has no files announced."
            : "Loaded " + files.length + " file(s) from the tracker."
        }

        function onError(message) {
            window.connecting = false
            status.text = message
        }
    }
}
