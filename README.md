# Stecknetz

Stecknetz displays HomePlug Powerline adapters on the local Ethernet network in a Qt network map. It discovers MAC addresses, reported network members, and any available firmware versions and device names. When an adapter reports its saved alias (HFID), the alias appears on its card and in the device details.

## Build and run

You need Linux, CMake, a C++17 compiler, and Qt 6.5 or later with Qt Network, Qt Quick, and Qt Quick Controls 2.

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

Licensed under the [MIT License](LICENSE).
