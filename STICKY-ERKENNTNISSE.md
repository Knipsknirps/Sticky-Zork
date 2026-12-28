## 2026-12-28 Refresh-Wakeup und Dialogschrift (Sticky-Zork@40c7c69)

Der Refresh-Worker verwendet statt eines FreeRTOS-Task-Notificationszähls ein
binäres Semaphor plus einen zweisekündigen Periodencheck. Dadurch kann ein
ausstehendes Bild auch nach einem möglicherweise verlorenen Wakeup erneut
geprüft werden. Nach einer ausstehenden Frame-Generation länger als 12 Sekunden
meldet die Firmware Worker-Phase, Frame-Generation und freien Worker-Stack.
Status: [SIM], Controller: SSD1677. Diese Veränderung ist noch nicht als
Hardwareursache oder Hardwarefix bestätigt.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/40c7c69d5f3fe3ca3c893ddd374b91eb8dbc909f

Die Slotüberschrift, Über-schreib-Abfrage und Slotbeschriftungen verwenden
Montserrat 24 statt 16 Punkt. Der native LVGL-Simulator prüft zusätzlich, dass
Modalüberschrift und Schaltflächen innerhalb des Dialogs liegen.
Status: [SIM], Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Zork/commit/40c7c69d5f3fe3ca3c893ddd374b91eb8dbc909f
