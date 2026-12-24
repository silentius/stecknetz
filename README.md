# Stecknetz

Stecknetz displays HomePlug Powerline adapters on the local Ethernet network in a Qt network map. It discovers MAC addresses, reported network members, and any available firmware versions and device names. When an adapter reports its saved alias (HFID), the alias appears on its card and in the device details.

Stecknetz is licensed under the [MIT License](LICENSE). It uses Qt 6 under
the [GNU LGPLv3](LICENSES/LGPL-3.0.txt). See the [Qt notice](THIRD_PARTY_NOTICES.txt)
and the accompanying [GNU GPLv3](LICENSES/GPL-3.0.txt). Select **Licenses** in
the app to read all four documents offline.

## Install on Debian or Ubuntu

Choose the `.deb` built for your distribution, release and CPU architecture.
From the download directory, install it with APT so it can resolve the Qt
and QML dependencies. For example, on Ubuntu 22.04 on an amd64 computer, run

```sh
sudo apt install ./stecknetz_0.1.0_ubuntu22.04_amd64.deb
```

Open **Network → Stecknetz** or search for **Stecknetz** in your desktop
launcher. Select **Grant LAN access** the first time you scan. Only the
discovery helper needs raw Ethernet access. If the desktop has no PolicyKit
agent, an administrator can grant it manually.

```sh
sudo setcap cap_net_raw=ep /usr/lib/stecknetz/stecknetz-discovery
```

Replacing the helper during an upgrade may require a new authorization.
Run `man stecknetz` for details. The package installs the MIT license and
Qt notice in `/usr/share/doc/stecknetz/copyright` and
`/usr/share/doc/stecknetz/THIRD_PARTY_NOTICES.txt`.

To uninstall, run `sudo apt remove stecknetz`. Local device names stay in
your user configuration directory.

## Build a Debian package

Build on the target Debian or Ubuntu release with its Qt packages. CPack
uses `dpkg-shlibdeps` to determine shared library dependencies. A separate
Qt SDK may require newer libraries than the distribution provides.

### CPack with Ninja

From the project directory, configure a fresh build directory once.

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build dpkg-dev file libgl-dev \
    libqt6opengl6-dev qt6-base-dev qt6-declarative-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/usr
```

For each package build, run

```sh
cd build
ninja package
```

The resulting `stecknetz_<version>_<architecture>.deb` is in the build
directory. From the project root, `ninja -C build package` does the same.
For example, to install version 0.1.0 on amd64 from the project root, run

```sh
sudo apt install ./build/stecknetz_0.1.0_amd64.deb
```

### Native Debian build

To build with debhelper and separate debug symbols, run these commands
from a clean source checkout.

```sh
sudo apt install build-essential dpkg-dev
sudo apt build-dep .
dpkg-buildpackage -us -uc -b
```

The installable `stecknetz_<version>_<architecture>.deb` appears in the parent
directory. When distributing builds for multiple releases, include the target
release in each filename. The optional debug symbols are packaged separately.

## Build and run from source

You need Linux, CMake, a C++17 compiler, and Qt 6.2 or later with Qt Network, Qt Quick, Qt Quick Controls 2 and the SVG plugin.

```sh
cmake -S . -B build
cmake --build build
./build/stecknetz
```

The discovery service needs `CAP_NET_RAW` to send and receive HomePlug Ethernet frames. When prompted, select **Grant LAN access** and confirm the system dialog. Stecknetz then retries the scan automatically. The authorization applies to the `stecknetz-discovery` executable and needs to be granted again after that executable is relinked. The Qt interface runs as a regular user.

To grant access from the app, the desktop session needs a graphical PolicyKit agent, `pkexec`, and `setcap`. You can also grant access in a terminal.

```sh
sudo setcap cap_net_raw=ep ./build/stecknetz-discovery
```

If you installed Qt separately, set `CMAKE_PREFIX_PATH` to the Qt installation.

## Which adapters appear?

Stecknetz scans active LAN interfaces on startup. Use the selector at the top of the window to scan a single interface.

To rename an adapter on this computer, open **Device details → Local name**. Stecknetz saves the name by MAC address and uses it on the network map. Clear the field and select **Save** to remove the local name.

**Read FRITZ!Box names** queries `fritz.box` over TR-064 for the names associated with the discovered MAC addresses. Matching names appear on the map and under **FRITZ!Box name** until you close the app. The router must make its device service available on the home network. The router setting is called **Allow access for applications**. [FRITZ!Box help](https://fritz.com/apps/knowledge-base/fritz-box-6860-5g/3668_FRITZ-App-Smart-Home-einrichten/) · [TR-064 Hosts service](https://fritz.support/resources/TR-064_Hosts.pdf#page=3)

The network map shows **AES-128** as the HomePlug AV encryption standard. Adapters with the same reported network ID get the same network number for the current scan. **Factory ID** identifies the known HomePlugAV factory network. A different ID suggests a separately configured network. Verifying encryption for individual packets requires a capture on the power line. [HomePlug AV, sections 4.4.1.3.1 and 7.10.2](https://docbox.etsi.org/Reference/homeplug_av11/homeplug_av11_specification_final_public.pdf#page=182)

- **Reachable over LAN** means the adapter replied directly to the local HomePlug request.
- **Reported over Powerline** means the adapter replied over the power line or was reported by a reachable adapter. Devices with the same MAC address appear once.
- An adapter on a separate Powerline network can be discovered over Ethernet if it is connected to the reachable LAN. Its firmware must respond to the read-only Qualcomm/Atheros or Broadcom/Gigle queries used by the scan.

See the protocol documentation for the discovery queries and device aliases. [Qualcomm open-plc-utils](https://github.com/qca/open-plc-utils/blob/master/plc/plclist.1) · [Broadcom/Gigle Discover](https://github.com/serock/pla-util/wiki/discover) · [HomePlug AV, sections 11.5.30–31](https://docbox.etsi.org/Reference/homeplug_av11/homeplug_av11_specification_final_public.pdf#page=608)
