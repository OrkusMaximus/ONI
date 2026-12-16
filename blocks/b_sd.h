// Блок SD: CS=SD_CS(26), общая шина VSPI. Логирование сканов/сниффа (pcap-этап позже).
#pragma once
#include <SD.h>
#include <SPI.h>
#include "core.h"
#include "b_gfx.h"

static bool sdOk = false;
static char sdVerdict[8] = "--";

static bool sdReady() { return sdOk; }

static void sdInit() {
  sdOk = SD.begin(SD_CS, SPI);
  snprintf(sdVerdict, sizeof sdVerdict, sdOk ? "OK" : "FAIL");
  logf("[sd] init ok=%d", sdOk);
  if (sdOk) SD.end();
}

static void sdSelftest() {
  gfxHeader("TEST SD");
  bool ok = SD.begin(SD_CS, SPI);
  gfxRow(ok, "1 mount %s", ok ? "PASS" : "FAIL");
  if (!ok) { sdOk = false; snprintf(sdVerdict, sizeof sdVerdict, "FAIL"); return; }
  sdOk = true;
  gfxRow(true, "2 type=%d mb=%lu", (int)SD.cardType(), (unsigned long)(SD.cardSize() / 2048));
  const char* fn = "oni_test.txt";
  bool rw = false;
  if (SD.remove(fn)) {}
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
  SD.end();
  snprintf(sdVerdict, sizeof sdVerdict, (ok && rw) ? "OK" : "FAIL");
}
