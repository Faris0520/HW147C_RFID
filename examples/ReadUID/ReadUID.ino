// Tes pembacaan kartu RFID dengan modul HW-147C (I2C).
// Buka Serial Monitor di 115200, lalu tempelkan kartu.

#include <Arduino.h>
#include <HW147C_RFID.h>

// Sesuaikan dengan kabel yang kamu pasang
const int8_t SDA_PIN = 21;
const int8_t SCL_PIN = 22;

// Pin RST modul otomatis memakai GPIO 4. Boleh tidak dipasang.
// Pin lain: HW147C_RFID rfid(5);  Tanpa RST: HW147C_RFID rfid(-1);
HW147C_RFID rfid;

// Tampilkan semua perangkat di bus I2C, untuk mencari penyebab reader tidak terdeteksi
void scanI2C() {
  Serial.println("Mencari perangkat I2C...");
  int found = 0;

  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  Ditemukan di 0x%02X\n", address);
      found++;
    }
  }

  if (found == 0) {
    Serial.println("  Tidak ada perangkat yang menjawab.");
  } else {
    Serial.println("  Modul HW-147C seharusnya muncul di 0x28.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Tes HW-147C RFID ===");

  if (rfid.begin(SDA_PIN, SCL_PIN)) {
    Serial.println("Siap. Tempelkan kartu...");
  } else {
    Serial.println("Reader tidak terdeteksi.");
    scanI2C();
  }
}

void loop() {
  // Memeriksa reader tiap 3 detik dan menyiapkannya ulang jika bermasalah
  rfid.maintain();

  HW147C_Card card;
  if (rfid.readCard(card)) {
    Serial.println("--- Kartu terbaca ---");
    Serial.println("UID     : " + card.uidString(':'));
    Serial.println("UID hex : " + card.uidString());
    Serial.printf("Panjang : %u byte\n", card.uidLength);
    Serial.printf("SAK     : 0x%02X\n", card.sak);
    Serial.printf("Jenis   : %s\n", card.typeName());
  }

  delay(50);
}
