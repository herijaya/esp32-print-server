# MAXsi Print Server

**Bahasa Indonesia** · [English](README.en.md)

MAXsi Print Server membuat printer thermal Bluetooth Classic dapat digunakan
sebagai printer jaringan. Aplikasi kasir mengirim data ESC/POS melalui TCP port
9100, lalu ESP32 meneruskannya ke printer melalui Bluetooth SPP. Proyek ini
dikembangkan untuk kebutuhan aplikasi kasir
[MAXsi POS](https://github.com/maxsipos/) dan dapat digunakan oleh aplikasi lain
yang mengirim data ESC/POS melalui RAW TCP.

## Quick Start

```bash
git clone https://github.com/herijaya/esp32-print-server.git
cd esp32-print-server
cp include/config.example.h include/config.h
pio run -t upload
pio device monitor --baud 115200
```

Setelah ESP32 menyala, hubungkan HP/laptop ke Setup AP, buka
`http://192.168.4.1/`, lalu atur WiFi dan pilih printer Bluetooth. Gunakan
adaptor 5 V minimal 1 A selama setup dan pemakaian.

```text
MAXsi POS / aplikasi kasir
          │
          │ RAW TCP :9100
          ▼
        ESP32
          │
          │ Bluetooth Classic SPP
          ▼
    Printer thermal
```

Firmware tidak merender nota dan tidak mengubah isi data. Format ESC/POS tetap
dibuat oleh aplikasi kasir.

## Fitur

- RAW TCP print server pada port 9100.
- Bluetooth Classic SPP initiator berbasis API native ESP-IDF.
- Streaming data tanpa batas tetap untuk ukuran total job.
- Flow-control berdasarkan event SPP agar data menunggu ketika printer sibuk.
- Reconnect WiFi setiap 30 detik dan Bluetooth setiap 40 detik.
- Percobaan reconnect tidak dijalankan bersamaan; yang jatuh tempo menunggu
  percobaan koneksi aktif selesai.
- Setup WiFi dan pemilihan printer melalui dashboard web.
- Konfigurasi disimpan di NVS.
- DHCP dan hostname lokal `maxsi-print.local`.
- Dashboard memakai HTTP Digest Authentication.
- Setup AP serta Bluetooth ESP32 tidak dibiarkan terbuka setelah konfigurasi.
- Print job bersamaan masuk antrean FIFO dan diteruskan satu per satu agar data
  antarkasir tidak tercampur.
- Jika printer terputus atau pengiriman Bluetooth gagal, job aktif dihentikan
  dan seluruh antrean menunggu direset agar job parsial tidak diulang.
- Congestion Bluetooth ditunggu maksimal 15 detik. Jika tidak pulih, sesi SPP
  diputus paksa agar reconnect dapat membuat koneksi yang bersih.

## Perangkat yang dibutuhkan

- ESP32 original yang mendukung Bluetooth Classic, misalnya ESP32-WROOM-32.
- Printer thermal dengan Bluetooth Classic SPP dan dukungan ESC/POS.
- **Adaptor 5 V minimal 1 A wajib digunakan.**
- Jaringan WiFi 2,4 GHz.

> [!WARNING]
> Jangan mengandalkan daya dari port USB yang tidak stabil. Gunakan adaptor
> 5 V dengan arus minimal 1 A untuk mencegah brownout, restart berulang, koneksi
> Bluetooth terputus, atau cetakan berhenti di tengah.

ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, dan ESP32-H2 tidak dapat digunakan
karena tidak memiliki Bluetooth Classic.

Proyek ini dikembangkan menggunakan printer `RPP02N`. Printer SPP lain dapat
digunakan selama protokol dan proses pairing-nya kompatibel.

## Persiapan

Proyek menggunakan PlatformIO. Salin konfigurasi contoh sebelum build:

```bash
cp include/config.example.h include/config.h
```

Sesuaikan nilai pada `include/config.h`, terutama password Setup AP dan
dashboard. File ini diabaikan Git dan tidak boleh dimasukkan ke repository.

Fresh clone tetap dapat dikompilasi tanpa `config.h` menggunakan nilai dari
`config.example.h`, tetapi nilai contoh harus diganti sebelum perangkat dipakai.

## Build dan upload

Build firmware:

```bash
pio run
```

Upload ke ESP32:

```bash
pio run -t upload
```

Jika pengguna belum memiliki akses ke port serial, jalankan perintah melalui
grup `dialout` atau login ulang setelah menambahkan pengguna ke grup tersebut.

Serial monitor:

```bash
pio device monitor --baud 115200
```

Board menggunakan partisi Huge APP 3 MB. Skema ini memberi ruang lebih besar
untuk firmware, tetapi tidak menyediakan dua slot aplikasi untuk OTA.

## Konfigurasi awal

Saat belum memiliki konfigurasi WiFi, ESP32 membuat Setup AP.

1. Hubungkan HP atau laptop ke Setup AP yang muncul.
2. Buka `http://192.168.4.1/`.
3. Login ke dashboard.
4. Isi SSID dan password WiFi, lalu simpan.
5. Catat IP LAN yang ditampilkan sebelum Setup AP ditutup.
6. Buka dashboard melalui IP LAN atau `http://maxsi-print.local/`.
7. Jalankan scan Bluetooth.
8. Pilih printer, isi PIN jika diperlukan, lalu simpan.
9. Tunggu status printer menjadi **Terhubung**.

Setup AP tetap tersedia sebentar setelah WiFi berhasil tersambung agar alamat IP
LAN dapat dilihat. Setelah itu AP dimatikan dan dashboard tetap berjalan di LAN.

ESP32 bertindak sebagai Bluetooth master. Nama Bluetooth ESP32 sendiri dibuat
tidak terlihat agar perangkat lain tidak mencoba melakukan pairing dengannya.

## Menghubungkan aplikasi POS

Gunakan koneksi RAW/AppSocket/JetDirect:

```text
Host     : IP ESP32
Port     : 9100
Protocol : RAW TCP
Format   : ESC/POS
```

Contoh Kotlin:

```kotlin
Socket().use { socket ->
    socket.connect(InetSocketAddress("192.168.57.110", 9100), 5000)
    socket.getOutputStream().use { output ->
        output.write(printData)
        output.flush()
    }
}
```

Jalankan operasi socket pada background thread. Tutup output stream setelah
seluruh data nota dikirim agar ESP32 dapat menyelesaikan job tersebut.

Jangan mengirim PDF, PostScript, IPP, LPD, atau halaman HTML langsung ke port
9100. Printer menerima byte ESC/POS yang sudah siap cetak.

## Cara kerja pengiriman

Satu koneksi TCP dianggap sebagai satu print job. Hingga tiga koneksi berikutnya
dapat menunggu saat satu job sedang dicetak. Data dibaca menggunakan buffer tetap
dan diteruskan secara bertahap ke SPP. Ketika buffer Bluetooth penuh, pembacaan
TCP menunggu sampai event congestion menyatakan jalur siap kembali.

Ukuran chunk internal bukan batas ukuran nota. Aplikasi boleh mengirim job yang
lebih besar selama koneksi tetap aktif. Firmware tidak menyimpan seluruh nota di
RAM.

Job yang sudah terkirim sebagian tidak diulang otomatis karena dapat membuat
nota tercetak dua kali. Status terkirim ke SPP juga bukan bukti bahwa mekanisme
printer telah selesai mencetak kertas.

## Dashboard

Dashboard menampilkan:

- status WiFi dan alamat IP;
- status serta nama printer Bluetooth;
- kondisi TCP port 9100;
- jumlah dan hasil job terakhir;
- free heap, minimum free heap, dan uptime.

Dashboard tetap dapat digunakan ketika printer mati atau terputus. Kegagalan
printer hanya menandai job sebagai gagal dan tidak seharusnya mematikan web.

## Pemecahan masalah

### Dashboard tidak dapat dibuka

- Pastikan menggunakan `http://`, bukan `https://`.
- Coba alamat IP LAN jika `maxsi-print.local` tidak dapat di-resolve.
- Periksa IP baru pada Setup AP atau daftar DHCP router.
- Pastikan ESP32 tidak mengalami brownout atau restart berulang.

### Printer selalu terputus

- Putuskan printer dari HP atau perangkat lain; banyak printer hanya menerima
  satu koneksi Bluetooth.
- Scan ulang dan pilih printer agar nama serta MAC tersimpan bersama.
- Isi PIN pairing yang sesuai dengan printer.
- Matikan lalu nyalakan printer jika modul Bluetooth-nya masih menahan koneksi
  sebelumnya.

### Job 0 byte

Client membuka port tetapi menutupnya tanpa mengirim payload. Periksa apakah
aplikasi menggunakan RAW TCP dan benar-benar menulis data ESC/POS.

### Cetakan berhenti di tengah

- Pastikan ESP32 memakai adaptor 5 V minimal 1 A yang stabil.
- Periksa apakah printer tetap berstatus terhubung.
- Pastikan aplikasi tidak memutus socket sebelum seluruh data selesai dikirim.
- Lihat hasil job dan minimum free heap pada dashboard.

## Keamanan

- Jangan mengekspos port 80 atau 9100 langsung ke internet.
- Gunakan proyek ini hanya pada jaringan lokal tepercaya.
- Ganti seluruh password contoh sebelum perangkat digunakan.
- Jangan menaruh password WiFi, PIN printer, token, atau private key di Git.

## Struktur sumber

```text
include/
├── bluetooth_manager.h
├── config.example.h
├── config_manager.h
├── print_server.h
├── web_server.h
└── wifi_manager.h

src/
├── bluetooth_manager.cpp
├── config_manager.cpp
├── main.cpp
├── print_server.cpp
├── web_server.cpp
└── wifi_manager.cpp
```

## Status

Gateway WiFi ke Bluetooth SPP, dashboard, konfigurasi NVS, reconnect, dan
streaming TCP sudah berjalan. Pengujian jangka panjang dan variasi printer lain
masih diperlukan sebelum firmware dianggap siap untuk penggunaan produksi 24/7.

## Status pengujian

- Board pengembangan: ESP32 original keluarga WROOM-32.
- Printer pengembangan: thermal Bluetooth Classic SPP `RPP02N`.
- Input cetak: ESC/POS melalui RAW TCP port `9100`.
- Skenario yang dicakup: reconnect WiFi, reconnect Bluetooth, antrean job, dan
  pemulihan sesi Bluetooth yang macet.

Model board dan printer lain dapat digunakan bila mendukung Bluetooth Classic
SPP, tetapi tetap perlu diuji pada perangkat masing-masing.

## Proyek terkait

- [TCP/IP Printer Server](https://github.com/herijaya/tcp-ip-printer-server) —
  alternatif berbasis PC Linux untuk beban dan antrean yang lebih besar.
- [ESC/P2 Printer Emulator](https://github.com/herijaya/printer-emulator-esc-p2)
  — preview hasil cetak ESC/P2 tanpa printer fisik.
- [MAXsi POS](https://github.com/maxsipos/) — ekosistem aplikasi kasir yang
  menjadi kebutuhan awal proyek ini.

## Lisensi

Belum ditentukan.
