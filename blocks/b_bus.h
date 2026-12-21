// Блок BUS: две независимые SPI-шины (распиновка 21.12.2026, канон ForONI.txt).
// VSPI (SPI, 18/23/19): TFT + CC1101 — TFT write-only, MISO общий но TFT не читает.
// HSPI (SPI1, 14/13/17): SD — отдельная шина, MISO свой.
// Арбитр 'C'/'S' больше не нужен для разделения MISO (шины физически разделены).
// Остался для совместимости вызовов busTake/busGive в b_rf.h/b_sd.h (no-op для 'C').
#pragma once
#include <SPI.h>
#include "core.h"

static SPIClass hspi(HSPI);   // SD: SCK14 MOSI13 MISO17
static char busOwner = 0;     // 0 = свободно ('C' = VSPI/CC1101, 'S' = HSPI/SD)

static bool busTake(char who) {
  if (busOwner && busOwner != who) return false;
  if (busOwner == who) return true;
  if (who == 'S') {
    hspi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);   // HSPI: SD (hardware CS=15)
  }
  // 'C' = VSPI: инициализируется в setup() через SPI.begin (TFT уже использует)
  busOwner = who;
  return true;
}
static void busGive(char who) { if (busOwner == who) busOwner = 0; }

// Инициализация: VSPI (TFT+CC1101) в setup() через SPI.begin; здесь только HSPI/SD.
static void busInit() {
  // HSPI (SD): отдельная шина, свой MISO (17), hardware CS=15
  hspi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  pinMode(CC1101_CSN, OUTPUT); digitalWrite(CC1101_CSN, HIGH);
  pinMode(SD_CS, OUTPUT);      digitalWrite(SD_CS, HIGH);
}