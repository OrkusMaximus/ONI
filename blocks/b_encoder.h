// Блок ENCODER: EC11 (S1=ENC_CLK 32, S2=ENC_DT 33, KEY=ENC_SW 25).
// Квадратура: 4 фронта/щелчок -> getCount()/4. Кнопка: INPUT_PULLUP,
// debounce 20 мс (GPIO25 шумный — без debounce ложные срабатывания, проверено),
// клик < 400 мс, long >= 400 мс.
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
  // дельта щелчков с прошлого вызова
  int ticks() {
    int s = (int)(enc.getCount() / 4);
    int d = s - steps;
    steps = s;
    return d;
  }
  // 0 = нет, 1 = клик (отпущено, короткое), 2 = long press (при удержании)
  int poll() {
    int ret = 0;
    bool lvl = (digitalRead(ENC_SW) == LOW);
    uint32_t now = millis();
    if (lvl != rawBtn) { rawBtn = lvl; chAt = now; }
    if (stbBtn != rawBtn && now - chAt >= 20) stbBtn = rawBtn;
    bool pr = stbBtn;
    if (pr && !was) { downAt = now; longFired = false; }
    if (pr && !longFired && now - downAt >= 400) { longFired = true; ret = 2; }
    if (!pr && was && !longFired) ret = 1;
    was = pr;
    return ret;
  }
};
static EncBlock enc;
