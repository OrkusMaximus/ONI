# ONI

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.

## Features - WIFI

- `SCAN` - active 2.4 GHz scan, AP list on screen: SSID, channel, RSSI. Encoder selection, click = exit. Scan is cached and reused by other functions.
- `PKT MONITOR` - wideband traffic monitor in promisc mode: frame counter, speed in frames/s, channel hop 1-13.
- `CHAN ANALYZER` - 10-second channel load measurement for channels 1-13, histogram in two columns.
- `PROBE SNIFF` - Probe Request interception, searching network names in serial log.
- `KARMA AP` - response to Probe Request with same SSID that station is searching for.
- `DEAUTH SNIFF` - Deauth/Disassociation frame detection, attacker-target pair table.
- `RAW CAP->SD` - blind dump of all frames in pcap to SD: `/wifi/captures/raw_NNN.pcap`.
- `DEAUTH SPAM` - broadcast deauth by AP list with rotation.
- `DEAUTH TARGET` - targeted deauth: AP selection from scan list by encoder.
- `DEAUTH STA` - deauth by pair (AP, station): AP selection, 10s station collection, station selection.
- `PMKID SNIFF` - passive PMKID collection from EAPOL Key-Info (msg1), write to `/handshakes/pmkid.22000` for `hashcat -m 22000`.
- `PMKID VIEW` - PMKID file view on screen.
- `BEACON RANDOM` - beacon spam with random SSID.
- `BEACON LIST` - beacon spam by list.
- `AP CLONE` - AP clone: same SSID, open network.
- `EVIL PORTAL` - evil portal: AP + DNS + web server for credential harvesting.
- `SNIFF HS->SD` - EAPOL sniffer to SD: `/handshakes/<SSID>_<bssid>.pcap`.
- `WIFI TEST` - Wi-Fi selftest.

## Features - BLE

- `BLE ANALYZER` - passive BLE air analyzer: advertising rate, device list with vendor classification.
- `BLE FINDMY` - FindMy/AirTag observation (Apple manufacturer ID 0x004C).

## Features - RF (CC1101)

- `RECORD` - RSSI monitor + GDO0 capture (async OOK). Click = start/stop recording. Long press = exit. Threshold selection by encoder. Files on `/rf/captures/`.
- `PLAYBACK` - playback last received packet from RAM or SD.
- `SWEEP CH0-8` - channel sweep 433.92 MHz with short preambles (TRX path check).
- `CC1101 TEST` - CC1101 selftest: MISO levels, version, TX/RX states.

## Features - SETTINGS

- `WEB MODE` - AP mode ONI-web, HTTP server, file browser, download from SD.
- `SYSTEM INFO` - system status, heap, version.
- `FILE BROWSER` - SD file browser: directory traversal, sizes, text preview.
- `SELFTEST ALL` - run all selftests: CC1101, SD, WIFI.
- `ABOUT` - about screen.

## Hardware

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, SD, EC11 encoder
- VSPI (shared, TFT + CC1101): SCK=18 MOSI=23 MISO=19; TFT CS=22 DC=26 RST=16; CC1101 CSN=5 GDO0=4 GDO2=35
- HSPI (separate, SD): SCK=14 MOSI=13 MISO=17 CS=15
- EC11: S1=25 S2=33 KEY=32

## Build

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

IMPORTANT: do not add `--build-property 'build.extra_flags=-Wl,--allow-multiple-definition'` - this flag breaks CC1101 initialization (VERSION register reads as 0x00). ONI compiles without it.

## Architecture

Kernel + autonomous blocks:
- `blocks/core.h` - block contract
- `blocks/b_gfx.h` - display (ST7735S 80x160)
- `blocks/b_encoder.h` - EC11 encoder
- `blocks/b_bus.h` - SPI bus arbitration
- `blocks/b_sd.h` - SD card
- `blocks/b_cc1101.h` - CC1101 radio
- `blocks/b_wifi.h` - Wi-Fi attacks
- `blocks/b_ble.h` - BLE analyzer
- `blocks/b_rf.h` - RF record/playback/sweep
- `blocks/b_settings.h` - system settings, file browser
- `blocks/b_web.h` - web server

Each block: own state, init, selftest, verdict. Radio and SPI bus - only via core.

## Version

v0.12.1 - CC1101 fix (removed --allow-multiple-definition flag), RF RECORD with RSSI threshold.
