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

static bool sdBeginWork() { return sdOk && sdMount(); }
static void sdEndWork()   { sdUnmount(); }

// Recursive wipe: remove every file and dir, then restore the tree.
static void sdWipeRecurse(const char* path, int* nf, int* nd) {
  File d = SD.open(path);
  if (!d) return;
  char names[32][48];
  bool isdir[32];
  int n = 0;
  File f;
  while ((f = d.openNextFile()) && n < 32) {
    bool dir = f.isDirectory();
    snprintf(names[n], 48, "%s", f.name());
    isdir[n] = dir;
    n++;
    f.close();
  }
  d.close();
  for (int i = 0; i < n; i++) {
    if (isdir[i]) {
      sdWipeRecurse(names[i], nf, nd);
      (*nd)++;
      SD.remove(names[i]);
    } else {
      SD.remove(names[i]);
      (*nf)++;
    }
  }
}

// Serial boot command "wipe": headless wipe without the encoder.
static void sdWipeBoot() {
  if (!sdOk) { logf("[wipe] sd FAIL"); return; }
  if (!sdBeginWork()) { logf("[wipe] mount FAIL"); return; }
  int nf = 0, nd = 0;
  sdWipeRecurse("/", &nf, &nd);
  sdMkdirs();
  sdEndWork();
  logf("[wipe] done files=%d dirs=%d", nf, nd);
}

// Serial boot command "sdinfo": mount diagnostics (card type/size).
static void sdInfoBoot() {
  if (!busTake('S')) { logf("[sdinfo] bus busy"); return; }
  for (uint32_t hz = 1000000; hz >= 100000; hz /= 4) {
    bool ok = SD.begin(SD_CS, hspi, hz);
    logf("[sdinfo] begin@%lu=%d type=%d size=%luKB",
         (unsigned long)hz, ok, (int)SD.cardType(),
         (unsigned long)(SD.cardSize() / 512));
    if (ok) break;
    SD.end();
  }
  SD.end();
  busGive('S');
}

// Serial boot command "sdpin": raw SPI probe (80 clocks + CMD0) and MISO levels.
static void sdPinsBoot() {
  if (!busTake('S')) { logf("[sdpin] bus busy"); return; }
  SPISettings set(400000, MSBFIRST, SPI_MODE0);
  digitalWrite(SD_CS, HIGH);
  int misoHi = digitalRead(SD_MISO);
  hspi.beginTransaction(set);
  for (int i = 0; i < 10; i++) hspi.transfer(0xFF); // 80 idle clocks
  digitalWrite(SD_CS, LOW);
  hspi.transfer(0x40); // CMD0
  hspi.transfer(0); hspi.transfer(0); hspi.transfer(0); hspi.transfer(0x95);
  uint8_t r0 = hspi.transfer(0xFF);
  hspi.endTransaction();
  digitalWrite(SD_CS, HIGH);
  int misoLo = digitalRead(SD_MISO);
  logf("[sdpin] CS=%d MISO hi=%d lo=%d CMD0=0x%02X (0x01=card alive)",
       SD_CS, misoHi, misoLo, r0);
  busGive('S');
}

static void sdWipeView() {
  gfxHeader("SD WIPE");
  if (!sdOk) { gfxRowAt(24, MAEL_RED, "SD FAIL"); gfxHint("click=back"); return; }
  if (!sdBeginWork()) { gfxRowAt(24, MAEL_RED, "mount FAIL"); gfxHint("click=back"); return; }
  int nf = 0, nd = 0;
  sdWipeRecurse("/", &nf, &nd);
  sdMkdirs();
  sdEndWork();
  gfxRowAt(24, MAEL_INDIGO2, "removed: %d files", nf);
  gfxRowAt(34, MAEL_INDIGO2, "removed: %d dirs", nd);
  gfxRowAt(44, MAEL_INDIGO, "tree restored");
  gfxHint("click=back");
  logf("[sd] wipe files=%d dirs=%d", nf, nd);
}
