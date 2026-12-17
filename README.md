# ONI

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.

Название на английском, описание на русском.

## Features — WIFI

- `SCAN` — активный скан 2.4 ГГц, список AP на экране: SSID, канал, RSSI. Выбор энкодером, клик = выход. Скан кэшируется и переиспользуется остальными функциями (повторный скан внутри promisc-mode возвращает FAILED — отсюда единый пре-скан).
- `PKT MONITOR` — широкополосный монитор трафика в promisc-mode: счётчик всех кадров, скорость в кадрах/с, хоп по каналам 1–11.
- `CHAN ANALYZER` — 10-секундный замер загрузки каналов 1–11, гистограмма в двух колонках (масштаб от максимума).
- `PROBE SNIFF` — перехват Probe Request, имена ищущих сетей в serial-лог (tag 0 из tagged-параметров кадра).
- `DEAUTH SNIFF` — детект кадров Deauth/Disassociation (по маске подтипов), счётчик атак в эфире.
- `RAW CAP->SD` — слепой дамп всех кадров в pcap на SD: `/wifi/captures/raw_NNN.pcap` (LINKTYPE_IEEE802_11 = 105, читается Wireshark).
- `DEAUTH SPAM` — широковещательный deauth по списку AP с ротацией, счётчик отправленных кадров.
- `DEAUTH TARGET` — точечный deauth: выбор AP из скан-списка энкодером, удар по его BSSID на его канале.
- `DEAUTH STA` — deauth по паре (AP, станция): выбор AP, 10 с сбор станций (кадры с `addr1 = AP` → адрес станции в `addr2`), выбор станции энкодером, удар с `addr1 = станция`.
- `PMKID SNIFF` — пассивный сбор PMKID из EAPOL Key-Info (msg1), запись в `/handshakes/pmkid.22000` для `hashcat -m 22000`. vendor-элемент `DD 14 00-0F-AC-04` ищется самодетектом по кадру, без фиксированных смещений (устойчиво к QoS-заголовкам). Дедуп по паре (AP, STA), экранирование SSID по формату 22000. Ключевое: STA в строке = `addr1` кадра msg1, подстановка чужого MAC ломает хеш.
- `BEACON RANDOM` — рассылка beacon-кадров (fc 0x80, теги SSID/rates/RSN WPA2) со случайными SSID/BSSID по каналам 1–11.
- `BEACON LIST` — beacon-спам из имён, собранных сканом.
- `AP CLONE` — beacon от имени выбранной точки (её SSID/BSSID/канал).
- `EVIL PORTAL` — фишинг-портал: softAP + DNS (53) + captive-редирект на портал, перехват форм `/login` в `/logs/portal.log`. Хендлеры Android (`/generate_204`) и iOS (`/hotspot-detect.html`, `/library.js`). WebServer пересоздаётся на каждую сессию: повторная регистрация хендлеров на живом объекте удваивала обработку и дублировала логи.
- `SNIFF HS->SD` — сбор EAPOL-handshake в pcap по каждой сети: `/handshakes/<SSID>_<bssid>.pcap`.
- `WIFI TEST` — самотест радиоподсистемы, вердикт в строке.

## Features — BLE

Пассивный sniffer на NimBLE (только приём, из скан-пути BLE никогда не выгружается: `deinit(false)`, иначе рвётся Wi-Fi coexistence).

- `BLE ANALYZER` — скорость advertisement, список устройств (имя, RSSI, вендор). Классификация по company ID: Apple 0x004C, Samsung 0x0075, Flipper 0x06D9, Google 0x00E0.
- `BLE FINDMY` — счётчик уникальных Apple-устройств (company ID 0x004C) и дельты за интервал: наблюдение FindMy/AirTag-меток.

## Features — RF (CC1101)

- `RECORD` — запись суб-ГГц пакетов в `/rf/captures/cap_NNN.raw` (стоп по 5 с тишины).
- `PLAYBACK` — повторная передача: RAM-буфер последнего приёма или последняя запись с SD.
- `SWEEP CH0-8` — проход по каналам с короткой TX-последовательностью.
- `CC1101 TEST` — чтение регистра VERSION (0x04/0x14/0x32/0x3C — норма; 0x00 — нет связи; 0xFF — MISO в верхнем состоянии). Питание строго 3.3 В.

## Features — SETTINGS

- `SYSTEM INFO` — версия, heap, параметры flash/NVS.
- `FILE BROWSER` — навигация по SD: каталоги, размеры, текстовый просмотр.
- `SELFTEST ALL` — обход всех блоков (CC1101, SD, Wi-Fi) со сводным вердиктом.
- `ABOUT` — версия и состав прошивки.

## UI

- Двухуровневое меню-карусель: `WIFI` / `BLE` / `RF` / `SETTINGS`.
- Энкодер EC11: поворот = выбор, клик = запуск, долгое нажатие = назад/стоп.
- Строка статуса — фиксированная полоса `y=64`: полная очистка перед печатью, перерисовка не чаще 250 мс и только при смене текста.
- Экран: шрифт GLCD 6x8 для списков/счётчиков, 8x16 для заголовка.

## Architecture

- Ядро (`ONI.ino`, `core.cpp`): экраны, карусель, arbitration радио/шины, L10N-шов `T(en,ru)`.
- Блоки (`blocks/b_*.h`): самодостаточные единицы — состояние, `init`, `selftest`, вердикт. GFX, энкодер, Wi-Fi, BLE, SD, CC1101, арбитр шины, настройки.
- Изменения радио — только внутри Wi-Fi-блока. Пользователи HSPI берут/отдают шину через арбитр.
- Снифферы Wi-Fi работают на одном promisc-тракте (`snifMask`/`snifRun`) — переиспользование, а не отдельные копии.
- Любая работа с SD идёт через арбитр (`sdBeginWork`/`sdEndWork`).

## Hardware

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, SD, EC11 энкодер (nRF24 вне сборки)
- VSPI: SCLK18 MOSI23, TFT CS5 DC17 RST16 (MISO не паять)
- HSPI: SCK14 MOSI13; **MISO разделён по модулям: CC1101 = 12, SD = 27**. Арбитр перенастраивает SPI-хост под владельца (`end`/`begin` с нужным MISO) — у SPI-хоста ровно один MISO. CC1101 CSN21 GDO0-4 GDO2-35; SD CS26
- EC11: S1=25 S2=33 KEY=32
- Boot-strap пины (0/2/12/15) под функции не используются, кроме CC1101 MISO=12 (вход, нагрузка на загрузку не влияет)

## Build

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

Serial-лог: 115200. ROM-загрузчик печатает на 74880 — для снятия boot-лога нужен сброс после открытия порта на 115200.
