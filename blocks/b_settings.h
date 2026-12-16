// Блок SETTINGS: статус системы + NVS (Preferences) — заложено, не наполнять.
#pragma once
#include <Preferences.h>
#include "core.h"
#include "b_gfx.h"
#include "b_sd.h"

static Preferences s_prefs;

static void stInit() {
  s_prefs.begin("oni", true); // read-only пока: чтение без записи
}

static void stSystemInfo() {
  gfxHeader("SYSTEM INFO");
  gfxRow(true, "fw  %s", FWVER_SHORT);
  gfxRow(true, "heap %u  flash %uM", ESP.getFreeHeap(), ESP.getFlashChipSize() / 1048576);
  gfxRow(sdOk, "sd %s", sdOk ? "OK" : "FAIL");
  if (sdBeginWork()) {
    uint64_t total = SD.totalBytes(), used = SD.usedBytes();
    gfxRow(true, "sd %llu/%llu MB", used / 1048576, total / 1048576);
    int n = 0;
    File d = SD.open("/handshakes");
    if (d) { File f; while ((f = d.openNextFile())) { n++; f.close(); } d.close(); }
    gfxRow(true, "handshakes=%d", n);
    n = 0;
    d = SD.open("/rf/captures");
    if (d) { File f; while ((f = d.openNextFile())) { n++; f.close(); } d.close(); }
    gfxRow(true, "rf captures=%d", n);
    sdEndWork();
  }
  gfxNote("pins: HSPI 14/13/27 CC21 SD26");
  gfxNote("VSPI 18/23 TFT CS5");
}

static void stAbout() {
  gfxHeader("ABOUT");
  gfxRow(true, "ONI kernel, ESP32-WROOM32");
  gfxRow(true, "blocks: gfx enc wifi sd");
  gfxRow(true, "      cc1101 rf bus");
  gfxNote("menu: turn=sel click=run");
  gfxNote("long=back");
}
