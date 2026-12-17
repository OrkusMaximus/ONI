// Блок ENCODER: EC11 (S1=ENC_CLK 25, S2=ENC_DT 33, KEY=ENC_SW 32).
// Квадратура: 4 фронта/щелчок -> getCount()/4. Кнопка: INPUT_PULLUP,
// debounce 20 мс (GPIO25 шумный — без debounce ложные срабатывания, проверено),
// long >= 400 мс срабатывает сразу при удержании, клик < 400 мс — на отпускании.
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
  // 0 = нет, 1 = клик (отпущено, короткое), 2 = long (сразу при удержании >=400 мс).
  // Long — НА ПОРОГЕ удержания: отклик мгновенный, не надо отпускать и жать
  // заново. Потери события нет: циклы опроса идут каждые ~20 мс << 400 мс,
  // порог всегда успевает быть замеченным. Клик — на отпускании, если long
  // уже не сработал.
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
