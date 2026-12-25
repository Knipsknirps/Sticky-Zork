# Sticky-Zork

Sticky-Zork ist ein geplantes ESP-IDF-Projekt für klassische Z-Machine-Textadventures auf dem [Seeed Studio reTerminal Sticky](https://www.seeedstudio.com/reTerminal-Sticky-p-6861.html).

Der erste Schwerpunkt sind **Zork I, Zork II und Zork III**. Die Firmware soll einen Z-Machine-Interpreter mit einer optimierten E-Ink-Oberfläche, Touch-/Tastenbedienung, MicroSD-Unterstützung und dauerhaften Spielständen verbinden.

## Projektstatus

Implementiert sind das PlatformIO-/ESP-IDF-Projektgerüst, ein host-testbares UI-Kernmodul und eine **Hardware-Diagnose**. Display, Touch-Koordinaten und FAT-Mount wurden auf einem Sticky getestet. Ein separater, experimenteller Bocfel-Prototyp verwendet vorerst nur die serielle Konsole; die Spieloberfläche auf dem Display und die Touch-Tastatur fehlen noch.

Auf dem Host wurde Zork I mit Bocfel einschließlich Save/Restore getestet. Die ESP32-Portierung und ihre serielle Bedienung sind noch nicht auf Hardware verifiziert; der Prototyp ist keine fertige Spielfirmware.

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

Der separate Interpreter-Prototyp wird mit `SDKCONFIG_DEFAULTS='sdkconfig.defaults;sdkconfig.sticky-serial.defaults' pio run -e sticky-serial` gebaut. Er benötigt das Octal-PSRAM des Sticky und verändert die Hardwarediagnose nicht.

Der GitHub-Actions-Workflow `Firmware` baut und prüft beide Varianten. Das Artefakt `sticky-firmware` enthält das Diagnoseabbild `sticky-flash.bin`; `sticky-serial-prototype` enthält ausschließlich die einzelne App `firmware.bin`. Nur die Diagnosevariante wird im Simulator gestartet. Der serielle Prototyp verwendet externes PSRAM, das QEMU nicht nachbildet; Simulatorläufe bestätigen daher weder seine Ausführung noch eine Spielsitzung.

### Experimenteller Bocfel-Prototyp

Eine eigene Zork-I-Datei als `games/zork1.z3` auf einer FAT-formatierten MicroSD bereitstellen; Storydateien sind nicht enthalten. Die **serielle Einzel-App `firmware.bin` darf nicht direkt an Adresse `0x0` installiert werden**. Sie ist für einen separaten Launcher-App-Slot vorgesehen und setzt voraus, dass Bootloader, Partitionstabelle und Launcher erhalten bleiben. Die serielle Variante über denselben UART0-Anschluss wie die Startmeldungen mit einem Terminal bei 115200 Baud und Zeilenende CR bedienen. Die Spielausgabe und Befehle laufen nur über das Terminal, nicht über Display und Touch. Das Display zeigt den Prototypstatus und den SD-Mount. Die Karte muss beim Start bereits eingelegt sein.

Dies ist ein **ungetesteter Geräteprototyp**: Eingabe, Dateizugriff und längere Laufzeit auf dem Sticky müssen noch geprüft werden. Der generische Bocfel-Dateidialog erwartet bei Save/Restore einen vollständigen Pfad, zum Beispiel `/sdcard/zork1.sav`; vorhandene Dateien können dabei überschrieben werden. Nur eine gesicherte Testkarte verwenden. Die Touchdiagnose bleibt über das normale `sticky`-Abbild verfügbar.

Für einen Hosttest kann `STICKY_ZORK_TEST_STORY` auf eine eigene `zork1.z3` zeigen. Der optionale Test führt dann eine kurze Interaktion sowie Save/Restore mit einer temporären Datei aus. Ohne diese Variable prüft der Test nur Interpreterstart und Fehlerbehandlung.

### Hardwarediagnose flashen und testen

**Achtung:** `sticky-flash.bin` ist ein vollständiges 32-MB-Abbild. Beim Flashen werden die bisherige Firmware und sämtliche Daten im internen Flash überschrieben, einschließlich NVS und anderer Partitionen. Vorher sichern, was erhalten bleiben soll. Es ist eine experimentelle Diagnose, kein spielbares Zork.

Nach einem erfolgreichen Workflow das Artefakt `sticky-firmware` herunterladen und entpacken. Mit installiertem `esptool` und dem richtigen seriellen Port:

```sh
esptool.py --chip esp32s3 --port /dev/ttyACM0 --baud 460800 \
  write_flash --flash_mode keep --flash_freq keep --flash_size keep 0x0 sticky-flash.bin
```

Port bei Bedarf anpassen. Falls der Upload nicht startet, den Sticky entsprechend der Seeed-Anleitung in den Download-Modus versetzen. Eine einzelne `firmware.bin` ist **nicht** dieses vollständige Abbild.

Nach Neustart sollte das Display `STICKY HARDWARE TEST`, den erkannten Displaycontroller, den Touch- und den MicroSD-Status anzeigen. `TOUCH: READY` bestätigt zunächst nur, dass der Controller auf I2C antwortet. Bildschirm berühren und nach dem Refresh prüfen, ob Koordinaten und ein Kreis erscheinen. Eine FAT-formatierte MicroSD einlegen: `FAT MOUNT OK` bedeutet, dass das Dateisystem eingehängt und die Kapazität abgefragt wurde. `NO CARD` oder `MOUNT ERROR` zeigt einen Fehler beziehungsweise eine fehlende Karte. Zusätzliche Meldungen und die Kapazität erscheinen seriell mit 115200 Baud.

Die Diagnose formatiert keine Karte und schreibt selbst keine Dateien; das FAT-Dateisystem wird allerdings nicht ausdrücklich schreibgeschützt eingehängt. Für den ersten Test daher eine gesicherte Testkarte verwenden. Display-Refresh kann mehrere Sekunden dauern; in dieser Zeit werden keine Berührungen ausgewertet. Fehler beim Displaystart erscheinen nur seriell.

Bei Verwendung eines installierten Launchers dessen Installationsverfahren und Partitionslayout beachten: Das Schreiben des vollständigen Flash-Abbilds an Adresse `0x0` per esptool überschreibt auch den Launcher. Ein E-Ink-Bild bleibt nach einem Reset sichtbar und belegt allein nicht, dass die Diagnose noch läuft.

Zum lokalen Erzeugen desselben Abbilds nach dem Build:

```sh
python3 simulator/merge.py .pio/build/sticky .pio/build/sticky/sticky-flash.bin
```

### ESP32-S3-Simulator

Der Simulator startet das vollständige Flash-Abbild in Espressifs QEMU-Variante und prüft die serielle Startausgabe. Voraussetzung ist Docker. Das Abbild muss zuvor wie oben erzeugt oder aus dem GitHub-Actions-Artefakt heruntergeladen werden.

```sh
docker build -f simulator/Dockerfile -t sticky-zork-simulator .
docker run --rm -v "$(pwd)/.pio/build/sticky:/firmware:ro" sticky-zork-simulator --flash /firmware/sticky-flash.bin
```

Beim Download des Artefakts stattdessen das Verzeichnis mit `sticky-flash.bin` auf `/firmware` einbinden. QEMU erhält eine temporäre Kopie; die Eingabedatei wird nicht verändert. Ohne `--flash` erstellt der Simulator weiterhin temporär ein Abbild aus den drei Einzeldateien.

QEMU emuliert hier den ESP32-S3 und ein 32-MB-SPI-Flashmodell, aber nicht das verwendete Octal-PSRAM. Die Firmware toleriert das fehlende PSRAM beim Start im Simulator; auf dem Gerät benötigt die Anzeige den externen Speicher und meldet dessen Fehlen seriell. Das Flashmodell wird durch einen kleinen Patch auf der festgelegten [Espressif-QEMU-Version](https://github.com/espressif/qemu/tree/esp-develop-9.2.2-20261109) aktiviert; der ungepatchte Emulator unterstützt für den ESP32-S3 nur bis zu 16 MB Flash. Die QEMU-Lizenz und der Patch liegen im Container unter `/usr/local/share/licenses/qemu/`. Der Simulator bildet weder das Sticky-E-Ink-Display noch Touch, MicroSD, Energieverbrauch oder andere Board-Peripherie nach und ersetzt keinen Hardwaretest.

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
- Die Boarddefinition, Display- und Touch-Treiber, Logging-Header sowie Canvas und Schrift stammen aus [reTerminal Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny/tree/084ad9c0218544e250f11d96a1de9061db9f1f0c); der MIT-Lizenztext steht in [`third_party/sticky-bunny-LICENSE`](third_party/sticky-bunny-LICENSE).
- Der Interpreter stammt aus [Bocfel](https://github.com/erkyrath/bocfel/tree/f3bab004d2c16be3f8000b82e4da9cb5f74d30dd), Commit `f3bab004d2c16be3f8000b82e4da9cb5f74d30dd`; die MIT-Lizenz liegt unter [`components/bocfel/LICENSE`](components/bocfel/LICENSE).
- Zork-Stories: Lizenz- und Markenstatus vor einer Veröffentlichung ausdrücklich klären.

Die Verwendung eines MIT-lizenzierten Projekts ersetzt keine Prüfung der Rechte an den eingesetzten Storydaten.
