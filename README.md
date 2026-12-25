# ONI (Русский)

ESP32-WROOM32 платформа для атаки на BLE, Wi-Fi и частотах 433.92 МГц.
Архитектура: ядро + автономные блоки.

## Функции - WIFI

- `SCAN` - активный скан 2.4 ГГц, список AP на экране: SSID, канал, RSSI. Выбор энкодером, клик = выход. Скан кэшируется и переиспользуется остальными функциями.
- `DEAUTH SNIFF` - детект кадров Deauth/Disassociation, таблица пар attacker-target.
- `RAW CAP->SD` - слепой дамп всех кадров в pcap на SD: `/wifi/captures/raw_NNN.pcap`.
- `DEAUTH TARGET` - точечный deauth: выбор AP из скан-списка, сбор клиентов 12 с, unicast kick-флуд по сильнейшей станции (чередование deauth/disassoc).
- `DEAUTH STA` - deauth по паре (AP, станция): выбор AP, 10с сбор станций, выбор станции.
- `PMKID SNIFF` - пассивный сбор PMKID из EAPOL Key-Info (msg1), запись в `/handshakes/pmkid.22000` для `hashcat -m 22000`.
- `BEACON RANDOM` - beacon spam с случайным SSID.
- `AP CLONE` - клон AP: тот же SSID, открытая сеть.
- `EVIL PORTAL` - evil portal: AP + DNS + web сервер для сбора учёток.
- `WIFI TEST` - самотест Wi-Fi.

## Функции - BLE

- `BLE ANALYZER` - пассивный анализатор BLE-эфира: скорость advertising, список устройств с классификацией по вендору.
- `BLE FINDMY` - наблюдение FindMy/AirTag (Apple manufacturer ID 0x004C).

## Функции - RF (CC1101)

- `RECORD` - RSSI монитор + захват GDO0 (async OOK). Клик = старт/стоп записи. Long press = выход. Выбор порога энкодером. Файлы формата CAP v2 на `/rf/captures/sig_NNNNN.txt`.
- `PLAYBACK` - воспроизведение захватов с SD: выбор файла энкодером (по умолчанию последний), клик = старт. Реплей edge-данных на GDO0 (async OOK). Long press = стоп/выход.
- `SWEEP CH0-8` - перебор каналов 433.92 МГц короткими преамбулами (проверка TRX тракта).
- `CC1101 TEST` - самотест CC1101: уровни MISO, версия, состояния TX/RX.
- `NRF24 TEST` - самотест nRF24L01+: SPI-ответ, p-вариант, TX-тракт.
- `NRF24 SNIFF` - приём пакетов на колонных pipe 00001/00002 (канал 80). Переключение канала энкодером, long press = выход.
- `NRF24 SCAN` - карта энергии 2.4 ГГц: RPD-детектор (~-64 dBm) по каналам 0-125. Видит любой излучатель (Wi-Fi, BLE, колония), без опознания.
- Примечание: nRF24 - GFSK-пакетное радио 2.4 ГГц. Пакеты - только nRF24-протокол (колония/устройства); Wi-Fi не демодулирует - список роутеров через WIFI/SCAN.

## Функции - SETTINGS

- `WEB MODE` - AP режим ONI-web, HTTP сервер, файловый браузер, скачивание с SD.
- `SYSTEM INFO` - статус системы, heap, версия.
- `FILE BROWSER` - браузер SD: обход каталогов, размеры, предпросмотр текста.
- `SD WIPE` - полная зачистка SD карты (файлы + каталоги) с восстановлением дерева.
- `SELFTEST ALL` - запуск всех самотестов: CC1101, SD, WIFI.
- `ABOUT` - экран о программе.

## Аппаратная часть

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, nRF24L01+, SD, EC11 энкодер
- VSPI (общая, TFT + CC1101 + nRF24): SCK=18 MOSI=23 MISO=19; TFT CS=22 DC=26 RST=16; CC1101 CSN=5 GDO0=4 GDO2=35; nRF24 CSN=27 CE=21
- HSPI (отдельная, SD): SCK=14 MOSI=13 MISO=17 CS=15
- EC11: S1=25 S2=33 KEY=32

## Сборка

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

ВАЖНО: не добавляй `--build-property 'build.extra_flags=-Wl,--allow-multiple-definition'` - этот флаг ломает инициализацию CC1101 (VERSION регистр читается как 0x00). ONI компилируется без него.

ВАЖНО 2: для инъекции deauth-кадров нужна пропатченная библиотека SDK `libnet80211.a` (sanity check пропускает mgmt-кадры). После обновления esp32 core один раз запусти `scripts/patch-net80211.sh`.

## Архитектура

Ядро + автономные блоки:
- `blocks/core.h` - контракт блоков
- `blocks/b_gfx.h` - дисплей (ST7735S 80x160)
- `blocks/b_encoder.h` - EC11 энкодер
- `blocks/b_bus.h` - арбитраж SPI шины
- `blocks/b_sd.h` - SD карта
- `blocks/b_cc1101.h` - радио CC1101
- `blocks/b_wifi.h` - Wi-Fi атаки
- `blocks/b_ble.h` - BLE анализатор
- `blocks/b_rf.h` - RF запись/воспроизведение/перебор
- `blocks/b_settings.h` - системные настройки, браузер файлов
- `blocks/b_web.h` - веб сервер

Каждый блок: своё состояние, init, selftest, вердикт. Радио и SPI шина - только через ядро.

## Версия

v0.15.3 - Точечный deauth: DEAUTH TARGET/STA (фиксация канала, сбор клиентов, unicast kick-флуд deauth/disassoc), детект PMF и serial-диагностика (dtest, wscan, dflood, dtarg), режим широковещательного SPAM удалён.

---

# ONI (English)

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.

## Features - WIFI

- `SCAN` - active 2.4 GHz scan, AP list on screen: SSID, channel, RSSI. Encoder selection, click = exit. Scan is cached and reused by other functions.
- `DEAUTH SNIFF` - Deauth/Disassociation frame detection, attacker-target pair table.
- `RAW CAP->SD` - blind dump of all frames in pcap to SD: `/wifi/captures/raw_NNN.pcap`.
- `DEAUTH TARGET` - targeted deauth: AP selection from scan list, 12s client collection, unicast kick flood at strongest station (alternating deauth/disassoc).
- `DEAUTH STA` - deauth by pair (AP, station): AP selection, 10s station collection, station selection.
- `PMKID SNIFF` - passive PMKID collection from EAPOL Key-Info (msg1), write to `/handshakes/pmkid.22000` for `hashcat -m 22000`.
- `BEACON RANDOM` - beacon spam with random SSID.
- `AP CLONE` - AP clone: same SSID, open network.
- `EVIL PORTAL` - evil portal: AP + DNS + web server for credential harvesting.
- `WIFI TEST` - Wi-Fi selftest.

## Features - BLE

- `BLE ANALYZER` - passive BLE air analyzer: advertising rate, device list with vendor classification.
- `BLE FINDMY` - FindMy/AirTag observation (Apple manufacturer ID 0x004C).

## Features - RF (CC1101)

- `RECORD` - RSSI monitor + GDO0 capture (async OOK). Click = start/stop recording. Long press = exit. Threshold selection by encoder. CAP v2 files on `/rf/captures/sig_NNNNN.txt`.
- `PLAYBACK` - replay captures from SD: file selection by encoder (last by default), click = start. Edge data replay on GDO0 (async OOK). Long press = stop/exit.
- `SWEEP CH0-8` - channel sweep 433.92 MHz with short preambles (TRX path check).
- `CC1101 TEST` - CC1101 selftest: MISO levels, version, TX/RX states.
- `NRF24 TEST` - nRF24L01+ selftest: SPI response, p-variant, TX path.
- `NRF24 SNIFF` - receive packets on colony pipes 00001/00002 (channel 80). Encoder switches channel, long press = exit.
- `NRF24 SCAN` - 2.4 GHz energy map: RPD detector (~-64 dBm) over channels 0-125. Detects any emitter (WiFi, BLE, colony), no identification.
- Note: nRF24 is a 2.4 GHz GFSK packet radio. Packets: nRF24 protocol only (colony/devices); it does not decode WiFi - router list via WIFI/SCAN.

## Features - SETTINGS

- `WEB MODE` - AP mode ONI-web, HTTP server, file browser, download from SD.
- `SYSTEM INFO` - system status, heap, version.
- `FILE BROWSER` - SD file browser: directory traversal, sizes, text preview.
- `SD WIPE` - full SD wipe (files + dirs) with tree restore.
- `SELFTEST ALL` - run all selftests: CC1101, SD, WIFI.
- `ABOUT` - about screen.

## Hardware

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, nRF24L01+, SD, EC11 encoder
- VSPI (shared, TFT + CC1101 + nRF24): SCK=18 MOSI=23 MISO=19; TFT CS=22 DC=26 RST=16; CC1101 CSN=5 GDO0=4 GDO2=35; nRF24 CSN=27 CE=21
- HSPI (separate, SD): SCK=14 MOSI=13 MISO=17 CS=15
- EC11: S1=25 S2=33 KEY=32

## Build

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

IMPORTANT: do not add `--build-property 'build.extra_flags=-Wl,--allow-multiple-definition'` - this flag breaks CC1101 initialization (VERSION register reads as 0x00). ONI compiles without it.

NOTE 2: deauth frame injection requires a patched SDK library `libnet80211.a` (sanity check passes mgmt frames). After an esp32 core update, run `scripts/patch-net80211.sh` once.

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

v0.15.3 - Targeted deauth: DEAUTH TARGET/STA (channel lock, client collection, unicast kick flood of deauth/disassoc), PMF detection and serial diagnostics (dtest, wscan, dflood, dtarg), area-wide SPAM mode removed.
