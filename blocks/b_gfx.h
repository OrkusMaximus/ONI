// Блок GFX: ST7735S 80x160. Всё отображение — через блок.
// GFX_ROT: ед. точка калибровки ориентации. 1 = ландшафт как в v0.4;
// 3 = те же 160x80, но развёрнуты на 180° (экран «вверх ногами» на корпусе).
#pragma once
#include <TFT_eSPI.h>
#include "core.h"

#define GFX_ROT 3

static TFT_eSPI tft;
static int gfxY = 0;

// Состояние строки статуса (полоса GFX_STATUS_Y) — объявлено до gfxHeader,
// который сбрасывает его при очистке экрана.
#define GFX_STATUS_Y 64
static char s_statusLast[48] = {0};
static uint32_t s_statusAt = 0;

static void gfxInit() {
  tft.init();
  tft.setRotation(GFX_ROT);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
}
static void gfxHeader(const char* txt) {
  tft.fillScreen(TFT_BLACK);
  gfxY = 0;
  s_statusLast[0] = 0;              // экран стёр — статус нужно нарисовать заново
  tft.setFreeFont(nullptr);
  tft.setTextFont(2);                 // 8x16
  tft.setTextColor(TFT_CYAN);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY = 17;
}

// Строка статуса: фиксированная полоса y=64. ВСЕГДА чистит полосу целиком
// (нет наложения остатков) и троттлит перерисовку: не чаще 250 мс и только
// при смене текста (устраняет рябь от счётчиков на 500 Гц; ST7735 без vsync).
static void gfxStatus(const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  uint32_t now = millis();
  if (strcmp(b, s_statusLast) == 0 && now - s_statusAt < 250) return;
  strcpy(s_statusLast, b);
  s_statusAt = now;
  tft.setTextFont(1);
  tft.fillRect(0, GFX_STATUS_Y, 160, 9, TFT_BLACK);
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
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
