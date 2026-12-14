# Stecknetz

Stecknetz zeigt HomePlug-Powerline-Adapter im lokalen Ethernet in einer Qt-Netzkarte an. Die Suche liest MAC-Adressen, gemeldete Netzteilnehmer sowie verfügbare Firmwarekennungen und Gerätenamen. Wenn der Adapter seinen gespeicherten Alias (HFID) meldet, steht er auf der Gerätekarte und in den Details.

## Bauen und starten

Voraussetzungen sind Linux, CMake, ein C++17-Compiler und Qt ab Version 6.5 mit Qt Network, Qt Quick und Qt Quick Controls 2.

```sh
cmake -S . -B build
cmake --build build
./build/stecknetz
```

Der mitgebaute Suchdienst braucht `CAP_NET_RAW` für die HomePlug-Ethernet-Frames. Wähle bei Bedarf **LAN-Zugriff freigeben** und bestätige im Systemdialog. Stecknetz startet die Suche danach automatisch erneut. Die Freigabe gilt für die Datei `stecknetz-discovery` und muss nach einem Neu-Linken dieses Programms erneut erteilt werden. Die Qt-Oberfläche läuft als normaler Benutzer.

Für die Freigabe aus der App braucht die Desktop-Sitzung eine grafische PolicyKit-Anmeldung sowie `pkexec` und `setcap`. Die Freigabe lässt sich auch im Terminal einrichten:

```sh
sudo setcap cap_net_raw=ep ./build/stecknetz-discovery
```

Bei einer separaten Qt-Installation kann `CMAKE_PREFIX_PATH` auf das Qt-Kit zeigen.

## Welche Adapter erscheinen?

Die Suche startet beim Öffnen der App auf den aktiven LAN-Schnittstellen. Oben im Fenster kann eine einzelne Schnittstelle gewählt und die Suche gestartet werden.

Unter **Gerätedetails → Lokaler Name** kann ein Adapter einen eigenen Namen bekommen. Stecknetz speichert ihn auf diesem Rechner zur MAC-Adresse und bevorzugt ihn auf der Netzkarte. Zum Entfernen das Feld leeren und speichern.

**FRITZ!Box-Namen lesen** fragt `fritz.box` über TR-064 nach den Namen zu den gefundenen MAC-Adressen. Treffer erscheinen bis zum Schließen der App in der Netzkarte und unter **Name in der FRITZ!Box**. Dafür muss die FRITZ!Box den Gerätedienst im Heimnetz bereitstellen. Die Einstellung heißt **Zugriff für Anwendungen zulassen**. [FRITZ!Box-Hilfe](https://fritz.com/apps/knowledge-base/fritz-box-6860-5g/3668_FRITZ-App-Smart-Home-einrichten/) · [TR-064-Gerätedienst](https://fritz.support/resources/TR-064_Hosts.pdf#page=3)

Die Netzkarte kennzeichnet HomePlug AV mit **AES-128**. Adapter mit derselben gemeldeten Netzkennung erhalten in der aktuellen Suche dieselbe Netznummer. **Werkskennung** weist auf das bekannte HomePlugAV-Werksnetz hin. Eine andere Kennung liefert einen Hinweis auf ein separat eingerichtetes Netz. Ein Nachweis der Verschlüsselung einzelner Datenpakete erfordert einen Mitschnitt auf der Stromleitung. [HomePlug AV, Abschnitte 4.4.1.3.1 und 7.10.2](https://docbox.etsi.org/Reference/homeplug_av11/homeplug_av11_specification_final_public.pdf#page=182)

- **Per LAN erreichbar** bezeichnet einen Adapter, der direkt auf die lokale HomePlug-Abfrage geantwortet hat.
- **Über Powerline gemeldet** bezeichnet einen Teilnehmer, der über die Stromleitung antwortet oder von einem erreichbaren Adapter gemeldet wird. Geräte mit derselben MAC-Adresse erscheinen einmal.
- Ein Adapter in einem getrennten Powerline-Netz kann per Ethernet erkannt werden, wenn er an das erreichbare LAN angeschlossen ist. Die Suche verwendet lesende Abfragen für Qualcomm/Atheros und Broadcom/Gigle. Die Firmware muss darauf antworten. Pairing und Netzwerkschlüssel werden durch die Suche nicht geändert.

Protokollreferenzen: [Qualcomm open-plc-utils](https://github.com/qca/open-plc-utils/blob/master/plc/plclist.1), [Broadcom/Gigle Discover](https://github.com/serock/pla-util/wiki/discover) und [HomePlug AV, Abschnitte 11.5.30–31](https://docbox.etsi.org/Reference/homeplug_av11/homeplug_av11_specification_final_public.pdf#page=608).

Lizenz: [MIT](LICENSE).
