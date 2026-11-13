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

    // The controller owns the peer session; neither tab is unloaded on navigation.
    // Log events are collected even while the Logs tab is hidden.
    function appendLog(message) {
        logModel.append({
            "timestamp": Qt.formatTime(new Date(), "HH:mm:ss"),
                        "line": String(message)
        })
        if (bottomTabs.currentIndex === 1)
            Qt.callLater(function() { logList.positionViewAtEnd() })
    }

    ListModel { id: logModel }

    Material.theme: Material.System
    Material.accent: themeColors.accent
    Material.primary: themeColors.accent
    Material.foreground: themeColors.onSurface
    Material.background: themeColors.surface

    background: Rectangle {
        color: themeColors.surface
    }

    // Material 3-inspired navigation bar: larger selected pill, dynamic tones,
    // and a fixed bottom location independent of the scrolling connection page.
    footer: TabBar {
        id: bottomTabs
        height: 82
        currentIndex: 0
        onCurrentIndexChanged: {
            if (currentIndex === 1)
                Qt.callLater(function() { logList.positionViewAtEnd() })
        }
        background: Rectangle { color: themeColors.surfaceContainer }

        TabButton {
            id: connectionTab
            text: "Connection"
            width: bottomTabs.width / 2
            background: Item { }
            contentItem: Item {
                Column {
                    anchors.centerIn: parent
                    spacing: 4
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 72
                        height: 32
                        radius: height / 2
                        color: connectionTab.checked ? themeColors.selected : "transparent"
                        Label {
                            anchors.centerIn: parent
                            text: "\u21C4"
                            font.pixelSize: 24
                            color: connectionTab.checked ? themeColors.selectedForeground : themeColors.onSurfaceVariant
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: connectionTab.text
                        font.pixelSize: 12
                        font.weight: connectionTab.checked ? Font.DemiBold : Font.Medium
                        color: connectionTab.checked ? themeColors.onSurface : themeColors.onSurfaceVariant
                    }
                }
            }
        }
        TabButton {
            id: logsTab
            text: "Logs"
            width: bottomTabs.width / 2
            background: Item { }
            contentItem: Item {
                Column {
                    anchors.centerIn: parent
                    spacing: 4
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 72
                        height: 32
                        radius: height / 2
                        color: logsTab.checked ? themeColors.selected : "transparent"
                        Label {
                            anchors.centerIn: parent
                            text: "\u2261"
                            font.pixelSize: 25
                            color: logsTab.checked ? themeColors.selectedForeground : themeColors.onSurfaceVariant
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: logsTab.text
                        font.pixelSize: 12
                        font.weight: logsTab.checked ? Font.DemiBold : Font.Medium
                        color: logsTab.checked ? themeColors.onSurface : themeColors.onSurfaceVariant
                    }
                }
            }
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: bottomTabs.currentIndex

        ScrollView {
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
                        color: themeColors.onSurface
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: "Enter your desktop tracker's LAN IP address to begin sharing. Avoid 127.0.0.1 on mobile devices."
                        font.pixelSize: 14
                        color: themeColors.onSurfaceVariant
                    }
                }
                // Connection Configuration Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: configLayout.implicitHeight + 32
                    color: themeColors.surfaceContainer
                    radius: 24
                    border.color: themeColors.onSurfaceVariant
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
                // Status Banner
                Rectangle {
                    id: statusCard
                    Layout.fillWidth: true
                    Layout.preferredHeight: statusLayout.implicitHeight + 24
                    color: window.connected ? themeColors.selected : themeColors.surfaceContainer
                    radius: 12
                    border.color: themeColors.onSurfaceVariant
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
                            color: window.connected ? themeColors.selectedForeground : themeColors.onSurface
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
                    color: themeColors.onSurface
                    Layout.topMargin: 8
                }
                // ListView Container Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 200
                    color: themeColors.surfaceContainer
                    radius: 24
                    border.color: themeColors.onSurfaceVariant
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
                                //color: themeColors.onSurface
                                color: Material.foreground
                            }
                        }
                    }
                }
            }
        }

        Pane {
            padding: 20
            background: Rectangle { color: themeColors.surface }

            ColumnLayout {
                anchors.fill: parent
                spacing: 16

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Label {
                            text: "Activity logs"
                            font.pixelSize: 28
                            font.weight: Font.Bold
                            color: themeColors.onSurface
                        }
                        Label {
                            text: logModel.count + " events this session"
                            font.pixelSize: 13
                            color: themeColors.onSurfaceVariant
                        }
                    }
                    Button {
                        text: "Clear"
                        enabled: logModel.count > 0
                        onClicked: logModel.clear()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 24
                    color: themeColors.surfaceContainer

                    Label {
                        anchors.centerIn: parent
                        visible: logModel.count === 0
                        text: "No logs yet.\nPeer messages will appear here."
                        horizontalAlignment: Text.AlignHCenter
                        color: themeColors.onSurfaceVariant
                    }
                    ListView {
                        id: logList
                        anchors.fill: parent
                        anchors.margins: 16
                        clip: true
                        spacing: 12
                        model: logModel
                        ScrollBar.vertical: ScrollBar { }

                        delegate: Label {
                            required property string timestamp
                            required property string line
                            width: logList.width
                            text: "[" + timestamp + "] " + line
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: 13
                            color: themeColors.onSurface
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
            window.appendLog(message)
        }

        function onStatus(message) {
            status.text = message
            window.appendLog(message)
        }
        function onFileList(files) {
            window.sharedFiles = files
            window.connecting = false
            status.text = files.length === 0
            ? "Connected; the tracker has no files announced."
            : "Loaded " + files.length + " file(s) from the tracker."
            window.appendLog(files.length === 0
            ? "No files available on tracker."
            : files.length + " file(s) available.")
        }

        function onError(message) {
            window.connecting = false
            status.text = message
            window.appendLog("Error: " + message)
        }
    }
}
