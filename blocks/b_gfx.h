// Блок GFX: ST7735S 80x160. Всё отображение — через блок.
// GFX_ROT: ед. точка калибровки ориентации. 1 = ландшафт как в v0.4;
// 3 = те же 160x80, но развёрнуты на 180° (экран «вверх ногами» на корпусе).
//
// Правила рендера (устраняют рябь/наложения):
//  - fillScreen — только при СМЕНЕ экрана (gfxHeader), не в цикле обновления;
//  - обновление строк/списков — gfxRowAt(): очистка полосы + печать, экран
//    не очищается целиком;
//  - статусная полоса (y=64) — gfxStatus(), перерисовка только при смене
//    текста.
#pragma once
#include <TFT_eSPI.h>
#include "core.h"
#include "b_icons.h"

#define GFX_ROT 3

static TFT_eSPI tft;
static int gfxY = 0;

#define GFX_STATUS_Y 64
static char s_statusLast[48] = {0};

// Иконка 16x16 (2 байта/строка, MSB = левый пиксель) со скейлом.
// 16*3=48 px — на 160x80 это крупный, читаемый знак, не «капля».
static void gfxIcon(const uint8_t* bmp, int x, int y, int scale, uint16_t fg) {
  for (int r = 0; r < 16; r++)
    for (int c = 0; c < 16; c++)
      if (bmp[r * 2 + (c >> 3)] & (0x80 >> (c & 7)))
        tft.fillRect(x + c * scale, y + r * scale, scale, scale, fg);
}

static void gfxInit() {
  tft.init();
  tft.setRotation(GFX_ROT);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
}
// Очистка экрана + сброс кэша статуса (чтобы следующий gfxStatus точно печатал).
static void gfxClearScreen() {
  tft.fillScreen(TFT_BLACK);
  gfxY = 0;
  s_statusLast[0] = 0;
}
static void gfxHeader(const char* txt) {
  gfxClearScreen();
  tft.setFreeFont(nullptr);
  tft.setTextFont(2);                 // 8x16
  tft.setTextColor(TFT_CYAN);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY = 17;
}

// Строка статуса: фиксированная полоса y=64. Печать ТОЛЬКО при смене текста
// (перерисовка того же текста = мерцание: ST7735 без vsync). Полоса чистится
// целиком — остатки длинных значений не накладываются на короткие.
static void gfxStatus(const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  if (strcmp(b, s_statusLast) == 0) return;
  strcpy(s_statusLast, b);
  tft.setTextFont(1);
  tft.fillRect(0, GFX_STATUS_Y, 160, 9, TFT_BLACK);
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
}

// Строка в абсолютной позиции с очисткой своей полосы. Для списков/счётчиков
// в циклах: без fillScreen, без остатков. font1 (6x8), h=10.
static void gfxRowAt(int y, uint16_t color, const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.fillRect(0, y, 160, 10, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextColor(color);
  tft.setCursor(0, y);
  tft.print(b);
}

// Крупный центрированный счётчик: font2 × scale (16×32 при scale=2).
// Полоса очищается целиком на всю ширину — остатки длинных значений не
// накладываются. Только при смене значения (вызывать из троттл-блока).
static void gfxBig(int y, uint8_t scale, uint16_t color, const char* fmt, ...) {
  va_list ap; char b[24];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.setFreeFont(nullptr);
  tft.setTextFont(2);
  tft.setTextSize(scale);
  int w = tft.textWidth(b);
  tft.fillRect(0, y, 160, 16 * scale, TFT_BLACK);
  tft.setTextColor(color);
  tft.setCursor(w > 160 ? 0 : (160 - w) / 2, y);
  tft.print(b);
  tft.setTextSize(1);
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
