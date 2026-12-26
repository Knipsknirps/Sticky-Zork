# Sticky-Zork

Sticky-Zork is an ESP-IDF project for classic Z-machine text adventures on the [Seeed Studio reTerminal Sticky](https://www.seeedstudio.com/reTerminal-Sticky-p-6861.html).

The initial focus is **Zork I, II and III**. The intended firmware combines a Z-machine interpreter with an E-Ink interface, touch and hardware-button input, microSD storage, and saved games.

## Project status

The project includes a PlatformIO/ESP-IDF foundation, a host-testable UI model, and a hardware diagnostic. Display output, touch coordinates and FAT mounting have been tested on a Sticky. An experimental Bocfel prototype has also run Zork I interactively on the device through a serial terminal. On the host, Zork I save and restore have been tested; save/restore and long sessions still need device testing.

The on-device game interface, touch keyboard, story picker and game menu described below are **planned**, not yet implemented.

## Planned interface

The game screen uses the existing 800 × 480 landscape orientation. A reading view reserves most of the display for the transcript, with a persistent directional pad and Up/Down movement buttons. A touch keyboard can be shown or hidden; when shown, the transcript viewport becomes smaller rather than being covered, and the transcript remains available.

The upper hardware page button scrolls back through the transcript; the lower one scrolls toward the latest output. There are no separate on-screen transcript scrolling buttons. The game menu provides **Save**, **Load**, **Help** and **Quit**. A start screen allows the player to choose a `.z3` story file from microSD. Interface labels and project documentation are in English.

Concept mockups (800 × 480 monochrome BMP): [reading](docs/mockups/01-reading.bmp), keyboard [letters](docs/mockups/02-keyboard.bmp), [numbers](docs/mockups/02-keyboard-numbers.bmp) and [symbols](docs/mockups/02-keyboard-symbols.bmp), [menu](docs/mockups/03-menu.bmp), and [story selection](docs/mockups/04-story-selection.bmp). The story names shown are examples, not bundled files.

The keyboard concept uses an English QWERTY layout, Shift, Backspace at the right of the letter rows, and switchable number and symbol layers. Tapping the command line is intended to position the caret for editing; Backspace removes the character before it. These are design proposals, not implemented controls.

To regenerate the three keyboard mockups with a C++17 compiler (no additional image library required):

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic -I src/graphics \
  tools/keyboard_mockup.cpp src/graphics/canvas.cpp src/graphics/font.cpp \
  -o /tmp/sticky-keyboard-mockup
/tmp/sticky-keyboard-mockup docs/mockups
python3 -m unittest discover -s tests -p 'test_keyboard_mockups.py'
```

The test also runs in GitHub Actions and checks that the checked-in BMPs match the generator.

GitHub Secret Scanning is available for this repository. The `CodeQL` workflow
analyzes host-built C++ components and Bocfel; it does not cover the
ESP-IDF-specific hardware paths. Its first run requires GitHub Actions approval.

### LVGL keyboard hardware prototype

The separate `sticky-lvgl` build is an experimental keyboard and E-Ink test, not
a game. It uses LVGL 9.6.1 and the existing display and GT911 drivers. Touch a
character, switch between letters and symbols, tap within the text to move the
cursor, use Backspace, and hide/show the keyboard. Display updates are queued
and may lag behind touch; partial refresh behavior and ghosting require testing
on the physical device. No story file is required.

The bottom-left keyboard icon closes the keyboard, and the separate screen
button can show it again. The Enter key submits a one-line command
(`LV_EVENT_READY`); the checkmark button is hidden because it duplicated Enter.
In this keyboard-only prototype, the ready event is tested but is not yet
connected to a game.

The **BLE Scan** button starts BLE only when explicitly tapped. The
prototype then scans for a BLE HID keyboard. It supports US-QWERTY and German
QWERTZ, including German umlauts, AltGr and common accent dead keys, as well as
Shift, Caps Lock, the numeric keypad, left/right arrows, Delete, Backspace and
Enter. Num Lock is initially on; when off, keypad left, right and Delete work as
navigation keys. Lock indicator LEDs are updated when the keyboard supports an
output report.

The prototype reads the optional HID Information country code: German (9) and
US (33) select the corresponding layout. Most keyboards report zero; in that
case, or for an unsupported code or a read failure, select **DE QWERTZ** or
**US QWERTY** on the screen. Bluetooth text input waits until a layout is known;
the touch keyboard is unaffected. Either button also overrides detection, and
the choice is saved in NVS for that Bluetooth address. Some devices rotate
their Bluetooth address, in which case the selection may be requested again.
Other national layouts are not supported. The UI updates
connection and pairing status; bonds are stored in NVS for reconnects. This
prototype continues scanning in 30-second rounds after a keyboard disconnects
or is not found. The five-minute idle timer is not restarted by each scan
retry. After five minutes without a connected keyboard, Bluetooth is stopped
automatically to avoid prolonged power consumption. Tap **BLE Scan** again to
restart it.

The keyboard host is adapted from Draftling's MIT-licensed BLE component at
[clackups/draftling at `99309e2`](https://github.com/clackups/draftling/tree/99309e2bfa803a99d58c453ea345e3c250abc59f/firmware/components/ble_keyboard).
Draftling's complete firmware requires ESP-IDF 6.1; Sticky-Zork remains on its
device-tested ESP-IDF 5.4.1 and uses its bundled `esp_hid` host. The initial BLE
prototype has connected to an RK98RGB keyboard on the Sticky, including Caps
Lock, keypad entry, manual layout selection and German character input. The
RK98RGB reports country code 0; automatic layout selection from a supported
country code has not been tested on hardware.

Known limitation: the Bluetooth prototype has rebooted during connection
while processing a queued GATT request. The backtrace points to a buffer
ownership bug in ESP-IDF 5.4.1; a fix has not yet been validated on the Sticky.

The input font is a subset of Montserrat, distributed under the SIL Open Font
License in `third_party/Montserrat-OFL.txt`.

Build the app image with:

```sh
IDF_COMPONENT_MANAGER=0 SDKCONFIG_DEFAULTS='sdkconfig.defaults;sdkconfig.sticky-lvgl.defaults' pio run -e sticky-lvgl
```

The component manager is disabled for this build because ESP-IDF 5.4.1's
bundled manager cannot parse LVGL 9.6.1's conditional manifest. LVGL itself is
provided by PlatformIO's pinned `lib_deps`.

The `sticky-lvgl-prototype` workflow artifact contains only `firmware.bin` for a
Launcher app slot. It is not a full flash image and must not be written at
`0x0`. The serial prototype and diagnostic remain separate builds.

### Interactive LVGL simulator

The native simulator runs the **same LVGL keyboard screen code** as the hardware
prototype. It opens an 800 × 480 black-and-white window; use the mouse or a host
touchscreen to operate it. This is a keyboard experiment, not the game.
It does not emulate ESP32, BLE pairing/input, GT911, E-Ink refresh timing,
ghosting or other device hardware. Hardware validation is still required.

On macOS or Linux, install Git, CMake 3.20 or newer, a C/C++ compiler and
Python 3 with Tkinter. Then run:

```sh
cmake -S simulator/lvgl -B simulator/lvgl/build -DCMAKE_BUILD_TYPE=Release
cmake --build simulator/lvgl/build -j 2
python3 -m unittest discover -s simulator/lvgl -p 'test_*.py'
python3 simulator/lvgl/run.py
```

The first CMake configure downloads the same pinned LVGL revision used by the
firmware. A graphical desktop is required to open the window, but not to run
the pointer and rendering tests. The simulator thresholds RGB565 pixels to
black and white using the device conversion threshold; it does not simulate
physical panel orientation or refresh behavior.

The user's other repositories were also reviewed for simulator approaches.
CrossPlay Backgammon has an SDL desktop simulator and a browser/WASM port built
around its own firmware and HAL. Its original code is MIT-licensed, while
third-party components have their own terms and the combined firmware is
GPLv3. Sticky-Backgammon has GPL-3.0 host tests with simulated touch and a
framebuffer, but no interactive graphical simulator was found there.
Sticky-Launcher has host policy tests, not a graphical device simulator.
No code from these repositories was copied into this simulator.

The [Sticky Playground registry](https://github.com/Seeed-Projects/reterminal-sticky-playground-registry)
lists tested community projects. [Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny)
(MIT) includes a touch keyboard for naming a pet and shares this project's
canvas and hardware-driver heritage. [Sticky OS](https://github.com/Sticky-OS/sticky-os)
(MIT) also includes a touch keyboard, but is built around Arduino and its own UI.
[SolarOS](https://github.com/nilseuropa/solar_os) (Apache-2.0) has an on-screen
keyboard coupled to its display, input-routing and session services. These are
references, not code imported into the LVGL prototype.

## Architecture and roadmap

1. ESP-IDF/PlatformIO foundation and hardware diagnostic, including the shared display/microSD SPI bus.
2. [Bocfel](https://github.com/erkyrath/bocfel) as a separate interpreter component, with a Sticky-specific I/O adapter.
3. Landscape reading view, touch keyboard, hardware-button scrolling, game menu and story selection.
4. MicroSD story loading and Quetzal-compatible save/restore, with visible errors for missing cards, invalid saves or full storage.
5. Batch E-Ink updates instead of refreshing for each character; use partial updates where suitable and periodic full refreshes.
6. Validate Zork I, including save/restore and long sessions, then extend testing to Zork II and III.

## Building and testing

### Host UI test

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I components/adventure_ui/include \
  components/adventure_ui/adventure_ui.cpp \
  components/adventure_ui/story_catalog.cpp \
  tests/adventure_ui_test.cpp \
  -o /tmp/sticky-zork-ui-tests
/tmp/sticky-zork-ui-tests
```

### Firmware build

Install PlatformIO Core, then build the diagnostic:

```sh
pio run -e sticky
```

Build the separate serial interpreter prototype with:

```sh
SDKCONFIG_DEFAULTS='sdkconfig.defaults;sdkconfig.sticky-serial.defaults' pio run -e sticky-serial
```

The serial prototype requires the Sticky's octal PSRAM. The `Firmware` GitHub Actions workflow builds both variants. The `sticky-firmware` artifact contains the full diagnostic image `sticky-flash.bin`; `sticky-serial-prototype` contains only the app image `firmware.bin`. Only the diagnostic is booted in the simulator: QEMU does not emulate the octal PSRAM needed by the serial prototype.

### Experimental serial Bocfel prototype

Place a legally obtained Zork I story file at `games/zork1.z3` on a FAT-formatted microSD card; story files are not included. Insert the card before starting the firmware. Install the serial `firmware.bin` in a separate Launcher app slot; **do not flash this app-only image at `0x0`**. The Launcher, bootloader and partition table must remain intact.

Use the same UART0 connection as the boot log, at 115200 baud with CR line endings. For example, on Linux:

```sh
picocom -b 115200 --echo --flow n /dev/ttyACM0
```

Replace the device path as needed. Exit picocom with Ctrl+A, then Ctrl+X. Game output and commands use the serial terminal, not the display or touch screen. The display shows prototype and microSD status.

The generic Bocfel save/restore prompt requires a full path such as `/sdcard/zork1.sav` and can overwrite an existing file. Use a backed-up test card. Serial interaction with Zork I has been confirmed on one Sticky; device save/restore and extended sessions remain unverified. The normal `sticky` image retains the touch diagnostic.

The optional host smoke test accepts an existing `zork1.z3` through `STICKY_ZORK_TEST_STORY`; it runs a short interaction and save/restore using a temporary file. Without this variable it checks interpreter startup and missing-file handling only.

### Flashing and testing the hardware diagnostic

**Warning:** `sticky-flash.bin` is a complete 32 MB image. Flashing it overwrites the existing firmware and all internal flash data, including NVS and other partitions. Back up anything needed first. Flashing at `0x0` with esptool also overwrites an installed Launcher; follow the Launcher's installation procedure and partition layout if you want to keep it. This image is an experimental diagnostic, not a playable Zork build.

Download and extract `sticky-firmware` from a successful workflow. With esptool installed and the correct serial port:

```sh
esptool.py --chip esp32s3 --port /dev/ttyACM0 --baud 460800 \
  write_flash --flash_mode keep --flash_freq keep --flash_size keep 0x0 sticky-flash.bin
```

Adjust the port if necessary. If upload does not start, use Seeed's instructions to enter download mode. The individual `firmware.bin` is **not** the complete image.

After startup, the display should show `STICKY HARDWARE TEST`, the detected display controller, and touch and microSD status. `TOUCH: READY` initially confirms only that the controller responds over I2C. A touch should produce coordinates and a circle after an E-Ink refresh. `FAT MOUNT OK` means the card was mounted and its capacity queried; `NO CARD` and `MOUNT ERROR` indicate a missing card or error. Additional messages and card capacity are available on the serial console at 115200 baud.

The diagnostic does not format the card or intentionally write files, but it does not explicitly mount FAT read-only. Use a backed-up test card. Refreshes can take several seconds, during which touches are not processed. Display initialization errors are reported only on the serial console. An E-Ink image remains visible after reset and does not by itself prove the diagnostic is still running.

To create the complete diagnostic image locally after building:

```sh
python3 simulator/merge.py .pio/build/sticky .pio/build/sticky/sticky-flash.bin
```

### ESP32-S3 simulator

The simulator boots the complete diagnostic flash image in Espressif's QEMU fork and checks serial startup output. Docker and a previously built or downloaded image are required:

```sh
docker build -f simulator/Dockerfile -t sticky-zork-simulator .
docker run --rm -v "$(pwd)/.pio/build/sticky:/firmware:ro" sticky-zork-simulator --flash /firmware/sticky-flash.bin
```

For a downloaded artifact, mount the directory containing `sticky-flash.bin` at `/firmware`. QEMU uses a temporary copy. Without `--flash`, the wrapper instead combines the three individual images temporarily.

The simulator emulates the ESP32-S3 and a 32 MB SPI flash, but not octal PSRAM. The diagnostic tolerates missing PSRAM at startup in QEMU; the physical display needs it. A patch enables 32 MB flash in the pinned [Espressif QEMU version](https://github.com/espressif/qemu/tree/esp-develop-9.2.2-20261109); the unpatched ESP32-S3 model supports at most 16 MB. The QEMU license and patch are in the container under `/usr/local/share/licenses/qemu/`. Display, touch, microSD, power consumption and other board peripherals are not emulated, so this is not a hardware test.

Run wrapper tests without Docker:

```sh
python3 -m unittest discover -s simulator -p 'test_*.py'
```

## Related projects

- [reTerminal Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny): MIT-licensed ESP-IDF 5.4.1/PlatformIO reference for SSD1677/SSD2677 displays, touch, microSD, RTC and sleep.
- [reTerminal Sticky InkSalah](https://github.com/limengdu/reTerminal_Sticky_InkSalah): MIT-licensed ESP-IDF examples for offline operation and native E-Ink.
- [Bocfel](https://github.com/erkyrath/bocfel): MIT-licensed C++14 Z-machine interpreter, used for the current prototype.
- [Frotz](https://github.com/curiousdannii/frotz): established C Z-machine interpreter, licensed under GPL-2.0.

## Zork story files

Historical source collections exist for [Zork I](https://github.com/historicalsource/zork1), [Zork II](https://github.com/historicalsource/zork2), and [Zork III](https://github.com/historicalsource/zork3). Their respective `COMPILED` directories contain `zork1.z3`, `zork2.z3`, and `zork3.z3`.

The repositories identify their collections as MIT-licensed. Do not assume that this alone establishes all usage, trademark, or distribution rights for the game contents. Confirm permission with the rights holders or repository publishers before redistributing story files.

## Attribution

- The board definition, display and touch drivers, logging header, canvas and font come from [reTerminal Sticky Bunny](https://github.com/limengdu/reTerminal_Sticky_Bunny/tree/084ad9c0218544e250f11d96a1de9061db9f1f0c); its MIT license is in [`third_party/sticky-bunny-LICENSE`](third_party/sticky-bunny-LICENSE).
- The interpreter comes from [Bocfel](https://github.com/erkyrath/bocfel/tree/f3bab004d2c16be3f8000b82e4da9cb5f74d30dd), commit `f3bab004d2c16be3f8000b82e4da9cb5f74d30dd`; its MIT license is in [`components/bocfel/LICENSE`](components/bocfel/LICENSE).
- The LVGL prototype uses [LVGL 9.6.1](https://github.com/lvgl/lvgl/tree/a57f5f6880774798fed780267f0c7f7ed28e4973), commit `a57f5f6880774798fed780267f0c7f7ed28e4973`; its MIT license is in [`third_party/lvgl-LICENSE`](third_party/lvgl-LICENSE).
- Check story-file and trademark rights separately before redistribution. An MIT-licensed interpreter does not grant rights to the game data.
