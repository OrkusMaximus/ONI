# Changelog

## [0.0.1] - 2026-12-16
### Добавлено
- Ядро: экраны MENU/TEST/STATUS, карусельное меню, L10N-шов T(en,ru) (RU-движок включится под экран 240x320).
- Блоки: encoder (EC11, debounce 20 мс, клик/long-press 400 мс), gfx (ST7735S 80x160), wifi (скан 300 мс/канал, scanDelete), sd (mount + file R/W), nrf24 (chip detect, регистры, TX, loopback, MISO-probe), cc1101 (VERSION, TX/RX MARCSTATE, отправка).
- Serial-логер ядра logf(), boot-маркер, полигон-прогон TEST ALL.
### Исправлено
- Пины энкодера приведены к фактическому монтажу: S1=25, S2=33, KEY=32 (ранее в User_Setup.h было CLK32/SW25 — кнопка и CLK местами, энкодер не читался).
