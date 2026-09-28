pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami

Item {
    id: root
    required property var backend

    readonly property int inset: Kirigami.Units.largeSpacing
    readonly property int gap: Kirigami.Units.smallSpacing
    readonly property bool linked: backend.connected || backend.bleConnected
    readonly property bool hasDevice: backend.paired || linked || backend.usbConnected
    readonly property bool ancsIssue: backend.notificationsEnabled && backend.paired
        && !backend.ancsAvailable && backend.ancsStatus !== "idle"
        && backend.ancsStatus !== "discovering"
    readonly property bool ancsOnlyError: ancsIssue && backend.lastError.length > 0
        && (backend.lastError === backend.ancsGuidance
            || backend.lastError === backend.ancsStatusText)
    property bool showMore: false

    implicitWidth: Kirigami.Units.gridUnit * 20
    implicitHeight: Math.min(Kirigami.Units.gridUnit * 30,
                             Math.max(Kirigami.Units.gridUnit * 10,
                                      body.implicitHeight + 2 * inset))
    Layout.minimumWidth: Kirigami.Units.gridUnit * 15
    Layout.preferredWidth: implicitWidth
    Layout.preferredHeight: implicitHeight

    function connectionLabel() {
        if (!backend.available) return "Сервис не запущен"
        if (linked) return backend.connected && backend.bleConnected
            ? "Bluetooth · BLE" : backend.bleConnected ? "Подключён по BLE" : "Подключён по Bluetooth"
        if (backend.usbConnected) return backend.usbTrusted ? "Подключён по USB" : "Ожидает доверия по USB"
        if (backend.nearby) return "Поблизости"
        return backend.paired ? "Не подключён" : "iPhone не найден"
    }

    function connectionColor() {
        if (linked || backend.usbTrusted) return Kirigami.Theme.positiveTextColor
        if (backend.nearby || backend.usbConnected) return Kirigami.Theme.neutralTextColor
        return Kirigami.Theme.textColor
    }

    QQC2.Dialog {
        id: backupConfirmation
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(root.width - 2 * root.inset, Kirigami.Units.gridUnit * 20)
        modal: true
        focus: true
        title: "Резервная копия"
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: root.backend.startBackup()

        PC3.Label {
            width: backupConfirmation.availableWidth
            wrapMode: Text.WordWrap
            text: "Копия сохранится в Документах. Она может занять много места и "
                + "будет зашифрована только если шифрование резервных копий "
                + "уже включено на iPhone. Данные на телефоне не удаляются."
        }
    }

    QQC2.Dialog {
        id: resumeConfirmation
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(root.width - 2 * root.inset, Kirigami.Units.gridUnit * 20)
        modal: true
        focus: true
        title: "Возобновить музыку?"
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: root.backend.togglePlayback()

        PC3.Label {
            width: resumeConfirmation.availableWidth
            wrapMode: Text.WordWrap
            text: "iPhone может переключить звук с AirPods на ноутбук. "
                + "Если динамики ПК выключены, музыка будет играть без звука. "
                + "Вернуть AirPods можно в меню аудиовыхода iPhone."
        }
    }

    QQC2.Dialog {
        id: reconnectConfirmation
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(root.width - 2 * root.inset, Kirigami.Units.gridUnit * 20)
        modal: true
        focus: true
        title: "Переподключить Bluetooth?"
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: root.backend.reconnectDevice()

        PC3.Label {
            width: reconnectConfirmation.availableWidth
            wrapMode: Text.WordWrap
            text: "Полное подключение может переключить аудиовыход iPhone "
                + "с AirPods на компьютер."
        }
    }

    QQC2.Dialog {
        id: bleConfirmation
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(root.width - 2 * root.inset, Kirigami.Units.gridUnit * 20)
        modal: true
        focus: true
        title: "Подключить BLE?"
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: root.backend.connectBle()

        PC3.Label {
            width: bleConfirmation.availableWidth
            wrapMode: Text.WordWrap
            text: "Это откроет сервис заряда и попробует подключить уведомления. "
                + "На этом iPhone BLE-подключение может переключить аудиовыход "
                + "с AirPods на ноутбук. Вернуть AirPods можно на телефоне."
        }
    }

    QQC2.ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        contentHeight: body.implicitHeight + 2 * root.inset
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

        ColumnLayout {
            id: body
            x: root.inset
            y: root.inset
            width: Math.max(0, scroll.availableWidth - 2 * root.inset)
            spacing: root.inset

            RowLayout {
                Layout.fillWidth: true
                spacing: root.inset

                Kirigami.Icon {
                    source: "phone"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 0

                    PC3.Label {
                        text: root.backend.deviceName || "iPhone"
                        font.weight: Font.DemiBold
                        font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 2
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    PC3.Label {
                        text: root.connectionLabel()
                        color: root.connectionColor()
                        font: Kirigami.Theme.smallFont
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                BatteryItem {
                    visible: root.backend.batteryAvailable
                    level: root.backend.batteryLevel
                    approximate: root.backend.batteryApproximate
                    available: root.backend.batteryAvailable
                }
            }

            ColumnLayout {
                visible: !root.backend.available
                Layout.fillWidth: true
                spacing: root.gap

                PC3.Label {
                    text: "Запустите LinuxIPhone, чтобы видеть состояние телефона."
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                PC3.Label {
                    text: "systemctl --user start linuxiphone-daemon"
                    font: Kirigami.Theme.smallFont
                    wrapMode: Text.WrapAnywhere
                    opacity: 0.7
                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                visible: root.backend.available && !root.hasDevice
                Layout.fillWidth: true
                spacing: root.gap

                PC3.Label {
                    text: "Сопрягите iPhone с компьютером в настройках Bluetooth."
                    wrapMode: Text.WordWrap
                    opacity: 0.8
                    Layout.fillWidth: true
                }
                PC3.Button {
                    text: "Найти iPhone"
                    icon.name: "view-refresh"
                    Layout.fillWidth: true
                    onClicked: root.backend.startScan()
                }
            }

            PC3.Button {
                visible: root.backend.available && root.backend.paired
                    && !root.linked && !root.backend.usbConnected
                text: "Подключить BLE"
                icon.name: "network-connect"
                Layout.fillWidth: true
                onClicked: bleConfirmation.open()
            }

            ColumnLayout {
                visible: root.backend.lastError.length > 0 && !root.ancsOnlyError
                Layout.fillWidth: true
                spacing: root.gap

                RowLayout {
                    Layout.fillWidth: true
                    spacing: root.gap
                    Kirigami.Icon {
                        source: "dialog-warning"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                    }
                    PC3.Label {
                        text: "Требуется внимание"
                        font.weight: Font.DemiBold
                        color: Kirigami.Theme.negativeTextColor
                        Layout.fillWidth: true
                    }
                }
                PC3.Label {
                    text: root.backend.lastError
                    wrapMode: Text.WordWrap
                    font: Kirigami.Theme.smallFont
                    Layout.fillWidth: true
                }
            }

            PC3.ToolButton {
                visible: root.ancsIssue
                text: "Уведомления · Настроить"
                icon.name: "notifications-disabled"
                Layout.fillWidth: true
                onClicked: root.showMore = true
            }

            ColumnLayout {
                visible: root.backend.mediaAvailable
                Layout.fillWidth: true
                spacing: root.gap

                Divider { Layout.fillWidth: true }
                SectionLabel { text: "Сейчас играет" }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: root.inset

                    Kirigami.Icon {
                        source: "media-default-album"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                        Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 0
                        PC3.Label {
                            text: root.backend.mediaTitle || "Без названия"
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        PC3.Label {
                            text: root.backend.mediaArtist || root.backend.mediaPlayerName || "iPhone"
                            font: Kirigami.Theme.smallFont
                            opacity: 0.7
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                PC3.ProgressBar {
                    visible: root.backend.mediaDuration > 0
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, root.backend.mediaDuration)
                    value: root.backend.mediaPosition
                    enabled: false
                }
                RowLayout {
                    visible: root.backend.mediaDuration > 0
                    Layout.fillWidth: true
                    PC3.Label {
                        text: root.backend.formatDuration(root.backend.mediaPosition)
                        font: Kirigami.Theme.smallFont
                        opacity: 0.65
                    }
                    Item { Layout.fillWidth: true }
                    PC3.Label {
                        text: root.backend.formatDuration(root.backend.mediaDuration)
                        font: Kirigami.Theme.smallFont
                        opacity: 0.65
                    }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    PC3.ToolButton {
                        icon.name: "media-skip-backward"
                        text: "Предыдущий"
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: root.backend.previousTrack()
                    }
                    PC3.ToolButton {
                        icon.name: root.backend.mediaStatus === "playing"
                            ? "media-playback-pause" : "media-playback-start"
                        text: root.backend.mediaStatus === "playing" ? "Пауза" : "Воспроизвести"
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: root.backend.mediaStatus === "playing"
                            ? root.backend.togglePlayback() : resumeConfirmation.open()
                    }
                    PC3.ToolButton {
                        icon.name: "media-skip-forward"
                        text: "Следующий"
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: root.backend.nextTrack()
                    }
                }
            }

            ColumnLayout {
                visible: root.backend.notificationCount > 0 || root.backend.ancsAvailable
                Layout.fillWidth: true
                spacing: root.gap

                Divider { Layout.fillWidth: true }
                SectionLabel { text: "Уведомления" }
                NotificationItem {
                    visible: root.backend.notificationCount > 0
                    Layout.fillWidth: true
                    title: root.backend.lastNotificationTitle
                    message: root.backend.lastNotificationMessage
                    app: root.backend.lastNotificationApp
                    category: root.backend.lastNotificationCategory
                    uid: root.backend.lastNotificationUid
                    hasPositiveAction: root.backend.lastNotificationHasPositive
                    hasNegativeAction: root.backend.lastNotificationHasNegative
                    positiveLabel: root.backend.lastNotificationPositiveLabel || "Принять"
                    negativeLabel: root.backend.lastNotificationNegativeLabel || "Отклонить"
                    onPositiveClicked: (uid) => root.backend.performPositiveAction(uid)
                    onNegativeClicked: (uid) => root.backend.performNegativeAction(uid)
                }
                PC3.Label {
                    visible: root.backend.notificationCount === 0
                    text: "Новых уведомлений нет"
                    font: Kirigami.Theme.smallFont
                    opacity: 0.7
                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                visible: root.backend.usbConnected || root.backend.backupPath.length > 0
                Layout.fillWidth: true
                spacing: root.gap

                Divider { Layout.fillWidth: true }
                SectionLabel { text: "USB и резервная копия" }
                PC3.Label {
                    visible: root.backend.usbConnected
                    text: root.backend.usbStatus
                    font: Kirigami.Theme.smallFont
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                PC3.Label {
                    visible: root.backend.backupStatus.length > 0
                    text: root.backend.backupStatus
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                PC3.Label {
                    visible: root.backend.backupPath.length > 0
                    text: root.backend.backupPath
                    font: Kirigami.Theme.smallFont
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                    QQC2.ToolTip.text: text
                    QQC2.ToolTip.visible: backupPathMouse.containsMouse
                    MouseArea {
                        id: backupPathMouse
                        anchors.fill: parent
                        hoverEnabled: true
                    }
                }
                PC3.Button {
                    visible: root.backend.usbTrusted
                    enabled: !root.backend.backupInProgress
                    text: root.backend.backupInProgress ? "Создание копии…" : "Создать резервную копию"
                    icon.name: "document-save"
                    Layout.fillWidth: true
                    onClicked: backupConfirmation.open()
                }
            }

            ColumnLayout {
                visible: root.backend.available
                Layout.fillWidth: true
                spacing: root.gap

                Divider { Layout.fillWidth: true }
                PC3.ToolButton {
                    text: root.showMore ? "Скрыть действия" : "Действия и настройки"
                    icon.name: root.showMore ? "arrow-up" : "configure"
                    Layout.fillWidth: true
                    onClicked: root.showMore = !root.showMore
                }

                ColumnLayout {
                    visible: root.showMore
                    Layout.fillWidth: true
                    spacing: root.gap

                    PC3.Button {
                        text: "Поиск устройств"
                        icon.name: "view-refresh"
                        Layout.fillWidth: true
                        onClicked: root.backend.startScan()
                    }
                    PC3.Button {
                        visible: root.backend.paired && !root.backend.bleConnected
                        text: "Подключить BLE"
                        icon.name: "network-connect"
                        Layout.fillWidth: true
                        onClicked: bleConfirmation.open()
                    }
                    PC3.Button {
                        visible: root.hasDevice
                        enabled: root.backend.bluetoothAddress.length > 0
                        text: "Переподключить Bluetooth"
                        icon.name: "network-connect"
                        Layout.fillWidth: true
                        onClicked: reconnectConfirmation.open()
                    }
                    PC3.Button {
                        visible: root.linked
                        text: "Отключить"
                        icon.name: "network-disconnect"
                        Layout.fillWidth: true
                        onClicked: root.backend.disconnect()
                    }
                    PC3.Button {
                        text: "Принимать экран по AirPlay"
                        icon.name: "video-display"
                        Layout.fillWidth: true
                        onClicked: root.backend.startScreenMirroring()
                    }
                    PC3.Button {
                        visible: root.backend.paired
                        text: "Аудио iPhone на компьютере"
                        icon.name: "audio-speakers"
                        Layout.fillWidth: true
                        onClicked: root.backend.connectPhoneAudio()
                    }
                    PC3.Button {
                        visible: root.backend.paired
                        text: "Подключить режим модема"
                        icon.name: "network-wireless-hotspot"
                        Layout.fillWidth: true
                        onClicked: root.backend.startTethering()
                    }

                    Divider { Layout.fillWidth: true }
                    FeatureRow {
                        text: "Автовосстановление BLE"
                        checked: root.backend.autoReconnect
                        onToggled: (checked) => root.backend.setAutoReconnect(checked)
                    }
                    FeatureRow {
                        text: "Уведомления iPhone"
                        checked: root.backend.notificationsEnabled
                        onToggled: (checked) => root.backend.setNotificationsEnabled(checked)
                    }
                    FeatureRow {
                        text: "Показывать на рабочем столе"
                        checked: root.backend.desktopNotifications
                        onToggled: (checked) => root.backend.setDesktopNotifications(checked)
                    }
                    PC3.Label {
                        visible: root.backend.paired && !root.backend.ancsAvailable
                        text: root.backend.ancsGuidance || root.backend.ancsStatusText
                        wrapMode: Text.WordWrap
                        font: Kirigami.Theme.smallFont
                        opacity: 0.7
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    component Divider: Rectangle {
        implicitHeight: 1
        color: Qt.rgba(Kirigami.Theme.textColor.r,
                       Kirigami.Theme.textColor.g,
                       Kirigami.Theme.textColor.b, 0.14)
    }

    component SectionLabel: PC3.Label {
        font.weight: Font.DemiBold
        Layout.fillWidth: true
    }
}
