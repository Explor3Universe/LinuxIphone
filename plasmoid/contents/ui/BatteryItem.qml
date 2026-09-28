pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

RowLayout {
    id: root
    property int level: 0
    property bool available: false
    property bool approximate: false

    spacing: Kirigami.Units.smallSpacing / 2

    Kirigami.Icon {
        source: !root.available ? "battery-missing"
            : root.level <= 15 ? "battery-caution"
            : root.level <= 35 ? "battery-low" : "battery-good"
        Layout.preferredWidth: Kirigami.Units.iconSizes.small
        Layout.preferredHeight: Kirigami.Units.iconSizes.small
    }

    PC3.Label {
        text: root.available ? (root.approximate ? "≈" : "") + root.level + "%" : "—"
        font.weight: Font.DemiBold
    }
}
