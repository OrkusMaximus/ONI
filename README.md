# ONI

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.


## Features — WIFI

- `SCAN` — активный скан 2.4 ГГц, список AP на экране: SSID, канал, RSSI. Выбор энкодером, клик = выход. Скан кэшируется и переиспользуется остальными функциями (повторный скан внутри promisc-mode возвращает FAILED — отсюда единый пре-скан).
- `PKT MONITOR` — широкополосный монитор трафика в promisc-mode: счётчик всех кадров, скорость в кадрах/с, хоп по каналам 1–13.
- `CHAN ANALYZER` — 10-секундный замер загрузки каналов 1–13, гистограмма в двух колонках (масштаб от максимума).
- `PROBE SNIFF` — перехват Probe Request, имена ищущих сетей в serial-лог (tag 0 из tagged-параметров кадра).
- `KARMA AP` — ответ на Probe Request с тем же SSID, который ищет станция (probe response: addr1 = станция, TSF ненулевой, caps ESS/open); счётчики `resp` / `probes` / канал. Ассоциации не принимает — платформа (ESP-IDF AP) принимает их только со своим SSID.
- `DEAUTH SNIFF` — детект кадров Deauth/Disassociation (по маске подтипов), счётчик атак в эфире, таблица пар attacker->target и журнал `/logs/deauth.log`.
- `RAW CAP->SD` — слепой дамп всех кадров в pcap на SD: `/wifi/captures/raw_NNN.pcap` (LINKTYPE_IEEE802_11 = 105, читается Wireshark).
- `DEAUTH SPAM` — широковещательный deauth по списку AP с ротацией, счётчик отправленных кадров.
- `DEAUTH TARGET` — точечный deauth: выбор AP из скан-списка энкодером, удар по его BSSID на его канале.
- `DEAUTH STA` — deauth по паре (AP, станция): выбор AP, 10 с сбор станций (кадры с `addr1 = AP` → адрес станции в `addr2`), выбор станции энкодером, удар с `addr1 = станция`.
- `PMKID SNIFF` — пассивный сбор PMKID из EAPOL Key-Info (msg1), запись в `/handshakes/pmkid.22000` для `hashcat -m 22000`. vendor-элемент `DD 14 00-0F-AC-04` ищется самодетектом по кадру, без фиксированных смещений (устойчиво к QoS-заголовкам). Дедуп по паре (AP, STA), экранирование SSID по формату 22000. Ключевое: STA в строке = `addr1` кадра msg1, подстановка чужого MAC ломает хеш.
- `PMKID VIEW` — просмотр собранных PMKID на экране: SSID, пара AP->STA, PMKID; счётчик в SYSTEM INFO.
- `BEACON RANDOM` — рассылка beacon-кадров (fc 0x80, теги SSID/rates/RSN WPA2) со случайными SSID/BSSID по каналам 1–13.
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

- `WEB MODE` — HTTP-сервер для скачивания файлов с SD карты. AP режим ONI-web (192.168.4.1), файловый браузер (корень + подпапки), скачивание по HTTP. Выход long press.
- `SYSTEM INFO` — версия, heap, параметры flash/NVS.
- `FILE BROWSER` — навигация по SD: каталоги, размеры, текстовый просмотр.
- `SELFTEST ALL` — обход всех блоков (CC1101, SD, Wi-Fi) со сводным вердиктом.
- `ABOUT` — версия и состав прошивки.

## UI

- Меню-карточка: на экране ОДНА крупная иконка (16x16, рендер со скейлом x3 = 48 px), подпись функции шрифтом 8x16, счётчик `i/n` и подсказка жестов. Два уровня: разделы `WIFI` / `BLE` / `RF` / `SETTINGS` и функции внутри раздела.
- Списки (сети, станции, файлы SD) — тот же принцип: одна запись на экран, имя/MAC шрифтом 8x16 по центру, иконка, счётчик. Имена не обрезаются до нечитаемого.
- Иконки (`blocks/b_icons.h`): 30 знаков, генерируются скриптом из примитивов (circle/line/rect/arc), арт в комментариях — знак правится в генераторе, а не вручную.
- Энкодер EC11: поворот = выбор, клик = запуск/открыть, долгое удержание (>=400 мс) = назад/стоп. Долгое срабатывает сразу при удержании — одним движением; клик во время работы функции игнорируется, случайное нажатие не роняет процесс.
- Подсказка называет каждый жест текущего экрана: `click=open long=test` на главном, `click=run long=back` в разделе.
- Строка статуса — фиксированная полоса `y=64`: полная очистка перед печатью, перерисовка только при смене текста.
- Экран 160x80: GLCD 6x8 для списков/счётчиков/подсказок, 8x16 для заголовков и подписей функций.

## Architecture

- Ядро (`ONI.ino`, `core.cpp`): экраны, карусель, arbitration радио/шины, L10N-шов `T(en,ru)`.
- Блоки (`blocks/b_*.h`): самодостаточные единицы — состояние, `init`, `selftest`, вердикт. GFX, энкодер, Wi-Fi, BLE, SD, CC1101, WEB (HTTP-сервер), арбитр шины, настройки.
- Изменения радио — только внутри Wi-Fi-блока. Пользователи HSPI берут/отдают шину через арбитр.
- Снифферы Wi-Fi работают на одном promisc-тракте (`snifMask`/`snifRun`) — переиспользование, а не отдельные копии.
- Любая работа с SD идёт через арбитр (`sdBeginWork`/`sdEndWork`).
- Авто-создание каталогов SD при инициализации (`sdMkdirs`): `/handshakes`, `/wifi/captures`, `/rf/captures`, `/logs` — при подключении новой карты структура создаётся автоматически.

## Hardware

- ESP32-WROOM-32, 4MB flash, `PartitionScheme=huge_app`
- TFT ST7735S 80x160, CC1101, SD, EC11 энкодер (nRF24 вне сборки)
- VSPI (общая, TFT + CC1101): SCK=18 MOSI=23 MISO=19; TFT CS=22 DC=26 RST=16 (write-only, MISO не читает); CC1101 CSN=5 GDO0=4 GDO2=35
- HSPI (отдельная, SD): SCK=14 MOSI=13 MISO=17 CS=15
- EC11: S1=25 S2=33 KEY=32
- Резерв под второй CC1101: CS=21 GDO0=35 GDO2=36 (не занимать)

## Build

```
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
```

ВАЖНО: не добавлять `--build-property 'build.extra_flags=-Wl,--allow-multiple-definition'` — этот флаг ломает инициализацию CC1101 (VERSION-регистр читается как 0x00). ONI собирается без него.

Serial-лог: 115200. ROM-загрузчик печатает на 74880 — для снятия boot-лога нужен сброс после открытия порта на 115200.
