// Блок CC1101: шина VSPI (SCK18 MOSI23 MISO19 — общая с TFT, TFT write-only),
// CSN=5, GDO0=4, GDO2=35. VSPI уже инициализирован в setup() через SPI.begin.
// ВАЖНО: НЕ вызываем ELECHOUSE_cc1101.Init() — он делает SPI.begin заново и ломает шину!
// Вместо этого: ручной SRES + прямое чтение регистров. Для RF-операций (b_rf.h)
// библиотека используется, но чип инициализируется вручную здесь.
//
// Регистры: PARTNUM 0x30 (норма 0x00), VERSION 0x31 (0x04/0x14/0x03)
// MARCSTATE 0x35, RSSI 0x34, RXBYTES 0x3B
// Strobe: SRES 0x30, SRX 0x34, STX 0x35, SIDLE 0x36, SPWD 0x39
#pragma once
#include <SmartRC_CC1101.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"

static bool ccOk = false;
static uint8_t ccVer = 0;
static char ccVerdict[8] = "--";

static bool ccReady() { return ccOk; }

static void ccInit() {
  if (!busTake('C')) return;

  // Настройка пинов через библиотеку (setSpiPin НЕ вызывает SPI.begin — безопасно).
  // Init() НЕ вызываем: он делает bus->begin() заново и ломает VSPI (уже настроен для TFT).
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
  pinMode(CC1101_GDO0, INPUT);
  ELECHOUSE_cc1101.setGDO0(CC1101_GDO0);

  // Ручной SRES через библиотечный SpiStrobe (не трогает SPI.begin).
  digitalWrite(CC1101_CSN, HIGH);
  delayMicroseconds(10);
  ELECHOUSE_cc1101.SpiStrobe(0x30);   // SRES
  delay(10);

  // Читаем PARTNUM и VERSION через библиотеку (SpiReadStatus = burst, безопасно).
  uint8_t pn = ELECHOUSE_cc1101.SpiReadStatus(0x30);
  uint8_t v1 = ELECHOUSE_cc1101.SpiReadStatus(0x31);
  uint8_t v2 = ELECHOUSE_cc1101.SpiReadStatus(0x31);
  ccVer = v2;
  ccOk  = (v1 == v2) && (v1 == 0x04 || v1 == 0x14 || v1 == 0x03);

  logf("[cc1101] PN=0x%02X V1=0x%02X V2=0x%02X %s ok=%d",
       pn, v1, v2, (v1 == v2) ? "stable" : "UNSTABLE(contact)", ccOk);
  snprintf(ccVerdict, sizeof ccVerdict, "%s", ccOk ? "OK" : "FAIL");
  busGive('C');
}

static void ccSelftest() {
  gfxHeader("TEST CC1101");
  if (!busTake('C')) { gfxRow(false, "0 bus busy"); return; }

  // PROBE: уровни в покое
  digitalWrite(CC1101_CSN, HIGH);
  delayMicroseconds(10);
  int misoHi = digitalRead(CC1101_MISO);
  int gdo0Hi = digitalRead(CC1101_GDO0), gdo2Hi = digitalRead(CC1101_GDO2);
  digitalWrite(CC1101_CSN, LOW);
  delayMicroseconds(10);
  int misoLo = digitalRead(CC1101_MISO);
  digitalWrite(CC1101_CSN, HIGH);

  gfxRow(misoLo == 0, "0 MISO%d idle=%d CSlo=%d GDO=%d/%d",
         CC1101_MISO, misoHi, misoLo, gdo0Hi, gdo2Hi);
  gfxRow(ccOk, "1 version 0x%02X %s", ccVer, ccOk ? "PASS" : "FAIL");
  if (ccVer == 0x00) gfxNote("  0x00 on VERSION: no power/wire");
  if (ccVer == 0xFF) gfxNote("  0xFF: MISO stuck");
  gfxNote("  PARTNUM=0x00 is NORMAL");
  if (!ccOk) { snprintf(ccVerdict, sizeof ccVerdict, "FAIL"); busGive('C'); return; }

  // TX test: STX strobe, читаем MARCSTATE
  ELECHOUSE_cc1101.SpiStrobe(0x35);  // STX
  delay(1);
  uint8_t stTx = ELECHOUSE_cc1101.SpiReadStatus(0x35);
  gfxRow((stTx & 0x1F) == 0x13 || (stTx & 0x1F) == 0x16,
         "2 TX MARCSTATE=0x%02X", stTx);

  // RX test: SRX strobe
  ELECHOUSE_cc1101.SpiStrobe(0x34);  // SRX
  uint8_t stRx = ELECHOUSE_cc1101.SpiReadStatus(0x35);
  gfxRow((stRx & 0x1F) == 0x0D, "4 RX MARCSTATE=0x%02X", stRx);

  // SIDLE
  ELECHOUSE_cc1101.SpiStrobe(0x36);
  snprintf(ccVerdict, sizeof ccVerdict, "OK");
  busGive('C');
}