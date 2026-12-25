// GFX block: ST7735S 80x160 display.
// Rotation: 1=landscape, 3=upside-down.
// Render rules: fillScreen only on screen change; update rows via gfxRowAt; status bar at y=64.
#pragma once
#include <TFT_eSPI.h>
#include "core.h"
#include "b_icons.h"

#define GFX_ROT 3

// Maelstrom palette (RGB565), same as laptop theme
#define MAEL_BG      0x0001  // #06030c
#define MAEL_RED     0xF8C3  // #ff1a1a
#define MAEL_INDIGO  0x6ADF  // #6a5aff
#define MAEL_INDIGO2 0x8C5F  // #8888ff
#define MAEL_TEXT    0xEF1C  // #e8e0e0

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
  tft.fillScreen(MAEL_BG);
  tft.setTextDatum(TL_DATUM);
  logf("[gfx] init done rot=%d", GFX_ROT);
}
// Clear screen and reset status cache.
static void gfxClearScreen() {
  tft.fillScreen(MAEL_BG);
  gfxY = 0;
  s_statusLast[0] = 0;
}

// Shade cell 8x16 in CP437 style: 0=light (25%), 1=medium (50%), 2=heavy (75%).
static void gfxShade(int x, int y, int level) {
  for (int py = 0; py < 16; py++)
    for (int px = 0; px < 8; px++) {
      bool on = (level == 0) ? (px % 2 == 0 && py % 2 == 0)
              : (level == 1) ? ((px + py) % 2 == 0)
              : !(px % 2 == 1 && py % 2 == 1);
      if (on) tft.drawPixel(x + px, y + py, MAEL_RED);
    }
}

// Boot splash: shade blocks + MAELSTROM, hold, then clear.
#define GFX_SPLASH_MS 1800
static void gfxSplash() {
  tft.fillScreen(MAEL_BG);
  tft.setTextFont(2);
  tft.setTextColor(MAEL_RED);
  const char* t = "MAELSTROM";
  int tw = tft.textWidth(t);
  int x = (160 - (6 * 8 + 2 * 8 + tw)) / 2;
  int y = (80 - 16) / 2;
  gfxShade(x, y, 2); gfxShade(x + 8, y, 1); gfxShade(x + 16, y, 0);
  tft.setCursor(x + 32, y);
  tft.print(t);
  int r = x + 32 + tw + 8;
  gfxShade(r, y, 0); gfxShade(r + 8, y, 1); gfxShade(r + 16, y, 2);
  delay(GFX_SPLASH_MS);
  gfxClearScreen();
}
static void gfxHeader(const char* txt) {
  gfxClearScreen();
  tft.setFreeFont(nullptr);
  tft.setTextFont(2);                 // 8x16
  tft.setTextColor(MAEL_RED);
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
  tft.fillRect(0, 63, 160, 13, MAEL_BG);
  tft.setTextColor(MAEL_INDIGO2);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
}

// Control hints in the bottom bar (silver). Same band as gfxStatus.
static void gfxHint(const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.setTextFont(1);
  tft.fillRect(0, 63, 160, 13, MAEL_BG);
  tft.setTextColor(MAEL_INDIGO);
  tft.setCursor(0, GFX_STATUS_Y);
  tft.print(b);
}

// Row at absolute position with clear. For lists/counters in loops.
static void gfxRowAt(int y, uint16_t color, const char* fmt, ...) {
  va_list ap; char b[48];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.fillRect(0, y, 160, 10, MAEL_BG);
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
  tft.fillRect(0, y, 160, 16 * scale, MAEL_BG);
  tft.setTextColor(color);
  tft.setCursor(w > 160 ? 0 : (160 - w) / 2, y);
  tft.print(b);
  tft.setTextSize(1);
}
static void gfxRow(bool ok, const char* fmt, ...) {
  va_list ap; char b[64];
  va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  tft.fillRect(0, gfxY, 160, 10, MAEL_BG);
  tft.setTextFont(1);                 // GLCD 6x8
  tft.setTextColor(ok ? MAEL_INDIGO2 : MAEL_RED);
  tft.setCursor(0, gfxY);
  tft.println(b);
  gfxY += 10;
}
static void gfxNote(const char* txt) {
  tft.fillRect(0, gfxY, 160, 10, MAEL_BG);
  tft.setTextFont(1);
  tft.setTextColor(MAEL_INDIGO);
  tft.setCursor(0, gfxY);
  tft.println(txt);
  gfxY += 10;
}
