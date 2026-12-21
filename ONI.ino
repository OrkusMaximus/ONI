/*
 * ONI — ядро (kernel). Проект атаки на ESP32-WROOM32 (наследник MARADER).
 * Архитектура: ядро-скелет + автономные блоки blocks/b_*.h.
 *  - каждый блок: состояние, init, selftest, вердикт;
 *  - радио и SPI-шина — только через явные точки ядра (b_bus: арбитр HSPI);
 *  - UI-строки — через T(en,ru) (фундамент RU).
 *
 * Пины (канон ForONI.txt = MARADER.ino, фактический монтаж 21.12.2026):
 *   VSPI TFT: SCLK18 MOSI23 CS22 DC26 RST16 (MISO19 общий с CC1101, TFT write-only)
 *   VSPI CC1101: SCK18 MISO19 MOSI23 CSN5 GDO0-4 GDO2-35
 *   HSPI SD: SCK14 MOSI13 MISO17 CS15
 *   EC11:     S1=25 S2=33 KEY=32 (фактический монтаж)
 *
 * v0.5.0: двухуровневое меню WIFI/BLE/RF/SETTINGS; SCAN-список AP на экране,
 * deauth-спам по ротору (AP стартует на канале цели), DEAUTH TARGET (выбор
 * цели энкодером), evil portal (AP+DNS+web), EAPOL-сниффер -> SD
 * (/handshakes/<SSID>_<bssid>.pcap), RF record/play/sweep, FILE BROWSER.
 * Канон сборки: --fqbn esp32:esp32:esp32:PartitionScheme=huge_app
 * Ошибка локализированна и находится в работе, переделана распиновка модуля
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
#include "blocks/b_web.h"

#define FWVER "ONI kernel v0.12.1"
#define ONI_DIAG 0   // 1 = серийный дамп пинов/heap каждую секунду (отладка)

enum Screen { SCR_MENU_MAIN, SCR_MENU_SUB, SCR_RUN };
static Screen scr = SCR_MENU_MAIN;
// Отдельная точка возврата из SCR_RUN: самотест запускается с ГЛАВНОГО экрана,
// клик после него обязан вернуть на главный, а не в подменю раздела.
static Screen runRet = SCR_MENU_MAIN;

struct MenuItem {
  const char* label;
  void (*fn)();
  const uint8_t* icon;
};

// Разделы верхнего уровня
static MenuItem M_WIFI[] = {
  { "SCAN",         wfScanView,        IC_WIFI },
  { "PKT MONITOR",  wfPacketMonitor,   IC_PKT },
  { "CHAN ANALYZER",wfChanAnalyzer,    IC_BARS },
  { "PROBE SNIFF",  wfProbeSniff,      IC_RADAR },
  { "KARMA AP",     wfKarma,           IC_PORTAL },
  { "DEAUTH SNIFF", wfDeauthSniff,     IC_SHIELD },
  { "RAW CAP->SD",  wfRawCapture,      IC_FILE },
  { "DEAUTH SPAM",  wfDeauthSpam,      IC_BOMB },
  { "DEAUTH TARGET",wfDeauthTarget,    IC_TARGET },
  { "DEAUTH STA",   wfDeauthTargetSta, IC_TARGETSTA },
  { "PMKID SNIFF",  wfPmkidSniff,      IC_KEY },
  { "PMKID VIEW",   wfPmkidView,       IC_FILE },
  { "BEACON RANDOM",wfBeaconSpamRandom,IC_BROADCAST },
  { "BEACON LIST",  wfBeaconSpamList,  IC_LIST },
  { "AP CLONE",     wfApClone,         IC_CLONE },
  { "EVIL PORTAL",  wfEvilPortal,      IC_PORTAL },
  { "SNIFF HS->SD", wfHandshakeSniff,  IC_HS },
  { "WIFI TEST",    wfSelftest,        IC_CHECK },
};
static MenuItem M_BLE[] = {
#if USE_BLE
  { "BLE ANALYZER", bleAnalyzer,   IC_BLE },
  { "BLE FINDMY",   bleFindMySniff, IC_APPLE },
#else
  { "COMING SOON",  stAbout, IC_BLE }, // BLE вне скоупа (решение: пропустить)
#endif
};
static MenuItem M_RF[] = {
  { "RECORD",       rfRecord,  IC_RECORD },
  { "PLAYBACK",     rfPlayback, IC_PLAY },
  { "SWEEP CH0-8",  rfSweep,   IC_SWEEP },
  { "CC1101 TEST",  ccSelftest, IC_CHIP },
};
static MenuItem M_SET[] = {
  { "WEB MODE",     webMode,        IC_FILE },
  { "SYSTEM INFO",  stSystemInfo, IC_INFO },
  { "FILE BROWSER", stFileBrowser, IC_FOLDER },
  { "SELFTEST ALL", nullptr,      IC_CHECK }, // спец: runAll
  { "ABOUT",        stAbout,      IC_ABOUT },
};

struct Section { const char* name; MenuItem* items; int n; int sel; const uint8_t* icon; };
static Section SECS[] = {
  { "WIFI",     M_WIFI, sizeof(M_WIFI)/sizeof(MenuItem), 0, IC_WIFI },
  { "BLE",      M_BLE,  sizeof(M_BLE)/sizeof(MenuItem),  0, IC_BLE },
  { "RF",       M_RF,   sizeof(M_RF)/sizeof(MenuItem),   0, IC_RF },
  { "SETTINGS", M_SET,  sizeof(M_SET)/sizeof(MenuItem),  0, IC_GEAR },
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

// Карточка функции: ОДНА крупная иконка (16x16 x3 = 48 px) + подпись font2.
// 160x80: иконка по центру сверху, подпись под ней, полоса счётчика (i/n) и
// подсказка — в нижней полосе. Перерисовка только при смене выбора.
static void drawCard(const char* title, const uint8_t* const* icons,
                     const char* const* labels, int n, int selIdx,
                     const char* hint) {
  // Геометрия впритык под 160x80: title font1 0..8, иконка 8..56,
  // подпись font2 56..72, подсказка font1 72..80.
  gfxClearScreen();
  tft.setTextFont(1);
  tft.setTextColor(TFT_CYAN);
  tft.setCursor(0, 0);
  tft.print(title);
  int scale = 3, iw = 16 * scale;
  gfxIcon(icons[selIdx], (160 - iw) / 2, 8, scale, TFT_CYAN);
  const char* lb = labels[selIdx];
  tft.setTextFont(2);
  tft.setTextColor(TFT_YELLOW);
  int w = tft.textWidth(lb);
  tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 56);
  tft.print(lb);
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, 72);
  tft.printf("%d/%d  %s", selIdx + 1, n, hint);
}

static void drawMain() {
  static const uint8_t* icons[SEC_N];
  static const char* ls[SEC_N];
  for (int i = 0; i < SEC_N; i++) { icons[i] = SECS[i].icon; ls[i] = SECS[i].name; }
  // Подсказка называет КАЖДЫЙ жест: клик=открыть раздел, long=полный самотест.
  drawCard(FWVER, icons, ls, SEC_N, sec, "click=open  long=test");
}

static void drawSub() {
  Section& s = SECS[sec];
  static const uint8_t* icons[24];
  static const char* ls[24]; // запас: разделы не длиннее 16 пунктов
  int n = s.n;
  for (int i = 0; i < n; i++) { icons[i] = s.items[i].icon; ls[i] = s.items[i].label; }
  drawCard(s.name, icons, ls, n, s.sel, "click=run  long=back");
}

static void enterSection() { scr = SCR_MENU_SUB; drawSub(); }

static void activateSub() {
  Section& s = SECS[sec];
  MenuItem& it = s.items[s.sel];
  logf("[menu] %s/%s", s.name, it.label);
  if (!it.fn) { // спецпункт SELFTEST ALL
    runAll();
    scr = SCR_RUN; runRet = SCR_MENU_SUB;
    tft.setTextFont(1); tft.setTextColor(TFT_SILVER);
    tft.setCursor(0, gfxY + 2);
    tft.print("click=back");
    return;
  }
  it.fn();
  scr = SCR_RUN; runRet = SCR_MENU_SUB;
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, gfxY + 2);
  tft.print("click=back");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  logf("BOOTMARK %s", FWVER);

  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS); // VSPI: TFT + CC1101 (CS=22 TFT, CSN=5 CC1101)
  gfxInit();
  enc.init();
  busInit();

  sdInit();
#if USE_CC1101
  ccInit();   // до wfInit/bleInit — как в MARADER.ino (эталон)
#endif
  wfInit();
#if USE_BLE
  bleInit();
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
    else if (ev == 2) { runAll(); scr = SCR_RUN; runRet = SCR_MENU_MAIN; }
  } else if (scr == SCR_MENU_SUB) {
    Section& s = SECS[sec];
    if (d) { s.sel = ((s.sel + d) % s.n + s.n) % s.n; drawSub(); }
    if (ev == 1) activateSub();
    else if (ev == 2) { drawMain(); scr = SCR_MENU_MAIN; }
  } else { // SCR_RUN: клик/long = возврат туда, откуда запустили
    if (ev == 1 || ev == 2) {
      if (runRet == SCR_MENU_MAIN) drawMain(), scr = SCR_MENU_MAIN;
      else drawSub(), scr = SCR_MENU_SUB;
    }
  }
  delay(2);
}
