// Encoder block: EC11 (S1=25, S2=33, KEY=32).
// Quadrature: 4 edges per click. Button: debounce 20ms, long press >= 400ms.
#pragma once
#include <ESP32Encoder.h>
#include "core.h"

struct EncBlock {
  ESP32Encoder enc;
  long raw = 0;
  int steps = 0;
  bool rawBtn = false, stbBtn = false, was = false, longFired = false;
  uint32_t chAt = 0, downAt = 0;

  void init() {
    enc.attachFullQuad(ENC_CLK, ENC_DT);
    enc.setCount(0);
    pinMode(ENC_SW, INPUT_PULLUP);
  }
  // Delta clicks since last call
  int ticks() {
    int s = (int)(enc.getCount() / 4);
    int d = s - steps;
    steps = s;
    return d;
  }
  // Returns: 0=no event, 1=short click (on release), 2=long press (at 400ms).
  int poll() {
    bool lvl = (digitalRead(ENC_SW) == LOW);
    uint32_t now = millis();
    if (lvl != rawBtn) { rawBtn = lvl; chAt = now; }
    if (stbBtn != rawBtn && now - chAt >= 20) stbBtn = rawBtn;
    bool pr = stbBtn;
    int ret = 0;
    if (pr && !was) { downAt = now; longFired = false; }
    if (pr && !longFired && now - downAt >= 400) { longFired = true; ret = 2; }
    if (!pr && was && !longFired) ret = 1;
    was = pr;
    return ret;
  }
};
static EncBlock enc;
