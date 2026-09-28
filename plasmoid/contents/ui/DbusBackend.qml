import QtQuick
import org.kde.plasma.plasma5support as P5

QtObject {
    id: root

    // Connection / presence
    property bool available: false
    property bool connected: false
    property bool nearby: false
    property bool paired: false
    property bool trusted: false
    property bool servicesResolved: false
    property bool bleConnected: false
    property int rssi: -100
    property string connectionState: ""
    property string lastSeenAt: ""

    // Device info
    property string deviceName: ""
    property string bluetoothAddress: ""
    property string modelNumber: ""
    property string serialNumber: ""
    property string firmwareRevision: ""
    property string hardwareRevision: ""
    property string softwareRevision: ""
    property string manufacturerName: ""

    // Battery
    property int batteryLevel: 0
    property bool batteryAvailable: false
    property bool batteryApproximate: false
    property string batterySource: ""
    property string batteryUpdatedAt: ""

    // Media
    property bool mediaAvailable: false
    property string mediaPlayerName: ""
    property string mediaStatus: ""
    property string mediaStatusText: ""
    property string mediaTitle: ""
    property string mediaArtist: ""
    property string mediaAlbum: ""
    property int mediaPosition: 0
    property int mediaDuration: 0

    // Notifications
    property bool ancsAvailable: false
    property bool notificationsEnabled: true
    property int notificationCount: 0
    property string lastNotificationTitle: ""
    property string lastNotificationMessage: ""
    property string lastNotificationApp: ""
    property string lastNotificationCategory: ""
    property int lastNotificationUid: 0
    property bool lastNotificationHasPositive: false
    property bool lastNotificationHasNegative: false
    property string lastNotificationPositiveLabel: ""
    property string lastNotificationNegativeLabel: ""
    property string ancsStatus: "idle"
    property string ancsStatusText: ""
    property string ancsGuidance: ""

    // Continuity BLE
    property string iphoneActivity: ""
    property bool iphoneWifiEnabled: false
    property bool iphoneAirpodsConnected: false
    property bool iphoneClipboardActive: false
    property int tetherBattery: -1
    property string tetherNetwork: ""
    property int tetherSignal: -1
    property bool findMyBeaconSeen: false
    property int findMyBattery: 0
    property bool airDropActive: false

    // Settings / status
    property bool autoReconnect: true
    property bool desktopNotifications: true
    property string lastError: ""
    property bool usbConnected: false
    property bool usbTrusted: false
    property string usbStatus: ""
    property bool backupInProgress: false
    property string backupStatus: ""
    property string backupPath: ""

    property int _seq: 0
    property string _pendingPoll: ""
    property double _pendingStartedAt: 0

    property var _pollDs: P5.DataSource {
        engine: "executable"
        onNewData: (cmd, data) => {
            disconnectSource(cmd)
            if (cmd !== root._pendingPoll) return
            root._pendingPoll = ""
            root._parse(data.stdout)
        }
    }

    property var _cmdDs: P5.DataSource {
        engine: "executable"
        onNewData: (cmd, data) => {
            disconnectSource(cmd)
            root._poll()
        }
    }

    property var _timer: Timer {
        interval: 2000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: root._poll()
    }

    function _poll() {
        if (_pendingPoll.length > 0 && Date.now() - _pendingStartedAt < 6000)
            return
        _seq++
        const cmd = "gdbus call --session -d me.linuxiphone "
            + "-o /me/linuxiphone "
            + "-m org.freedesktop.DBus.Properties.GetAll "
            + "me.linuxiphone.Manager #" + _seq
        _pendingPoll = cmd
        _pendingStartedAt = Date.now()
        _pollDs.connectSource(cmd)
    }

    function _call(method, arg) {
        _seq++
        const a = arg !== undefined ? " " + arg : ""
        const cmd = "gdbus call --session -d me.linuxiphone "
            + "-o /me/linuxiphone "
            + "-m me.linuxiphone.Manager." + method + a + " #" + _seq
        _cmdDs.connectSource(cmd)
    }

    function reconnectDevice()               { _call("ReconnectDevice") }
    function startScan()                     { _call("StartScan") }
    function connectBle()                   { _call("ConnectBle") }
    function disconnect()                    { _call("Disconnect") }
    function connectToAddress(addr) {
        if (/^([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}$/.test(addr))
            _call("ConnectToAddress", "'" + addr + "'")
    }
    function togglePlayback()                { _call("TogglePlayback") }
    function nextTrack()                     { _call("NextTrack") }
    function previousTrack()                 { _call("PreviousTrack") }
    function startScreenMirroring()          { _call("StartScreenMirroring") }
    function connectPhoneAudio()             { _call("ConnectPhoneAudio") }
    function startTethering()                { _call("StartTethering") }
    function startBackup()                   { _call("StartBackup") }
    function setNotificationsEnabled(b)      { _call("SetNotificationsEnabled", b) }
    function setAutoReconnect(b)             { _call("SetAutoReconnect", b) }
    function setDesktopNotifications(b)      { _call("SetDesktopNotifications", b) }
    function performPositiveAction(uid)      { _call("PerformPositiveAction", uid) }
    function performNegativeAction(uid)      { _call("PerformNegativeAction", uid) }

    function formatDuration(ms) {
        if (!ms || ms <= 0) return "0:00"
        let total = Math.floor(ms / 1000)
        let minutes = Math.floor(total / 60)
        let seconds = total % 60
        return minutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }

    function signalQualityText() {
        if (rssi <= -100) return "нет данных"
        if (rssi >= -60) return "отличный"
        if (rssi >= -75) return "хороший"
        if (rssi >= -90) return "слабый"
        return "очень слабый"
    }

    function _parse(stdout) {
        if (!stdout || stdout.indexOf("(") === -1) {
            available = false
            return
        }
        available = true

        // gdbus prints GVariant, not JSON. Read the closing '>' outside a
        // quoted string so titles such as "a > b" do not corrupt the state.
        let re = /'([A-Za-z][A-Za-z0-9]*)':\s*</g
        let m
        let props = {}
        while ((m = re.exec(stdout)) !== null) {
            let key = m[1]
            let i = re.lastIndex
            let quote = ""
            let escaped = false
            let nesting = 0
            while (i < stdout.length) {
                const c = stdout[i]
                if (escaped) { escaped = false; i++; continue }
                if (quote && c === "\\") { escaped = true; i++; continue }
                if (quote) { if (c === quote) quote = ""; i++; continue }
                if (c === "'" || c === '"') { quote = c; i++; continue }
                if (c === "<") nesting++
                if (c === ">") {
                    if (nesting === 0) break
                    nesting--
                }
                i++
            }
            if (i === stdout.length) { available = false; return }
            let raw = stdout.slice(re.lastIndex, i).trim()
            re.lastIndex = i + 1
            let val
            if (raw === "true") val = true
            else if (raw === "false") val = false
            else if (raw.startsWith("'") && raw.endsWith("'")) {
                val = raw.slice(1, -1).replace(/\\(['\\nrt])/g, (match, c) => {
                    if (c === "n") return "\n"
                    if (c === "r") return "\r"
                    if (c === "t") return "\t"
                    return c
                })
            }
            else if (raw.startsWith("byte ")) val = parseInt(raw.replace("byte ", "").replace("0x", ""), raw.indexOf("0x") >= 0 ? 16 : 10)
            else if (raw.startsWith("int32 ")) val = parseInt(raw.replace("int32 ", ""))
            else if (raw.startsWith("uint32 ")) val = parseInt(raw.replace("uint32 ", ""))
            else if (!isNaN(raw)) val = Number(raw)
            else val = raw
            props[key] = val
        }

        function v(key, def) { return props[key] !== undefined ? props[key] : def }

        connected               = v("Connected", false)
        nearby                  = v("Nearby", false)
        paired                  = v("Paired", false)
        trusted                 = v("Trusted", false)
        servicesResolved        = v("ServicesResolved", false)
        bleConnected            = v("BleConnected", false)
        rssi                    = v("RSSI", -100)
        connectionState         = v("ConnectionState", "")
        lastSeenAt              = v("LastSeenAt", "")
        deviceName              = v("DeviceName", "")
        bluetoothAddress        = v("BluetoothAddress", "")
        modelNumber             = v("ModelNumber", "")
        serialNumber            = v("SerialNumber", "")
        firmwareRevision        = v("FirmwareRevision", "")
        hardwareRevision        = v("HardwareRevision", "")
        softwareRevision        = v("SoftwareRevision", "")
        manufacturerName        = v("ManufacturerName", "")
        batteryLevel            = v("BatteryLevel", 0)
        batteryAvailable        = v("BatteryAvailable", false)
        batteryApproximate      = v("BatteryApproximate", false)
        batterySource           = v("BatterySource", "")
        batteryUpdatedAt        = v("BatteryUpdatedAt", "")
        mediaAvailable          = v("MediaAvailable", false)
        mediaPlayerName         = v("MediaPlayerName", "")
        mediaStatus             = v("MediaStatus", "")
        mediaStatusText         = v("MediaStatusText", "")
        mediaTitle              = v("MediaTitle", "")
        mediaArtist             = v("MediaArtist", "")
        mediaAlbum              = v("MediaAlbum", "")
        mediaPosition           = v("MediaPosition", 0)
        mediaDuration           = v("MediaDuration", 0)
        ancsAvailable           = v("AncsAvailable", false)
        notificationsEnabled    = v("NotificationsEnabled", true)
        notificationCount       = v("NotificationCount", 0)
        lastNotificationTitle   = v("LastNotificationTitle", "")
        lastNotificationMessage = v("LastNotificationMessage", "")
        lastNotificationApp     = v("LastNotificationApp", "")
        lastNotificationCategory = v("LastNotificationCategory", "")
        lastNotificationUid     = v("LastNotificationUid", 0)
        lastNotificationHasPositive = v("LastNotificationHasPositive", false)
        lastNotificationHasNegative = v("LastNotificationHasNegative", false)
        lastNotificationPositiveLabel = v("LastNotificationPositiveLabel", "")
        lastNotificationNegativeLabel = v("LastNotificationNegativeLabel", "")
        ancsStatus               = v("AncsStatus", "idle")
        ancsStatusText           = v("AncsStatusText", "")
        ancsGuidance             = v("AncsGuidance", "")
        iphoneActivity           = v("IphoneActivity", "")
        iphoneWifiEnabled       = v("IphoneWifiEnabled", false)
        iphoneAirpodsConnected  = v("IphoneAirpodsConnected", false)
        iphoneClipboardActive   = v("IphoneClipboardActive", false)
        tetherBattery           = v("TetherBattery", -1)
        tetherNetwork           = v("TetherNetwork", "")
        tetherSignal            = v("TetherSignal", -1)
        findMyBeaconSeen        = v("FindMyBeaconSeen", false)
        findMyBattery           = v("FindMyBattery", 0)
        airDropActive           = v("AirDropActive", false)
        autoReconnect           = v("AutoReconnect", true)
        desktopNotifications    = v("DesktopNotifications", true)
        lastError               = v("LastError", "")
        usbConnected            = v("UsbConnected", false)
        usbTrusted              = v("UsbTrusted", false)
        usbStatus               = v("UsbStatus", "")
        backupInProgress        = v("BackupInProgress", false)
        backupStatus            = v("BackupStatus", "")
        backupPath              = v("BackupPath", "")
    }
}
