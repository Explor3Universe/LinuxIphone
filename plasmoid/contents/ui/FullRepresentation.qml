pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.components as PC3
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: root
    required property var backend

    readonly property int spaceXs: 4
    readonly property int spaceS: 8
    readonly property int spaceM: 12
    readonly property int spaceL: 16
    readonly property int spaceXl: 24
    readonly property int radiusS: 10
    readonly property int radiusM: 16
    readonly property int radiusL: 22

    readonly property color panelColor: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                                                Kirigami.Theme.backgroundColor.g,
                                                Kirigami.Theme.backgroundColor.b, 0.82)
    readonly property color elevatedPanelColor: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                                                        Kirigami.Theme.backgroundColor.g,
                                                        Kirigami.Theme.backgroundColor.b, 0.94)
    readonly property color borderColor: Qt.rgba(Kirigami.Theme.textColor.r,
                                                 Kirigami.Theme.textColor.g,
                                                 Kirigami.Theme.textColor.b, 0.08)
    readonly property color softColor: Qt.rgba(Kirigami.Theme.textColor.r,
                                               Kirigami.Theme.textColor.g,
                                               Kirigami.Theme.textColor.b, 0.05)
    readonly property color connectedTone: Qt.rgba(0.16, 0.62, 0.45, 0.16)
    readonly property color nearbyTone: Qt.rgba(0.86, 0.62, 0.18, 0.16)
    readonly property color offlineTone: Qt.rgba(Kirigami.Theme.textColor.r,
                                                 Kirigami.Theme.textColor.g,
                                                 Kirigami.Theme.textColor.b, 0.08)
    readonly property color errorTone: Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                                               Kirigami.Theme.negativeTextColor.g,
                                               Kirigami.Theme.negativeTextColor.b, 0.12)

    readonly property bool hasPresenceData: backend.connected
        || backend.usbConnected
        || backend.nearby
        || backend.batteryAvailable
        || backend.lastSeenAt.length > 0
    readonly property bool hasActivityData: backend.iphoneActivity.length > 0
        || backend.tetherBattery >= 0
        || backend.iphoneClipboardActive
        || backend.airDropActive
        || backend.findMyBeaconSeen
        || backend.iphoneWifiEnabled
        || backend.iphoneAirpodsConnected
    readonly property bool hasSignalData: backend.rssi > -100
    readonly property bool daemonMissing: !backend.available
    readonly property bool quietState: backend.available
        && !backend.connected
        && !backend.nearby
        && !backend.usbConnected
        && !backend.mediaAvailable
        && !backend.batteryAvailable
        && backend.notificationCount === 0
        && backend.lastError.length === 0

    function statusAccent() {
        if (backend.connected || backend.bleConnected) return Kirigami.Theme.positiveTextColor;
        if (backend.usbTrusted) return Kirigami.Theme.positiveTextColor;
        if (backend.nearby) return Kirigami.Theme.neutralTextColor;
        return Kirigami.Theme.textColor;
    }

    function statusTone() {
        if (backend.connected || backend.bleConnected) return connectedTone;
        if (backend.usbTrusted) return connectedTone;
        if (backend.nearby) return nearbyTone;
        return offlineTone;
    }

    function statusLabel() {
        if (backend.connected || backend.bleConnected) return "Подключен";
        if (backend.usbConnected) return "По USB";
        if (backend.nearby) return "Рядом";
        return "Не в сети";
    }

    function statusNarrative() {
        if (!backend.available)
            return "Демон не запущен";
        if (backend.usbConnected && !backend.connected)
            return backend.usbStatus;
        if (backend.connectionState.length > 0)
            return backend.connectionState;
        if (backend.connected)
            return "iPhone подключен и готов к работе";
        if (backend.nearby)
            return "Устройство рядом, но активное соединение не установлено";
        return "Подключите iPhone по Bluetooth, чтобы открыть расширенные функции";
    }

    Layout.minimumWidth: Kirigami.Units.gridUnit * 24
    Layout.minimumHeight: Kirigami.Units.gridUnit * 22
    Layout.preferredWidth: Kirigami.Units.gridUnit * 25
    Layout.preferredHeight: Kirigami.Units.gridUnit * 36
    spacing: 0

    Item {
        Layout.preferredWidth: 0
        Layout.preferredHeight: 0

    QQC2.Dialog {
        id: backupConfirmation
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 380)
        modal: true
        focus: true
        title: "Резервная копия iPhone"
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: root.backend.startBackup()

        PC3.Label {
            width: backupConfirmation.availableWidth
            wrapMode: Text.WordWrap
            text: "Копия будет создана в папке Документы/LinuxIPhone/Backups. "
                + "Это может занять время и много места. Если шифрование резервных "
                + "копий на iPhone не включено, копия может быть НЕ зашифрована. "
                + "Данные не удаляются с телефона."
        }
    }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: headerContent.implicitHeight + root.spaceXl * 2
        radius: root.radiusL
        color: root.elevatedPanelColor
        border.width: 1
        border.color: root.borderColor
        clip: true

        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(root.statusAccent().r, root.statusAccent().g, root.statusAccent().b, 0.20) }
            GradientStop { position: 0.55; color: Qt.rgba(root.statusAccent().r, root.statusAccent().g, root.statusAccent().b, 0.06) }
            GradientStop { position: 1.0; color: root.elevatedPanelColor }
        }

        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            width: parent.width * 0.42
            height: parent.height * 0.9
            radius: width / 2
            color: Qt.rgba(root.statusAccent().r, root.statusAccent().g, root.statusAccent().b, 0.10)
            rotation: -18
            x: parent.width * 0.62
            y: -parent.height * 0.2
        }

        ColumnLayout {
            id: headerContent
            anchors.fill: parent
            anchors.margins: root.spaceXl
            spacing: root.spaceM

            RowLayout {
                Layout.fillWidth: true
                spacing: root.spaceL

                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: root.radiusM
                    color: Qt.rgba(root.statusAccent().r, root.statusAccent().g, root.statusAccent().b, 0.16)
                    border.width: 1
                    border.color: Qt.rgba(root.statusAccent().r, root.statusAccent().g, root.statusAccent().b, 0.22)

                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        source: "phone"
                        color: root.statusAccent()
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    PC3.Label {
                        text: "LINUXIPHONE"
                        font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                        font.weight: Font.Bold
                        font.letterSpacing: 1.4
                        opacity: 0.55
                    }

                    PC3.Label {
                        text: backend.deviceName.length > 0 ? backend.deviceName : "iPhone"
                        font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 6
                        font.weight: Font.Bold
                        font.letterSpacing: -0.4
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    PC3.Label {
                        text: root.statusNarrative()
                        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                        wrapMode: Text.WordWrap
                        opacity: 0.68
                        Layout.fillWidth: true
                    }
                }

                StatusChip {
                    text: root.statusLabel()
                    accentColor: root.statusAccent()
                    fillColor: root.statusTone()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: root.spaceS

                InfoChip {
                    visible: backend.batteryAvailable
                    label: "Заряд"
                    value: (backend.batteryApproximate ? "~" : "") + backend.batteryLevel + "%"
                }

                InfoChip {
                    visible: backend.mediaAvailable
                    label: "Медиа"
                    value: backend.mediaTitle.length > 0 ? backend.mediaTitle : backend.mediaStatusText
                    Layout.fillWidth: true
                }

                    InfoChip {
                        visible: !backend.connected && backend.lastSeenAt.length > 0
                    label: "Последний контакт"
                    value: backend.lastSeenAt
                }
            }
        }
    }

    PlasmaExtras.PlaceholderMessage {
        visible: root.daemonMissing
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: root.spaceXl
        Layout.rightMargin: root.spaceXl
        iconName: "network-disconnect-symbolic"
        text: "Демон LinuxIPhone не запущен"
        explanation: "Запустите `systemctl --user start linuxiphone-daemon`, чтобы получить доступ к аккумулятору, медиа и уведомлениям."
    }

    QQC2.ScrollView {
        visible: !root.daemonMissing
        Layout.fillWidth: true
        Layout.fillHeight: true
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff
        contentWidth: availableWidth

        ColumnLayout {
            width: parent.width
            spacing: root.spaceL

            Item { Layout.preferredHeight: root.spaceL }

            GlassCard {
                visible: backend.lastError.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.errorTone
                strokeColor: Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                                     Kirigami.Theme.negativeTextColor.g,
                                     Kirigami.Theme.negativeTextColor.b, 0.24)

                RowLayout {
                    width: parent.width
                    spacing: root.spaceM

                    Kirigami.Icon {
                        source: "dialog-warning-symbolic"
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                        color: Kirigami.Theme.negativeTextColor
                    }
                    InfoChip {
                        visible: backend.usbConnected
                        label: "USB"
                        value: backend.usbTrusted ? "Доверен" : "Ожидает доверия"
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        PC3.Label {
                            text: "Требуется внимание"
                            font.weight: Font.DemiBold
                        }

                        PC3.Label {
                            text: backend.lastError
                            wrapMode: Text.WordWrap
                            opacity: 0.78
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            GlassCard {
                visible: root.hasPresenceData
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                RowLayout {
                    width: parent.width
                    spacing: root.spaceL

                    BatteryItem {
                        Layout.alignment: Qt.AlignTop
                        level: backend.batteryLevel
                        available: backend.batteryAvailable
                        approximate: backend.batteryApproximate
                        label: backend.deviceName.length > 0 ? backend.deviceName : "iPhone"
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: root.spaceM

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            SectionTitle { text: "Устройство" }

                            PC3.Label {
                                text: backend.connectionState.length > 0 ? backend.connectionState : root.statusLabel()
                                font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 2
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            PC3.Label {
                                text: backend.connected
                                    ? "Активные функции работают через Bluetooth и BLE"
                                    : backend.nearby
                                        ? "iPhone рядом и может быстро вернуться в активное состояние"
                                        : "Сейчас устройство не отвечает по Bluetooth"
                                opacity: 0.65
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            rowSpacing: root.spaceS
                            columnSpacing: root.spaceS

                            MetricTile {
                                label: "Сигнал"
                                value: root.hasSignalData ? backend.rssi + " dBm" : "Нет данных"
                            }

                            MetricTile {
                                label: "BLE"
                                value: backend.bleConnected ? "Активен" : "Неактивен"
                            }

                            MetricTile {
                                label: "Последний контакт"
                                value: backend.lastSeenAt.length > 0 ? backend.lastSeenAt : "Неизвестно"
                            }

                            MetricTile {
                                label: "Уведомления"
                                value: backend.ancsAvailable ? "Готовы" : "Недоступны"
                            }
                            MetricTile {
                                label: "USB"
                                value: backend.usbStatus.length > 0 ? backend.usbStatus : "Не проверен"
                            }
                        }
                    }
                }
            }

            GlassCard {
                visible: root.quietState
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.softColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceM

                    Kirigami.Icon {
                        source: "network-disconnect-symbolic"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        opacity: 0.45
                    }

                    PC3.Label {
                        text: "Подключение не активно"
                        font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 2
                        font.weight: Font.DemiBold
                        Layout.alignment: Qt.AlignHCenter
                    }

                    PC3.Label {
                        text: "Откройте настройки Bluetooth на компьютере и iPhone, чтобы вернуть полный набор функций."
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        opacity: 0.62
                        Layout.fillWidth: true
                    }
                }
            }

            GlassCard {
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        SectionTitle {
                            text: "Сейчас играет"
                            Layout.fillWidth: true
                        }

                        StatusChip {
                            text: backend.mediaAvailable ? backend.mediaStatusText : "Ожидание"
                            accentColor: backend.mediaAvailable ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                            fillColor: backend.mediaAvailable
                                ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                                          Kirigami.Theme.highlightColor.g,
                                          Kirigami.Theme.highlightColor.b, 0.12)
                                : root.softColor
                        }
                    }

                    ColumnLayout {
                        visible: backend.mediaAvailable
                        Layout.fillWidth: true
                        spacing: root.spaceM

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: root.spaceM

                            Rectangle {
                                Layout.preferredWidth: 60
                                Layout.preferredHeight: 60
                                radius: root.radiusM
                                color: Qt.rgba(Kirigami.Theme.highlightColor.r,
                                               Kirigami.Theme.highlightColor.g,
                                               Kirigami.Theme.highlightColor.b, 0.14)

                                Kirigami.Icon {
                                    anchors.centerIn: parent
                                    width: 26
                                    height: 26
                                    source: "media-default-album"
                                    color: Kirigami.Theme.highlightColor
                                    opacity: 0.82
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3

                                PC3.Label {
                                    text: backend.mediaTitle.length > 0 ? backend.mediaTitle : "Без названия"
                                    font.pixelSize: Kirigami.Theme.defaultFont.pixelSize + 3
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                PC3.Label {
                                    text: backend.mediaArtist.length > 0
                                        ? backend.mediaArtist
                                        : "Исполнитель не указан"
                                    opacity: 0.7
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                PC3.Label {
                                    visible: backend.mediaAlbum.length > 0 || backend.mediaPlayerName.length > 0
                                    text: [backend.mediaAlbum, backend.mediaPlayerName].filter(Boolean).join(" · ")
                                    opacity: 0.48
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        ColumnLayout {
                            visible: backend.mediaDuration > 0
                            Layout.fillWidth: true
                            spacing: root.spaceXs

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 6
                                radius: 3
                                color: Qt.rgba(Kirigami.Theme.textColor.r,
                                               Kirigami.Theme.textColor.g,
                                               Kirigami.Theme.textColor.b, 0.08)

                                Rectangle {
                                    width: backend.mediaDuration > 0
                                        ? parent.width * Math.min(backend.mediaPosition / backend.mediaDuration, 1.0)
                                        : 0
                                    height: parent.height
                                    radius: parent.radius
                                    color: Kirigami.Theme.highlightColor

                                    Behavior on width {
                                        NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                PC3.Label {
                                    text: backend.formatDuration(backend.mediaPosition)
                                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                    opacity: 0.48
                                }

                                Item { Layout.fillWidth: true }

                                PC3.Label {
                                    text: backend.formatDuration(backend.mediaDuration)
                                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                    opacity: 0.48
                                }
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: root.spaceL

                            TransportButton {
                                iconName: "media-skip-backward"
                                onClicked: backend.previousTrack()
                            }

                            PlayButton {
                                playing: backend.mediaStatus === "playing"
                                onClicked: backend.togglePlayback()
                            }

                            TransportButton {
                                iconName: "media-skip-forward"
                                onClicked: backend.nextTrack()
                            }
                        }
                    }

                    ColumnLayout {
                        visible: !backend.mediaAvailable
                        Layout.fillWidth: true
                        spacing: 4

                        PC3.Label {
                            text: backend.connected
                                ? "Медиасессия пока не активна"
                                : "Подключите iPhone, чтобы управлять воспроизведением"
                            font.weight: Font.DemiBold
                            Layout.alignment: Qt.AlignHCenter
                        }

                        PC3.Label {
                            text: backend.connected
                                ? "Как только на iPhone начнется воспроизведение, здесь появятся трек и транспортные кнопки."
                                : "После подключения можно будет управлять воспроизведением и видеть метаданные трека."
                            opacity: 0.58
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            GlassCard {
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        SectionTitle { text: "Уведомления"; Layout.fillWidth: true }

                        StatusChip {
                            text: backend.ancsAvailable ? "ANCS активен" : "ANCS недоступен"
                            accentColor: backend.ancsAvailable ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.textColor
                            fillColor: backend.ancsAvailable
                                ? Qt.rgba(Kirigami.Theme.positiveTextColor.r,
                                          Kirigami.Theme.positiveTextColor.g,
                                          Kirigami.Theme.positiveTextColor.b, 0.14)
                                : root.softColor
                        }
                    }

                    NotificationItem {
                        visible: backend.lastNotificationTitle.length > 0
                        Layout.fillWidth: true
                        title: backend.lastNotificationTitle
                        message: backend.lastNotificationMessage
                        app: backend.lastNotificationApp
                        category: backend.lastNotificationCategory
                        uid: backend.lastNotificationUid
                        hasPositiveAction: backend.lastNotificationHasPositive
                        hasNegativeAction: backend.lastNotificationHasNegative
                        positiveLabel: backend.lastNotificationPositiveLabel.length > 0 ? backend.lastNotificationPositiveLabel : "Принять"
                        negativeLabel: backend.lastNotificationNegativeLabel.length > 0 ? backend.lastNotificationNegativeLabel : "Отклонить"
                        onPositiveClicked: backend.performPositiveAction(uid)
                        onNegativeClicked: backend.performNegativeAction(uid)
                    }

                    ColumnLayout {
                        visible: backend.lastNotificationTitle.length === 0
                        Layout.fillWidth: true
                        spacing: 3

                        PC3.Label {
                            text: backend.ancsAvailable
                                ? "Новых уведомлений пока нет"
                                : "Сервис уведомлений сейчас недоступен"
                            font.weight: Font.DemiBold
                            Layout.alignment: Qt.AlignHCenter
                        }

                        PC3.Label {
                            text: backend.ancsAvailable
                                ? "Когда на iPhone придет новое уведомление, оно появится здесь."
                                : (backend.ancsStatusText.length > 0
                                    ? backend.ancsStatusText
                                    : "Когда ANCS заработает, здесь будут отображаться последние уведомления и быстрые действия.")
                            opacity: 0.56
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            Layout.fillWidth: true
                        }
                    }

                    Rectangle {
                        visible: !backend.ancsAvailable && backend.ancsGuidance.length > 0
                        Layout.fillWidth: true
                        implicitHeight: guidanceLabel.implicitHeight + root.spaceM * 2
                        radius: root.radiusS
                        color: Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                                       Kirigami.Theme.negativeTextColor.g,
                                       Kirigami.Theme.negativeTextColor.b, 0.08)
                        border.width: 1
                        border.color: Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                                              Kirigami.Theme.negativeTextColor.g,
                                              Kirigami.Theme.negativeTextColor.b, 0.16)

                        PC3.Label {
                            id: guidanceLabel
                            anchors.fill: parent
                            anchors.margins: root.spaceM
                            text: backend.ancsGuidance
                            wrapMode: Text.WordWrap
                            opacity: 0.82
                            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                            color: Kirigami.Theme.negativeTextColor
                        }
                    }

                    PC3.Label {
                        visible: backend.notificationCount > 1
                        text: "Всего в буфере: " + backend.notificationCount
                        opacity: 0.4
                        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                        Layout.alignment: Qt.AlignHCenter
                    }
                }
            }

            GlassCard {
                visible: root.hasActivityData
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceS

                    SectionTitle { text: "Активность" }
                    DetailRow { visible: backend.iphoneActivity.length > 0; icon: "user-available"; label: "Состояние"; value: backend.iphoneActivity }
                    DetailRow { visible: backend.tetherBattery >= 0; icon: "battery-good"; label: "Батарея сети"; value: backend.tetherBattery + "%" }
                    DetailRow { visible: backend.tetherNetwork.length > 0 && backend.tetherNetwork !== "Unknown"; icon: "network-wireless"; label: "Сеть"; value: backend.tetherNetwork + (backend.tetherSignal >= 0 ? " · " + backend.tetherSignal + "/4" : "") }
                    DetailRow { visible: backend.iphoneWifiEnabled; icon: "network-wireless-connected"; label: "Wi-Fi"; value: "Включен" }
                    DetailRow { visible: backend.iphoneAirpodsConnected; icon: "audio-headphones"; label: "AirPods"; value: "Подключены" }
                    DetailRow { visible: backend.iphoneClipboardActive; icon: "edit-paste"; label: "Буфер обмена"; value: "Есть активность" }
                    DetailRow { visible: backend.airDropActive; icon: "folder-download"; label: "AirDrop"; value: "Устройство рядом" }
                    DetailRow { visible: backend.findMyBeaconSeen; icon: "gps"; label: "Локатор"; value: "Маяк · " + backend.findMyBattery + "/3" }
                }
            }

            GlassCard {
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceM

                    SectionTitle { text: "Действия" }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        rowSpacing: root.spaceS
                        columnSpacing: root.spaceS

                        ActionButton {
                            icon: "view-refresh"
                            label: "Переподключить"
                            enabled: backend.bluetoothAddress.length > 0
                            onClicked: backend.reconnectDevice()
                        }

                        ActionButton {
                            icon: "network-connect"
                            label: "Начать поиск"
                            enabled: backend.available
                            onClicked: backend.startScan()
                        }

                        ActionButton {
                            icon: "network-disconnect"
                            label: "Отключить"
                            enabled: backend.connected || backend.bleConnected
                            onClicked: backend.disconnect()
                        }

                        ActionButton {
                            icon: "video-display"
                            label: "Показ экрана"
                            enabled: true
                            onClicked: backend.startScreenMirroring()
                        }

                        ActionButton {
                            icon: "audio-speakers"
                            label: "Аудио на ПК"
                            enabled: backend.connected || backend.nearby
                            onClicked: backend.connectPhoneAudio()
                        }

                        ActionButton {
                            icon: "network-wireless-hotspot"
                            label: "Раздать сеть"
                            enabled: backend.paired
                            onClicked: backend.startTethering()
                        }

                        ActionButton {
                            icon: "document-save"
                            label: backend.backupInProgress ? "Копирование…" : "Резервная копия"
                            enabled: backend.usbTrusted && !backend.backupInProgress
                            onClicked: backupConfirmation.open()
                        }
                    }

                    PC3.Label {
                        visible: backend.backupStatus.length > 0
                        text: backend.backupStatus
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    PC3.Label {
                        visible: backend.backupPath.length > 0
                        text: backend.backupPath
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                        QQC2.ToolTip.text: backend.backupPath
                        QQC2.ToolTip.visible: backupPathMouse.containsMouse
                        MouseArea { id: backupPathMouse; anchors.fill: parent; hoverEnabled: true }
                    }
                }
            }

            GlassCard {
                Layout.fillWidth: true
                Layout.leftMargin: root.spaceXl
                Layout.rightMargin: root.spaceXl
                fillColor: root.panelColor

                ColumnLayout {
                    width: parent.width
                    spacing: root.spaceS

                    SectionTitle { text: "Настройки" }

                    FeatureRow {
                        text: "Автоподключение"
                        checked: backend.autoReconnect
                        onToggled: backend.setAutoReconnect(checked)
                    }

                    FeatureRow {
                        text: "Уведомления на рабочем столе"
                        checked: backend.desktopNotifications
                        onToggled: backend.setDesktopNotifications(checked)
                    }

                    FeatureRow {
                        text: "Уведомления ANCS"
                        checked: backend.notificationsEnabled
                        onToggled: backend.setNotificationsEnabled(checked)
                    }
                }
            }

            Item { Layout.preferredHeight: root.spaceXl }
        }
    }

    component GlassCard: Rectangle {
        property color fillColor: root.panelColor
        property color strokeColor: root.borderColor
        default property alias content: contentItem.data

        radius: root.radiusM
        color: fillColor
        border.width: 1
        border.color: strokeColor
        implicitHeight: Math.max(contentItem.childrenRect.height, root.spaceL) + root.spaceL * 2

        Item {
            id: contentItem
            anchors.fill: parent
            anchors.margins: root.spaceL
        }
    }

    component SectionTitle: PC3.Label {
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
        font.weight: Font.Bold
        font.letterSpacing: 1.1
        opacity: 0.48
    }

    component StatusChip: Rectangle {
        property string text: ""
        property color accentColor: Kirigami.Theme.highlightColor
        property color fillColor: root.softColor

        implicitWidth: chipLabel.implicitWidth + root.spaceM * 2
        implicitHeight: chipLabel.implicitHeight + root.spaceS
        radius: implicitHeight / 2
        color: fillColor
        border.width: 1
        border.color: Qt.rgba(accentColor.r, accentColor.g, accentColor.b, 0.20)

        PC3.Label {
            id: chipLabel
            anchors.centerIn: parent
            text: parent.text
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.DemiBold
            color: parent.accentColor
        }
    }

    component InfoChip: Rectangle {
        id: infoChip
        property string label: ""
        property string value: ""

        Layout.preferredHeight: chipColumn.implicitHeight + root.spaceS * 2
        implicitWidth: chipColumn.implicitWidth + root.spaceL * 2
        radius: root.radiusS
        color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                       Kirigami.Theme.backgroundColor.g,
                       Kirigami.Theme.backgroundColor.b, 0.42)
        border.width: 1
        border.color: root.borderColor

        Column {
            id: chipColumn
            anchors.centerIn: parent
            spacing: 1

            PC3.Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: infoChip.label
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                opacity: 0.48
            }

            PC3.Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: infoChip.value
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }
    }

    component MetricTile: Rectangle {
        id: metricTile
        property string label: ""
        property string value: ""

        Layout.fillWidth: true
        implicitHeight: tileColumn.implicitHeight + root.spaceM * 2
        radius: root.radiusS
        color: Qt.rgba(Kirigami.Theme.backgroundColor.r,
                       Kirigami.Theme.backgroundColor.g,
                       Kirigami.Theme.backgroundColor.b, 0.36)
        border.width: 1
        border.color: root.borderColor

        ColumnLayout {
            id: tileColumn
            anchors.fill: parent
            anchors.margins: root.spaceM
            spacing: 2

            PC3.Label {
                text: metricTile.label
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize - 1
                opacity: 0.46
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            PC3.Label {
                text: metricTile.value
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize + 1
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    component DetailRow: RowLayout {
        property string icon: ""
        property string label: ""
        property string value: ""

        Layout.fillWidth: true
        spacing: root.spaceM

        Kirigami.Icon {
            visible: parent.icon.length > 0
            source: parent.icon
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            opacity: 0.56
        }

        PC3.Label {
            text: parent.label
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            opacity: 0.56
        }

        Item { Layout.fillWidth: true }

        PC3.Label {
            text: parent.value
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
            Layout.maximumWidth: root.width * 0.56
        }
    }

    component TransportButton: Rectangle {
        property string iconName: ""
        signal clicked()

        implicitWidth: 38
        implicitHeight: 38
        radius: implicitHeight / 2
        color: transportMouse.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                      Kirigami.Theme.highlightColor.g,
                      Kirigami.Theme.highlightColor.b, 0.14)
            : root.softColor
        border.width: 1
        border.color: transportMouse.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                      Kirigami.Theme.highlightColor.g,
                      Kirigami.Theme.highlightColor.b, 0.24)
            : root.borderColor

        Kirigami.Icon {
            anchors.centerIn: parent
            width: 18
            height: 18
            source: parent.iconName
            opacity: 0.84
        }

        MouseArea {
            id: transportMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
            onPressed: parent.scale = 0.94
            onReleased: parent.scale = 1.0
        }

        Behavior on color { ColorAnimation { duration: 150 } }
        Behavior on border.color { ColorAnimation { duration: 150 } }
        Behavior on scale { NumberAnimation { duration: 90 } }
    }

    component PlayButton: Rectangle {
        property bool playing: false
        signal clicked()

        implicitWidth: 52
        implicitHeight: 52
        radius: implicitHeight / 2
        color: playMouse.containsMouse
            ? Qt.lighter(Kirigami.Theme.highlightColor, 1.08)
            : Kirigami.Theme.highlightColor

        Kirigami.Icon {
            anchors.centerIn: parent
            width: 24
            height: 24
            source: parent.playing ? "media-playback-pause" : "media-playback-start"
            color: Kirigami.Theme.highlightedTextColor
        }

        MouseArea {
            id: playMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
            onPressed: parent.scale = 0.95
            onReleased: parent.scale = 1.0
        }

        Behavior on color { ColorAnimation { duration: 150 } }
        Behavior on scale { NumberAnimation { duration: 90 } }
    }

    component ActionButton: Rectangle {
        id: actionButton
        property string icon: ""
        property string label: ""
        signal clicked()

        Layout.fillWidth: true
        implicitHeight: actionContent.implicitHeight + root.spaceL * 2
        radius: root.radiusS
        color: enabled
            ? actionMouse.containsMouse
                ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                          Kirigami.Theme.highlightColor.g,
                          Kirigami.Theme.highlightColor.b, 0.14)
                : root.softColor
            : Qt.rgba(Kirigami.Theme.textColor.r,
                      Kirigami.Theme.textColor.g,
                      Kirigami.Theme.textColor.b, 0.03)
        border.width: 1
        border.color: enabled && actionMouse.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r,
                      Kirigami.Theme.highlightColor.g,
                      Kirigami.Theme.highlightColor.b, 0.24)
            : root.borderColor
        opacity: enabled ? 1.0 : 0.46

        ColumnLayout {
            id: actionContent
            anchors.centerIn: parent
            spacing: 5

            Kirigami.Icon {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                source: actionButton.icon
                color: enabled && actionMouse.containsMouse
                    ? Kirigami.Theme.highlightColor
                    : Kirigami.Theme.textColor
                opacity: 0.84
            }

            PC3.Label {
                Layout.alignment: Qt.AlignHCenter
                text: actionButton.label
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                font.weight: Font.Medium
                opacity: 0.74
            }
        }

        MouseArea {
            id: actionMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: parent.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (parent.enabled) parent.clicked()
            onPressed: if (parent.enabled) parent.scale = 0.97
            onReleased: parent.scale = 1.0
        }

        Behavior on color { ColorAnimation { duration: 140 } }
        Behavior on border.color { ColorAnimation { duration: 140 } }
        Behavior on scale { NumberAnimation { duration: 90 } }
    }
}
