# Changelog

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
