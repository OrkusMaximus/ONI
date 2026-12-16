// Блок GFX: ST7735S 80x160 (rotation 1 = 160x80). Всё отображение — через блок.
#pragma once
#include <TFT_eSPI.h>
#include "core.h"

static TFT_eSPI tft;
static int gfxY = 0;

static void gfxInit() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
}
static void gfxHeader(const char* txt) {
  tft.fillScreen(TFT_BLACK);
  gfxY = 0;
  tft.setFreeFont(nullptr);
  tft.setTextFont(2);                 // 8x16
  tft.setTextColor(TFT_CYAN);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY = 17;
}
static void gfxRow(bool ok, const char* fmt, ...) {
  va_list ap; char b[64];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.setTextFont(1);                 // GLCD 6x8
  tft.setTextColor(ok ? TFT_GREEN : TFT_RED);
  tft.setCursor(0, gfxY);
  tft.println(b);
  gfxY += 10;
}
static void gfxNote(const char* txt) {
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY += 10;
}
