import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Rectangle {
    id: root

    property string title: ""
    property string message: ""
    property string app: ""
    property string category: ""
    property int uid: 0
    property bool hasPositiveAction: false
    property bool hasNegativeAction: false
    property string positiveLabel: "Принять"
    property string negativeLabel: "Отклонить"

    readonly property bool isCall: category === "IncomingCall" || category === "Входящий звонок"
    readonly property bool actionable: hasPositiveAction || hasNegativeAction
    readonly property color accentColor: {
        if (isCall) return Kirigami.Theme.positiveTextColor;
        switch (category) {
        case "MissedCall":
        case "Пропущенный звонок":
            return Kirigami.Theme.negativeTextColor;
        case "Email":
        case "Почта":
            return "#007AFF";
        case "Social":
        case "Соцсети":
            return "#22A07A";
        case "Schedule":
        case "Календарь":
            return "#E39A1F";
        case "News":
        case "Новости":
            return "#D24B64";
        default:
            return Kirigami.Theme.highlightColor;
        }
    }

    signal positiveClicked(int uid)
    signal negativeClicked(int uid)

    Layout.fillWidth: true
    implicitHeight: contentColumn.implicitHeight + 28
    radius: 16
    color: isCall
        ? Qt.rgba(accentColor.r, accentColor.g, accentColor.b, 0.12)
        : Qt.rgba(Kirigami.Theme.backgroundColor.r,
                  Kirigami.Theme.backgroundColor.g,
                  Kirigami.Theme.backgroundColor.b, 0.56)
    border.width: 1
    border.color: Qt.rgba(accentColor.r, accentColor.g, accentColor.b, isCall ? 0.30 : 0.16)

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 4
        radius: 2
        color: root.accentColor
        opacity: 0.85
    }

    ColumnLayout {
        id: contentColumn
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 16
        anchors.topMargin: 14
        anchors.bottomMargin: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                radius: 10
                color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.14)

                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 14
                    height: 14
                    source: {
                        if (root.isCall) return "call-start";
                        switch (root.category) {
                        case "MissedCall":
                        case "Пропущенный звонок":
                            return "call-start";
                        case "Email":
                        case "Почта":
                            return "mail-message";
                        case "Social":
                        case "Соцсети":
                            return "user-available";
                        case "Schedule":
                        case "Календарь":
                            return "x-office-calendar";
                        case "News":
                        case "Новости":
                            return "news-subscribe";
                        default:
                            return "notifications";
                        }
                    }
                    color: root.accentColor
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                PC3.Label {
                    text: root.app.length > 0 ? root.app : "iPhone"
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                    font.weight: Font.DemiBold
                    opacity: 0.62
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                PC3.Label {
                    visible: root.category.length > 0
                    text: root.category
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                    opacity: 0.42
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Rectangle {
                visible: root.isCall
                implicitWidth: callLabel.implicitWidth + 14
                implicitHeight: callLabel.implicitHeight + 6
                radius: implicitHeight / 2
                color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.14)

                PC3.Label {
                    id: callLabel
                    anchors.centerIn: parent
                    text: "Звонок"
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                    font.weight: Font.Bold
                    color: root.accentColor
                }
            }
        }

        PC3.Label {
            visible: root.title.length > 0
            text: root.title
            font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 2
            font.weight: Font.Bold
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        PC3.Label {
            visible: root.message.length > 0
            text: root.message
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            opacity: 0.72
            wrapMode: Text.WordWrap
            maximumLineCount: 4
            elide: Text.ElideRight
            lineHeight: 1.28
            Layout.fillWidth: true
        }

        Rectangle {
            visible: root.actionable
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Qt.rgba(Kirigami.Theme.textColor.r,
                           Kirigami.Theme.textColor.g,
                           Kirigami.Theme.textColor.b, 0.08)
        }

        RowLayout {
            visible: root.actionable
            Layout.fillWidth: true
            spacing: 8

            ActionSurface {
                visible: root.hasPositiveAction
                Layout.fillWidth: true
                label: root.positiveLabel
                accentColor: root.isCall ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.highlightColor
                filled: root.isCall
                onClicked: root.positiveClicked(root.uid)
            }

            ActionSurface {
                visible: root.hasNegativeAction
                Layout.fillWidth: true
                label: root.negativeLabel
                accentColor: root.isCall ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                filled: root.isCall
                destructive: root.isCall
                onClicked: root.negativeClicked(root.uid)
            }
        }
    }

    component ActionSurface: Rectangle {
        property string label: ""
        property color accentColor: Kirigami.Theme.highlightColor
        property bool filled: false
        property bool destructive: false
        signal clicked()

        implicitHeight: buttonLabel.implicitHeight + 16
        radius: 10
        color: filled
            ? accentColor
            : Qt.rgba(accentColor.r, accentColor.g, accentColor.b, destructive ? 0.12 : 0.10)
        border.width: filled ? 0 : 1
        border.color: Qt.rgba(accentColor.r, accentColor.g, accentColor.b, 0.20)

        PC3.Label {
            id: buttonLabel
            anchors.centerIn: parent
            text: parent.label
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.DemiBold
            color: parent.filled ? Kirigami.Theme.highlightedTextColor : parent.accentColor
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
            onPressed: parent.scale = 0.98
            onReleased: parent.scale = 1.0
        }

        Behavior on scale { NumberAnimation { duration: 90 } }
    }
}
