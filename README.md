# ONI (Русский)

ESP32-WROOM32 платформа для атаки на BLE, Wi-Fi и частотах 433.92 МГц.
Архитектура: ядро + автономные блоки.

## Функции - WIFI

- `SCAN` - активный скан 2.4 ГГц, список AP на экране: SSID, канал, RSSI. Выбор энкодером, клик = выход. Скан кэшируется и переиспользуется остальными функциями.
- `PKT MONITOR` - широкополосный монитор трафика в promisc режиме: счётчик кадров, скорость в кадрах/с, хоп по каналам 1-13.
- `CHAN ANALYZER` - 10-секундный замер загрузки каналов 1-13, гистограмма в двух колонках.
- `PROBE SNIFF` - перехват Probe Request, имена ищущих сетей в serial-лог.
- `KARMA AP` - ответ на Probe Request с тем же SSID, который ищет станция.
- `DEAUTH SNIFF` - детект кадров Deauth/Disassociation, таблица пар attacker-target.
- `RAW CAP->SD` - слепой дамп всех кадров в pcap на SD: `/wifi/captures/raw_NNN.pcap`.
- `DEAUTH SPAM` - широковещательный deauth по списку AP с ротацией.
- `DEAUTH TARGET` - точечный deauth: выбор AP из скан-списка энкодером.
- `DEAUTH STA` - deauth по паре (AP, станция): выбор AP, 10с сбор станций, выбор станции.
- `PMKID SNIFF` - пассивный сбор PMKID из EAPOL Key-Info (msg1), запись в `/handshakes/pmkid.22000` для `hashcat -m 22000`.
- `PMKID VIEW` - просмотр PMKID файла на экране.
- `BEACON RANDOM` - beacon spam с случайным SSID.
- `BEACON LIST` - beacon spam по списку.
- `AP CLONE` - клон AP: тот же SSID, открытая сеть.
- `EVIL PORTAL` - evil portal: AP + DNS + web сервер для сбора учёток.
- `SNIFF HS->SD` - EAPOL сниффер на SD: `/handshakes/<SSID>_<bssid>.pcap`.
- `WIFI TEST` - самотест Wi-Fi.

## Функции - BLE

- `BLE ANALYZER` - пассивный анализатор BLE-эфира: скорость advertising, список устройств с классификацией по вендору.
- `BLE FINDMY` - наблюдение FindMy/AirTag (Apple manufacturer ID 0x004C).

## Функции - RF (CC1101)

- `RECORD` - RSSI монитор + захват GDO0 (async OOK). Клик = старт/стоп записи. Long press = выход. Выбор порога энкодером. Файлы формата CAP v2 на `/rf/captures/sig_NNNNN.txt`.
- `PLAYBACK` - воспроизведение захватов с SD: выбор файла энкодером (по умолчанию последний), клик = старт. Реплей edge-данных на GDO0 (async OOK). Long press = стоп/выход.
- `SWEEP CH0-8` - перебор каналов 433.92 МГц короткими преамбулами (проверка TRX тракта).
- `CC1101 TEST` - самотест CC1101: уровни MISO, версия, состояния TX/RX.

## Функции - SETTINGS

- `WEB MODE` - AP режим ONI-web, HTTP сервер, файловый браузер, скачивание с SD.
- `SYSTEM INFO` - статус системы, heap, версия.
- `FILE BROWSER` - браузер SD: обход каталогов, размеры, предпросмотр текста.
- `SD WIPE` - полная зачистка SD карты (файлы + каталоги) с восстановлением дерева.
- `SELFTEST ALL` - запуск всех самотестов: CC1101, SD, WIFI.
- `ABOUT` - экран о программе.

## Аппаратная часть

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, SD, EC11 энкодер
- VSPI (общая, TFT + CC1101): SCK=18 MOSI=23 MISO=19; TFT CS=22 DC=26 RST=16; CC1101 CSN=5 GDO0=4 GDO2=35
- HSPI (отдельная, SD): SCK=14 MOSI=13 MISO=17 CS=15
- EC11: S1=25 S2=33 KEY=32

## Сборка

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

ВАЖНО: не добавляй `--build-property 'build.extra_flags=-Wl,--allow-multiple-definition'` - этот флаг ломает инициализацию CC1101 (VERSION регистр читается как 0x00). ONI компилируется без него.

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

v0.13.0 - SD WIPE, единый формат захвата CAP v2 (record+playback), выбор файла при воспроизведении, нижняя панель подсказок, фикс наложения текста в RF RECORD.

---

# ONI (English)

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

- `RECORD` - RSSI monitor + GDO0 capture (async OOK). Click = start/stop recording. Long press = exit. Threshold selection by encoder. CAP v2 files on `/rf/captures/sig_NNNNN.txt`.
- `PLAYBACK` - replay captures from SD: file selection by encoder (last by default), click = start. Edge data replay on GDO0 (async OOK). Long press = stop/exit.
- `SWEEP CH0-8` - channel sweep 433.92 MHz with short preambles (TRX path check).
- `CC1101 TEST` - CC1101 selftest: MISO levels, version, TX/RX states.

## Features - SETTINGS

- `WEB MODE` - AP mode ONI-web, HTTP server, file browser, download from SD.
- `SYSTEM INFO` - system status, heap, version.
- `FILE BROWSER` - SD file browser: directory traversal, sizes, text preview.
- `SD WIPE` - full SD wipe (files + dirs) with tree restore.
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

v0.13.0 - SD WIPE, unified CAP v2 capture format (record+playback), file selection on playback, bottom hint bar, RF RECORD text overlap fix.
