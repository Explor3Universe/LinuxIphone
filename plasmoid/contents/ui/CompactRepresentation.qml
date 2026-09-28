import QtQuick
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Item {
    id: root
    required property var backend

    readonly property color stateColor: backend.connected || backend.bleConnected || backend.usbTrusted
        ? Kirigami.Theme.positiveTextColor
        : backend.nearby
            ? Kirigami.Theme.neutralTextColor
            : Kirigami.Theme.textColor
    readonly property bool showBattery: backend.connected && backend.batteryAvailable
    readonly property bool showNotifications: !showBattery && backend.notificationCount > 0
    readonly property bool showMediaHint: !showBattery && !showNotifications && backend.mediaAvailable
    readonly property string batteryBadgeText: String(Math.max(0, Math.min(backend.batteryLevel, 99)))
    readonly property string badgeText: showBattery
        ? batteryBadgeText
        : (showNotifications
            ? (backend.notificationCount > 9 ? "9+" : String(backend.notificationCount))
            : "")

    implicitWidth: Kirigami.Units.gridUnit * 3.2
    implicitHeight: Kirigami.Units.gridUnit * 3.2

    MouseArea {
        id: compactMouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: expanded = !expanded
    }

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                       Kirigami.Theme.backgroundColor.g,
                       Kirigami.Theme.backgroundColor.b, backend.available ? 0.94 : 0.68)
        border.width: 1
        border.color: Qt.rgba(root.stateColor.r, root.stateColor.g, root.stateColor.b,
                              compactMouse.containsMouse ? 0.24 : 0.12)

        Behavior on border.color { ColorAnimation { duration: 150 } }
        Behavior on color { ColorAnimation { duration: 150 } }

        Kirigami.Icon {
            anchors.centerIn: parent
            width: parent.width * 0.58
            height: width
            source: "phone"
            color: backend.available ? root.stateColor : Kirigami.Theme.textColor
            opacity: backend.available ? 0.90 : 0.40
        }

        Rectangle {
            visible: root.badgeText.length > 0
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 3
            implicitWidth: root.showBattery
                ? Math.max(16, badgeLabel.implicitWidth + 6)
                : badgeLabel.implicitWidth + 7
            implicitHeight: badgeLabel.implicitHeight + 3
            radius: 4
            color: root.showBattery
                ? Qt.rgba(root.stateColor.r, root.stateColor.g, root.stateColor.b, 0.20)
                : Kirigami.Theme.negativeTextColor
            border.width: 1
            border.color: root.showBattery
                ? Qt.rgba(root.stateColor.r, root.stateColor.g, root.stateColor.b, 0.28)
                : Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                          Kirigami.Theme.negativeTextColor.g,
                          Kirigami.Theme.negativeTextColor.b, 0.42)

            PC3.Label {
                id: badgeLabel
                anchors.centerIn: parent
                text: root.badgeText
                font.pixelSize: Math.max(Kirigami.Theme.smallFont.pixelSize - 2, 8)
                font.weight: Font.Bold
                color: root.showBattery ? root.stateColor : Kirigami.Theme.highlightedTextColor
                horizontalAlignment: Text.AlignHCenter
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 3
            width: 7
            height: 7
            radius: 3.5
            visible: root.showMediaHint
            color: Kirigami.Theme.highlightColor
            border.width: 1
            border.color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                                  Kirigami.Theme.backgroundColor.g,
                                  Kirigami.Theme.backgroundColor.b, 0.95)
        }

        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 3
            width: 8
            height: 8
            radius: 4
            visible: backend.available
            color: backend.connected || backend.bleConnected || backend.usbTrusted
                ? Kirigami.Theme.positiveTextColor
                : backend.nearby
                    ? Kirigami.Theme.neutralTextColor
                    : Qt.rgba(Kirigami.Theme.textColor.r,
                              Kirigami.Theme.textColor.g,
                              Kirigami.Theme.textColor.b, 0.45)
            border.width: 1
            border.color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                                  Kirigami.Theme.backgroundColor.g,
                                  Kirigami.Theme.backgroundColor.b, 0.95)
        }
    }
}
