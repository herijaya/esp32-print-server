# MAXsi Print Server

[Bahasa Indonesia](README.md) | **English**

MAXsi Print Server is an ESP32-based print server that turns a Bluetooth
Classic SPP printer into a TCP/IP network printer. Android, Windows, and Linux
devices can print over a local network without an intermediary computer. It was
developed for the [MAXsi POS](https://github.com/maxsipos/) cashier application
ecosystem and works with other applications that send ESC/POS over RAW TCP.

## Quick Start

```bash
git clone https://github.com/herijaya/esp32-print-server.git
cd esp32-print-server
cp include/config.example.h include/config.h
pio run -t upload
pio device monitor --baud 115200
```

Connect a phone or laptop to the Setup AP, open `http://192.168.4.1/`, then
configure WiFi and select the Bluetooth printer. Use a 5 V, 1 A minimum power
adapter during setup and normal operation.

## 1. Project Goals

- Turn a Bluetooth printer into a network printer.
- Support RAW TCP printing on port 9100.
- Support ESC/POS thermal printers.
- Support ESC/P2 printers with compatible Bluetooth SPP connectivity.
- Integrate with MAXsi POS.
- Work without an internet connection.
- Use affordable, low-power hardware.
- Operate independently for 24/7 use.

## 2. Hardware

| Component | Specification |
|---|---|
| Microcontroller | Original-generation ESP32 |
| Module | ESP32-WROOM-32E or ESP32-WROVER-E |
| Flash | 4 MB minimum; 16 MB recommended |
| PSRAM | Optional |
| WiFi | 2.4 GHz |
| Bluetooth | Classic SPP |
| Power supply | **5 V adapter rated at 1 A minimum (required)** |
| Target printer | Zjiang ZJ-5802 and compatible SPP printers |

> [!WARNING]
> Do not rely on an unstable USB port for power. A stable 5 V adapter rated at
> 1 A or higher is required to prevent brownouts, repeated restarts, Bluetooth
> disconnections, or interrupted print jobs.

ESP32-S3, ESP32-C3, and ESP32-C6 are not used because they do not support
Bluetooth Classic SPP.

## 3. Architecture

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
|   Print Job            |
|        |               |
|   Bluetooth SPP Client |
+------------------------+
           |
    Bluetooth Classic
           |
      Thermal Printer
```

The ESP32 acts as a transparent gateway. Print data is forwarded without
modifying its ESC/POS or ESC/P2 format.

## 4. Technology Stack

- Language: C++
- Framework: Arduino ESP32
- Build system: PlatformIO
- Web interface: vanilla HTML, CSS, and JavaScript
- Configuration storage: NVS Preferences
- Network protocol: RAW TCP/IP
- Bluetooth protocol: Classic SPP/RFCOMM
- Multitasking: FreeRTOS

## 5. Main Features

### WiFi Management

- WiFi station mode with DHCP.
- Password-protected setup access point.
- Persistent SSID and password storage.
- Automatic reconnect with a fallback setup mode.
- Setup AP remains available briefly after a successful connection so the new
  LAN address can be viewed.
- Local hostname: `maxsi-print.local`.
- Dashboard remains available on the LAN after setup.

### Bluetooth Management

- Scan for Bluetooth Classic devices.
- Display device names and MAC addresses.
- Select and replace a printer from the web dashboard.
- Optional pairing PIN.
- Store the selected printer in NVS.
- Reconnect automatically in a background task.
- Keep the dashboard responsive while a printer is offline.

### TCP Print Server

- RAW TCP port `9100` by default.
- Binary-safe transport for ESC/POS and ESC/P2 data.
- No parsing, rendering, encoding conversion, or print formatting.
- One TCP connection is treated as one print job.
- A bounded, fixed-size streaming buffer.
- Job idle timeout and Bluetooth delivery error handling.
- Print jobs run separately from the web dashboard.
- A failed job is closed and reported without blocking other services.
- One active print job at a time in the current phase, preventing data from
  different clients from being mixed.

The TCP client must close its connection after sending the complete print job.

### Web Dashboard

The dashboard is lightweight, responsive, and suitable for Android and desktop
browsers. It provides:

- WiFi, Bluetooth, printer, and TCP server status.
- LAN IP address and setup AP status.
- Free heap, uptime, job count, and the latest job result.
- WiFi configuration with a password-visibility toggle.
- Bluetooth scan, printer selection, MAC address, and optional PIN.
- Digest authentication for the dashboard and all API endpoints.

## 6. Initial Setup

1. Power on the ESP32.
2. The device checks its saved configuration.
3. If WiFi is not configured or unavailable, the setup AP starts.
4. Connect a phone to the `MAXsi-Print-Setup-*` WiFi network.
5. Open `http://192.168.4.1`.
6. Sign in to the dashboard.
7. Enter the 2.4 GHz WiFi SSID and password.
8. Confirm the new LAN IP before the setup AP turns off.
9. Open `http://maxsi-print.local` or the displayed LAN IP.
10. Scan for and select the Bluetooth printer.
11. The RAW TCP print server is ready on port `9100` when the printer connects.

The setup access point is password-protected. The main WiFi network should use
2.4 GHz and WPA2-PSK/AES or a compatible WPA2/WPA3 mixed mode.

## 7. Configuration and Secrets

Copy the public template before a production build:

```bash
cp include/config.example.h include/config.h
```

Then replace every example password in `include/config.h`.

- `include/config.example.h` is public and tracked.
- `include/config.h` contains local secrets and is ignored by Git.
- A fresh clone can still compile using the example configuration.
- The compiler emits a warning whenever the example configuration is used.
- WiFi credentials and the selected printer are stored at runtime in NVS.
- WiFi passwords and Bluetooth PINs are never returned by the status API.

Never commit a real password, token, or private key.

## 8. Build and Upload

Install PlatformIO Core, then build the firmware:

```bash
pio run
```

Upload it to the connected ESP32:

```bash
pio run -t upload
```

Open the serial monitor:

```bash
pio device monitor -b 115200
```

The project uses the Huge APP partition scheme on 4 MB devices. The standard
Huge APP layout does not provide OTA update slots.

## 9. MAXsi POS Integration

MAXsi POS sends already-formatted print bytes through a TCP socket:

```text
Connection : TCP/IP
IP Address : 192.168.1.100
Port       : 9100
Protocol   : ESC/POS
```

Android Kotlin example:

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

Run socket operations on a background thread. ESC/POS formatting remains in
MAXsi POS; the ESP32 is responsible only for transporting the bytes.

## 10. Reliability Rules

The device is designed to recover from:

- A powered-off or disconnected Bluetooth printer.
- WiFi loss or a router restart.
- An interrupted TCP client.
- A failed print job.
- Invalid or unavailable saved WiFi configuration.
- ESP32 restarts.

WiFi reconnect, Bluetooth reconnect, and print delivery are isolated so a slow
or failed operation does not block the web dashboard. A partially transmitted
print job is never automatically replayed because doing so could print a
duplicate receipt. Successful byte delivery also does not prove that the
physical printer has finished printing.

## 11. Memory Management

- Use fixed-size buffers for print data.
- Stream large jobs instead of storing complete jobs in RAM.
- Avoid excessive dynamic allocation and repeated `String` operations.
- Limit active clients and queue capacity.
- Monitor free heap and minimum free heap during long-running tests.
- Avoid flash writes for every print job.
- Keep the web UI framework-free and store assets in flash.

## 12. Security

- Dashboard and API access require authentication.
- The setup AP requires a password.
- WiFi passwords are not written to logs or returned by the API.
- Bluetooth PINs are not returned by the API.
- Validate configuration inputs.
- Use TCP port 9100 only on a trusted local network.
- Never expose port 9100 or the dashboard directly to the internet.
- Use a DHCP reservation when a fixed POS destination address is required.

HTTP Digest authentication protects the dashboard from unauthenticated local
access, but traffic is not encrypted. Keep the device on a trusted LAN.

## 13. Current Project Structure

```text
esp32-bluetooth-tcp-ip-printer/
├── platformio.ini
├── README.md
├── README.en.md
├── include/
│   ├── app_config.h
│   ├── bluetooth_manager.h
│   ├── config.example.h
│   ├── config_loader.h
│   ├── config_manager.h
│   ├── constants.h
│   ├── print_server.h
│   ├── web_server.h
│   └── wifi_manager.h
└── src/
    ├── bluetooth_manager.cpp
    ├── config_manager.cpp
    ├── main.cpp
    ├── print_server.cpp
    ├── web_server.cpp
    └── wifi_manager.cpp
```

## 14. Development Roadmap

### Phase 1 — Core Gateway

- WiFi station and fallback AP.
- Bluetooth SPP client.
- RAW TCP server on port 9100.
- Binary-safe streaming.
- Initial Zjiang ZJ-5802 testing.

### Phase 2 — Configuration

- Captive portal improvements.
- WiFi scanning and static IP options.
- Extended system settings.
- Printer test and disconnect actions.

### Phase 3 — Reliability

- Bounded multi-client print queue.
- Backpressure and extended timeout handling.
- Memory and long-duration stability tests.
- Minimum free-heap monitoring.

### Phase 4 — Production

- Factory reset with confirmation.
- Firmware update support where the partition layout permits it.
- Hardware enclosure and power validation.
- MAXsi POS production integration.
- 24/7 field testing.

## 15. Development Principles

- Lightweight and low-latency.
- Low memory use and minimal dependencies.
- Offline-first and reliable.
- Modular without unnecessary abstraction.
- No cloud dependency.

## Project Status

Phase 1 is in development. The Bluetooth SPP gateway, authenticated dashboard,
dynamic WiFi configuration, Bluetooth printer selection, background reconnect,
mDNS hostname, and isolated print-job processing are implemented and compile
successfully. The Bluetooth data path uses the native ESP-IDF SPP initiator,
event-driven congestion flow control, staged reconnect backoff, and TCP
streaming without a fixed total job-size limit.

## Developer

MAXsi.ID

MAXsi Print Server — Bluetooth to Network Printing Gateway.
