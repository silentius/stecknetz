pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: map

    required property var devices
    required property string interfaceLabel
    required property string selectedMac
    required property bool scanning
    required property bool needsLanPermission
    required property bool requestingLanPermission
    required property string error

    signal deviceSelected(string mac)
    signal lanPermissionRequested()

    readonly property color ink: "#172d38"
    readonly property color muted: "#576c76"
    readonly property color accent: "#147466"
    readonly property int columns: width >= 735 ? 3 : width >= 480 ? 2 : 1
    readonly property int cardHeight: 112
    readonly property int rowPitch: cardHeight + 20
    readonly property int firstCardY: height < 255 ? 104 : 126
    readonly property int sideInset: 33
    readonly property int gap: 12
    readonly property real cardWidth: (viewport.width - 2 * sideInset - (columns - 1) * gap) / columns
    readonly property int rows: Math.ceil(devices.length / columns)

    onRowsChanged: paths.requestPaint()
    onColumnsChanged: paths.requestPaint()
    onFirstCardYChanged: paths.requestPaint()

    Canvas {
        id: paths

        anchors.fill: parent

        onPaint: {
            const c = getContext("2d")
            const offset = viewport.contentY
            c.reset()
            c.fillStyle = "#d2dedb"
            for (let x = 14; x < width; x += 16) {
                for (let y = 12 - offset % 16; y < height; y += 16) {
                    c.fillRect(x, y, 1.3, 1.3)
                }
            }

            const center = width / 2
                const hostBottom = hostCard.y + hostCard.height
            c.translate(0, -offset)
            c.strokeStyle = "#98b6ac"
            c.lineWidth = 1.5
            c.beginPath()
            if (map.rows === 0) {
                c.setLineDash([3, 4])
                    c.moveTo(center, hostBottom)
                    c.lineTo(center, map.firstCardY - 14)
            } else {
                const rail = map.sideInset - 14
                const firstBranch = map.firstCardY - 16
                    c.moveTo(center, hostBottom)
                c.lineTo(center, firstBranch)
                c.lineTo(rail, firstBranch)
                c.lineTo(rail, firstBranch + (map.rows - 1) * map.rowPitch)
                const firstRow = Math.max(0, Math.floor((offset - firstBranch) / map.rowPitch))
                const endRow = Math.min(map.rows, 1 + Math.ceil((offset + height - firstBranch) / map.rowPitch))
                for (let row = firstRow; row < endRow; ++row) {
                    const y = firstBranch + row * map.rowPitch
                    const count = Math.min(map.columns, map.devices.length - row * map.columns)
                    for (let column = 0; column < count; ++column) {
                        const x = map.sideInset + map.cardWidth / 2 + column * (map.cardWidth + map.gap)
                        c.moveTo(rail, y)
                        c.lineTo(x, y)
                        c.lineTo(x, y + 16)
                    }
                }
            }
            c.stroke()
        }
    }

    Flickable {
        id: viewport

        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, map.firstCardY + (map.rows > 0
            ? (map.rows - 1) * map.rowPitch + map.cardHeight : emptyCard.height) + 14)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        onContentYChanged: paths.requestPaint()

        Rectangle {
            id: hostCard

            anchors.horizontalCenter: parent.horizontalCenter
            y: map.height < 255 ? 14 : 24
            width: Math.min(238, viewport.width - 30)
            height: 60
            radius: 11
            color: "#173d40"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 11

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    radius: 8
                    color: "#285252"

                    Glyph {
                        anchors.centerIn: parent
                        kind: "computer"
                        ink: "#d5eee3"
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Label {
                        text: qsTr("Dieser Rechner")
                        color: "#ffffff"
                        font.pixelSize: 15
                        font.bold: true
                    }

                    Label {
                        Layout.fillWidth: true
                        text: map.interfaceLabel
                        color: "#c5e1d7"
                        elide: Text.ElideRight
                        font.pixelSize: 12
                    }
                }
            }
        }

        Repeater {
            model: map.devices
            onCountChanged: paths.requestPaint()

            delegate: Button {
                id: node

                required property var modelData
                required property int index

                readonly property bool selected: modelData.mac === map.selectedMac
                readonly property color nodeAccent: modelData.direct ? map.accent : "#4c6493"
                readonly property string displayName: modelData.localName || modelData.fritzName
                                                      || modelData.alias || modelData.name
                readonly property var powerlineNetworks: modelData.networks || []
                readonly property bool hasFactoryNetwork: powerlineNetworks.some(network => network.factory)
                readonly property string networkLabel: powerlineNetworks.length === 0 ? qsTr("Netz unbekannt")
                    : powerlineNetworks.length === 1 ? qsTr("Netz %1").arg(powerlineNetworks[0].number)
                    : qsTr("Netze %1").arg(powerlineNetworks.map(network => network.number).join(", "))
                readonly property string linkLabel: modelData.direct ? qsTr("Per LAN erreichbar")
                                                                      : qsTr("Über Powerline gemeldet")

                x: map.sideInset + (index % map.columns) * (map.cardWidth + map.gap)
                y: map.firstCardY + Math.floor(index / map.columns) * map.rowPitch
                width: map.cardWidth
                height: map.cardHeight
                padding: 11
                hoverEnabled: true

                Accessible.name: displayName + " " + modelData.mac
                Accessible.description: [linkLabel, networkLabel, networkType.text].filter(Boolean).join(". ")
                ToolTip.visible: (hovered || activeFocus) && networkText.truncated
                ToolTip.text: networkLabel
                onClicked: map.deviceSelected(modelData.mac)
                onActiveFocusChanged: {
                    if (activeFocus) {
                        const bottom = y + height + 10 - viewport.height
                        viewport.contentY = Math.max(0, Math.min(Math.max(bottom, viewport.contentY), y - 10))
                    }
                }

                background: Rectangle {
                    radius: 10
                    color: node.selected ? "#f3fbf7" : "#ffffff"
                    border.color: node.selected || node.activeFocus ? node.nodeAccent
                                   : node.hovered ? "#a0b7ad" : "#cddcd7"
                    border.width: node.selected || node.activeFocus ? 2 : 1
                }

                contentItem: ColumnLayout {
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 33
                            Layout.preferredHeight: 33
                            color: node.modelData.direct ? "#e4f2eb" : "#e9eef8"
                            radius: 7

                            Glyph {
                                anchors.centerIn: parent
                                width: 21
                                height: 21
                                kind: "adapter"
                                ink: node.nodeAccent
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: node.displayName
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: map.ink
                                font.bold: true
                                font.pixelSize: 14
                            }

                            Label {
                                Layout.fillWidth: true
                                text: node.modelData.mac
                                elide: Text.ElideRight
                                color: map.muted
                                font.family: "monospace"
                                font.pixelSize: 11
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: node.linkLabel
                        elide: Text.ElideRight
                        color: node.nodeAccent
                        font.pixelSize: 12
                        font.bold: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 25
                        radius: 5
                        color: node.hasFactoryNetwork ? "#f6eadb"
                               : node.powerlineNetworks.length > 0 ? "#e3f0e9" : "#edf1f0"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            spacing: 5

                            Glyph {
                                Layout.preferredWidth: 15
                                Layout.preferredHeight: 15
                                visible: node.powerlineNetworks.length > 0
                                kind: "lock"
                                ink: networkText.color
                            }

                            Label {
                                id: networkText

                                Layout.fillWidth: true
                                text: node.networkLabel
                                elide: Text.ElideRight
                                color: node.hasFactoryNetwork ? "#734617"
                                       : node.powerlineNetworks.length > 0 ? "#215e51" : map.muted
                                font.pixelSize: 12
                                font.bold: node.powerlineNetworks.length > 0
                            }

                            Label {
                                id: networkType

                                visible: text.length > 0
                                text: node.hasFactoryNetwork ? qsTr("Werkskennung")
                                      : node.powerlineNetworks.length > 0 ? qsTr("AES-128") : ""
                                color: networkText.color
                                font.pixelSize: 11
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            id: emptyCard

            anchors.horizontalCenter: parent.horizontalCenter
            y: map.firstCardY
            width: Math.min(350, viewport.width - 48)
            height: emptyMessage.implicitHeight + 36
            visible: map.devices.length === 0
            radius: 11
            color: "#ffffff"
            border.color: "#d8e2de"

            ColumnLayout {
                id: emptyMessage

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 7

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: map.scanning ? qsTr("Suche nach Powerline-Adaptern")
                          : map.needsLanPermission ? qsTr("LAN-Zugriff für die Suche")
                          : map.error ? qsTr("Suche nicht verfügbar") : qsTr("Keine Adapter gefunden")
                    color: map.ink
                    wrapMode: Text.Wrap
                    font.pixelSize: 17
                    font.bold: true
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: map.scanning ? qsTr("Warte auf Antworten aus dem lokalen Netz.")
                          : map.requestingLanPermission ? qsTr("Bestätige die Freigabe im Systemdialog.")
                          : map.error || qsTr("Prüfe die LAN-Verbindung zum Powerline-Netz und suche erneut.")
                    color: map.muted
                    wrapMode: Text.Wrap
                    font.pixelSize: 13
                }

                Button {
                    id: grantButton

                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 5
                    visible: map.needsLanPermission && !map.scanning
                    enabled: !map.requestingLanPermission
                    text: qsTr("LAN-Zugriff freigeben")
                    onClicked: map.lanPermissionRequested()
                    hoverEnabled: true
                    padding: 9
                    horizontalPadding: 13

                    background: Rectangle {
                        radius: 8
                        color: !grantButton.enabled ? "#e0e9e4" : grantButton.down ? "#0e5a50"
                               : grantButton.hovered ? "#116c61" : map.accent
                        border.color: "#87c9b8"
                        border.width: grantButton.activeFocus ? 2 : 0
                    }

                    contentItem: Label {
                        text: grantButton.text
                        color: grantButton.enabled ? "#ffffff" : "#425e58"
                        font.bold: true
                    }
                }
            }
        }
    }
}
