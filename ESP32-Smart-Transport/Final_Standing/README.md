# Final Standing

This folder contains an individual Arduino/ESP32 sketch project or a separately preserved development variant from the supplied source archive.

## Source files

- `Final_Standing.ino`

## Libraries and platform

The source includes the following headers; install the corresponding libraries where they are not part of the Arduino core:

- `Adafruit_GFX.h`
- `Adafruit_ILI9341.h`
- `ESP32Servo.h`
- `Fonts/FreeSerif12pt7b.h`
- `Fonts/FreeSerif18pt7b.h`
- `Fonts/FreeSerif9pt7b.h`
- `MFRC522.h`
- `Preferences.h`
- `SPI.h`

## Pin and configuration references

The following pin/configuration declarations were found in the source. Verify them against the actual hardware before wiring:

- `#define RST_PIN 17`
- `#define SS_PIN 22`

## Build and upload

1. Open the `.ino` file in Arduino IDE.
2. Select the board that matches the hardware used by this sketch.
3. Install any required external libraries listed above.
4. Check board-specific pin assignments and power requirements.
5. Verify, upload, and test with the hardware safely secured.

## Notes

This README describes the source files present in this folder. A folder name or source snapshot does not establish that the sketch is the latest or fully tested version. Compare alternate versions and validate the hardware configuration before use.
