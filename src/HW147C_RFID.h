#pragma once

#include <Arduino.h>
#include <Wire.h>

// Data of one ISO14443A card, filled in by HW147C_RFID::readCard().
struct HW147C_Card {
  uint8_t uid[10] = {0};
  uint8_t uidLength = 0;  // 4, 7 or 10 bytes
  uint8_t sak = 0;
  uint8_t atqa[2] = {0};

  // UID in uppercase hex. Without a separator: "A1B2C3D4". uidString(':'): "A1:B2:C3:D4".
  String uidString(char separator = '\0') const;

  // Card type guessed from the SAK, e.g. "MIFARE Classic 1K".
  const char *typeName() const;
};

// I2C driver for the HW-147C RFID module (Si512 / PN512 chip, address 0x28).
class HW147C_RFID {
 public:
  static constexpr uint8_t DEFAULT_ADDRESS = 0x28;
  static constexpr uint32_t DEFAULT_I2C_FREQ = 100000;
  static constexpr int8_t DEFAULT_RST_PIN = 4;

  // rstPin: GPIO wired to the module's RST pin. The default is fine even if RST is not connected.
  // Pass -1 if that GPIO is used for something else; the library will then leave it alone.
  explicit HW147C_RFID(int8_t rstPin = DEFAULT_RST_PIN, uint8_t address = DEFAULT_ADDRESS, TwoWire &wire = Wire);

  // Starts the I2C bus and sets up the chip. Returns true if the reader is ready.
  bool begin(int8_t sdaPin, int8_t sclPin, uint32_t i2cFrequency = DEFAULT_I2C_FREQ);

  // Reads one card; returns false right away if there is no card.
  // haltAfterRead = true: a card is read once per tap (remove it before it can be read again).
  bool readCard(HW147C_Card &card, bool haltAfterRead = true);

  // Tells the active card to stay silent until it is removed from the reader.
  void haltCard();

  // Call this continuously in loop(). Every intervalMs the reader is checked, and set up again if
  // the chip does not respond or its antenna is off. Returns isReady().
  bool maintain(uint32_t intervalMs = 3000);

  // Frees a stuck I2C bus, resets the chip if needed, then sets it up again.
  // Calls Wire.end() and Wire.begin(), so other devices on the same bus are briefly disconnected.
  bool recover();

  // Result of the last begin() / maintain() / recover().
  bool isReady() const { return ready_; }

  // Asks the chip right now: is it still responding, with its antenna on?
  bool isAlive();

  // Contents of VersionReg; 0xFF if the chip does not respond.
  uint8_t chipVersion();

  // Where status messages and hints are printed. Default: Serial. setDebug(nullptr) = silent.
  void setDebug(Print *output) { debug_ = output; }

 private:
  enum class Status : uint8_t { Ok, Timeout, Collision, Error };

  bool writeReg(uint8_t reg, uint8_t value);
  bool readReg(uint8_t reg, uint8_t &value);
  bool setBits(uint8_t reg, uint8_t mask);
  bool clearBits(uint8_t reg, uint8_t mask);

  Status transceive(const uint8_t *tx, uint8_t txLength, uint8_t *rx, uint8_t &rxLength, uint8_t txLastBits = 0);
  bool requestCard(uint8_t *atqa);
  bool selectCard(HW147C_Card &card);

  bool prepareReader();
  bool initChip();
  bool hardReset();
  void recoverBus();
  void debugLine(const char *message);
  void suggestResetPin();

  TwoWire &wire_;
  Print *debug_ = &Serial;
  uint32_t i2cFrequency_ = DEFAULT_I2C_FREQ;
  unsigned long lastCheckMs_ = 0;
  uint8_t address_;
  int8_t rstPin_;
  int8_t sdaPin_ = -1;
  int8_t sclPin_ = -1;
  bool ready_ = false;
};
