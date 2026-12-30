## 2026-12-28 Refresh-Wakeup und Dialogschrift (Sticky-Zork@40c7c69)

Der Refresh-Worker verwendet statt eines FreeRTOS-Task-Notification-Zählers ein
binäres Semaphor plus einen zweisekündigen Periodencheck. Dadurch kann ein
ausstehendes Bild auch nach einem möglicherweise verlorenen Wakeup erneut
geprüft werden. Nach einer ausstehenden Frame-Generation länger als 12 Sekunden
meldet die Firmware Worker-Phase, Frame-Generation und freien Worker-Stack.
Status: [Q], Controller: SSD1677. Der Simulator führt den Refresh-Worker nicht
aus. Ursache und Wirksamkeit sind nicht bestätigt.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/40c7c69d5f3fe3ca3c893ddd374b91eb8dbc909f

Die Slotüberschrift, Überschreib-Abfrage und Slotbeschriftungen verwenden
Montserrat 24 statt 16 Punkt. Der native LVGL-Simulator prüft zusätzlich, dass
Modalüberschrift und Schaltflächen innerhalb des Dialogs liegen.
Status: [SIM], Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/40c7c69d5f3fe3ca3c893ddd374b91eb8dbc909f

## 2026-12-28 Längere Spielsitzungen auf Hardware (Sticky-Zork@40c7c69)

Fünfmal Quit mit Neustart und Rückkehr zur Spielauswahl lief ohne Hänger oder
Absturz. Weder `Display wakeup missed` noch die 12-s-Diagnose erschien. Der
früher beobachtete Hänger ist damit nicht reproduziert, seine Ursache und die
Wirksamkeit der Änderung bleiben unbestätigt.

Refreshzeiten aus dem Log: Full 800×480 ca. 1,99 s; kleine Partials ca. 0,48 s;
696×454 ca. 1,14 s; 784×453 ca. 1,23 s. Nach einer Eingabe folgen teils zwei
große Partials direkt aufeinander.

Die BLE-Tastatur verbindet und tippt; nach einem Verbindungsabbruch
(Supervision-Timeout) liefen Scan und erneuter Versuch ohne Absturz. Ein
erfolgreicher Reconnect wurde nicht beobachtet. Freier interner Heap: ca.
237 KB ohne BLE, ca. 72–85 KB mit BLE.

Die Meldungen `sdspi_transaction ... command not supported` beim SD-Mount
störten den Mount nicht; bei `chip_id=0xFF legacy fallback` lief das Display.
Status: [HW], Controller: SSD1677.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/40c7c69d5f3fe3ca3c893ddd374b91eb8dbc909f

## 2026-12-28 Light Sleep über die obere Taste (Sticky-Zork@606efd0)

Langer Druck (1,5 s) auf GPIO4 startet Light Sleep, erneuter Druck weckt. Vorher
wird der BLE-Stack (HIDH, Bluedroid, Controller) vollständig abgebaut und danach
neu aufgebaut. Latch-, Stromversorgungs- und Panel-Steuerpins werden mit
`gpio_hold_en` gehalten; für GPIO4 ist `gpio_sleep_sel_dis` gesetzt. Sleep/Wake,
BLE nach dem Aufwachen und Ruhestrom sind ungeprüft. Der zuvor als erfolgreicher
Build dieses Commits bezeichnete Workflow 52307773300 baute tatsächlich e87945a
und enthält keinen Schlafmodus.
Status: [Q] (nur Bildschirm: [SIM]), Controller: SSD1677.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/606efd0cc59251350b18fcfa51172cc8e2918cc6

## 2026-12-28 Display-Hänger nach Quit (Sticky-Zork@e87945a)

Nach Spielstart, BLE-Verbindung, Laden und Quit startete die App wie vorgesehen
neu. Danach wurde der erste Full-Refresh abgeschlossen, ein späteres Update
blieb hängen: `phase=updating pending=4 displayed=2 worker stack free=4092`.
Die UI lief weiter und ignorierte Touch wegen des ausstehenden Updates. Das Log
weist den Build e87945a ohne Schlafmodus aus; daher ist der Hänger kein
Nachweis für einen Fehler beim Eintritt in Light Sleep. Die blockierende
Operation und Ursache sind nicht bekannt; ein weiterer Hardwaretest mit
zusätzlicher Display-Diagnose ist erforderlich.
Status: [HW], Controller: SSD1677.
Quelle: Nutzerlog vom 2026-12-28; Build https://github.com/Knipsknirps/Sticky-Zork/actions/runs/52307773300

## 2026-12-28 Display-Hänger direkt nach Start (Sticky-Zork@28050f3)

Der Nutzer meldet beim SSD1677 einen Hänger unmittelbar nach dem Start. Der
erste Full-Refresh war erfolgreich; danach blieb der Worker bei
`phase=updating pending=4 displayed=2` hängen. Die UI ignorierte Berührungen
wegen des ausstehenden Frames. Es gab keinen Hinweis auf einen Aufruf des
Schlafmodus; BLE war noch nicht aktiviert. Der genaue blockierende
Treiberschritt und die Ursache sind weiterhin unbekannt.
Status: [HW], Controller: SSD1677.
Quelle: Nutzerlog vom 2026-12-28; Build https://github.com/Knipsknirps/Sticky-Zork/actions/runs/52320508665

## 2026-12-30 Standalone-Flash-Image (Sticky-Zork@b45f7e0)

Der Launcher-Build bleibt ein App-Image für den bmorcelli-Launcher. Das
Standalone-Artefakt kombiniert den Bootloader und die App aus `sticky-game`
mit der Factory-Partitionstabelle aus dem normalen `sticky`-Build. Die CI
prüft ein 32-MB-Merged-Image mit Factory-App ab `0x10000` (8 MiB), Tabelle ab
`0x8000` und Bootloader ab `0x0`. Ein zusätzlicher PlatformIO-Build mit neuem
`sdkconfig`-Namen scheiterte an der LVGL-Komponentenerkennung; die CI verwendet
deshalb die vorhandenen Builds. Das Image ist nicht auf Hardware gebootet;
QEMU emuliert den benötigten Octal-PSRAM nicht. Flashen ab `0x0` ersetzt den
Launcher und andere interne Flash-Inhalte. Story-Dateien bleiben auf der
microSD-Karte erforderlich und sind nicht im Image enthalten.

Status: [Q], Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/025097c
CI-Build: https://github.com/Knipsknirps/Sticky-Zork/actions/runs/52725349057 (grün).
SHA-256 des Images: `bb4cb6e306cbaf1d475f0b8ebea070544720d6ec69940ab882e89d91ddcca140`.

## 2026-12-30 Standalone-Firmware auf Hardware getestet (v0.2.0)

Der Nutzer hat das vollständige Standalone-Image auf seinem reTerminal Sticky
erfolgreich getestet. Das Testgerät hat den SSD1677-Controller. Daraus folgt
keine Aussage über SSD2677. Das Image wird für v0.2.0 als Pre-Release
veröffentlicht; der Flash-Vorgang ersetzt einen installierten Launcher und
andere interne Flash-Inhalte.

Status: [HW], Controller: SSD1677.
Quelle: Nutzerbestätigung vom 2026-12-30; Image aus
https://github.com/Knipsknirps/Sticky-Zork/actions/runs/52725349057

## 2026-12-30 Fehlende Story-Dateien auf Hardware (v0.2.0)

Der Nutzer berichtet, dass `Zork2.z3` und `zork3.z3` im Verzeichnis `games`
auf seinem Sticky nicht in der Story-Auswahl erscheinen, auch nach erneutem
Flashen. Größe und Inhalt dieser konkreten Dateien sind nicht bekannt; die
Ursache ist noch nicht ermittelt.
Status: [HW], Controller: SSD1677.
Quelle: Nutzerbericht vom 2026-12-30; Firmware
https://github.com/Knipsknirps/Sticky-Zork/releases/tag/v0.2.0

Im nativen LVGL-Simulator wurden drei erzeugte V3-Dateien mit den Namen
`zork1.z3`, `Zork2.z3` und `zork3.z3` gemeinsam angezeigt. Dies bildet das
Dateisystem der SD-Karte oder den SD-Zugriff auf der Hardware nicht nach.
Status: [SIM], Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/blob/9f7da8344c09a89d560341c3b2aa2ba9ff0ff45d/src/game_storage.cpp

## 2026-12-30 Story-Dateien waren keine V3-Spieldateien (Sticky-Zork@b5f36b2)

Der Nutzer prüfte die betroffenen Dateien: `zork2.z3`, `zork3.z3` und `s4.z3`
begannen mit Byte `0x3c` und waren jeweils größer als 128 KiB; die angezeigte
`zork1.z3` begann mit `0x03`. Die Dateien mit `0x3c` sind keine gültigen
V3-Story-Dateien; ihr Anfang ist mit HTML vereinbar, ihr vollständiger Inhalt
wurde nicht untersucht. Der Scanner blendete sie bislang ohne Hinweis aus.
Status: [HW] (Nutzerbericht und Dateiprüfung), Controller: SSD1677.
Quelle: Nutzerausgabe vom 2026-12-30; Firmware
https://github.com/Knipsknirps/Sticky-Zork/releases/tag/v0.2.0

Die Auswahl meldet nun die Anzahl ungültiger oder nicht lesbarer `.z3`-Dateien.
Ein Hosttest deckt gültige und ungültige Dateien gemeinsam ab. Ein erneuter
Test der geänderten Firmware auf Hardware steht aus.
Status: [SIM], Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/b5f36b2b795b3be69de55b25a2d41cf70b2e03c1

## 2026-12-30 Story-Auswahl und Speichern auf Hardware (Sticky-Zork@b5f36b2)

Der Nutzer berichtet, dass sich gültige `.z3`-Spiele auf seinem Sticky im
Startbildschirm auswählen lassen. Speichern, Beenden und anschließendes Starten
eines anderen Spiels funktionierten bei seinem Test wie erwartet.
Status: [HW], Controller: SSD1677.
Quelle: Nutzerbericht vom 2026-12-30; getesteter Build
https://github.com/Knipsknirps/Sticky-Zork/actions/runs/52824988209
