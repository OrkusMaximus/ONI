/*
 * ONI — ядро (kernel). Проект атаки на ESP32-WROOM32 (наследник MARADER).
 * Архитектура: ядро-скелет + автономные блоки blocks/b_*.h.
 *  - каждый блок: состояние, init, selftest, вердикт;
 *  - радио и SPI-шина — только через явные точки ядра;
 *  - UI-строки — через T(en,ru) (фундамент RU).
 *
 * Пины — в User_Setup.h TFT_eSPI (общая шина VSPI 18/23/19; CS: TFT5,
 * CC1101-15, NRF24-22, SD-26; DC17 RST16 CE21 GDO0-4 GDO2-2; EC11 32/33/25).
 *
 * v0.1: полигон — меню-карусель по модулям, selftest каждого, статус-строка.
 * Канон сборки: --fqbn esp32:esp32:esp32:PartitionScheme=huge_app
 */
#include <Arduino.h>
#include <SPI.h>
#include "blocks/core.h"
#include "blocks/b_gfx.h"
#include "blocks/b_encoder.h"
#include "blocks/b_wifi.h"
#include "blocks/b_sd.h"
#include "blocks/b_nrf24.h"
#include "blocks/b_cc1101.h"

#define FWVER "ONI kernel v0.1"

enum Screen { SCR_MENU, SCR_TEST, SCR_STATUS };
static Screen scr = SCR_MENU;

struct MenuItem {
  const char* label;
  void (*test)();
  char* verdict;
};
static MenuItem MENU[] = {
  { "TEST ALL",    nullptr,        nullptr }, // спецпункт 0
  { "NRF24",       nrfSelftest,    nrfVerdict },
  { "CC1101",      ccSelftest,     ccVerdict },
  { "SD",          sdSelftest,     sdVerdict },
  { "WIFI",        wfSelftest,     wfVerdict },
  { "STATUS",      nullptr,        nullptr }, // спецпункт
};
#define MENU_N ((int)(sizeof(MENU)/sizeof(MENU[0])))
#define IT_ALL 0
#define IT_STATUS (MENU_N - 1)
static int sel = 0;

static void runAll() {
  nrfSelftest();
  ccSelftest();
  sdSelftest();
  wfSelftest();
  scr = SCR_TEST; // последний тестовый экран остаётся видимым, сводка ниже
  tft.setTextFont(1);
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(0, gfxY + 2);
  tft.printf("ALL: NRF %s CC %s SD %s WF %s", nrfVerdict, ccVerdict, sdVerdict, wfVerdict);
  logf("[poly] NRF=%s CC=%s SD=%s WF=%s", nrfVerdict, ccVerdict, sdVerdict, wfVerdict);
}

static void drawStatus() {
  gfxHeader("ONI STATUS");
  gfxRow(nrfOk, "NRF24  %s", nrfVerdict);
  gfxRow(ccOk, "CC1101 %s", ccVerdict);
  gfxRow(sdOk, "SD     %s", sdVerdict);
  gfxRow(wfOk, "WIFI   %s n=%d", wfVerdict, wfN);
  gfxNote(T("clk=run  turn=sel", "clk=zapusk  turn=vybor"));
  gfxNote("LONG=back");
  gfxRow(true, "heap %u free", ESP.getFreeHeap());
}

static void drawMenu() {
  gfxHeader(FWVER);
  for (int i = 0; i < MENU_N; i++) {
    bool cur = (i == sel);
    tft.setTextFont(2);
    tft.setTextColor(cur ? TFT_YELLOW : TFT_WHITE);
    tft.setCursor(0, gfxY);
    tft.printf("%c%-12s", cur ? '>' : ' ', MENU[i].label);
    if (MENU[i].verdict) {
      tft.setTextFont(1);
      bool ok = (strcmp(MENU[i].verdict, "OK") == 0);
      tft.setTextColor(ok ? TFT_GREEN : TFT_RED);
      tft.setCursor(110, gfxY + 4);
      tft.printf("%s", MENU[i].verdict);
    }
    gfxY += 16;
  }
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, gfxY + 2);
  tft.print(T("clk=run  turn=sel  LONG=selftest-all", "clk=zapusk  turn=vybor  LONG=test-vse"));
}

static void activate(int item) {
  if (item == IT_ALL) {
    runAll();
    scr = SCR_TEST;
  } else if (item == IT_STATUS) {
    drawStatus();
    scr = SCR_STATUS;
  } else {
    MENU[item].test();
    scr = SCR_TEST;
    tft.setTextFont(1);
    tft.setTextColor(TFT_SILVER);
    tft.setCursor(0, gfxY + 2);
    tft.print("LONG=back");
  }
  logf("[menu] run %s", MENU[item].label);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  logf("BOOTMARK %s", FWVER);

  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI);
  gfxInit();
  enc.init();

  wfInit();
  sdInit();
  nrfInit();
  ccInit();

  drawMenu();
}

static void loopDiag() {
  static uint32_t at = 0;
  if (millis() - at < 1000) return;
  at = millis();
  logf("[pins] CLK25=%d DT33=%d SW32=%d", digitalRead(ENC_CLK), digitalRead(ENC_DT), digitalRead(ENC_SW));
}

void loop() {
  loopDiag();
  int d = enc.ticks();
  if (d) logf("[enc] d=%d steps=%d sel=%d scr=%d", d, enc.steps, sel, (int)scr);
  if (d && scr == SCR_MENU) {
    sel = ((sel + d) % MENU_N + MENU_N) % MENU_N;
    drawMenu();
  }

  int ev = enc.poll();
  if (ev == 1) { // клик
    if (scr == SCR_MENU) activate(sel);
    else { drawMenu(); scr = SCR_MENU; }
  } else if (ev == 2) { // long
    if (scr == SCR_MENU) { runAll(); scr = SCR_TEST; }
    else { drawMenu(); scr = SCR_MENU; }
  }
  delay(2);
}
