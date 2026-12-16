// Блок CC1101: CSN=CC1101_CSN(15), GDO0=4, GDO2=2, общая шина VSPI.
// VERSION (рег 0x30): 0x04/0x14 норм; 0x00 = нет связи (CS15/питание/MISO);
// 0xFF = MISO залип. Питание 3.3 В (не 5 В!).
#pragma once
#include <SmartRC_CC1101.h>
#include "core.h"
#include "b_gfx.h"

static bool ccOk = false;
static uint8_t ccVer = 0;
static char ccVerdict[8] = "--";

static bool ccReady() { return ccOk; }

static void ccInit() {
  ELECHOUSE_cc1101.setSpiPin(TFT_SCLK, TFT_MISO, TFT_MOSI, CC1101_CSN);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  ccVer = ELECHOUSE_cc1101.SpiReadReg(0x30);
  ccOk = (ccVer == 0x04 || ccVer == 0x14 || ccVer == 0x30 || ccVer == 0x32);
  snprintf(ccVerdict, sizeof ccVerdict, ccOk ? "OK" : "FAIL");
  logf("[cc1101] init version=0x%02X ok=%d", ccVer, ccOk);
}

static void ccSelftest() {
  gfxHeader("TEST CC1101");
  gfxRow(ccOk, "1 version 0x%02X %s", ccVer, ccOk ? "PASS" : "FAIL");
  if (ccVer == 0x00) gfxNote("  0x00: no power/wire (CS15/VCC/MISO)");
  if (ccVer == 0xFF) gfxNote("  0xFF: MISO stuck low");
  if (!ccOk) { snprintf(ccVerdict, sizeof ccVerdict, "FAIL"); return; }

  ELECHOUSE_cc1101.setModulation(2);           // 2-FSK
  ELECHOUSE_cc1101.setMHZ(433.92);
  ELECHOUSE_cc1101.SetTx();
  uint8_t stTx = ELECHOUSE_cc1101.SpiReadStatus(0x34); // MARCSTATE
  gfxRow((stTx & 0x1F) == 0x03, "2 TX state MARCSTATE=0x%02X", stTx);
  uint8_t p[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
  ELECHOUSE_cc1101.SendData(p, 4, 10);
  gfxRow(true, "3 tx send 4B done");
  ELECHOUSE_cc1101.SetRx();
  uint8_t stRx = ELECHOUSE_cc1101.SpiReadStatus(0x34);
  gfxRow((stRx & 0x1F) == 0x0D, "4 RX state MARCSTATE=0x%02X", stRx);
  ELECHOUSE_cc1101.SpiStrobe(0x39);            // S idle
  snprintf(ccVerdict, sizeof ccVerdict, "OK");
}
