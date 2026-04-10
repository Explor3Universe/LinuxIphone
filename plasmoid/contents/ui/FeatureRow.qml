import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Rectangle {
    id: root

    property string text: ""
    property bool checked: false
    signal toggled(bool checked)

    Layout.fillWidth: true
    implicitHeight: rowLayout.implicitHeight + 18
    radius: 12
    color: rowMouse.containsMouse
        ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                  Kirigami.Theme.highlightColor.g,
                  Kirigami.Theme.highlightColor.b, 0.08)
        : Qt.rgba(Kirigami.Theme.textColor.r,
                  Kirigami.Theme.textColor.g,
                  Kirigami.Theme.textColor.b, 0.02)
    border.width: 1
    border.color: rowMouse.containsMouse
        ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                  Kirigami.Theme.highlightColor.g,
                  Kirigami.Theme.highlightColor.b, 0.16)
        : Qt.rgba(Kirigami.Theme.textColor.r,
                  Kirigami.Theme.textColor.g,
                  Kirigami.Theme.textColor.b, 0.05)

    RowLayout {
        id: rowLayout
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 12
        anchors.topMargin: 9
        anchors.bottomMargin: 9
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1

            PC3.Label {
                text: root.text
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                font.weight: Font.Medium
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            PC3.Label {
                text: root.checked ? "Включено" : "Выключено"
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                opacity: 0.46
            }
        }

        PC3.Switch {
            checked: root.checked
            opacity: 0.95
        }
    }

    MouseArea {
        id: rowMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }

    Behavior on color { ColorAnimation { duration: 140 } }
    Behavior on border.color { ColorAnimation { duration: 140 } }
}
