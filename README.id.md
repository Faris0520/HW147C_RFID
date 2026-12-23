# HW147C_RFID

[English](README.md) | **Bahasa Indonesia**

[![Lisensi: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-red.svg)
![Framework: Arduino](https://img.shields.io/badge/Framework-Arduino-00979D.svg)

Library Arduino untuk membaca UID kartu dengan modul RFID/NFC **HW-147C** (chip **Si512 / PN512**) lewat I2C di ESP32.

HW-147C mirip modul PN532, tetapi chip, alamat I2C, dan protokolnya berbeda, sehingga library PN532 tidak bisa mendeteksinya. Library ini berkomunikasi langsung dengan chipnya.

## Fitur

- Membaca UID 4, 7, dan 10 byte dari kartu ISO14443A (MIFARE Classic, Ultralight, NTAG, DESFire, dan lainnya)
- Memperkirakan jenis kartu dari SAK
- Memulihkan bus I2C yang macet atau chip yang ter-reset sendiri
- Menampilkan pesan diagnosa yang membantu menemukan masalah kabel
- Tidak membutuhkan library lain

## Daftar isi

- [Kompatibilitas](#kompatibilitas)
- [Sambungan](#sambungan)
- [Pemasangan](#pemasangan)
- [Mulai cepat](#mulai-cepat)
- [Referensi API](#referensi-api)
- [Jika bermasalah](#jika-bermasalah)
- [Batasan](#batasan)
- [Lisensi](#lisensi)

## Kompatibilitas

Library ini mendukung board **ESP32** dengan framework Arduino.

Untuk memeriksa modulmu, jalankan I2C scanner atau contoh [ReadUID](examples/ReadUID/ReadUID.ino), yang akan memindai bus jika reader tidak ditemukan.

| Alamat yang muncul | Artinya |
|---|---|
| `0x28` | Kemungkinan cocok. Alamat ini juga dipakai chip lain, jadi pastikan dengan `ReadUID` |
| `0x24` | Itu PN532. Pakai library PN532, misalnya Adafruit PN532 |
| Tidak ada | Periksa kabel. Jika modul punya saklar atau jumper mode, pilih I2C |

## Sambungan

![Skema sambungan HW-147C ke ESP32](docs/images/wiring.png)

| HW-147C | ESP32 | Keterangan |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| SDA | GPIO 21 | Diatur di `begin()` |
| SCL | GPIO 22 | Diatur di `begin()` |
| RST | GPIO 4 | Opsional, tetapi disarankan |

### Pin RST

Jika modul tidak menjawab, library me-reset chip lewat RST lalu mencoba lagi. Pin bawaannya **GPIO 4**.

| Kondisi | Kode |
|---|---|
| RST di GPIO 4, atau tidak dipasang | `HW147C_RFID rfid;` |
| RST di pin lain | `HW147C_RFID rfid(5);` |
| GPIO 4 dipakai untuk hal lain | `HW147C_RFID rfid(-1);` |

> [!IMPORTANT]
> Dengan pengaturan bawaan, library tetap mengendalikan GPIO 4 sebagai output walau RST tidak dipasang. Isi `-1` atau pin lain jika proyekmu memakai GPIO 4.

## Pemasangan

### Arduino IDE

1. Jika belum ada, pasang **esp32 by Espressif Systems** lewat **Tools > Board > Boards Manager**.
2. Di halaman GitHub, klik **Code > Download ZIP**. File ZIP tidak perlu diekstrak.
3. Di Arduino IDE, buka **Sketch > Include Library > Add .ZIP Library**, lalu pilih file ZIP itu.

### PlatformIO

Tambahkan repo ini ke `lib_deps` di `platformio.ini`. Cara ini membutuhkan Git.

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    https://github.com/Pamungkas584/HW147C_RFID.git
```

Tanpa Git, unduh ZIP-nya lalu ekstrak ke folder `lib/` di proyekmu. Dengan cara ini, baris `lib_deps` tidak perlu ditulis.

## Mulai cepat

```cpp
#include <Arduino.h>
#include <HW147C_RFID.h>

HW147C_RFID rfid;  // RST di GPIO 4 (opsional)

void setup() {
  Serial.begin(115200);
  delay(500);

  if (rfid.begin(21, 22)) {  // SDA, SCL
    Serial.println("Siap. Tempelkan kartu...");
  } else {
    Serial.println("Reader tidak terdeteksi. Cek kabel.");
  }
}

void loop() {
  rfid.maintain();  // Periksa reader berkala, pulihkan jika perlu

  HW147C_Card card;
  if (rfid.readCard(card)) {
    Serial.println("UID   : " + card.uidString(':'));
    Serial.printf("Jenis : %s\n", card.typeName());
  }

  delay(50);
}
```

Buka Serial Monitor di 115200 baud, lalu tempelkan kartu. Pesan berawalan `[RFID]` berasal dari library dan berbahasa Inggris:

```text
[RFID] VersionReg: 0x82
[RFID] Reader ready.
Siap. Tempelkan kartu...
UID   : A1:B2:C3:D4
Jenis : MIFARE Classic 1K
```

Nilai `VersionReg` bisa berbeda di modulmu. Selama bukan `0x00` atau `0xFF`, chip menjawab.

Untuk versi yang lebih lengkap, buka **File > Examples > HW147C_RFID > ReadUID** di Arduino IDE, atau lihat [ReadUID.ino](examples/ReadUID/ReadUID.ino).

## Referensi API

### `HW147C_RFID`

```cpp
HW147C_RFID rfid(rstPin, address, wire);
```

Semua parameter opsional.

| Parameter | Bawaan | Keterangan |
|---|---|---|
| `rstPin` | `4` | GPIO yang tersambung ke RST, atau `-1` untuk mematikannya |
| `address` | `0x28` | Alamat I2C modul |
| `wire` | `Wire` | Bus I2C yang dipakai, misalnya `Wire1` |

| Fungsi | Hasil | Keterangan |
|---|---|---|
| `begin(sdaPin, sclPin, i2cFrequency = 100000)` | `bool` | Menyalakan I2C dan reader. `true` jika reader siap |
| `readCard(card, haltAfterRead = true)` | `bool` | Membaca satu kartu ke `card`. `false` jika tidak ada kartu. Isi parameter kedua dengan `false` agar kartu yang tetap menempel bisa terbaca lagi |
| `haltCard()` | `void` | Membuat kartu yang aktif diam sampai diangkat |
| `maintain(intervalMs = 3000)` | `bool` | Memeriksa reader tiap `intervalMs` dan memulihkannya jika perlu. Panggil di `loop()` |
| `recover()` | `bool` | Memulihkan bus I2C dan chip saat itu juga |
| `isReady()` | `bool` | Hasil terakhir `begin()`, `maintain()`, atau `recover()` |
| `isAlive()` | `bool` | Memeriksa chip dan antenanya saat itu juga |
| `chipVersion()` | `uint8_t` | Isi register versi chip, atau `0xFF` jika chip tidak menjawab |
| `setDebug(output)` | `void` | Tujuan pesan. Bawaan `&Serial`. Isi `nullptr` agar diam |

### `HW147C_Card`

| Anggota | Tipe | Keterangan |
|---|---|---|
| `uid` | `uint8_t[10]` | Byte UID |
| `uidLength` | `uint8_t` | Panjang UID: 4, 7, atau 10 |
| `sak`, `atqa` | `uint8_t`, `uint8_t[2]` | Data mentah untuk mengenali jenis kartu |
| `uidString()` | `String` | UID sebagai teks, misalnya `A1B2C3D4` |
| `uidString(':')` | `String` | UID dengan pemisah, misalnya `A1:B2:C3:D4` |
| `typeName()` | `const char *` | Perkiraan jenis kartu, atau `Unknown` jika tidak dikenal |

## Jika bermasalah

| Gejala | Yang perlu dilakukan |
|---|---|
| `Module not responding on the I2C bus` | Periksa apakah SDA/SCL tertukar, daya 3.3V, GND, dan mode I2C |
| `SCL held LOW` | Periksa kabel SCL dan daya modul |
| Reader siap, tetapi kartu tidak terbaca | Tempelkan lebih dekat. Pastikan kartunya 13,56 MHz, bukan 125 kHz |
| Kartu hanya terbaca sekali | Memang begitu bawaannya. Angkat dulu kartunya, atau pakai `readCard(card, false)` |
| Modul macet sampai dayanya dicabut-pasang | Sambungkan RST dan panggil `maintain()` di `loop()` |
| Reader mati saat relay berpindah | Pisahkan daya relay, sambungkan RST, dan panggil `maintain()` di `loop()` |

## Batasan

- Hanya membaca UID. Membaca atau menulis memori kartu belum didukung.
- Hanya satu kartu dalam satu waktu. Beberapa kartu yang ditempel bersamaan tidak dipisahkan.
- `begin()`, `maintain()`, dan `recover()` bisa memulai ulang bus I2C, sehingga perangkat lain di bus yang sama terganggu sesaat.

> [!WARNING]
> UID bisa disalin ke kartu lain. Jangan jadikan UID satu-satunya pengaman untuk hal penting.

## Lisensi

Dirilis di bawah [Lisensi MIT](LICENSE).
