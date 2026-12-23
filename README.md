# HW147C_RFID

Library Arduino untuk modul RFID/NFC **HW-147C** (chip **Si512 / PN512**) lewat I2C di ESP32.

Modul ini mirip modul PN532, tetapi chipnya berbeda. Library PN532 tidak bisa mendeteksinya karena alamat I2C dan cara komunikasinya lain. Library ini berbicara langsung dengan chipnya.

> **English:** I2C driver for the HW-147C RFID/NFC module (Si512 / PN512 chip at address `0x28`) on ESP32. Use it when PN532 libraries cannot find your module. It reads ISO14443A card UIDs; see the example below.

## Apakah modulku cocok?

Jalankan I2C scanner, atau contoh `ReadUID` di bawah.

| Alamat yang muncul | Artinya |
|---|---|
| `0x28` | Kemungkinan cocok. Alamat ini juga dipakai chip lain, jadi pastikan dengan contoh `ReadUID` |
| `0x24` | Itu PN532. Pakai library PN532, misalnya Adafruit PN532 |
| Tidak ada | Periksa kabel. Jika modul punya saklar atau jumper mode, pilih I2C |

## Sambungan

![Skema sambungan HW-147C ke ESP32](docs/images/wiring.png)

<!-- Foto asli modul: simpan sebagai docs/images/modul-hw147c.jpg, lalu hapus tanda komentar ini.
![Foto modul HW-147C](docs/images/modul-hw147c.jpg)
-->

| HW-147C | ESP32 | Keterangan |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| SDA | GPIO 21 | Bisa diganti di kode |
| SCL | GPIO 22 | Bisa diganti di kode |
| RST | GPIO 4 | Boleh tidak dipasang, tetapi disarankan. Lihat [Pin RST](#pin-rst) |

### Pin RST

Library otomatis memakai **GPIO 4** untuk RST, tanpa kode tambahan. Jika modul gagal terbaca, chip di-reset lewat pin ini lalu dicoba lagi.

- **Tidak dipasang:** kartu tetap bisa dibaca. Jika modul gagal terbaca, Serial Monitor menampilkan saran untuk memasangnya.
- **Memakai pin lain:** tulis nomornya, misalnya `HW147C_RFID rfid(5);`
- **GPIO 4 dipakai untuk hal lain:** tulis `HW147C_RFID rfid(-1);`. Jika tidak, library akan tetap mengendalikan GPIO 4 sebagai output.

## Pemasangan

### PlatformIO

Git harus terpasang di komputermu. Tambahkan alamat repo ini ke `lib_deps` di `platformio.ini`:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    https://github.com/Pamungkas584/HW147C_RFID.git
```

PlatformIO mengunduhnya otomatis saat build pertama. Untuk mengambil versi terbaru, jalankan `pio pkg update`.

**Tanpa Git:** klik **Code > Download ZIP** di halaman GitHub, lalu ekstrak foldernya ke `lib/` di proyekmu. Baris `lib_deps` di atas tidak perlu ditulis.

### Arduino IDE

1. Pasang board **esp32 by Espressif Systems** lewat **Tools > Board > Boards Manager**, jika belum ada.
2. Di halaman GitHub ini, klik **Code > Download ZIP**. File ZIP tidak perlu diekstrak.
3. Di Arduino IDE, buka **Sketch > Include Library > Add .ZIP Library**, lalu pilih file ZIP itu.
4. Pilih board ESP32-mu, lalu buka **File > Examples > HW147C_RFID > ReadUID**.

## Tes pembacaan kartu

Salin ke `src/main.cpp` (PlatformIO) atau ke sketch baru (Arduino IDE), upload, lalu buka Serial Monitor di 115200.

```cpp
#include <Arduino.h>
#include <HW147C_RFID.h>

HW147C_RFID rfid;  // RST otomatis di GPIO 4, boleh tidak dipasang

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
  rfid.maintain();  // Periksa reader berkala, siapkan ulang jika bermasalah

  HW147C_Card card;
  if (rfid.readCard(card)) {
    Serial.println("UID   : " + card.uidString(':'));
    Serial.printf("Jenis : %s\n", card.typeName());
  }

  delay(50);
}
```

Contoh hasil:

```text
[RFID] VersionReg: 0x82
[RFID] Reader siap.
Siap. Tempelkan kartu...
UID   : A1:B2:C3:D4
Jenis : MIFARE Classic 1K
```

Nilai `VersionReg` bisa berbeda di modulmu. Selama bukan `0x00` atau `0xFF`, chip terbaca.

Jika modul gagal terbaca, pesannya seperti ini:

```text
[RFID] Modul tidak menjawab di bus I2C. Cek kabel SDA, SCL, 3.3V, dan GND.
[RFID] Reset chip lewat pin RST...
[RFID] Modul tidak menjawab di bus I2C. Cek kabel SDA, SCL, 3.3V, dan GND.
[RFID] SARAN: jika pin RST modul belum dipasang, sambungkan ke GPIO 4 supaya chip yang macet bisa di-reset otomatis.
```

Versi yang lebih lengkap, dengan pencarian perangkat I2C, ada di [examples/ReadUID](examples/ReadUID/ReadUID.ino).

## Daftar fungsi

| Fungsi | Kegunaan |
|---|---|
| `HW147C_RFID rfid(rstPin, address, wire)` | Semua parameter opsional. Bawaan: `4`, `0x28`, `Wire`. Isi `rstPin` dengan `-1` untuk mematikan RST |
| `begin(sda, scl, frekuensi)` | Menyalakan I2C dan reader. `true` jika siap. Frekuensi bawaan 100000 |
| `readCard(card)` | Membaca satu kartu. `false` jika tidak ada kartu |
| `readCard(card, false)` | Sama, tetapi kartu yang tetap menempel bisa terbaca lagi |
| `maintain(intervalMs)` | Panggil di `loop()`. Memeriksa reader tiap 3 detik dan memulihkannya |
| `recover()` | Memulihkan bus I2C dan chip saat itu juga |
| `isReady()` | Status terakhir reader |
| `isAlive()` | Memeriksa chip dan antena saat itu juga |
| `chipVersion()` | Isi register versi chip |
| `haltCard()` | Membuat kartu diam sampai diangkat |
| `setDebug(output)` | Tujuan pesan status dan saran. Bawaan `&Serial`. Isi `nullptr` agar diam |

Isi `HW147C_Card`:

| Anggota | Isi |
|---|---|
| `uid`, `uidLength` | Byte UID dan panjangnya (4, 7, atau 10) |
| `uidString()` | UID sebagai teks, misalnya `A1B2C3D4` |
| `uidString(':')` | UID dengan pemisah, misalnya `A1:B2:C3:D4` |
| `typeName()` | Perkiraan jenis kartu |
| `sak`, `atqa` | Data mentah untuk mengenali jenis kartu |

## Jika bermasalah

| Gejala | Yang perlu dicek |
|---|---|
| `Modul tidak menjawab di bus I2C` | Kabel SDA/SCL tertukar, daya 3.3V, GND, dan mode I2C |
| `SCL tertahan LOW` | Kabel SCL atau daya modul |
| Reader siap, kartu tidak terbaca | Tempelkan lebih dekat. Pastikan kartunya 13,56 MHz, bukan 125 kHz |
| Kartu hanya terbaca sekali | Memang begitu. Angkat dulu kartunya, atau pakai `readCard(card, false)` |
| Modul macet dan baru normal setelah dicabut-pasang | Sambungkan RST ke GPIO 4 dan panggil `maintain()` di `loop()` |
| Reader mati saat relay berpindah | Pisahkan daya relay, sambungkan RST, dan panggil `maintain()` di `loop()` |

## Batasan

- Hanya membaca UID. Membaca atau menulis isi memori kartu belum didukung.
- Hanya untuk ESP32 dengan framework Arduino.
- Satu kartu dalam satu waktu. Beberapa kartu yang ditempel bersamaan tidak dipisahkan.
- `begin()`, `maintain()`, dan `recover()` mengatur ulang bus I2C. Perhatikan ini jika ada perangkat lain di bus yang sama.
- UID bisa disalin ke kartu lain. Jangan jadikan UID satu-satunya pengaman untuk hal penting.

## Lisensi

[MIT](LICENSE)
