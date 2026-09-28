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
            return "Демон не запущен";

        let parts = [];
        parts.push(_backend.connectionState.length > 0
            ? _backend.connectionState
            : (_backend.connected ? "Подключен" : "Не подключен"));

        if (_backend.batteryAvailable)
            parts.push("Заряд: " + (_backend.batteryApproximate ? "~" : "") + _backend.batteryLevel + "%");
        if (_backend.usbConnected)
            parts.push(_backend.usbStatus);
        if (!_backend.connected && _backend.lastSeenAt.length > 0)
            parts.push("Последний контакт: " + _backend.lastSeenAt);
        if (_backend.notificationCount > 0)
            parts.push("Уведомлений: " + _backend.notificationCount);
        if (_backend.notificationsEnabled && !_backend.ancsAvailable && _backend.ancsStatusText.length > 0)
            parts.push("ANCS: " + _backend.ancsStatusText);
        if (_backend.mediaAvailable && _backend.mediaTitle.length > 0)
            parts.push("Сейчас играет: " + _backend.mediaTitle);

        return parts.length > 0 ? parts.join(" · ") : "Статус недоступен";
    }

    badgeText: ""

    compactRepresentation: CompactRepresentation { backend: root.backend }
    fullRepresentation: FullRepresentation { backend: root.backend }
}
