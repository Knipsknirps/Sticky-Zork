# Sticky-Zork

Sticky-Zork ist ein geplantes ESP-IDF-Projekt für klassische Z-Machine-Textadventures auf dem [Seeed Studio reTerminal Sticky](https://www.seeedstudio.com/reTerminal-Sticky-p-6861.html).

Der erste Schwerpunkt sind **Zork I, Zork II und Zork III**. Die Firmware soll einen Z-Machine-Interpreter mit einer optimierten E-Ink-Oberfläche, Touch-/Tastenbedienung, MicroSD-Unterstützung und dauerhaften Spielständen verbinden.

## Projektstatus

Implementiert sind derzeit das PlatformIO-/ESP-IDF-Projektgerüst, ein host-testbares UI-Kernmodul mit begrenztem Textverlauf und Kommandoeingabe sowie die Metadaten für die drei Story-Dateien. Das Gerät zeigt noch keine E-Ink-Oberfläche; auch Interpreter und MicroSD-Zugriff fehlen noch.

Die erste konkrete Entwicklungsstufe ist ein Bocfel-Port-Prototyp. Anschließend folgen Display-/Touch-Anbindung, MicroSD, Save/Restore und die schrittweise Integration von Zork I bis III.

## Zielarchitektur

1. **ESP-IDF-/PlatformIO-Basis**
   - Firmware für den ESP32-S3 des reTerminal Sticky
   - Unterstützung für die bekannten E-Ink-Revisionen
   - Touch, seitliche Tasten, Deep Sleep und gemeinsame Display/MicroSD-SPI-Anbindung

2. **Z-Machine-Interpreter als eigene Komponente**
   - [Bocfel](https://github.com/erkyrath/bocfel) ist der bevorzugte Kandidat für einen frühen Prototyp
   - C++14 und MIT-Lizenz machen die Integration gegenüber GPL-lizenzierten Alternativen einfacher
   - Das upstream stdio-/Glk-I/O wird durch einen Sticky-spezifischen Host-Adapter ersetzt

3. **Kleine Textoberfläche**
   - Seitenweise Textausgabe mit Scrollverlauf
   - Eingabezeile für Zork-Befehle
   - Touch-Tastatur oder bestehende Hardwareeingaben
   - Spielauswahl für Zork I bis III

4. **Permanente Speicherung auf MicroSD**
   - `.z3`-Storydateien unter `SD:/games/`
   - Quetzal-kompatible Save-Zustände für Spielsitzungen
   - Eigener Save-Slot je Spiel
   - Sichtbare Fehlerbehandlung bei fehlender Karte, beschädigtem Save oder vollem Speicher

5. **Gebündelte E-Ink-Aktualisierung**
   - Ausgabe nicht nach jedem einzelnen Zeichen neu zeichnen
   - Textseiten zunächst im Speicher aufbauen
   - Partial Updates für Eingabe und begrenzte Änderungen verwenden
   - Periodische Full Refreshes für stabile Lesbarkeit einplanen

## Implementierungsreihenfolge

1. ESP-IDF/PlatformIO-Gerüst und Hardware-Smoke-Test
2. Bocfel-Portierung mit isolierter I/O-Komponente
3. Textausgabe, Eingabe, Verlauf und Spielauswahl
4. MicroSD-Storyladung und Save/Restore
5. Zork I: Parser, Ausgabe, Save/Restore und lange Sitzung testen
6. Zork II und Zork III mit derselben Interpreter- und Speicherbasis

### Host-Test des UI-Kerns

Mit einem C++17-Compiler lassen sich die UI-Kern- und Storykatalogtests ohne Sticky-Hardware ausführen:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I components/adventure_ui/include \
  components/adventure_ui/adventure_ui.cpp \
  components/adventure_ui/story_catalog.cpp \
  tests/adventure_ui_test.cpp \
  -o /tmp/sticky-zork-ui-tests
/tmp/sticky-zork-ui-tests
```

### Firmware bauen

Mit installiertem PlatformIO Core lässt sich das ESP-IDF-Projekt bauen; die benötigte Sticky-Boarddefinition liegt im Repository:

```sh
pio run -e sticky
```

Der GitHub-Actions-Workflow `Firmware` führt den Firmware-Build, die Host-Tests und den Simulator-Test ebenfalls bei Änderungen an `main`, bei Pull Requests und auf manuellen Start aus. Die erzeugten Firmware-, Bootloader- und Partitionstabellen-Binärdateien stehen beim erfolgreichen Build als Artefakt `sticky-firmware` bereit. Das aktuelle Gerüst gibt lediglich Startinformationen über die serielle Konsole aus.

### ESP32-S3-Simulator

Der Simulator startet die drei unveränderten Firmwaredateien in Espressifs QEMU-Variante und prüft die serielle Startausgabe. Voraussetzung ist Docker. Die Firmwaredateien müssen zuvor mit `pio run -e sticky` gebaut oder aus dem GitHub-Actions-Artefakt heruntergeladen werden.

```sh
docker build -f simulator/Dockerfile -t sticky-zork-simulator .
docker run --rm -v "$(pwd)/.pio/build/sticky:/firmware:ro" sticky-zork-simulator
```

Beim Download des Artefakts stattdessen das Verzeichnis mit `bootloader.bin`, `partitions.bin` und `firmware.bin` auf `/firmware` einbinden. Das erzeugte Flash-Abbild ist temporär; die Eingabedateien werden nicht verändert.

QEMU emuliert hier den ESP32-S3 mit 8 MB PSRAM und einem 32-MB-SPI-Flashmodell. Das 32-MB-Modell wird durch einen kleinen Patch auf der festgelegten [Espressif-QEMU-Version](https://github.com/espressif/qemu/tree/esp-develop-9.2.2-20261109) aktiviert; der ungepatchte Emulator unterstützt für den ESP32-S3 nur bis zu 16 MB Flash. Die QEMU-Lizenz und der Patch liegen im Container unter `/usr/local/share/licenses/qemu/`. Der Simulator bildet weder das Sticky-E-Ink-Display noch Touch, MicroSD, Energieverbrauch oder andere Board-Peripherie nach und ersetzt keinen Hardwaretest.

Die Tests des Simulator-Wrappers laufen ohne Docker:

```sh
python3 -m unittest discover -s simulator -p 'test_*.py'
```

## Geeignete bestehende Projekte

### reTerminal Sticky

- [reTerminal Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny)
  - MIT-Lizenz
  - ESP-IDF 5.4.1 und PlatformIO
  - Referenz für Display-Revisionen `SSD1677`/`SSD2677`, Touch, MicroSD, RTC und Sleep
- [reTerminal Sticky InkSalah](https://github.com/limengdu/reTerminal_Sticky_InkSalah)
  - MIT-Lizenz
  - Weitere ESP-IDF-Beispiele für Offline-Betrieb und native E-Ink-Anbindung

### Z-Machine-Interpreter

- [Bocfel](https://github.com/erkyrath/bocfel)
  - C++14
  - MIT-Lizenz
  - Naheliegender Kandidat für den frühen Prototyp
  - Benötigt einen eigenen I/O-/Datei-/UI-Adapter für ESP32-S3 und ePaper
- [Frotz](https://github.com/curiousdannii/frotz)
  - etablierter C-Z-Machine-Interpreter
  - GPL-2.0-Lizenz
  - Alternative, wenn eine GPL-konforme Verteilung gewünscht ist

Kein in dieser Recherche gefundener Open-Source-Port integriert Bocfel oder Frotz bereits gezielt mit dem reTerminal Sticky. Eine direkte Wiederverwendung fertiger Hardware-UI-Dateien ist daher nicht zu erwarten.

## Zork-I-bis-III-Storydateien

Für Zork I bis III existieren historische Quellcode-Sammlungen:

- [Zork I](https://github.com/historicalsource/zork1)
- [Zork II](https://github.com/historicalsource/zork2)
- [Zork III](https://github.com/historicalsource/zork3)

Die Repositories kennzeichnen die Sammlung als MIT-lizenziert. Die jeweiligen `COMPILED`-Verzeichnisse enthalten `.z3`-Storydateien:

- Zork I: `COMPILED/zork1.z3`
- Zork II: `COMPILED/zork2.z3`
- Zork III: `COMPILED/zork3.z3`

Die MIT-Lizenz und das gemeinsame Repository-Dokument sollten nicht ungeprüft als vollständige Nutzungs-, Marken- oder Vertriebsfreigabe für alle Inhalte der Spiele interpretiert werden. Vor einer Veröffentlichung oder Redistribution sollten Rechteinhaber oder Repository-Herausgeber die erlaubte Verwendung der Storydateien bestätigen.

## Rechte und Attribution

Die Integration fremder Quelltexte ist nur nach Prüfung der jeweiligen Lizenz vorgesehen:

- Sticky-Firmware-Beispiele: Lizenzangaben des jeweiligen Projekts übernehmen.
- Die Boarddefinition stammt aus [reTerminal Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny/tree/084ad9c0218544e250f11d96a1de9061db9f1f0c); ihr MIT-Lizenztext steht in [`third_party/sticky-bunny-LICENSE`](third_party/sticky-bunny-LICENSE).
- Bocfel: MIT-Lizenz und Copyright-Hinweis in Distributionspaketen erhalten.
- Zork-Stories: Lizenz- und Markenstatus vor einer Veröffentlichung ausdrücklich klären.

Die Verwendung eines MIT-lizenzierten Projekts ersetzt keine Prüfung der Rechte an den eingesetzten Storydaten.
