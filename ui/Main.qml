import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: window

    required property var discovery
    required property var licenses
    property string selectedMac: ""
    readonly property var selectedDevice: discovery.devices.find(device => device.mac === selectedMac)
    readonly property bool networkBusy: discovery.scanning || discovery.readingFritzNames
                                        || discovery.requestingLanPermission
    readonly property bool hasReportedPowerlineNetwork: discovery.devices.some(device => device.networks?.length > 0)
    readonly property color ink: "#172d38"
    readonly property color muted: "#576c76"
    readonly property color edge: "#dce5e1"
    readonly property color teal: "#147466"

    width: 1140
    height: 738
    minimumWidth: 760
    minimumHeight: 570
    visible: true
    title: qsTr("Stecknetz")
    color: "#f6f8f6"
    font.family: "Lato"
    font.pixelSize: 14

    function startScan() {
        const chosen = interfaceSelector.currentIndex > 0 ? interfaceSelector.currentText : ""
        discovery.scan(chosen)
    }

    function powerlineNetworkLabel(device) {
        if (device.networks?.length > 0) {
            return device.networks.map(network => network.factory
                ? qsTr("Network %1 · HomePlugAV factory ID").arg(network.number)
                : qsTr("Network %1 · Non-factory ID").arg(network.number)).join("\n")
        }
        switch (device.networkIdStatus) {
        case "factory": return qsTr("HomePlugAV factory network detected")
        case "mixed": return qsTr("Multiple IDs, including the HomePlugAV factory ID")
        case "other": return qsTr("Differs from the HomePlugAV factory ID")
        default: return qsTr("Unknown")
        }
    }

    Component.onCompleted: startScan()

    Connections {
        target: window.discovery
        function onResultChanged() {
            const devices = window.discovery.devices
            if (!devices.some(device => device.mac === window.selectedMac)) {
                window.selectedMac = devices[0]?.mac ?? ""
            }
        }
    }

    Dialog {
        id: licenseDialog

        parent: window.contentItem
        anchors.centerIn: parent
        width: Math.min(700, window.width - 48)
        height: Math.min(580, window.contentItem.height - 32)
        modal: true
        title: qsTr("Licenses")
        standardButtons: Dialog.Close
        padding: 18
        onOpened: licenseSelector.forceActiveFocus()

        contentItem: ColumnLayout {
            spacing: 12

            ComboBox {
                id: licenseSelector

                Layout.fillWidth: true
                Accessible.name: qsTr("License document")
                textRole: "title"
                valueRole: "body"
                model: [
                    { title: qsTr("Qt 6 notice"), body: window.licenses.qt },
                    { title: qsTr("GNU Lesser General Public License v3.0"), body: window.licenses.lgpl },
                    { title: qsTr("GNU General Public License v3.0"), body: window.licenses.gpl },
                    { title: qsTr("Stecknetz · MIT License"), body: window.licenses.mit }
                ]
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true

                TextArea {
                    Accessible.name: licenseSelector.currentText
                    background: Rectangle { color: "#ffffff" }
                    padding: 10
                    text: licenseSelector.currentValue || ""
                    textFormat: TextEdit.PlainText
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    color: window.ink
                    font.family: "monospace"
                    font.pixelSize: 13
                    onTextChanged: cursorPosition = 0
                }
            }
        }
    }

    header: Rectangle {
        height: 68
        color: "#ffffff"

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: window.edge
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 29
            anchors.rightMargin: 29
            spacing: 11

            Rectangle {
                Layout.preferredWidth: 37
                Layout.preferredHeight: 37
                radius: 10
                color: "#183f41"

                Glyph {
                    anchors.centerIn: parent
                    kind: "plug"
                    ink: "#e5f6ef"
                }
            }

            Label {
                text: qsTr("Stecknetz")
                color: window.ink
                font.bold: true
                font.pixelSize: 20
            }

            Item { Layout.fillWidth: true }

            Button {
                text: qsTr("Licenses")
                flat: true
                palette.buttonText: window.teal
                onClicked: licenseDialog.open()
            }

            ComboBox {
                id: interfaceSelector

                Layout.preferredWidth: 187
                Layout.preferredHeight: 38
                model: [qsTr("All LAN interfaces")].concat(Array.from(window.discovery.interfaces))
                enabled: !window.networkBusy
                Accessible.name: qsTr("LAN interface")
                onActivated: window.startScan()
                rightPadding: 32
                leftPadding: 11

                background: Rectangle {
                    radius: 8
                    color: "#ffffff"
                    border.color: interfaceSelector.activeFocus ? window.teal : "#cedbd5"
                }

                indicator: Glyph {
                    x: interfaceSelector.width - width - 8
                    y: (interfaceSelector.height - height) / 2
                    kind: "chevron"
                    ink: window.muted
                }

                contentItem: Label {
                    text: interfaceSelector.displayText
                    color: window.ink
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    font.pixelSize: 13
                }
            }

            Button {
                id: scanButton

                Layout.preferredWidth: 111
                Layout.preferredHeight: 38
                text: window.discovery.scanning ? qsTr("Scanning…") : qsTr("Scan")
                enabled: !window.networkBusy
                hoverEnabled: true
                onClicked: window.startScan()

                background: Rectangle {
                    radius: 8
                    color: !scanButton.enabled ? "#e0e9e4" : scanButton.down ? "#0e5a50"
                           : scanButton.hovered ? "#116c61" : "#147466"
                    border.width: scanButton.activeFocus ? 2 : 0
                    border.color: "#87c9b8"
                }

                contentItem: RowLayout {
                    spacing: 5

                    Item { Layout.fillWidth: true }

                    Glyph {
                        Layout.preferredWidth: 19
                        Layout.preferredHeight: 19
                        kind: "search"
                        ink: scanButton.enabled ? "#ffffff" : "#425e58"
                    }

                    Label {
                        text: scanButton.text
                        color: scanButton.enabled ? "#ffffff" : "#425e58"
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Item { Layout.fillWidth: true }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 29
        spacing: 20

        RowLayout {
            Layout.fillWidth: true
            spacing: 15

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5

                Label {
                    text: qsTr("Powerline network")
                    color: window.ink
                    font.pixelSize: 33
                    font.bold: true
                }

                Label {
                    text: qsTr("HomePlug adapters on the local Ethernet network")
                    color: window.muted
                    font.pixelSize: 15
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignVCenter
                implicitHeight: 32
                implicitWidth: statusRow.implicitWidth + 24
                radius: 16
                color: window.discovery.error && !window.discovery.scanning ? "#f9eae1"
                       : window.discovery.scanning ? "#e8eeed" : "#e1eee7"

                RowLayout {
                    id: statusRow

                    anchors.centerIn: parent
                    spacing: 7

                    Rectangle {
                        Layout.preferredWidth: 7
                        Layout.preferredHeight: 7
                        radius: 4
                        color: window.discovery.scanning ? "#617a79"
                               : window.discovery.error ? "#a54b2b" : window.teal
                    }

                    Label {
                        text: window.discovery.requestingLanPermission ? qsTr("Waiting for authorization")
                              : window.discovery.scanning ? qsTr("Scan in progress")
                              : window.discovery.needsLanPermission ? qsTr("LAN access required")
                              : window.discovery.error ? qsTr("Scan failed")
                              : window.discovery.devices.length === 1 ? qsTr("1 adapter found")
                              : qsTr("%1 adapters found").arg(window.discovery.devices.length)
                        color: window.discovery.error && !window.discovery.scanning ? "#8c3d25" : "#28534b"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 13
                color: "#ffffff"
                border.color: window.edge

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 1
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 17
                        Layout.rightMargin: 17
                        Layout.preferredHeight: 55
                        spacing: 8

                        Glyph {
                            Layout.preferredWidth: 19
                            Layout.preferredHeight: 19
                            kind: "network"
                            ink: window.teal
                        }

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Network map")
                            color: window.ink
                            font.pixelSize: 16
                            font.bold: true
                        }

                        Button {
                            text: window.discovery.readingFritzNames ? qsTr("Reading FRITZ!Box…") : qsTr("Read FRITZ!Box names")
                            enabled: !window.networkBusy && window.discovery.devices.length > 0
                            onClicked: window.discovery.readFritzNames()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 55
                        visible: window.discovery.devices.length > 0
                        color: "#e4f0ea"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 17
                            anchors.rightMargin: 17
                            spacing: 10

                            Rectangle {
                                Layout.preferredWidth: 32
                                Layout.preferredHeight: 32
                                radius: 8
                                color: "#cfe6da"

                                Glyph {
                                    anchors.centerIn: parent
                                    width: 20
                                    height: 20
                                    kind: "lock"
                                    ink: window.teal
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: qsTr("Powerline encryption")
                                    font.bold: true
                                    color: window.ink
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: window.hasReportedPowerlineNetwork ? qsTr("Grouped by network ID")
                                          : qsTr("No network IDs reported")
                                    color: window.muted
                                    elide: Text.ElideRight
                                    font.pixelSize: 12
                                }
                            }

                            Label {
                                text: qsTr("AES-128 · HomePlug AV")
                                color: "#215e51"
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#eef4f1"

                        NetworkMap {
                            anchors.fill: parent
                            devices: window.discovery.devices
                            error: window.discovery.error
                            scanning: window.discovery.scanning
                            needsLanPermission: window.discovery.needsLanPermission
                            requestingLanPermission: window.discovery.requestingLanPermission
                            selectedMac: window.selectedMac
                            interfaceLabel: interfaceSelector.currentText
                            onDeviceSelected: mac => window.selectedMac = mac
                            onLanPermissionRequested: window.discovery.requestLanPermission()
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.margins: 13
                        Layout.leftMargin: 17
                        text: [window.discovery.note, window.discovery.fritzStatus].filter(Boolean).join(" ")
                              || qsTr("The map shows how each adapter was discovered.")
                        color: window.muted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                }
            }

            ScrollView {
                id: sidebar

                Layout.preferredWidth: 264
                Layout.maximumWidth: 264
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    width: sidebar.availableWidth
                    spacing: 14

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: details.implicitHeight + 36
                        color: "#ffffff"
                        radius: 13
                        border.color: window.edge

                        ColumnLayout {
                            id: details

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 18
                            spacing: 14

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Device details")
                                color: window.ink
                                font.pixelSize: 16
                                font.bold: true
                            }

                            Label {
                                Layout.fillWidth: true
                                visible: !window.selectedDevice
                                text: qsTr("Select an adapter on the network map.")
                                wrapMode: Text.Wrap
                                color: window.muted
                                font.pixelSize: 13
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                visible: Boolean(window.selectedDevice)
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 42
                                    Layout.preferredHeight: 42
                                    color: window.selectedDevice?.direct ? "#e4f2eb" : "#e9eef8"
                                    radius: 8

                                    Glyph {
                                        anchors.centerIn: parent
                                        kind: "adapter"
                                        ink: window.selectedDevice?.direct ? window.teal : "#4c6493"
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: window.selectedDevice?.name || ""
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    color: window.ink
                                    font.bold: true
                                    font.pixelSize: 16
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 1
                                visible: Boolean(window.selectedDevice)
                                color: window.edge
                            }

                            ColumnLayout {
                                id: localNameForm

                                property bool saveFailed: false

                                Layout.fillWidth: true
                                visible: Boolean(window.selectedDevice)
                                spacing: 5

                                function saveName() {
                                    saveFailed = !window.discovery.saveLocalName(window.selectedMac, localNameInput.text)
                                }

                                Connections {
                                    target: window
                                    function onSelectedMacChanged() {
                                        localNameForm.saveFailed = false
                                    }
                                }

                                Label {
                                    text: qsTr("Local name")
                                    color: window.muted
                                    font.pixelSize: 12
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 7

                                    TextField {
                                        id: localNameInput

                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        maximumLength: 64
                                        text: window.selectedDevice?.localName || ""
                                        placeholderText: qsTr("Enter a name")
                                        Accessible.name: qsTr("Local name")
                                        selectByMouse: true
                                        onAccepted: {
                                            if (saveNameButton.enabled) {
                                                localNameForm.saveName()
                                            }
                                        }
                                    }

                                    Button {
                                        id: saveNameButton

                                        text: qsTr("Save")
                                        enabled: localNameInput.text.trim() !== (window.selectedDevice?.localName || "")
                                        onClicked: localNameForm.saveName()
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    visible: localNameForm.saveFailed
                                    text: qsTr("Could not save the name.")
                                    wrapMode: Text.Wrap
                                    color: "#8c3d25"
                                    font.pixelSize: 12
                                }
                            }

                            Repeater {
                                model: window.selectedDevice ? [
                                    { label: qsTr("FRITZ!Box name"), value: window.selectedDevice.fritzName, mono: false },
                                    { label: qsTr("Adapter alias"), value: window.selectedDevice.alias || qsTr("No alias reported"), mono: false },
                                    { label: qsTr("MAC address"), value: window.selectedDevice.mac, mono: true },
                                    { label: qsTr("Firmware"), value: window.selectedDevice.firmware || qsTr("Not reported"), mono: true },
                                    { label: qsTr("Powerline network ID"), value: window.powerlineNetworkLabel(window.selectedDevice), mono: false },
                                    { label: qsTr("Discovered via"), value: window.selectedDevice.direct ? qsTr("LAN") : qsTr("Powerline"), mono: false },
                                    { label: qsTr("LAN interface"), value: window.selectedDevice.interfaces, mono: true }
                                ].filter(detail => detail.value) : []

                                delegate: ColumnLayout {
                                    id: field

                                    required property var modelData

                                    Layout.fillWidth: true
                                    spacing: 4

                                    Label {
                                        text: field.modelData.label
                                        color: window.muted
                                        font.pixelSize: 12
                                    }

                                    TextEdit {
                                        Layout.fillWidth: true
                                        text: field.modelData.value
                                        textFormat: TextEdit.PlainText
                                        readOnly: true
                                        selectByMouse: true
                                        activeFocusOnTab: true
                                        Accessible.name: field.modelData.label
                                        wrapMode: TextEdit.WrapAnywhere
                                        color: window.ink
                                        font.family: field.modelData.mono ? "monospace" : window.font.family
                                        font.pixelSize: 13
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: visibilityNote.implicitHeight + 32
                        radius: 12
                        color: "#e9f1ed"

                        ColumnLayout {
                            id: visibilityNote

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 16
                            spacing: 6

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Visibility")
                                font.bold: true
                                color: window.ink
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Adapters on a separate Powerline network appear if they are reachable over LAN.")
                                wrapMode: Text.Wrap
                                color: window.muted
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }
        }
    }
}
