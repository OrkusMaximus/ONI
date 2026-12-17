/*
 * ONI — ядро (kernel). Проект атаки на ESP32-WROOM32 (наследник MARADER).
 * Архитектура: ядро-скелет + автономные блоки blocks/b_*.h.
 *  - каждый блок: состояние, init, selftest, вердикт;
 *  - радио и SPI-шина — только через явные точки ядра (b_bus: арбитр HSPI);
 *  - UI-строки — через T(en,ru) (фундамент RU).
 *
 * Пины (канон F NUserSetup.h.txt от 20:54 17.12; MISO разделён по модулям):
 *   VSPI TFT: SCLK18 MOSI23 CS5 DC17 RST16 (MISO не паять)
 *   HSPI:     SCK14 MOSI13; MISO: CC1101=12, SD=27 (арбитр b_bus.h
 *             перенастраивает хост под владельца); CC1101 CSN21 GDO0-4 GDO2-35
 *   EC11:     S1=25 S2=33 KEY=32 (фактический монтаж)
 *
 * v0.5.0: двухуровневое меню WIFI/BLE/RF/SETTINGS; SCAN-список AP на экране,
 * deauth-спам по ротору (AP стартует на канале цели), DEAUTH TARGET (выбор
 * цели энкодером), evil portal (AP+DNS+web), EAPOL-сниффер -> SD
 * (/handshakes/<SSID>_<bssid>.pcap), RF record/play/sweep, FILE BROWSER.
 * Канон сборки: --fqbn esp32:esp32:esp32:PartitionScheme=huge_app
 */
#include <Arduino.h>
#include <SPI.h>
#include "blocks/core.h"
#include "blocks/b_gfx.h"
#include "blocks/b_encoder.h"
#include "blocks/b_bus.h"
#include "blocks/b_sd.h"
#include "blocks/b_wifi.h"
#define USE_NRF24 0
#define USE_CC1101 1
#define USE_BLE 1
#if USE_CC1101
#include "blocks/b_cc1101.h"
#include "blocks/b_rf.h"
#endif
#if USE_BLE
#include "blocks/b_ble.h"
#endif
#include "blocks/b_settings.h"

#define FWVER "ONI kernel v0.9.2"
#define ONI_DIAG 0   // 1 = серийный дамп пинов/heap каждую секунду (отладка)

enum Screen { SCR_MENU_MAIN, SCR_MENU_SUB, SCR_RUN };
static Screen scr = SCR_MENU_MAIN;

struct MenuItem {
  const char* label;
  void (*fn)();
};

// Разделы верхнего уровня
static MenuItem M_WIFI[] = {
  { "SCAN",         wfScanView },
  { "PKT MONITOR",  wfPacketMonitor },
  { "CHAN ANALYZER",wfChanAnalyzer },
  { "PROBE SNIFF",  wfProbeSniff },
  { "DEAUTH SNIFF", wfDeauthSniff },
  { "RAW CAP->SD",  wfRawCapture },
  { "DEAUTH SPAM",  wfDeauthSpam },
  { "DEAUTH TARGET",wfDeauthTarget },
  { "DEAUTH STA",   wfDeauthTargetSta },
  { "PMKID SNIFF",  wfPmkidSniff },
  { "BEACON RANDOM",wfBeaconSpamRandom },
  { "BEACON LIST",  wfBeaconSpamList },
  { "AP CLONE",     wfApClone },
  { "EVIL PORTAL",  wfEvilPortal },
  { "SNIFF HS->SD", wfHandshakeSniff },
  { "WIFI TEST",    wfSelftest },
};
static MenuItem M_BLE[] = {
#if USE_BLE
  { "BLE ANALYZER", bleAnalyzer },
  { "BLE FINDMY",   bleFindMySniff },
#else
  { "COMING SOON",  stAbout }, // BLE вне скоупа (решение: пропустить)
#endif
};
static MenuItem M_RF[] = {
  { "RECORD",       rfRecord },
  { "PLAYBACK",     rfPlayback },
  { "SWEEP CH0-8",  rfSweep },
  { "CC1101 TEST",  ccSelftest },
};
static MenuItem M_SET[] = {
  { "SYSTEM INFO",  stSystemInfo },
  { "FILE BROWSER", stFileBrowser },
  { "SELFTEST ALL", nullptr }, // спец: runAll
  { "ABOUT",        stAbout },
};

struct Section { const char* name; MenuItem* items; int n; int sel; };
static Section SECS[] = {
  { "WIFI",     M_WIFI, sizeof(M_WIFI)/sizeof(MenuItem), 0 },
  { "BLE",      M_BLE,  sizeof(M_BLE)/sizeof(MenuItem),  0 },
  { "RF",       M_RF,   sizeof(M_RF)/sizeof(MenuItem),   0 },
  { "SETTINGS", M_SET,  sizeof(M_SET)/sizeof(MenuItem),  0 },
};
#define SEC_N ((int)(sizeof(SECS)/sizeof(SECS[0])))
static int sec = 0;

static void runAll() {
#if USE_CC1101
  ccSelftest();
#endif
  sdSelftest();
  wfSelftest();
  tft.setTextFont(1);
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(0, gfxY + 2);
  char sum[64]; sum[0] = 0;
#if USE_CC1101
  strncat(sum, "CC ", 63); strncat(sum, ccVerdict, 63); strncat(sum, " ", 63);
#endif
  strncat(sum, "SD ", 63); strncat(sum, sdVerdict, 63);
  strncat(sum, " WF ", 63); strncat(sum, wfVerdict, 63);
  tft.printf("ALL: %s", sum);
  logf("[poly] %s", sum);
}

// Карусель: список labels, курсор sel, заголовок, окна 4 пункта (FONT2 16px, 80px)
static void drawList(const char* title, const char* const* labels, int n, int selIdx,
                     const char* hint) {
  gfxHeader(title);
  const int VIS = 4;
  int first = 0;
  if (n > VIS) {
    first = selIdx - VIS / 2;
    if (first < 0) first = 0;
    if (first > n - VIS) first = n - VIS;
  }
  int y = gfxY;
  for (int i = first; i < first + VIS && i < n; i++) {
    bool cur = (i == selIdx);
    tft.setTextFont(2);
    tft.setTextColor(cur ? TFT_YELLOW : TFT_WHITE);
    tft.setCursor(0, y);
    tft.printf("%c%-15s", cur ? '>' : ' ', labels[i]);
    y += 15;
  }
  if (first > 0) { tft.setTextColor(TFT_SILVER); tft.setTextFont(1); tft.setCursor(150, 17); tft.print("^"); }
  if (first + VIS < n) { tft.setTextColor(TFT_SILVER); tft.setTextFont(1); tft.setCursor(150, 70); tft.print("v"); }
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, 72);
  tft.print(hint);
  gfxY = y;
}

static const char* const* mainLabels() {
  static const char* ls[SEC_N];
  for (int i = 0; i < SEC_N; i++) ls[i] = SECS[i].name;
  return ls;
}

static void drawMain() {
  drawList(FWVER, mainLabels(), SEC_N, sec,
           T("clk=open turn=sel", "clk=otkrit turn=vybor"));
}

static void drawSub() {
  Section& s = SECS[sec];
  static const char* ls[24]; // запас: разделы не длиннее 16 пунктов
  int n = s.n;
  for (int i = 0; i < n; i++) ls[i] = s.items[i].label;
  char title[24]; snprintf(title, sizeof title, "%s", s.name);
  drawList(title, ls, n, s.sel, T("clk=run turn=sel LONG=back", "clk=run turn=sel LONG=nazad"));
}

static void enterSection() { scr = SCR_MENU_SUB; drawSub(); }

static void activateSub() {
  Section& s = SECS[sec];
  MenuItem& it = s.items[s.sel];
  logf("[menu] %s/%s", s.name, it.label);
  if (!it.fn) { // спецпункт SELFTEST ALL
    runAll();
    scr = SCR_RUN;
    tft.setTextFont(1); tft.setTextColor(TFT_SILVER);
    tft.setCursor(0, gfxY + 2);
    tft.print("click=back");
    return;
  }
  it.fn();
  scr = SCR_RUN;
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, gfxY + 2);
  tft.print("click=back");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  logf("BOOTMARK %s", FWVER);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI); // VSPI только для TFT (MISO нет)
  gfxInit();
  enc.init();
  busInit();

  wfInit();
  sdInit();
#if USE_BLE
  bleInit();
#endif
#if USE_CC1101
  ccInit();
#endif
  stInit();

  drawMain();
}

// Диагностика пинов: только под ONI_DIAG=1 (в проде спамит serial каждую секунду)
#if ONI_DIAG
static void loopDiag() {
  static uint32_t at = 0;
  if (millis() - at < 1000) return;
  at = millis();
  logf("[pins] CLK=%d DT=%d SW=%d heap=%u", digitalRead(ENC_CLK), digitalRead(ENC_DT),
       digitalRead(ENC_SW), ESP.getFreeHeap());
}
#endif

void loop() {
#if ONI_DIAG
  loopDiag();
#endif
  int d = enc.ticks();
  int ev = enc.poll();

  if (scr == SCR_MENU_MAIN) {
    if (d) { sec = ((sec + d) % SEC_N + SEC_N) % SEC_N; drawMain(); }
    if (ev == 1) enterSection();
    else if (ev == 2) { runAll(); scr = SCR_RUN; }
  } else if (scr == SCR_MENU_SUB) {
    Section& s = SECS[sec];
    if (d) { s.sel = ((s.sel + d) % s.n + s.n) % s.n; drawSub(); }
    if (ev == 1) activateSub();
    else if (ev == 2) { drawMain(); scr = SCR_MENU_MAIN; }
  } else { // SCR_RUN: клик/long = возврат в раздел
    if (ev == 1 || ev == 2) drawSub(), scr = SCR_MENU_SUB;
  }
  delay(2);
}
