pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

PlasmoidItem {
    id: root

    property alias backend: _backend
    DbusBackend { id: _backend }

    Plasmoid.status: _backend.connected || _backend.bleConnected || _backend.usbConnected || _backend.nearby || _backend.mediaAvailable
        ? PlasmaCore.Types.ActiveStatus
        : PlasmaCore.Types.PassiveStatus

    Plasmoid.icon: "phone"

    toolTipMainText: _backend.deviceName.length > 0 ? _backend.deviceName : "LinuxIPhone"
    toolTipSubText: {
        if (!_backend.available)
            return "Сервис не запущен";

        let parts = [];
        if (_backend.connected || _backend.bleConnected)
            parts.push("Подключён");
        else if (_backend.usbConnected)
            parts.push("Подключён по USB");
        else if (_backend.nearby)
            parts.push("Поблизости");
        else
            parts.push("Не подключён");
        if (_backend.batteryAvailable)
            parts.push((_backend.batteryApproximate ? "≈" : "") + _backend.batteryLevel + "%");
        if (_backend.backupInProgress)
            parts.push("Создаётся резервная копия");
        return parts.join(" · ");
    }

    badgeText: ""

    compactRepresentation: CompactRepresentation {
        backend: root.backend
        onActivated: root.expanded = !root.expanded
    }
    fullRepresentation: FullRepresentation { backend: root.backend }
}
