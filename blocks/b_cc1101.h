// Блок CC1101: шина VSPI (SCK18 MOSI23 MISO19 — общая с TFT, TFT write-only),
// CSN=5, GDO0=4, GDO2=35 (опционально). VSPI инициализируется в setup() через
// SPI.begin (TFT уже использует). Арбитр 'C' — no-op (шина не делится с SD).
// VERSION (рег 0x30): 0x04/0x14/0x32/0x3C норм; 0x00 = нет связи; 0xFF = MISO залип.
// Питание 3.3 В (не 5 В!).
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
  ELECHOUSE_cc1101.setSpiBus(&SPI);             // VSPI: общий с TFT
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  ccVer = ELECHOUSE_cc1101.SpiReadReg(0x30);
  uint8_t v2 = ELECHOUSE_cc1101.SpiReadReg(0x30);
  logf("[cc1101] VERSION read1=0x%02X read2=0x%02X %s",
       ccVer, v2, (ccVer == v2) ? "stable" : "UNSTABLE (contact)");
  ccVer = v2;
  ccOk = (ccVer != 0x00 && ccVer != 0xFF);
  snprintf(ccVerdict, sizeof ccVerdict, ccOk ? "OK" : "FAIL");
  logf("[cc1101] init version=0x%02X ok=%d", ccVer, ccOk);
  busGive('C');
}

static void ccSelftest() {
  gfxHeader("TEST CC1101");
  if (!busTake('C')) { gfxRow(false, "0 bus busy"); return; }
  // PROBE: уровни в покое (модуль не выбран)
  digitalWrite(CC1101_CSN, HIGH);
  delayMicroseconds(10);
  int misoHi = digitalRead(CC1101_MISO);
  int gdo0Hi = digitalRead(CC1101_GDO0), gdo2Hi = digitalRead(CC1101_GDO2);
  digitalWrite(CC1101_CSN, LOW);
  delayMicroseconds(10);
  int misoLo = digitalRead(CC1101_MISO);
  digitalWrite(CC1101_CSN, HIGH);
  gfxRow(misoHi == 1, "0 MISO%d idle=%d CSlo=%d GDO=%d/%d", CC1101_MISO, misoHi, misoLo, gdo0Hi, gdo2Hi);
  gfxRow(ccOk, "1 version 0x%02X %s", ccVer, ccOk ? "PASS" : "FAIL");
  if (ccVer == 0x00) gfxNote("  0x00: no power/wire (CS5/VCC/MISO19)");
  if (ccVer == 0xFF) gfxNote("  0xFF: MISO stuck");
  if (!ccOk) { snprintf(ccVerdict, sizeof ccVerdict, "FAIL"); busGive('C'); return; }

  ELECHOUSE_cc1101.setModulation(2);           // 2-FSK
  ELECHOUSE_cc1101.setMHZ(433.92);
  ELECHOUSE_cc1101.SetTx();
  uint8_t stTx = ELECHOUSE_cc1101.SpiReadStatus(0x34); // MARCSTATE
  gfxRow((stTx & 0x1F) == 0x03, "2 TX MARCSTATE=0x%02X", stTx);
  uint8_t p[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
  ELECHOUSE_cc1101.SendData(p, 4, 10);
  gfxRow(true, "3 tx send 4B done");
  ELECHOUSE_cc1101.SetRx();
  uint8_t stRx = ELECHOUSE_cc1101.SpiReadStatus(0x34);
  gfxRow((stRx & 0x1F) == 0x0D, "4 RX MARCSTATE=0x%02X", stRx);
  ELECHOUSE_cc1101.SpiStrobe(0x39);            // S idle
  snprintf(ccVerdict, sizeof ccVerdict, "OK");
  busGive('C');
}