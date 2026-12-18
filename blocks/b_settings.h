// Блок SETTINGS: статус системы + NVS (Preferences).
#pragma once
#include <Preferences.h>
#include "core.h"
#include "b_gfx.h"
#include "b_sd.h"

static Preferences s_prefs;

#define WEB_PASS_LEN 64
static char s_webPass[WEB_PASS_LEN] = "oni12345"; // default password

static void stInit() {
  s_prefs.begin("oni", false);
  s_prefs.getString("webpass", s_webPass, WEB_PASS_LEN);
  if (strlen(s_webPass) == 0) {
    strcpy(s_webPass, "oni12345");
    s_prefs.putString("webpass", s_webPass);
  }
  s_prefs.end();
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
    d = SD.open("/handshakes/pmkid.22000");
    if (d) { int c; while ((c = d.read()) >= 0) if (c == '\n') n++; d.close(); }
    gfxRow(true, "pmkid lines=%d", n);
    n = 0;
    d = SD.open("/rf/captures");
    if (d) { File f; while ((f = d.openNextFile())) { n++; f.close(); } d.close(); }
    gfxRow(true, "rf captures=%d", n);
    sdEndWork();
  }
  gfxNote("pins: HSPI S14 M13; MISO CC12 SD27");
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

// Файловый браузер SD: обход каталогов, размеры, предпросмотр текстовых.
// Каталог: список (5 строк), клик=в каталог/файл, long=вверх/выход.
// Файл: первые строки, клик/long=назад.
#define FB_MAX 24
static char s_fbName[FB_MAX][17];
static bool s_fbDir[FB_MAX];
static uint32_t s_fbSize[FB_MAX];

static int fbReadDir(const char* path) {
  int n = 0;
  File d = SD.open(path);
  if (!d) return 0;
  File f;
  while ((f = d.openNextFile())) {
    if (n < FB_MAX) {
      const char* nm = f.name();
      const char* base = strrchr(nm, '/');
      snprintf(s_fbName[n], 17, "%s", base ? base + 1 : nm);
      s_fbDir[n] = f.isDirectory();
      s_fbSize[n] = f.isDirectory() ? 0 : f.size();
      n++;
    }
    f.close();
  }
  d.close();
  for (int i = 0; i < n - 1; i++) // сортировка выбором: каталоги, затем по имени
    for (int j = i + 1; j < n; j++) {
      bool sw = (s_fbDir[j] && !s_fbDir[i]) ||
                (s_fbDir[j] == s_fbDir[i] && strcmp(s_fbName[j], s_fbName[i]) < 0);
      if (sw) {
        char tn[17]; bool td = s_fbDir[i]; uint32_t ts = s_fbSize[i];
        strcpy(tn, s_fbName[i]); strcpy(s_fbName[i], s_fbName[j]); strcpy(s_fbName[j], tn);
        s_fbDir[i] = s_fbDir[j]; s_fbDir[j] = td;
        s_fbSize[i] = s_fbSize[j]; s_fbSize[j] = ts;
      }
    }
  return n;
}

static void fbShowFile(const char* path) {
  gfxHeader("FILE");
  File f = SD.open(path, FILE_READ);
  if (!f) { gfxNote("open FAIL"); return; }
  gfxNote(path);
  // readStringUntil на двоичном/большом файле собирал String до '\n' или EOF
  // → пик heap и риск OOM. Побайтовый reading с фиксированным буфером.
  int y = 0;
  char ln[28]; int li = 0; int ch;
  while (y < 5 && (ch = f.read()) >= 0) {
    if (ch == '\n' || li == 26) {
      ln[li] = 0;
      gfxRowAt(gfxY + y * 10, TFT_WHITE, "%s", ln);
      y++; li = 0;
    } else if (ch >= 0x20 && ch < 0x7F) ln[li++] = (char)ch;
  }
  if (li && y < 5) { ln[li] = 0; gfxRowAt(gfxY + y * 10, TFT_WHITE, "%s", ln); }
  f.close();
  while (enc.poll() == 0) delay(20); // клик/long = выход
}

static void stFileBrowser() {
  char path[64] = "/";
  if (!sdBeginWork()) { gfxHeader("SD FILES"); gfxNote("SD mount FAIL"); return; }
  for (;;) {
    int n = fbReadDir(path);
    int sel = 0;
    int act = 0; // 0 = нет, 1 = открыть sel, 2 = вверх
    int drawn = -1;
    while (!act) {
      if (drawn != sel) {        // полный экран только при смене каталога/выбора
        gfxClearScreen();
        tft.setTextFont(1);
        tft.setTextColor(TFT_CYAN);
        tft.setCursor(0, 0);
        char hd[40];
        snprintf(hd, sizeof hd, "%s  %d/%d", path, n > 0 ? sel + 1 : 0, n);
        tft.print(hd);
        gfxIcon(IC_FOLDER, (160 - 32) / 2, 10, 2, TFT_CYAN);
        if (n == 0) {
          tft.setTextColor(TFT_SILVER);
          tft.setCursor(0, 44);
          tft.print("(empty)");
        } else {
          tft.setTextFont(2);
          tft.setTextColor(TFT_YELLOW);
          char nm[21]; snprintf(nm, sizeof nm, "%s", s_fbName[sel]); // 20 симв.
          int w = tft.textWidth(nm);
          tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 44);
          tft.print(nm);
          tft.setTextFont(1);
          tft.setTextColor(TFT_WHITE);
          char d[24];
          if (s_fbDir[sel]) snprintf(d, sizeof d, "dir");
          else snprintf(d, sizeof d, "%lu bytes", (unsigned long)s_fbSize[sel]);
          w = tft.textWidth(d);
          tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 62);
          tft.print(d);
        }
        tft.setTextFont(1);
        tft.setTextColor(TFT_SILVER);
        tft.setCursor(0, 72);
        tft.print("click=open  long=up");
        drawn = sel;
      }
      int d = enc.ticks();
      int ev = enc.poll();
      if (n > 0 && d) sel = ((sel + d) % n + n) % n;
      if (ev == 2) act = 2;
      else if (ev == 1 && n > 0) act = 1;
      else if (ev == 1) act = 2; // клик по пустому каталогу = вверх
      delay(20);
    }
    if (act == 1) {
      char np[80];
      if (strcmp(path, "/") == 0) snprintf(np, sizeof np, "/%s", s_fbName[sel]);
      else snprintf(np, sizeof np, "%s/%s", path, s_fbName[sel]);
      if (s_fbDir[sel]) { snprintf(path, sizeof path, "%s", np); continue; }
      fbShowFile(np);
      continue;
    }
    // act == 2: вверх по пути; на корне = выход
    char* sl = strrchr(path, '/');
    if (!sl || sl == path) { sdEndWork(); return; }
    *sl = 0;
  }
}
