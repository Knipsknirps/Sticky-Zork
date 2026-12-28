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
