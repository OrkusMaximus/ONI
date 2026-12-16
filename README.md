# ONI

ESP32-WROOM32 attack platform. Kernel + autonomous blocks architecture.

## Architecture
- Kernel (`ONI.ino`, `core.cpp`): screens, carousel menu, radio/bus arbitration, L10N seam `T(en,ru)`.
- Blocks (`blocks/b_*.h`): self-contained units (state, init, selftest, verdict).
  Encoder, GFX, Wi-Fi, SD, nRF24, CC1101.

## Hardware
- ESP32-WROOM-32, 4MB flash, PartitionScheme=huge_app
- TFT ST7735S 80x160, CC1101, SD, EC11 encoder (nRF24 out of build)
- VSPI: SCLK18 MOSI23, TFT CS5 DC17 RST16 (no MISO)
- HSPI (shared, core arbitrates CS): SCK14 MISO27 MOSI13; CC1101 CSN21 GDO0-4 GDO2-35; SD CS26
- EC11: S1=25 S2=33 KEY=32

## Build
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app"
arduino-cli upload  --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --port /dev/ttyUSB0
