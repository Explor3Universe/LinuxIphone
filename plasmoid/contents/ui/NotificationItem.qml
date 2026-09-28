pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

ColumnLayout {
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

    signal positiveClicked(int uid)
    signal negativeClicked(int uid)

    spacing: Kirigami.Units.smallSpacing

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
        Kirigami.Icon {
            source: root.category === "Входящий звонок" ? "call-start" : "notifications"
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
        }
        PC3.Label {
            text: root.app || root.category || "iPhone"
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    PC3.Label {
        text: root.title || root.category || "Уведомление"
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
    PC3.Label {
        visible: root.message.length > 0
        text: root.message
        wrapMode: Text.WordWrap
        maximumLineCount: 3
        elide: Text.ElideRight
        opacity: 0.8
        Layout.fillWidth: true
    }

    RowLayout {
        visible: root.hasPositiveAction || root.hasNegativeAction
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
        PC3.Button {
            visible: root.hasPositiveAction
            text: root.positiveLabel
            Layout.fillWidth: true
            onClicked: root.positiveClicked(root.uid)
        }
        PC3.Button {
            visible: root.hasNegativeAction
            text: root.negativeLabel
            Layout.fillWidth: true
            onClicked: root.negativeClicked(root.uid)
        }
    }
}
