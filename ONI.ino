/*
 * ONI kernel v0.12.1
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
  { "COMING SOON",  stAbout, IC_BLE },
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

static void drawCard(const char* title, const uint8_t* const* icons,
                     const char* const* labels, int n, int selIdx,
                     const char* hint) {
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

  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
  gfxInit();
  enc.init();
  busInit();

  sdInit();
#if USE_CC1101
  ccInit();
#endif
  wfInit();
#if USE_BLE
  bleInit();
#endif
  stInit();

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
    else if (ev == 2) { runAll(); scr = SCR_RUN; runRet = SCR_MENU_MAIN; }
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
