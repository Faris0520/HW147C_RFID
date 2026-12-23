// Reads RFID card UIDs with the HW-147C module (I2C).
// Open the Serial Monitor at 115200 baud, then tap a card.

#include <Arduino.h>
#include <HW147C_RFID.h>

// Change these to match your wiring
const int8_t SDA_PIN = 21;
const int8_t SCL_PIN = 22;

// The module's RST pin uses GPIO 4 by default. Connecting it is optional.
// Another pin: HW147C_RFID rfid(5);  No RST: HW147C_RFID rfid(-1);
HW147C_RFID rfid;

// Lists every device on the I2C bus, to help find out why the reader is not detected
void scanI2C() {
  Serial.println("Scanning for I2C devices...");
  int found = 0;

  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  Found at 0x%02X\n", address);
      found++;
    }
  }

  if (found == 0) {
    Serial.println("  No device responded.");
  } else {
    Serial.println("  The HW-147C module should appear at 0x28.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== HW-147C RFID test ===");

  if (rfid.begin(SDA_PIN, SCL_PIN)) {
    Serial.println("Ready. Tap a card...");
  } else {
    Serial.println("Reader not detected.");
    scanI2C();
  }
}

void loop() {
  // Checks the reader every 3 seconds and sets it up again if something is wrong
  rfid.maintain();

  HW147C_Card card;
  if (rfid.readCard(card)) {
    Serial.println("--- Card read ---");
    Serial.println("UID     : " + card.uidString(':'));
    Serial.println("UID hex : " + card.uidString());
    Serial.printf("Length  : %u bytes\n", card.uidLength);
    Serial.printf("SAK     : 0x%02X\n", card.sak);
    Serial.printf("Type    : %s\n", card.typeName());
  }

  delay(50);
}
