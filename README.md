# LinuxIPhone

KDE Plasma widget and Qt/BlueZ user daemon for an iPhone paired with Linux. No
iOS application is required. Bluetooth provides media control, battery data
when exposed by iOS/BlueZ, and notifications via Apple's ANCS. USB detection
uses `libimobiledevice` and **does not** pair or change the phone automatically.

## Build and run

Install a C++ compiler, CMake, Qt 6 Core/Bluetooth/DBus development packages,
BlueZ and Plasma 6. On Fedora the Qt packages are `qt6-qtbase-devel` and
`qt6-qtconnectivity-devel`. For USB status and backups install `libimobiledevice`
utilities (`idevice_id`, `idevicepair`, `idevicebackup2`); for screen receiving
install `uxplay`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build
systemctl --user daemon-reload
systemctl --user enable --now linuxiphone-daemon.service
```

The service and D-Bus activation files are generated for the selected
`CMAKE_INSTALL_PREFIX` (default `/usr/local`). With a user-local prefix,
the systemd unit is installed in `~/.local/share/systemd/user`, and the
plasmoid under `~/.local/share/plasma/plasmoids`. Restart Plasma or add the
widget from the widget picker. No commands above install anything on the phone.

For notifications, pair the iPhone in the Bluetooth settings of both devices,
then enable notification sharing for this computer in the iPhone's Bluetooth
device settings. ANCS access depends on what iOS exposes and authorizes; an
ANCS action is available only when the corresponding notification advertises
it. For USB status, unlock the phone and approve **Trust This Computer**. USB
trust and Bluetooth pairing are separate. The **Резервная копия** button is
explicitly confirmed by the user; it writes a *new*, private directory under
`~/Documents/LinuxIPhone/Backups` (or the configured Documents folder). Backup
encryption follows the iPhone's existing backup setting: without it, local
backup contents may be unencrypted. Check free disk space beforehand. If an
operation fails or the daemon stops, a partial backup is retained, not silently
deleted. Restore, changing backup encryption and deleting backups are never
performed by this program.

"Показ экрана" launches an AirPlay receiver; start screen mirroring **from the
iPhone**. This is not remote control or Apple's iPhone Mirroring. The Internet
sharing action requires Personal Hotspot enabled on the iPhone and a working
Linux networking stack.

Classic Bluetooth **and BLE are not connected automatically**: on some
iPhones even opening the BLE session activates the computer's A2DP sink and
switches audio away from AirPods. Use the widget's explicit BLE action only
when you accept that possibility. Auto-reconnect controls BLE retries *after*
this opt-in, for the current daemon session. Connecting audio, explicitly
reconnecting classic Bluetooth, or AVRCP Play may also change the audio route;
the widget warns first. Restore AirPods from the iPhone's output picker if
needed. ANCS may remain unavailable if iOS does not expose it for this pair;
the daemon never removes/recreates the pair on its own.

## Diagnostics and limitations

```sh
systemctl --user status linuxiphone-daemon.service
journalctl --user -u linuxiphone-daemon.service -n 100 --no-pager
gdbus call --session -d me.linuxiphone -o /me/linuxiphone \
  -m me.linuxiphone.Manager.GetDeviceInfoJson
idevice_id --list
```

The daemon does not import photos, access Messages or browse the
iPhone filesystem. BLE Continuity broadcasts are attributed to the selected
device **only if their Bluetooth addresses match**; modern iPhones often
rotate their BLE address, so these optional activity indicators may remain
empty rather than incorrectly show activity from somebody else's device.
Notifications and their actions are valid only in the current ANCS session;
the daemon does not persist message contents to disk or log them.

No automated test can substitute for checking pairing, ANCS permissions,
Bluetooth audio, tethering and screen streaming with a real iPhone.
