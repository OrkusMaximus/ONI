// GFX block: ST7735S 80x160 display.
// Rotation: 1=landscape, 3=upside-down.
// Render rules: fillScreen only on screen change; update rows via gfxRowAt; status bar at y=64.
#pragma once
#include <TFT_eSPI.h>
#include "core.h"
#include "b_icons.h"

#define GFX_ROT 3

static TFT_eSPI tft;
static int gfxY = 0;

#define GFX_STATUS_Y 64
static char s_statusLast[48] = {0};

// 16x16 icon (2 bytes per row, MSB=left pixel) with scale.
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
// Clear screen and reset status cache.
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

// Status bar at y=64. Only redraw on text change (avoid flicker).
static void gfxStatus(const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  if (strcmp(b, s_statusLast) == 0) return;
  strcpy(s_statusLast, b);
  tft.setTextFont(1);
  tft.fillRect(0, 63, 160, 13, TFT_BLACK);
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
}

// Control hints in the bottom bar (silver). Same band as gfxStatus.
static void gfxHint(const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.setTextFont(1);
  tft.fillRect(0, 63, 160, 13, TFT_BLACK);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
}

// Row at absolute position with clear. For lists/counters in loops.
static void gfxRowAt(int y, uint16_t color, const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.fillRect(0, y, 160, 10, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextColor(color);
  tft.setCursor(0, y);
  tft.print(b);
}

// Large centered counter: font2 x scale.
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
  tft.fillRect(0, gfxY, 160, 10, TFT_BLACK);
  tft.setTextFont(1);                 // GLCD 6x8
  tft.setTextColor(ok ? TFT_GREEN : TFT_RED);
  tft.setCursor(0, gfxY);
  tft.println(b);
  gfxY += 10;
}
static void gfxNote(const char* txt) {
  tft.fillRect(0, gfxY, 160, 10, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY += 10;
}
