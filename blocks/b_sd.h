// Блок SD: HSPI (SPI1: SCK14 MOSI13 MISO17, CS=SD_CS 15). Отдельная шина,
// MISO не делится с CC1101 (VSPI). Арбитр 'S' оставлен для совместимости вызовов.
// Каталоги данных создаются при mount: /handshakes /rf/captures /logs.
#pragma once
#include <SD.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"

static bool sdOk = false;
static char sdVerdict[8] = "--";

static bool sdReady() { return sdOk; }

static void sdMkdirs() {
  if (!SD.exists("/handshakes")) SD.mkdir("/handshakes");
  if (!SD.exists("/wifi")) SD.mkdir("/wifi");
  if (!SD.exists("/wifi/captures")) SD.mkdir("/wifi/captures");
  if (!SD.exists("/rf")) SD.mkdir("/rf");
  if (!SD.exists("/rf/captures")) SD.mkdir("/rf/captures");
  if (!SD.exists("/logs")) SD.mkdir("/logs");
}

// Монтирование всегда через арбитр: шина взята, владелец 'S'.
// 1 МГц — как в MARADER.ino (эталон). 4/10 МГц маргинальны на длинных проводах.
static bool sdMount() {
  if (!busTake('S')) return false;
  return SD.begin(SD_CS, hspi, 1000000);
}
static void sdUnmount() { SD.end(); busGive('S'); }

static void sdInit() {
  sdOk = sdMount();
  if (sdOk) { sdMkdirs(); sdUnmount(); }
  else busGive('S');
  snprintf(sdVerdict, sizeof sdVerdict, sdOk ? "OK" : "FAIL");
  logf("[sd] init ok=%d", sdOk);
}

static void sdSelftest() {
  gfxHeader("TEST SD");
  bool ok = sdMount();
  gfxRow(ok, "1 mount HSPI %s", ok ? "PASS" : "FAIL");
  if (!ok) { sdOk = false; busGive('S'); snprintf(sdVerdict, sizeof sdVerdict, "FAIL"); return; }
  sdOk = true;
  gfxRow(true, "2 type=%d mb=%lu", (int)SD.cardType(), (unsigned long)(SD.cardSize() / 2048));
  sdMkdirs();
  const char* fn = "/logs/oni_test.txt";
  bool rw = false;
  SD.remove(fn);
  File f = SD.open(fn, FILE_WRITE);
  if (f) { f.print("ONI-PING"); f.close(); }
  f = SD.open(fn, FILE_READ);
  if (f) {
    char b[16] = {0};
    f.readBytes(b, 9);
    f.close();
    rw = (strcmp(b, "ONI-PING") == 0);
    SD.remove(fn);
  }
  gfxRow(rw, "3 file write/read %s", rw ? "PASS" : "FAIL");
  sdUnmount();
  snprintf(sdVerdict, sizeof sdVerdict, (ok && rw) ? "OK" : "FAIL");
}

// Сессия для функций-пользователей (handshake/RF): взять/отдать вокруг файлов
static bool sdBeginWork() { return sdOk && sdMount(); }
static void sdEndWork()   { sdUnmount(); }
