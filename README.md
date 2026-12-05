# MAXsi Print Server

**Bahasa Indonesia** | [English](README.en.md)

MAXsi Print Server adalah perangkat print server berbasis ESP32 yang mengubah printer Bluetooth Classic SPP menjadi printer jaringan TCP/IP, sehingga dapat digunakan oleh beberapa perangkat Android, Windows, dan Linux melalui jaringan lokal tanpa komputer perantara.

## 1. Tujuan Proyek

- Mengubah printer Bluetooth menjadi printer jaringan.
- Mendukung RAW TCP Printing melalui port 9100.
- Mendukung printer thermal ESC/POS.
- Mendukung printer ESC/P2 yang memiliki koneksi Bluetooth SPP kompatibel.
- Terintegrasi dengan MAXsi POS.
- Beroperasi tanpa koneksi internet.
- Menggunakan hardware murah dengan konsumsi daya rendah.
- Beroperasi secara mandiri selama 24 jam.

## 2. Hardware

| Komponen | Spesifikasi |
|---|---|
| Mikrokontroler | ESP32 generasi original |
| Modul | ESP32-WROOM-32E atau ESP32-WROVER-E |
| Flash | 4 MB minimum, 16 MB direkomendasikan |
| PSRAM | Opsional |
| WiFi | 2.4 GHz |
| Bluetooth | Classic SPP |
| Power supply | USB 5V |
| Printer target | Zjiang ZJ-5802 dan printer SPP kompatibel |

ESP32-S3, ESP32-C3, dan ESP32-C6 tidak digunakan karena tidak mendukung Bluetooth Classic SPP.

## 3. Arsitektur

```text
Android / Windows / Linux
           |
      WiFi / LAN
           |
     Router / AP
           |
      TCP :9100
           |
+------------------------+
|   MAXsi Print Server   |
|                        |
|   TCP Server           |
|        |               |
|   Print Queue          |
|        |               |
|   Bluetooth SPP Client |
+------------------------+
           |
    Bluetooth Classic
           |
      Printer Thermal
```

ESP32 bertindak sebagai transparent gateway. Data cetakan diteruskan tanpa mengubah format ESC/POS atau ESC/P2.

## 4. Technology Stack

- Bahasa: C++
- Framework: Arduino ESP32
- Build system: PlatformIO
- Web interface: HTML, CSS, JavaScript vanilla
- Configuration storage: NVS Preferences
- File storage: LittleFS (opsional)
- Network protocol: RAW TCP/IP
- Bluetooth protocol: Classic SPP/RFCOMM
- Multitasking: FreeRTOS

## 5. Library

| Library | Fungsi |
|---|---|
| WiFi.h | Koneksi WiFi |
| WiFiManager | Captive portal dan konfigurasi WiFi |
| WebServer.h | Web configuration server |
| ESP-IDF Bluedroid SPP API | Bluetooth Classic SPP initiator dengan flow-control event-driven |
| Preferences.h | Penyimpanan konfigurasi |
| LittleFS.h | Penyimpanan aset web jika diperlukan |
| ESPmDNS.h | Hostname jaringan lokal |
| Update.h | Firmware update jika partisi mendukung OTA |

Prioritaskan library bawaan Arduino ESP32 dan hindari dependency yang tidak diperlukan.

## 6. Fitur Utama

### WiFi Management

- WiFi Station Mode.
- Access Point untuk konfigurasi awal.
- Captive portal.
- Scan jaringan WiFi.
- DHCP dan static IP.
- Automatic reconnect.
- Penyimpanan SSID dan password.
- Hostname: maxsi-print.local.
- Fallback configuration mode.

### Bluetooth Management

- Scan perangkat Bluetooth Classic.
- Menampilkan nama dan MAC address perangkat.
- Pemilihan printer melalui web interface.
- Dukungan PIN pairing sesuai kemampuan perangkat.
- Menyimpan MAC address printer.
- Automatic reconnect.
- Menampilkan status koneksi.
- Disconnect dan penggantian printer.
- Test print.

### TCP Print Server

- Default TCP port: 9100.
- Menerima RAW binary data.
- Mendukung ESC/POS dan ESC/P2.
- Tidak melakukan parsing atau rendering cetakan.
- Tidak mengubah encoding data.
- Mendukung beberapa TCP client melalui antrean.
- Mencegah data cetakan antar-client tercampur.
- Connection timeout.
- Backpressure dan bounded buffer.
- Menolak pekerjaan baru jika antrean penuh.

Satu koneksi TCP dianggap sebagai satu print job. Client menutup koneksi setelah selesai mengirim seluruh data cetakan.

### Web Configuration

Web interface harus ringan, responsif, dan dapat diakses melalui browser Android maupun desktop.

Menu:

**Dashboard**

- Status perangkat.
- Alamat IP.
- Status WiFi.
- Status Bluetooth.
- Nama printer.
- Free heap.
- Minimum free heap.
- Flash usage.
- Uptime.
- Jumlah print job.
- Status antrean.

**WiFi Settings**

- Scan WiFi.
- SSID.
- Password.
- DHCP/static IP.
- IP address.
- Gateway.
- Subnet mask.
- DNS.

**Printer Settings**

- Scan Bluetooth.
- Nama printer.
- MAC address.
- PIN Bluetooth.
- TCP port.
- Connection timeout.
- Test print.
- Disconnect printer.

**System Settings**

- Device name.
- Restart device.
- Factory reset.
- Firmware version.
- Firmware update jika didukung.
- Authentication.

## 7. Initial Setup

1. Nyalakan ESP32.
2. ESP32 memeriksa konfigurasi yang tersimpan.
3. Jika belum dikonfigurasi, aktifkan Access Point.
4. Hubungkan HP ke WiFi MAXsi-Print-Setup.
5. Buka captive portal atau http://192.168.4.1.
6. Pilih jaringan WiFi.
7. Masukkan password WiFi.
8. Scan dan pilih printer Bluetooth.
9. Simpan konfigurasi.
10. ESP32 terhubung ke jaringan lokal.
11. ESP32 terhubung ke printer Bluetooth.
12. TCP Print Server siap digunakan.

Access Point konfigurasi harus dilindungi password dan dinonaktifkan setelah konfigurasi berhasil.

## 8. Memory Management

Flash dan RAM merupakan resource terbatas. Firmware harus dioptimalkan untuk penggunaan jangka panjang.

- Hindari React, Vue, Bootstrap, dan framework frontend besar.
- Gunakan HTML, CSS, dan JavaScript vanilla.
- Simpan aset web di flash.
- Gunakan gzip compression jika diperlukan.
- Hindari alokasi memory dinamis berlebihan.
- Hindari penggunaan String berulang untuk data cetakan.
- Gunakan fixed-size buffer.
- Batasi jumlah TCP client.
- Batasi kapasitas print queue.
- Gunakan streaming dan backpressure untuk data cetakan besar.
- Jangan menyimpan seluruh cetakan ke RAM tanpa batas.
- Gunakan PSRAM jika tersedia.
- Pantau internal free heap secara berkala.
- Hindari penulisan flash untuk setiap print job.

### Flash Partition

ESP32 4 MB:

- Gunakan Huge APP 3 MB jika firmware tidak cukup pada partisi default.
- OTA tidak tersedia pada skema Huge APP standar.

ESP32 8 MB atau 16 MB:

- Gunakan custom partition table.
- Sediakan dua partisi aplikasi untuk OTA.
- Sediakan NVS dan filesystem sesuai kebutuhan.

Ukuran partisi harus disesuaikan dengan hasil kompilasi firmware.

## 9. Reliability

Perangkat harus mampu menangani kondisi berikut:

- Printer Bluetooth mati.
- Printer Bluetooth kehilangan koneksi.
- WiFi terputus.
- Router restart.
- TCP client terputus.
- Beberapa kasir mencetak bersamaan.
- Print queue penuh.
- ESP32 restart.
- Konfigurasi tidak valid.

Gunakan state machine dan non-blocking operation sejauh memungkinkan.

Jangan otomatis mengulang seluruh print job yang sudah terkirim sebagian karena dapat menyebabkan nota tercetak ganda.

Status pengiriman data tidak boleh dianggap sebagai konfirmasi bahwa printer telah selesai mencetak.

## 10. Security

- Web configuration menggunakan autentikasi.
- Setup Access Point menggunakan password.
- Password WiFi tidak ditampilkan dalam log.
- Password dan PIN tidak dikirim kembali melalui API status.
- Factory reset membutuhkan konfirmasi.
- TCP print server hanya digunakan dalam jaringan lokal tepercaya.
- Jangan mengekspos port 9100 ke internet.
- Validasi seluruh input konfigurasi.
- Batasi jumlah koneksi dan ukuran data.

## 11. Struktur Project

```text
maxsi-print-server/
├── platformio.ini
├── README.md
├── partitions.csv
├── include/
│   ├── config.h
│   └── constants.h
├── src/
│   ├── main.cpp
│   ├── wifi_manager.cpp
│   ├── bluetooth_manager.cpp
│   ├── print_server.cpp
│   ├── print_queue.cpp
│   ├── web_server.cpp
│   ├── config_manager.cpp
│   └── system_monitor.cpp
├── data/
│   ├── index.html
│   ├── style.css
│   └── app.js
└── test/
```

## 12. Integrasi MAXsi POS

MAXsi POS mengirimkan data cetakan melalui TCP Socket.

Default configuration:

```text
Connection : TCP/IP
IP Address  : 192.168.1.100
Port        : 9100
Protocol    : ESC/POS
```

Contoh Android Kotlin:

```kotlin
Socket().use { socket ->
    socket.connect(
        InetSocketAddress("192.168.1.100", 9100),
        5000
    )
    socket.getOutputStream().write(printData)
    socket.getOutputStream().flush()
}
```

Operasi socket dijalankan pada background thread.

Formatter ESC/POS tetap berada di aplikasi MAXsi POS. ESP32 hanya bertanggung jawab terhadap transport data.

## 13. Build and Upload

Build firmware:

```bash
pio run
```

Upload firmware:

```bash
pio run -t upload
```

Upload filesystem jika menggunakan LittleFS:

```bash
pio run -t uploadfs
```

Serial monitor:

```bash
pio device monitor -b 115200
```

## 14. Development Roadmap

### Phase 1 — Core Gateway

- WiFi connection.
- Bluetooth SPP client.
- TCP server port 9100.
- RAW data forwarding.
- Test print Zjiang ZJ-5802.

### Phase 2 — Configuration

- Captive portal.
- Web interface.
- Bluetooth scanning.
- Persistent configuration.
- DHCP dan static IP.

### Phase 3 — Reliability

- Automatic reconnect.
- Print queue.
- Timeout handling.
- Memory optimization.
- Multi-client support.
- Long-duration stability testing.

### Phase 4 — Production

- Web authentication.
- Firmware update.
- Factory reset.
- Hardware enclosure.
- Integrasi MAXsi POS.
- Pengujian penggunaan 24/7.

## 15. Development Principles

- Lightweight.
- Low latency.
- Low memory usage.
- Minimal dependencies.
- Offline first.
- Reliable.
- Modular.
- No unnecessary abstraction.
- No cloud dependency.

## Project Status

Phase 1 in development — gateway memakai native ESP-IDF SPP initiator,
flow-control congestion event-driven, reconnect bertahap, dan streaming TCP
tanpa batas ukuran total job.

### Menjalankan Phase 1

1. Salin `include/config.example.h` menjadi `include/config.h`.
2. Ganti password setup AP dan dashboard di `include/config.h`.
3. Build firmware dengan `pio run`.
4. Setelah memastikan board dan port benar, upload dengan `pio run -t upload`.
5. Pantau setup AP melalui `pio device monitor -b 115200`.
6. Hubungkan perangkat ke setup AP lalu buka `http://192.168.4.1`.
7. Simpan WiFi dan pilih printer dari hasil scan Bluetooth.

`include/config.h` diabaikan Git karena berisi konfigurasi rahasia lokal.
Fresh clone tanpa file tersebut tetap dapat dibangun menggunakan
`config.example.h`, tetapi compiler akan menampilkan warning dan nilai contoh
wajib diganti sebelum perangkat digunakan di production.

Konfigurasi disimpan di NVS Preferences dan tidak perlu dikompilasi ke firmware.
Setelah WiFi tersambung, setup AP dinonaktifkan tetapi dashboard tetap aktif
melalui alamat IP perangkat di jaringan lokal.
Implementasi Phase 1 menerima satu TCP print job pada satu waktu agar data dari
beberapa client tidak tercampur. Antrean multi-client merupakan bagian Phase 3.

## Developer

MAXsi.ID

MAXsi Print Server — Bluetooth to Network Printing Gateway.
