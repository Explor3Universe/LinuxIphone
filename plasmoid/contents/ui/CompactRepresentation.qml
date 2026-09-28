pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Item {
    id: root
    required property var backend
    signal activated()

    implicitWidth: Kirigami.Units.gridUnit * 2
    implicitHeight: Kirigami.Units.gridUnit * 2

    Rectangle {
        id: phoneShape
        anchors.centerIn: parent
        width: Math.min(root.width, root.height) * 0.46
        height: Math.min(root.width, root.height) * 0.68
        radius: Math.max(2, width * 0.16)
        color: "transparent"
        border.width: Math.max(1, Math.round(width * 0.1))
        border.color: Kirigami.Theme.textColor
        opacity: root.backend.available ? 1 : 0.5

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: Math.max(3, phoneShape.height * 0.13)
            width: phoneShape.width * 0.34
            height: Math.max(1, phoneShape.border.width / 2)
            radius: height / 2
            color: phoneShape.border.color
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Math.max(2, phoneShape.height * 0.1)
            width: Math.max(2, phoneShape.width * 0.12)
            height: width
            radius: width / 2
            color: phoneShape.border.color
        }
    }

    Rectangle {
        visible: root.backend.available
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 2
        width: Math.max(6, Math.min(root.width, root.height) * 0.18)
        height: width
        radius: width / 2
        color: root.backend.connected || root.backend.bleConnected || root.backend.usbTrusted
            ? Kirigami.Theme.positiveTextColor
            : root.backend.nearby || root.backend.usbConnected
                ? Kirigami.Theme.neutralTextColor
                : Kirigami.Theme.disabledTextColor
        border.width: 1
        border.color: Kirigami.Theme.backgroundColor
    }

    PC3.Label {
        visible: root.width >= Kirigami.Units.gridUnit * 2.5
            && root.backend.batteryAvailable
        anchors.right: parent.right
        anchors.top: parent.top
        text: root.backend.batteryLevel + "%"
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
        font.weight: Font.DemiBold
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.activated()
    }
}
