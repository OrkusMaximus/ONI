# Changelog

## [0.8.0] - 2026-12-17
### Добавлено
- BLE-блок (NimBLE 2.6.0, пассивный sniffer): BLE ANALYZER (счётчик adv/с, 5 устройств имя/вендор/RSSI, полный список в serial), BLE FINDMY SNIFF (уникальный счёт Apple company ID 0x004C — наблюдение FindMy/AirTag). Классификация вендоров: Apple 0x004C, Samsung 0x0075, Flipper 0x06D9, Google 0x00E0.
- Раздел BLE в меню занят реальными функциями (был COMING SOON).

### Исправлено
- BLE-инициализация использует NimBLE deinit(false) — полный выгрузка BT-контроллера из прошивки исключена (урок v2.0.5: deinit(true) рвёт Wi-Fi coexistence).
- BLE и Wi-Fi скан разделены по входам в меню: пересечения радио-состояний нет.

## [0.7.0] - 2026-12-17
### Добавлено
- BEACON SPAM RANDOM: рассылка beacon-кадров (fc 0x80, теги SSID/rates/RSN WPA2) со случайными SSID/BSSID по каналам 1–11.
- BEACON SPAM LIST: beacon-спам из имён, собранных сканом (роль по списку обнаруженных AP).
- AP CLONE: выбор точки из scan-списка энкодером, beacon от её имени (её SSID/BSSID/канал).

### Исправлено
- Инъекция beacon/deauth на WIFI_IF_AP идёт с en_sys_ctrl=false — addr2 не подменяется ядром, поддельный BSSID сохраняется (урок ESP32Marauder: на AP-интерфейсе системный контроль переписывает src-MAC).

## [0.6.0] - 2026-12-17
### Добавлено
- Sniffer-ядро (один promisc-тракт, фильтр по подтипам 802.11): PKT MONITOR (счётчик пакетов/сек), CHAN ANALYZER (загрузка каналов 1–11 за 10 с, гистограмма), PROBE SNIFF (probe request: SSID+RSSI в serial), DEAUTH SNIFF (детект deauth/disassoc — наблюдение за атаками), RAW CAP->SD (полный дамп в /wifi/captures/raw_NNN.pcap).
- Каталоги SD: /wifi/captures.

### Исправлено
- PCAP-заголовки: LINKTYPE 127 (протоприентированный, Wireshark режет) → LINKTYPE_IEEE802_11 (105), стандарт для esp_wifi promisc; pcap читаются в Wireshark/tcpdump как есть.
- Подменю: жёсткий лимит 8 пунктов терял пункты 9+ (WIFI вырос до 11) — лимит снят, карусель прокручивает любой список.

## [0.5.0] - 2026-12-17
### Добавлено
- SCAN: список обнаруженных AP на экране (SSID/канал/RSSI), прокрутка энкодером.
- DEAUTH TARGET: выбор цели из списка AP энкодером, инъекция только по выбранной BSSID.
- FILE BROWSER в SETTINGS: обход каталогов SD, размеры файлов, предпросмотр текстовых (портал-логи, списки).
- RF PLAYBACK: воспроизведение последней записи с SD (cap_NNN.raw), если RAM-буфер пуст.
- Единый кэш скана AP (b_wifi.h): один скан на все функции; имена сетей для EAPOL-файлов берутся из pre-scan.

### Изменено
- Deauth-спам: инжекционный AP стартует на канале цели (перезапуск softAP на каждом AP из ротации) — детерминированная смена канала вместо попыток set_channel в живом AP.
- Evil portal: WebServer пересоздаётся на каждую сессию (чистый набор хендлеров).
- Строка статуса функций вынесена в одну точку (y=64), не перекрывает списки.

### Исправлено
- EAPOL-сниффер: Wi-Fi-скан для имён сетей больше не вызывается внутри promisc-режима (в promisc скан всегда FAILED — имена целей терялись).
- Серийная диагностика пинов (дамп каждую секунду) вынесена под компиляторный флаг ONI_DIAG=0 — в обычной сборке лог чистый.

## [0.4.1] - 2026-12-17
### Добавлено
- Двухуровневое меню: WIFI (deauth-спам, evil portal, EAPOL-сниффер→SD), BLE (заглушка), RF (record/playback/sweep), SETTINGS (system info, selftest all, about).
- Арбитр шины HSPI (b_bus.h): CC1101 (CSN21) и SD (CS26) на одной шине SCK14/MISO27/MOSI13; блоки берут шину через busTake/busGive.
- Deauth-спам по списку AP (esp_wifi_80211_tx с WIFI_IF_AP, канал за AP, кнопка=стоп).
- Evil portal: AP + DNSServer + WebServer, 302-редирект captive-детекторов (generate_204/hotspot-detect/library.js), форма логина в /logs/portal.log.
- EAPOL-сниффер: promisc, детект ethertype 0x888E, pcap-запись в /handshakes/<SSID>_<bssid>.pcap (имя сети в имени файла).
- RF-блоки на CC1101: запись пакетов в /rf/captures/cap_NNN.raw, воспроизведение из RAM, перебор каналов 0–8.
- Каталоги SD при mount: /handshakes /rf/captures /logs.

### Исправлено
- Экран развёрнут на 180° (GFX_ROT=3 в b_gfx.h — единственная точка калибровки ориентации).
- Пины по финальной распиновке 17.12: CC1101 на HSPI (CSN 21, GDO0 4, GDO2 35), SD на HSPI (CS 26); boot-strap GPIO2/GPIO15 освобождены.
- Патч SmartRC-CC1101-Driver-Lib: выбор SPI-хоста (bus=&HSPI) вместо жёсткого глобального SPI.

## [0.2.1] - 2026-12-16
### Исправлено
- Карусель: список из 6 пунктов (113 px) не влезал в экран 80 px — пункты ниже y=80 были невидимы, скролла не было. Добавлено скользящее окно из 4 пунктов, курсор всегда в видимой зоне, индикаторы ^/v у края.

## [0.0.1] - 2026-12-16
### Добавлено
- Ядро: экраны MENU/TEST/STATUS, карусельное меню, L10N-шов T(en,ru) (RU-движок включится под экран 240x320).
- Блоки: encoder (EC11, debounce 20 мс, клик/long-press 400 мс), gfx (ST7735S 80x160), wifi (скан 300 мс/канал, scanDelete), sd (mount + file R/W), nrf24 (chip detect, регистры, TX, loopback, MISO-probe), cc1101 (VERSION, TX/RX MARCSTATE, отправка).
- Serial-логер ядра logf(), boot-маркер, полигон-прогон TEST ALL.
### Исправлено
- Пины энкодера приведены к фактическому монтажу: S1=25, S2=33, KEY=32 (ранее в User_Setup.h было CLK32/SW25 — кнопка и CLK местами, энкодер не читался).
