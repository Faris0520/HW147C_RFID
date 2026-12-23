#include "HW147C_RFID.h"

#include <string.h>

namespace {

// Register Si512 / PN512
constexpr uint8_t REG_COMMAND = 0x01;
constexpr uint8_t REG_COM_IRQ = 0x04;
constexpr uint8_t REG_ERROR = 0x06;
constexpr uint8_t REG_FIFO_DATA = 0x09;
constexpr uint8_t REG_FIFO_LEVEL = 0x0A;
constexpr uint8_t REG_CONTROL = 0x0C;
constexpr uint8_t REG_BIT_FRAMING = 0x0D;
constexpr uint8_t REG_COLL = 0x0E;
constexpr uint8_t REG_MODE = 0x11;
constexpr uint8_t REG_TX_MODE = 0x12;
constexpr uint8_t REG_RX_MODE = 0x13;
constexpr uint8_t REG_TX_CONTROL = 0x14;
constexpr uint8_t REG_TX_ASK = 0x15;
constexpr uint8_t REG_MOD_WIDTH = 0x24;
constexpr uint8_t REG_RF_CFG = 0x26;
constexpr uint8_t REG_T_MODE = 0x2A;
constexpr uint8_t REG_T_PRESCALER = 0x2B;
constexpr uint8_t REG_T_RELOAD_H = 0x2C;
constexpr uint8_t REG_T_RELOAD_L = 0x2D;
constexpr uint8_t REG_VERSION = 0x37;

// Perintah chip
constexpr uint8_t CMD_IDLE = 0x00;
constexpr uint8_t CMD_TRANSCEIVE = 0x0C;
constexpr uint8_t CMD_SOFT_RESET = 0x0F;

// Perintah kartu ISO14443A
constexpr uint8_t PICC_REQA = 0x26;
constexpr uint8_t PICC_HLTA = 0x50;
constexpr uint8_t PICC_SELECT[3] = {0x93, 0x95, 0x97};
constexpr uint8_t PICC_CASCADE_TAG = 0x88;

constexpr uint8_t ANTENNA_BITS = 0x03;
constexpr uint8_t FIFO_SIZE = 64;
constexpr unsigned long TRANSCEIVE_TIMEOUT_MS = 60;
constexpr unsigned long RESET_TIMEOUT_MS = 500;

// CRC_A ISO14443A
void crcA(const uint8_t *data, uint8_t length, uint8_t *output) {
  uint16_t crc = 0x6363;

  for (uint8_t i = 0; i < length; i++) {
    uint8_t value = data[i] ^ static_cast<uint8_t>(crc & 0xFF);
    value ^= static_cast<uint8_t>(value << 4);
    crc = (crc >> 8)
        ^ (static_cast<uint16_t>(value) << 8)
        ^ (static_cast<uint16_t>(value) << 3)
        ^ (static_cast<uint16_t>(value) >> 4);
  }

  output[0] = crc & 0xFF;
  output[1] = crc >> 8;
}

}  // namespace

// ========================================
// DATA KARTU
// ========================================

String HW147C_Card::uidString(char separator) const {
  String result;
  result.reserve(uidLength * 3);

  for (uint8_t i = 0; i < uidLength; i++) {
    if (i > 0 && separator != '\0') result += separator;
    char hex[3];
    snprintf(hex, sizeof(hex), "%02X", uid[i]);
    result += hex;
  }

  return result;
}

const char *HW147C_Card::typeName() const {
  switch (sak & 0x7F) {
    case 0x00: return "MIFARE Ultralight / NTAG";
    case 0x08: return "MIFARE Classic 1K";
    case 0x09: return "MIFARE Mini";
    case 0x10: return "MIFARE Plus 2K";
    case 0x11: return "MIFARE Plus 4K";
    case 0x18: return "MIFARE Classic 4K";
    case 0x20: return "ISO14443-4 / DESFire";
    default:   return "Tidak dikenal";
  }
}

// ========================================
// FUNGSI UTAMA
// ========================================

HW147C_RFID::HW147C_RFID(int8_t rstPin, uint8_t address, TwoWire &wire)
    : wire_(wire), address_(address), rstPin_(rstPin) {}

bool HW147C_RFID::begin(int8_t sdaPin, int8_t sclPin, uint32_t i2cFrequency) {
  sdaPin_ = sdaPin;
  sclPin_ = sclPin;
  i2cFrequency_ = i2cFrequency;

  if (rstPin_ >= 0) {
    pinMode(rstPin_, OUTPUT);
    digitalWrite(rstPin_, HIGH);
    delay(50);
  }

  wire_.begin(sdaPin_, sclPin_, i2cFrequency_);
  prepareReader();
  lastCheckMs_ = millis();
  return ready_;
}

bool HW147C_RFID::readCard(HW147C_Card &card, bool haltAfterRead) {
  if (!ready_) return false;

  HW147C_Card found;
  if (!requestCard(found.atqa) || !selectCard(found)) {
    return false;
  }

  if (haltAfterRead) haltCard();

  card = found;
  return true;
}

void HW147C_RFID::haltCard() {
  uint8_t command[4] = {PICC_HLTA, 0x00, 0x00, 0x00};
  crcA(command, 2, &command[2]);

  // Kartu yang menerima HLTA memang tidak menjawab, jadi hasilnya diabaikan.
  uint8_t response[2];
  uint8_t length = sizeof(response);
  transceive(command, sizeof(command), response, length);
}

bool HW147C_RFID::maintain(uint32_t intervalMs) {
  if (sdaPin_ < 0) return false;  // begin() belum dipanggil
  if (millis() - lastCheckMs_ < intervalMs) return ready_;
  lastCheckMs_ = millis();

  if (ready_ && isAlive()) return true;

  debugLine("Reader tidak siap, disiapkan ulang...");
  return recover();
}

bool HW147C_RFID::recover() {
  if (sdaPin_ < 0) return false;  // begin() belum dipanggil

  recoverBus();
  return prepareReader();
}

bool HW147C_RFID::isAlive() {
  const uint8_t version = chipVersion();
  if (version == 0x00 || version == 0xFF) return false;

  // Chip bisa ter-reset sendiri (mis. tegangan turun sesaat) tetapi tetap menjawab I2C.
  // Setelah reset antenanya mati, sehingga kartu tidak terdeteksi.
  uint8_t txControl = 0;
  return readReg(REG_TX_CONTROL, txControl) && (txControl & ANTENNA_BITS) == ANTENNA_BITS;
}

uint8_t HW147C_RFID::chipVersion() {
  uint8_t version = 0xFF;
  return readReg(REG_VERSION, version) ? version : 0xFF;
}

// ========================================
// AKSES REGISTER LEWAT I2C
// Status transaksi dikembalikan terpisah dari nilainya, karena 0xFF adalah data yang sah
// (mis. byte UID kartu).
// ========================================

bool HW147C_RFID::writeReg(uint8_t reg, uint8_t value) {
  wire_.beginTransmission(address_);
  wire_.write(reg);
  wire_.write(value);
  return wire_.endTransmission() == 0;
}

bool HW147C_RFID::readReg(uint8_t reg, uint8_t &value) {
  wire_.beginTransmission(address_);
  wire_.write(reg);
  if (wire_.endTransmission() != 0) return false;

  if (wire_.requestFrom(address_, static_cast<uint8_t>(1)) != 1) return false;

  value = static_cast<uint8_t>(wire_.read());
  return true;
}

bool HW147C_RFID::setBits(uint8_t reg, uint8_t mask) {
  uint8_t value = 0;
  return readReg(reg, value) && writeReg(reg, value | mask);
}

bool HW147C_RFID::clearBits(uint8_t reg, uint8_t mask) {
  uint8_t value = 0;
  return readReg(reg, value) && writeReg(reg, value & static_cast<uint8_t>(~mask));
}

// ========================================
// KOMUNIKASI DENGAN KARTU
// ========================================

// rxLength: masuk = kapasitas rx, keluar = jumlah byte yang diterima.
HW147C_RFID::Status HW147C_RFID::transceive(
    const uint8_t *tx, uint8_t txLength, uint8_t *rx, uint8_t &rxLength, uint8_t txLastBits) {
  const uint8_t capacity = rxLength;
  rxLength = 0;

  writeReg(REG_COMMAND, CMD_IDLE);
  writeReg(REG_COM_IRQ, 0x7F);     // Hapus semua flag interrupt
  writeReg(REG_FIFO_LEVEL, 0x80);  // Kosongkan FIFO

  for (uint8_t i = 0; i < txLength; i++) {
    if (!writeReg(REG_FIFO_DATA, tx[i])) return Status::Error;
  }

  writeReg(REG_BIT_FRAMING, txLastBits);
  writeReg(REG_COMMAND, CMD_TRANSCEIVE);
  setBits(REG_BIT_FRAMING, 0x80);  // Mulai kirim

  const unsigned long startMs = millis();
  bool received = false;

  while (millis() - startMs < TRANSCEIVE_TIMEOUT_MS) {
    uint8_t irq = 0;
    if (!readReg(REG_COM_IRQ, irq)) return Status::Error;

    if (irq & 0x30) {  // Data diterima atau perintah selesai
      received = true;
      break;
    }
    if (irq & 0x01) break;  // Timer chip habis: tidak ada jawaban
  }

  clearBits(REG_BIT_FRAMING, 0x80);

  if (!received) return Status::Timeout;

  uint8_t error = 0;
  if (!readReg(REG_ERROR, error) || (error & 0x13)) return Status::Error;

  uint8_t count = 0;
  if (!readReg(REG_FIFO_LEVEL, count) || count > FIFO_SIZE) return Status::Error;

  uint8_t stored = 0;
  for (uint8_t i = 0; i < count; i++) {
    uint8_t value = 0;
    if (!readReg(REG_FIFO_DATA, value)) return Status::Error;
    if (stored < capacity) rx[stored++] = value;
  }
  rxLength = stored;

  return (error & 0x08) ? Status::Collision : Status::Ok;
}

bool HW147C_RFID::requestCard(uint8_t *atqa) {
  writeReg(REG_TX_MODE, 0x00);
  writeReg(REG_RX_MODE, 0x00);
  writeReg(REG_MOD_WIDTH, 0x26);
  clearBits(REG_COLL, 0x80);

  const uint8_t command = PICC_REQA;
  uint8_t length = 2;
  const Status status = transceive(&command, 1, atqa, length, 7);  // REQA hanya 7 bit

  return (status == Status::Ok || status == Status::Collision) && length == 2;
}

// Anticollision + select, sampai 3 tingkat (UID 4, 7, atau 10 byte).
bool HW147C_RFID::selectCard(HW147C_Card &card) {
  card.uidLength = 0;

  for (uint8_t level = 0; level < 3; level++) {
    clearBits(REG_COLL, 0x80);

    const uint8_t anticollision[2] = {PICC_SELECT[level], 0x20};
    uint8_t part[5];
    uint8_t length = sizeof(part);
    if (transceive(anticollision, sizeof(anticollision), part, length) != Status::Ok || length != 5) {
      return false;
    }

    const uint8_t bcc = part[0] ^ part[1] ^ part[2] ^ part[3];
    if (bcc != part[4]) return false;

    uint8_t select[9] = {PICC_SELECT[level], 0x70};
    memcpy(&select[2], part, 5);
    crcA(select, 7, &select[7]);

    uint8_t response[3];
    length = sizeof(response);
    if (transceive(select, sizeof(select), response, length) != Status::Ok || length != 3) {
      return false;
    }

    uint8_t crc[2];
    crcA(response, 1, crc);
    if (crc[0] != response[1] || crc[1] != response[2]) return false;

    card.sak = response[0];

    const bool uidComplete = !(response[0] & 0x04);
    if (uidComplete) {
      memcpy(&card.uid[card.uidLength], part, 4);
      card.uidLength += 4;
      return true;
    }

    // UID masih berlanjut: byte pertama harus cascade tag, 3 byte sisanya bagian UID
    if (part[0] != PICC_CASCADE_TAG || level == 2) return false;
    memcpy(&card.uid[card.uidLength], &part[1], 3);
    card.uidLength += 3;
  }

  return false;
}

// ========================================
// INISIALISASI & PEMULIHAN
// ========================================

// Siapkan chip; jika gagal, coba sekali lagi setelah reset lewat pin RST.
bool HW147C_RFID::prepareReader() {
  ready_ = initChip();
  if (!ready_ && hardReset()) {
    ready_ = initChip();
  }
  if (!ready_) suggestResetPin();
  return ready_;
}

bool HW147C_RFID::initChip() {
  wire_.beginTransmission(address_);
  if (wire_.endTransmission() != 0) {
    debugLine("Modul tidak menjawab di bus I2C. Cek kabel SDA, SCL, 3.3V, dan GND.");
    return false;
  }

  const uint8_t version = chipVersion();
  if (debug_) debug_->printf("[RFID] VersionReg: 0x%02X\n", version);
  if (version == 0x00 || version == 0xFF) {
    debugLine("Chip tidak menjawab pembacaan register.");
    return false;
  }

  if (!writeReg(REG_COMMAND, CMD_SOFT_RESET)) return false;
  delay(50);

  const unsigned long startMs = millis();
  while (true) {
    uint8_t command = 0;
    if (!readReg(REG_COMMAND, command)) {
      debugLine("Gagal membaca chip setelah reset.");
      return false;
    }
    if (!(command & 0x10)) break;  // Bit PowerDown turun: reset selesai
    if (millis() - startMs >= RESET_TIMEOUT_MS) {
      debugLine("Reset chip terlalu lama.");
      return false;
    }
    delay(1);
  }

  const uint8_t settings[][2] = {
    {REG_TX_MODE, 0x00},
    {REG_RX_MODE, 0x00},
    {REG_MOD_WIDTH, 0x26},
    {REG_T_MODE, 0x80},       // Timer mulai otomatis setelah kirim, batas tunggu jawaban 25 ms
    {REG_T_PRESCALER, 0xA9},
    {REG_T_RELOAD_H, 0x03},
    {REG_T_RELOAD_L, 0xE8},
    {REG_TX_ASK, 0x40},       // Modulasi 100% ASK
    {REG_MODE, 0x3D},         // Nilai awal CRC 0x6363
    {REG_CONTROL, 0x10},      // Mode initiator (Si512 / PN512)
    {REG_RF_CFG, 0x70},       // Penguatan penerima maksimal
  };
  for (const auto &setting : settings) {
    if (!writeReg(setting[0], setting[1])) {
      debugLine("Gagal menulis pengaturan chip.");
      return false;
    }
  }

  if (!setBits(REG_TX_CONTROL, ANTENNA_BITS)) {
    debugLine("Gagal menyalakan antena.");
    return false;
  }
  delay(10);

  debugLine("Reader siap.");
  return true;
}

// Reset lewat pin RST (aktif LOW), setara mencabut-pasang daya modul.
bool HW147C_RFID::hardReset() {
  if (rstPin_ < 0) return false;

  debugLine("Reset chip lewat pin RST...");
  digitalWrite(rstPin_, LOW);
  delay(20);
  digitalWrite(rstPin_, HIGH);
  delay(50);
  recoverBus();
  return true;
}

// Jika modul berhenti di tengah transaksi, SDA bisa tertahan LOW dan bus macet.
// Pemulihan standar: lepas driver I2C, beri hingga 9 pulsa SCL, lalu kirim STOP.
void HW147C_RFID::recoverBus() {
  wire_.end();

  pinMode(sdaPin_, INPUT_PULLUP);
  pinMode(sclPin_, INPUT_PULLUP);
  delayMicroseconds(10);

  if (digitalRead(sclPin_) == LOW) {
    debugLine("SCL tertahan LOW: cek kabel SCL dan daya modul.");
  }

  if (digitalRead(sdaPin_) == LOW) {
    debugLine("SDA tertahan LOW, mengirim pulsa pemulihan...");

    pinMode(sclPin_, OUTPUT_OPEN_DRAIN);
    for (uint8_t i = 0; i < 9 && digitalRead(sdaPin_) == LOW; i++) {
      digitalWrite(sclPin_, LOW);
      delayMicroseconds(5);
      digitalWrite(sclPin_, HIGH);
      delayMicroseconds(5);
    }

    // Kondisi STOP: SDA naik saat SCL HIGH
    pinMode(sdaPin_, OUTPUT_OPEN_DRAIN);
    digitalWrite(sdaPin_, LOW);
    delayMicroseconds(5);
    digitalWrite(sclPin_, HIGH);
    delayMicroseconds(5);
    digitalWrite(sdaPin_, HIGH);
    delayMicroseconds(5);
    pinMode(sdaPin_, INPUT_PULLUP);
  }

  wire_.begin(sdaPin_, sclPin_, i2cFrequency_);
}

// Kabel RST tidak bisa dideteksi lewat software, jadi saran ditulis dengan "jika belum".
void HW147C_RFID::suggestResetPin() {
  if (!debug_) return;
  if (rstPin_ >= 0) {
    debug_->printf("[RFID] SARAN: jika pin RST modul belum dipasang, sambungkan ke GPIO %d "
                   "supaya chip yang macet bisa di-reset otomatis.\n", rstPin_);
  } else {
    debug_->printf("[RFID] SARAN: pin RST dimatikan di kode. Sambungkan RST modul ke sebuah GPIO dan isi "
                   "nomornya, mis. HW147C_RFID rfid(%d), supaya chip yang macet bisa di-reset otomatis.\n",
                   DEFAULT_RST_PIN);
  }
}

void HW147C_RFID::debugLine(const char *message) {
  if (!debug_) return;
  debug_->print("[RFID] ");
  debug_->println(message);
}
