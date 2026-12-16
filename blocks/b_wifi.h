// Блок WIFI (встроенное радио ESP32 — общее с BT; BLE из Wi-Fi пути НЕ трогать).
// Канон скана: sync, hidden, 300 мс/канал (120 -> таймаут scanComplete по core
// 2.0.17), scanDelete перед стартом. Инъекция/снифф — атакующие блоки (этап 2+),
// смена режимов радио — только через ядро.
#pragma once
#include <WiFi.h>
#include "core.h"
#include "b_gfx.h"

static bool wfOk = false;
static int wfN = -1;
static char wfVerdict[8] = "--";

static bool wfReady() { return wfOk; }

static void wfInit() {
  WiFi.mode(WIFI_STA);
  wfOk = true;
  snprintf(wfVerdict, sizeof wfVerdict, "OK");
}

static void wfSelftest() {
  gfxHeader("TEST WIFI");
  WiFi.scanDelete();
  uint32_t t0 = millis();
  int n = WiFi.scanNetworks(false, true, false, 300); // sync, hidden, 300ms/chan
  uint32_t ms = millis() - t0;
  wfN = n;
  gfxRow(n >= 0, "1 scan n=%d %lums", n, ms);
  for (int i = 0; i < n && i < 4; i++)
    logf("  ap %2d '%s' ch=%d rssi=%d", i, WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i));
  WiFi.scanDelete();
  gfxNote("  list in serial");
  wfOk = (n >= 0 && ms < 20000);
  snprintf(wfVerdict, sizeof wfVerdict, wfOk ? "OK" : "FAIL");
}
