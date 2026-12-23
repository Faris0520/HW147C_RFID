# HW147C_RFID

**English** | [Bahasa Indonesia](README.id.md)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-red.svg)
![Framework: Arduino](https://img.shields.io/badge/Framework-Arduino-00979D.svg)

Arduino library for reading card UIDs with the **HW-147C** RFID/NFC module (**Si512 / PN512** chip) over I2C on ESP32.

The HW-147C looks like a PN532 module, but it has a different chip, I2C address and protocol, so PN532 libraries cannot detect it. This library talks to the chip directly.

## Features

- Reads 4, 7 and 10 byte UIDs from ISO14443A cards (MIFARE Classic, Ultralight, NTAG, DESFire and others)
- Guesses the card type from its SAK
- Recovers from a stuck I2C bus or a chip that has reset itself
- Prints diagnostic messages that point to wiring problems
- Needs no other libraries

## Contents

- [Compatibility](#compatibility)
- [Wiring](#wiring)
- [Installation](#installation)
- [Quick start](#quick-start)
- [API reference](#api-reference)
- [Troubleshooting](#troubleshooting)
- [Limitations](#limitations)
- [License](#license)

## Compatibility

This library supports **ESP32** boards with the Arduino framework.

To check your module, run an I2C scanner or the [ReadUID](examples/ReadUID/ReadUID.ino) example, which scans the bus if it cannot find the reader.

| Address found | Meaning |
|---|---|
| `0x28` | Probably compatible. Other chips use this address too, so confirm with `ReadUID` |
| `0x24` | This is a PN532. Use a PN532 library, such as Adafruit PN532 |
| None | Check the wiring. If the module has a mode switch or jumper, set it to I2C |

## Wiring

![Wiring diagram: HW-147C to ESP32](docs/images/wiring.png)

<!-- Photo of the module: save it as docs/images/hw147c-module.jpg, then remove this comment's markers.
![HW-147C module](docs/images/hw147c-module.jpg)
-->

| HW-147C | ESP32 | Notes |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| SDA | GPIO 21 | Set in `begin()` |
| SCL | GPIO 22 | Set in `begin()` |
| RST | GPIO 4 | Optional but recommended |

### RST pin

If the module fails to respond, the library resets the chip through RST and tries again. It uses **GPIO 4** by default.

| Your setup | Code |
|---|---|
| RST on GPIO 4, or not connected | `HW147C_RFID rfid;` |
| RST on another pin | `HW147C_RFID rfid(5);` |
| GPIO 4 is used for something else | `HW147C_RFID rfid(-1);` |

> [!IMPORTANT]
> With the default setting, the library drives GPIO 4 as an output even if RST is not connected. Pass `-1` or another pin if your project uses GPIO 4.

## Installation

### Arduino IDE

1. If you have not already, install **esp32 by Espressif Systems** from **Tools > Board > Boards Manager**.
2. On the GitHub page, click **Code > Download ZIP**. Do not extract the file.
3. In the Arduino IDE, open **Sketch > Include Library > Add .ZIP Library** and select the ZIP file.

### PlatformIO

Add the repository to `lib_deps` in `platformio.ini`. This requires Git.

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    https://github.com/Pamungkas584/HW147C_RFID.git
```

Without Git, download the ZIP and extract it into your project's `lib/` folder. You do not need the `lib_deps` entry in that case.

## Quick start

```cpp
#include <Arduino.h>
#include <HW147C_RFID.h>

HW147C_RFID rfid;  // RST on GPIO 4 (optional)

void setup() {
  Serial.begin(115200);
  delay(500);

  if (rfid.begin(21, 22)) {  // SDA, SCL
    Serial.println("Ready. Tap a card...");
  } else {
    Serial.println("Reader not detected. Check the wiring.");
  }
}

void loop() {
  rfid.maintain();  // Checks the reader regularly and recovers it if needed

  HW147C_Card card;
  if (rfid.readCard(card)) {
    Serial.println("UID  : " + card.uidString(':'));
    Serial.printf("Type : %s\n", card.typeName());
  }

  delay(50);
}
```

Open the Serial Monitor at 115200 baud and tap a card:

```text
[RFID] VersionReg: 0x82
[RFID] Reader ready.
Ready. Tap a card...
UID  : A1:B2:C3:D4
Type : MIFARE Classic 1K
```

`VersionReg` may differ on your module. Any value other than `0x00` or `0xFF` means the chip is responding.

For a fuller version, open **File > Examples > HW147C_RFID > ReadUID** in the Arduino IDE, or see [ReadUID.ino](examples/ReadUID/ReadUID.ino).

## API reference

### `HW147C_RFID`

```cpp
HW147C_RFID rfid(rstPin, address, wire);
```

All parameters are optional.

| Parameter | Default | Description |
|---|---|---|
| `rstPin` | `4` | GPIO connected to RST, or `-1` to disable it |
| `address` | `0x28` | I2C address of the module |
| `wire` | `Wire` | I2C bus to use, for example `Wire1` |

| Method | Returns | Description |
|---|---|---|
| `begin(sdaPin, sclPin, i2cFrequency = 100000)` | `bool` | Starts I2C and the reader. `true` if the reader is ready |
| `readCard(card, haltAfterRead = true)` | `bool` | Reads one card into `card`. `false` if there is no card. Pass `false` as the second argument to read a card again while it stays on the reader |
| `haltCard()` | `void` | Silences the active card until it is removed |
| `maintain(intervalMs = 3000)` | `bool` | Checks the reader every `intervalMs` and recovers it if needed. Call it in `loop()` |
| `recover()` | `bool` | Recovers the I2C bus and the chip immediately |
| `isReady()` | `bool` | Result of the last `begin()`, `maintain()` or `recover()` |
| `isAlive()` | `bool` | Checks the chip and its antenna immediately |
| `chipVersion()` | `uint8_t` | Chip version register, or `0xFF` if the chip does not respond |
| `setDebug(output)` | `void` | Where to print messages. Default `&Serial`. Pass `nullptr` to silence them |

### `HW147C_Card`

| Member | Type | Description |
|---|---|---|
| `uid` | `uint8_t[10]` | UID bytes |
| `uidLength` | `uint8_t` | UID length: 4, 7 or 10 |
| `sak`, `atqa` | `uint8_t`, `uint8_t[2]` | Raw card data used to identify the card type |
| `uidString()` | `String` | UID as text, such as `A1B2C3D4` |
| `uidString(':')` | `String` | UID with a separator, such as `A1:B2:C3:D4` |
| `typeName()` | `const char *` | Likely card type, or `Unknown` |

## Troubleshooting

| Symptom | What to do |
|---|---|
| `Module not responding on the I2C bus` | Check for swapped SDA/SCL wires, 3.3V power, GND and I2C mode |
| `SCL held LOW` | Check the SCL wire and the module's power |
| The reader is ready but cards are not read | Hold the card closer. Make sure it is a 13.56 MHz card, not 125 kHz |
| A card is only read once | This is the default. Remove the card first, or use `readCard(card, false)` |
| The module hangs until it is power cycled | Connect RST and call `maintain()` in `loop()` |
| The reader stops when a relay switches | Power the relay separately, connect RST and call `maintain()` in `loop()` |

## Limitations

- Reads UIDs only. Reading or writing card memory is not supported.
- Reads one card at a time. Cards presented together are not told apart.
- `begin()`, `maintain()` and `recover()` may restart the I2C bus, which briefly affects other devices on it.

> [!WARNING]
> UIDs can be cloned. Do not rely on a UID alone to protect anything important.

## License

Released under the [MIT License](LICENSE).
