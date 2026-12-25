/*
 * ONI kernel
 */
#include <Arduino.h>
#include <SPI.h>
#include "blocks/core.h"
#include "blocks/b_gfx.h"
#include "blocks/b_encoder.h"
#include "blocks/b_bus.h"
#include "blocks/b_sd.h"
#include "blocks/b_wifi.h"
#define USE_NRF24 1
#define USE_CC1101 1
#define USE_BLE 1
#if USE_NRF24
#include "blocks/b_nrf24.h"
#endif
#if USE_CC1101
#include "blocks/b_cc1101.h"
#include "blocks/b_rf.h"
#endif
#if USE_BLE
#include "blocks/b_ble.h"
#endif
#include "blocks/b_settings.h"
#include "blocks/b_web.h"

#define FWVER "ONI kernel v0.16.1"
#define ONI_DIAG 0

enum Screen { SCR_MENU_MAIN, SCR_MENU_SUB, SCR_RUN };
static Screen scr = SCR_MENU_MAIN;
static Screen runRet = SCR_MENU_MAIN;

struct MenuItem {
  const char* label;
  void (*fn)();
  const uint8_t* icon;
};

static MenuItem M_WIFI[] = {
  { "SCAN",         wfScanView,        IC_WIFI },
  { "DEAUTH SNIFF", wfDeauthSniff,     IC_SHIELD },
  { "RAW CAP->SD",  wfRawCapture,      IC_FILE },
  { "DEAUTH TARGET",wfDeauthTarget,    IC_TARGET },
  { "DEAUTH STA",   wfDeauthTargetSta, IC_TARGETSTA },
  { "PMKID SNIFF",  wfPmkidSniff,      IC_KEY },
  { "BEACON RANDOM",wfBeaconSpamRandom,IC_BROADCAST },
  { "AP CLONE",     wfApClone,         IC_CLONE },
  { "EVIL PORTAL",  wfEvilPortal,      IC_PORTAL },
  { "WIFI TEST",    wfSelftest,        IC_CHECK },
};
static MenuItem M_BLE[] = {
#if USE_BLE
  { "BLE ANALYZER", bleAnalyzer,   IC_BLE },
  { "BLE FINDMY",   bleFindMySniff, IC_APPLE },
#else
  { "COMING SOON",  stAbout, IC_BLE },
#endif
};
static MenuItem M_RF[] = {
  { "RECORD",       rfRecord,  IC_RECORD },
  { "PLAYBACK",     rfPlayback, IC_PLAY },
  { "SWEEP CH0-8",  rfSweep,   IC_SWEEP },
  { "CC1101 TEST",  ccSelftest, IC_CHIP },
#if USE_NRF24
  { "NRF24 TEST",   nrfSelftest, IC_RF },
  { "NRF24 SNIFF",  nrfSniff,   IC_SCAN },
  { "NRF24 SCAN",   nrfScan,    IC_SWEEP },
#endif
};
static MenuItem M_SET[] = {
  { "WEB MODE",     webMode,        IC_FILE },
  { "SYSTEM INFO",  stSystemInfo, IC_INFO },
  { "FILE BROWSER", stFileBrowser, IC_FOLDER },
  { "SD WIPE",      sdWipeView,    IC_SD },
  { "SELFTEST ALL", nullptr,      IC_CHECK },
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
#if USE_NRF24
  nrfSelftest();
#endif
  sdSelftest();
  wfSelftest();
  gfxClearScreen();
  gfxHeader("TEST ALL");
#if USE_CC1101
  gfxRowAt(24, MAEL_INDIGO2, "CC1101 %s", ccVerdict);
  logf("[poly] CC %s", ccVerdict);
#endif
  gfxRowAt(34, MAEL_INDIGO2, "SD %s", sdVerdict);
  logf("[poly] SD %s", sdVerdict);
  gfxRowAt(44, MAEL_INDIGO2, "WIFI %s", wfVerdict);
  logf("[poly] WF %s", wfVerdict);
#if USE_NRF24
  gfxRowAt(54, MAEL_INDIGO2, "NRF24 %s", nrfVerdict);
  logf("[poly] NRF %s", nrfVerdict);
#endif
}

static void drawCard(const char* title, const uint8_t* const* icons,
                     const char* const* labels, int n, int selIdx,
                     const char* hint) {
  gfxClearScreen();
  tft.setTextFont(2);
  tft.setTextColor(MAEL_RED);
  tft.setCursor(0, 0);
  tft.print(title);
  tft.drawFastHLine(0, 16, 160, MAEL_RED);
  int scale = 2, iw = 16 * scale;
  gfxIcon(icons[selIdx], (160 - iw) / 2, 21, scale, MAEL_RED);
  const char* lb = labels[selIdx];
  tft.setTextFont(2);
  tft.setTextColor(MAEL_INDIGO2);
  int w = tft.textWidth(lb);
  tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 55);
  tft.print(lb);
  tft.setTextFont(1);
  tft.fillRect(0, 71, 160, 9, MAEL_BG);
  tft.setTextColor(MAEL_INDIGO);
  tft.setCursor(0, 72);
  tft.printf("%d/%d  %s", selIdx + 1, n, hint);
}

static void drawMain() {
  static const uint8_t* icons[SEC_N];
  static const char* ls[SEC_N];
  for (int i = 0; i < SEC_N; i++) { icons[i] = SECS[i].icon; ls[i] = SECS[i].name; }
  drawCard(FWVER, icons, ls, SEC_N, sec, "click=open  long=test");
}

static void drawSub() {
  Section& s = SECS[sec];
  static const uint8_t* icons[24];
  static const char* ls[24];
  int n = s.n;
  for (int i = 0; i < n; i++) { icons[i] = s.items[i].icon; ls[i] = s.items[i].label; }
  drawCard(s.name, icons, ls, n, s.sel, "click=run  long=back");
}

static void enterSection() { scr = SCR_MENU_SUB; drawSub(); }

static void activateSub() {
  Section& s = SECS[sec];
  MenuItem& it = s.items[s.sel];
  logf("[menu] %s/%s", s.name, it.label);
  if (!it.fn) {
    runAll();
    scr = SCR_RUN; runRet = SCR_MENU_SUB;
    gfxHint("click=back");
    return;
  }
  it.fn();
  if (enc.longFired) { drawSub(); scr = SCR_MENU_SUB; return; } // long press stopped the run: straight back
  scr = SCR_RUN; runRet = SCR_MENU_SUB;
  gfxHint("click=back");
}

// Boot serial commands (3s window after reset): "wipe" = headless SD wipe.
static void bootSerialCmd() {
  uint32_t t0 = millis();
  char cmd[16];
  int ci = 0;
  while (millis() - t0 < 3000) {
    while (Serial.available() > 0) {
      char c = (char)Serial.read();
      if (c == '\n' || c == '\r') {
        cmd[ci] = 0;
        if (ci > 0) {
          logf("[cmd] %s", cmd);
          if (!strcmp(cmd, "wipe")) sdWipeBoot();
          if (!strcmp(cmd, "sdinfo")) sdInfoBoot();
          if (!strcmp(cmd, "sdpin")) sdPinsBoot();
          if (!strcmp(cmd, "dtest")) wfDeauthTest();
          if (!strcmp(cmd, "wscan")) wfScanTest();
          if (!strcmp(cmd, "dflood")) wfFloodTest();
          if (!strcmp(cmd, "nrf")) nrfSelftestBoot();
          if (!strcmp(cmd, "nrfsniff")) nrfSniffBoot(5000);
          if (!strcmp(cmd, "tft")) {
            logf("[tft] red");   tft.fillScreen(TFT_RED);   delay(700);
            logf("[tft] green"); tft.fillScreen(TFT_GREEN); delay(700);
            logf("[tft] blue");  tft.fillScreen(TFT_BLUE);  delay(700);
            logf("[tft] white"); tft.fillScreen(TFT_WHITE); delay(700);
            tft.fillScreen(MAEL_BG);
            logf("[tft] done");
          }
          if (!strncmp(cmd, "dtarg", 5)) {
            char* sp = cmd + 5;
            while (*sp == ' ') sp++;
            wfTargetTest(*sp ? sp : nullptr);
          }
        }
        ci = 0;
      } else if (ci < (int)sizeof(cmd) - 1) cmd[ci++] = c;
    }
    delay(2);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  logf("BOOTMARK %s", FWVER);

  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
  gfxInit();
  gfxSplash();
  enc.init();
  busInit();

  sdInit();
#if USE_CC1101
  ccInit();
#endif
#if USE_NRF24
  nrfInit();
#endif
  wfInit();
#if USE_BLE
  bleInit();
#endif
  stInit();

  bootSerialCmd();
  drawMain();
}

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
    else if (ev == 2) {
      runAll(); scr = SCR_RUN; runRet = SCR_MENU_MAIN;
      gfxHint("click=back");
    }
  } else if (scr == SCR_MENU_SUB) {
    Section& s = SECS[sec];
    if (d) { s.sel = ((s.sel + d) % s.n + s.n) % s.n; drawSub(); }
    if (ev == 1) activateSub();
    else if (ev == 2) { drawMain(); scr = SCR_MENU_MAIN; }
  } else {
    if (ev == 1 || ev == 2) {
      if (runRet == SCR_MENU_MAIN) drawMain(), scr = SCR_MENU_MAIN;
      else drawSub(), scr = SCR_MENU_SUB;
    }
  }
  delay(2);
}
