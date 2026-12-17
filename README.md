# ONI

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.

## Features
- WIFI: AP scan list on screen; sniffers on a single promisc core (packet monitor, channel analyzer, probe sniff, deauth sniff, raw capture to SD `/wifi/captures/raw_NNN.pcap`); deauth spam (AP rotation), deauth target (pick by encoder), beacon spam (random/list), AP clone (pick target), evil portal (AP + DNS + captive redirect, logins to SD), EAPOL handshake sniffer to `/handshakes/<SSID>_<bssid>.pcap`.
- BLE: passive sniffer (NimBLE) — BLE ANALYZER (adv rate, device list, vendor classify Apple/Samsung/Flipper/Google), BLE FINDMY SNIFF (Apple 0x004C counter).
- RF (CC1101): packet record to `/rf/captures/cap_NNN.raw`, playback (RAM buffer or last SD capture), channel sweep.
- SETTINGS: system info, SD file browser (dirs, sizes, text preview), selftest all.
- UI: two-level carousel menu (WIFI / BLE / RF / SETTINGS), encoder navigation, click = run, long-press = back/stop.

## Architecture
- Kernel (`ONI.ino`, `core.cpp`): screens, carousel menu, radio/bus arbitration, L10N seam `T(en,ru)`.
- Blocks (`blocks/b_*.h`): self-contained units (state, init, selftest, verdict).
  Encoder, GFX, Wi-Fi, SD, nRF24, CC1101, bus arbiter, settings.
- Radio changes happen only inside the Wi-Fi block; HSPI users take/release the bus via the arbiter.

## Hardware
- ESP32-WROOM-32, 4MB flash, PartitionScheme=huge_app
- TFT ST7735S 80x160, CC1101, SD, EC11 encoder (nRF24 out of build)
- VSPI: SCLK18 MOSI23, TFT CS5 DC17 RST16 (no MISO)
- HSPI (shared, core arbitrates CS): SCK14 MISO27 MOSI13; CC1101 CSN21 GDO0-4 GDO2-35; SD CS26
- EC11: S1=25 S2=33 KEY=32

## Build
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
