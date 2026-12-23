#pragma once

#include <Arduino.h>
#include <Wire.h>

// Data satu kartu ISO14443A hasil HW147C_RFID::readCard().
struct HW147C_Card {
  uint8_t uid[10] = {0};
  uint8_t uidLength = 0;  // 4, 7, atau 10 byte
  uint8_t sak = 0;
  uint8_t atqa[2] = {0};

  // UID dalam hex huruf besar. Tanpa pemisah: "A1B2C3D4". uidString(':'): "A1:B2:C3:D4".
  String uidString(char separator = '\0') const;

  // Perkiraan jenis kartu dari SAK, mis. "MIFARE Classic 1K".
  const char *typeName() const;
};

// Driver I2C untuk modul RFID HW-147C (chip Si512 / PN512, alamat 0x28).
class HW147C_RFID {
 public:
  static constexpr uint8_t DEFAULT_ADDRESS = 0x28;
  static constexpr uint32_t DEFAULT_I2C_FREQ = 100000;
  static constexpr int8_t DEFAULT_RST_PIN = 4;

  // rstPin: GPIO untuk pin RST modul. Boleh dibiarkan bawaan walau kabelnya tidak dipasang.
  // Isi -1 jika GPIO itu dipakai untuk hal lain; library tidak akan menyentuhnya.
  explicit HW147C_RFID(int8_t rstPin = DEFAULT_RST_PIN, uint8_t address = DEFAULT_ADDRESS, TwoWire &wire = Wire);

  // Menyalakan bus I2C dan menyiapkan chip. true jika reader siap dipakai.
  bool begin(int8_t sdaPin, int8_t sclPin, uint32_t i2cFrequency = DEFAULT_I2C_FREQ);

  // Baca satu kartu; langsung kembali dengan false jika tidak ada kartu.
  // haltAfterRead = true: kartu dibaca sekali per tempelan (harus diangkat dulu untuk dibaca lagi).
  bool readCard(HW147C_Card &card, bool haltAfterRead = true);

  // Suruh kartu yang sedang aktif diam sampai diangkat dari reader.
  void haltCard();

  // Panggil terus di loop(). Setiap intervalMs reader diperiksa, dan disiapkan ulang jika
  // chip tidak menjawab atau antenanya mati. Mengembalikan isReady().
  bool maintain(uint32_t intervalMs = 3000);

  // Pulihkan bus I2C yang macet, reset chip bila perlu, lalu siapkan ulang.
  // Memanggil Wire.end() dan Wire.begin(), jadi perangkat lain di bus yang sama ikut terputus sesaat.
  bool recover();

  // Hasil begin() / maintain() / recover() terakhir.
  bool isReady() const { return ready_; }

  // Tanya chip sekarang juga: masih menjawab dan antenanya menyala?
  bool isAlive();

  // Isi VersionReg; 0xFF jika chip tidak menjawab.
  uint8_t chipVersion();

  // Tujuan pesan status dan saran. Bawaan: Serial. setDebug(nullptr) = diam.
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
