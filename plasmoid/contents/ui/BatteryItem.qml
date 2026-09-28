import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Item {
    id: root

    property string label: "iPhone"
    property int level: 0
    property bool available: false
    property bool approximate: false
    property bool charging: false

    readonly property color accentColor: {
        if (!available)
            return Qt.rgba(Kirigami.Theme.textColor.r,
                           Kirigami.Theme.textColor.g,
                           Kirigami.Theme.textColor.b, 0.48)
        if (charging)
            return Kirigami.Theme.positiveTextColor
        if (level <= 10)
            return Kirigami.Theme.negativeTextColor
        if (level <= 25)
            return Kirigami.Theme.neutralTextColor
        return Kirigami.Theme.highlightColor
    }
    readonly property string stateText: {
        if (!available) return "Нет данных";
        if (charging) return "Зарядка";
        if (approximate) return "Оценка уровня";
        return "Точный уровень";
    }
    readonly property string supportText: {
        if (!available) return "BLE-данные появятся после активного соединения";
        if (approximate) return "Показан приблизительный уровень по Bluetooth";
        return "Показан подтвержденный уровень заряда";
    }

    implicitWidth: Math.max(ringSize + 24, labelText.implicitWidth)
    implicitHeight: contentColumn.implicitHeight

    property real ringSize: Kirigami.Units.gridUnit * 6.2
    property real ringWidth: 8
    property real ringRadius: (ringSize - ringWidth) / 2
    property real animatedSweep: root.available ? (Math.max(0, Math.min(root.level, 100)) / 100) * 360 : 0

    Behavior on animatedSweep {
        NumberAnimation { duration: 650; easing.type: Easing.OutCubic }
    }

    ColumnLayout {
        id: contentColumn
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8

        PC3.Label {
            id: labelText
            Layout.alignment: Qt.AlignHCenter
            text: root.label
            font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 1
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
        }

        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.ringSize + 26
            Layout.preferredHeight: root.ringSize + 26

            Rectangle {
                anchors.centerIn: parent
                width: root.ringSize + 24
                height: root.ringSize + 24
                radius: width / 2
                color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b,
                               root.available ? 0.10 : 0.04)
            }

            Rectangle {
                anchors.centerIn: parent
                width: root.ringSize + 4
                height: root.ringSize + 4
                radius: width / 2
                color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                               Kirigami.Theme.backgroundColor.g,
                               Kirigami.Theme.backgroundColor.b, 0.9)
                border.width: 1
                border.color: Qt.rgba(Kirigami.Theme.textColor.r,
                                      Kirigami.Theme.textColor.g,
                                      Kirigami.Theme.textColor.b, 0.06)
            }

            Shape {
                id: ring
                anchors.centerIn: parent
                width: root.ringSize
                height: root.ringSize
                layer.enabled: true
                layer.samples: 8

                ShapePath {
                    strokeColor: Qt.rgba(Kirigami.Theme.textColor.r,
                                         Kirigami.Theme.textColor.g,
                                         Kirigami.Theme.textColor.b, 0.08)
                    strokeWidth: root.ringWidth
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: root.ringSize / 2
                        centerY: root.ringSize / 2
                        radiusX: root.ringRadius
                        radiusY: root.ringRadius
                        startAngle: -90
                        sweepAngle: 360
                    }
                }

                ShapePath {
                    strokeColor: root.accentColor
                    strokeWidth: root.ringWidth
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: root.ringSize / 2
                        centerY: root.ringSize / 2
                        radiusX: root.ringRadius
                        radiusY: root.ringRadius
                        startAngle: -90
                        sweepAngle: root.animatedSweep
                    }
                }

                SequentialAnimation {
                    running: root.charging
                    loops: Animation.Infinite
                    NumberAnimation { target: ring; property: "opacity"; to: 0.72; duration: 900; easing.type: Easing.InOutSine }
                    NumberAnimation { target: ring; property: "opacity"; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
                    onRunningChanged: if (!running) ring.opacity = 1.0
                }
            }

            Column {
                anchors.centerIn: parent
                spacing: 2

                PC3.Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: root.available ? (root.approximate ? "~" : "") + root.level + "%" : "—"
                    font.pixelSize: Kirigami.Units.gridUnit * 1.15
                    font.weight: Font.Bold
                    font.letterSpacing: -0.5
                    color: root.available ? Kirigami.Theme.textColor : Qt.rgba(Kirigami.Theme.textColor.r,
                                                                               Kirigami.Theme.textColor.g,
                                                                               Kirigami.Theme.textColor.b, 0.48)
                }

                PC3.Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: root.stateText
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                    font.weight: Font.Medium
                    color: root.accentColor
                }
            }
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: stateLabel.implicitWidth + 20
            implicitHeight: stateLabel.implicitHeight + 8
            radius: implicitHeight / 2
            color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b,
                           root.available ? 0.14 : 0.08)
            border.width: 1
            border.color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.22)

            PC3.Label {
                id: stateLabel
                anchors.centerIn: parent
                text: root.charging ? "Идет зарядка" : root.stateText
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                font.weight: Font.DemiBold
                color: root.accentColor
            }
        }

        PC3.Label {
            Layout.alignment: Qt.AlignHCenter
            text: root.supportText
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            opacity: 0.56
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Layout.maximumWidth: root.ringSize + 48
        }
    }
}
