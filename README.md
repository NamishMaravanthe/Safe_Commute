# ESP32 Smart Transport Seat Allocation

An ESP32-based public-transport prototype combining RFID passenger identification, seat allocation, fare/balance handling, a TFT interface, gate servos and bus-control inputs.

## What is included

This folder preserves four source snapshots from the supplied archive:

| Snapshot | Notes |
|---|---|
| `BASE/BASE.ino` | Earlier integrated version. |
| `final/final.ino` | Later version; pin assignments differ from `BASE`. |
| `Final_Standing/Final_Standing.ino` | Adds standing-passenger handling and extra switches; defines a standing capacity of two. |
| `GrandFinal/GrandFinal.ino` | Separate later snapshot without the same standing-control definitions. |

These are retained as distinct historical versions, not merged. Review the pin definitions and code before choosing one to upload.

## Hardware indicated by the source

- ESP32 development board
- MFRC522 RFID reader
- ILI9341 TFT display
- Entry/exit servo motors
- Motor output, buzzer and push-button/switch inputs

### Pin map in `Final_Standing/Final_Standing.ino`

| Function | ESP32 GPIO |
|---|---:|
| MFRC522 RST / SS | 17 / 22 |
| TFT CS / DC / RST | 15 / 2 / 4 |
| Entry / exit servo | 27 / 14 |
| Motor | 25 |
| Switch inputs | 33, 32, 12, 13 |
| Buzzer | 21 |

Other snapshots use different pin assignments. In particular, `BASE/BASE.ino` and `final/final.ino` do not share an identical servo mapping.

## Libraries

Install the Arduino libraries matching these includes:

- MFRC522
- Adafruit GFX Library
- Adafruit ILI9341
- ESP32Servo

`Preferences` is provided by the ESP32 Arduino core. The source also includes Adafruit font headers from the GFX library.

## Open in Arduino IDE

Open the `.ino` file inside the version folder you intend to test. Select an ESP32 board and its serial port, install the dependencies, verify the GPIO wiring, then compile and upload.

## Important notes

- The code uses project-specific RFID card/category data and balance logic. Inspect and configure these values for your own test cards.
- This is a prototype, not a certified fare collection or passenger-safety system.
- No wiring diagram or complete bill of materials was present in the supplied source archive.
- The archive did not establish which snapshot is the final, tested release. Compare and bench-test before deployment.
