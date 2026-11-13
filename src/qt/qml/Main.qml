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

    SystemPalette {
        id: sysPalette
        colorGroup: SystemPalette.Active
    }

    background: Rectangle {
        color: sysPalette.window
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
                    color: sysPalette.text
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "Enter your desktop tracker's LAN IP address to begin sharing. Avoid 127.0.0.1 on mobile devices."
                    font.pixelSize: 14
                    color: sysPalette.windowText
                }
            }

            // Connection Configuration Card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: configLayout.implicitHeight + 32
                color: sysPalette.base
                radius: 16
                border.color: sysPalette.mid
                border.width: 1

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
                        peerController.refresh()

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

            // Status Banner (with safe contrast calculation)
            Rectangle {
                id: statusCard
                Layout.fillWidth: true
                Layout.preferredHeight: statusLayout.implicitHeight + 24

                // Dynamically pick contrasting background/foreground based on connection state and system palette
                color: window.connected ? sysPalette.highlight : sysPalette.alternateBase
                radius: 12
                border.color: sysPalette.mid
                border.width: 1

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

                        // Automatically switches text to dark if background color is light, and white if dark
                        color: {
                            const bg = statusCard.color;
                            const luminance = (0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b);
                            return luminance > 0.5 ? "#1D1B20" : "#F7F2FA";
                        }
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
                color: sysPalette.text
                Layout.topMargin: 8
            }

            // ListView Container Card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 200
                color: sysPalette.base
                radius: 16
                border.color: sysPalette.mid
                border.width: 1

                ListView { //each file is a button
                    id: fileListView
                    anchors.fill: parent
                    anchors.margins: 4
                    clip: true
                    model: window.sharedFiles

                    delegate: Button {
                        required property string modelData
                        width: fileListView.width
                        text: modelData
                        enabled: window.connected

                        onClicked:  {
                            status.text = "Selected file: " + modelData
                            peerController.download(modelData, null)
                        }
                        contentItem: Label {
                            text: modelData
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignLeft
                            leftPadding: 12
                            font.pixelSize: 14
                            //color: sysPalette.text
                            color: Material.foreground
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
