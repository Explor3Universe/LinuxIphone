pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3

RowLayout {
    id: root
    property string text: ""
    property bool checked: false
    signal toggled(bool checked)

    spacing: 8
    Layout.fillWidth: true

    PC3.Label {
        text: root.text
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
    PC3.Switch {
        checked: root.checked
        Accessible.name: root.text
        onToggled: root.toggled(checked)
    }
}
