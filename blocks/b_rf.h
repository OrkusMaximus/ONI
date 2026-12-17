// Блок RF (CC1101): запись сигнала, воспроизведение, перебор популярных сигналов.
// Арбитр шины 'C'. Данные: /rf/captures/cap_NNN.pcap-like (.raw: freq,rate,bytes).
// Формат .raw: [4]=freq_hz [2]=bitrate_raw [2]=len [N]=payload — свой простой формат,
// полный raw-IFS сэмпл (для точного повтора) — этап 2 (нужен radio raw RX).
#pragma once
#include <SmartRC_CC1101.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"
#include "b_sd.h"

#define RF_MHZ 433.92

// Последний принятый пакет в RAM (для воспроизведения; SD-загрузка — след. ревизия)
static uint8_t s_rfLast[64] = {0};
static int s_rfLastLen = 0;

static int rfCapCount() {
  int n = 0;
  File d = SD.open("/rf/captures");
  if (!d) return 0;
  File f;
  while ((f = d.openNextFile())) { n++; f.close(); }
  d.close();
  return n;
}

// ---------- 1. Запись сигнала (пакеты с RX FIFO) ----------
static void rfRecord() {
  gfxHeader("RF RECORD");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  ELECHOUSE_cc1101.SetRx();
  gfxNote("listening 433.92 long=stop");
  wfBeginBusy();
  int pkts = 0;
  uint8_t buf[64];
  while (wfBusy && !wfStopRequested()) {
    if (ELECHOUSE_cc1101.CheckReceiveFlag() > 0) {
      int n = ELECHOUSE_cc1101.ReceiveData(buf);
      if (n > 0) {
        pkts++;
        memcpy((void*)s_rfLast, buf, n > 64 ? 64 : n);
        s_rfLastLen = n > 64 ? 64 : n;
        gfxStatus("pkts=%d len=%d", pkts, n);
        // Захват пишем СРАЗУ: арбитр не допускает вложенного владения,
        // поэтому на время SD отпускаем шину 'C' и берём её снова.
        if (s_rfLastLen > 0 && sdBeginWork()) {
          char path[64];
          int idx = rfCapCount();
          snprintf(path, sizeof path, "/rf/captures/cap_%03d.raw", idx % 1000);
          if (SD.exists(path)) snprintf(path, sizeof path, "/rf/captures/cap_x%03d.raw", idx % 1000);
          File f = SD.open(path, FILE_WRITE);
          if (f) {
            uint32_t hz = (uint32_t)(RF_MHZ * 1000000UL);
            uint16_t br = 0, ln = s_rfLastLen;
            f.write((uint8_t*)&hz, 4); f.write((uint8_t*)&br, 2); f.write((uint8_t*)&ln, 2);
            f.write(s_rfLast, s_rfLastLen);
            f.close();
            logf("[rf] saved %s len=%d", path, s_rfLastLen);
            gfxStatus("pkts=%d saved %s", pkts, path + 13);
          }
          sdEndWork();
        }
      }
    }
    delay(2);
  }
  ELECHOUSE_cc1101.SpiStrobe(0x39);
  wfEndBusy();
  busGive('C');
  gfxNote("STOP: captures on /rf/captures");
}

// ---------- 2. Воспроизведение: RAM-буфер (последняя запись) или SD-файл ----------
static int rfLoadFile(int idx) { // загрузить cap_NNN.raw в s_rfLast; 0 = нет файла
  char path[64];
  snprintf(path, sizeof path, "/rf/captures/cap_%03d.raw", idx);
  if (!sdBeginWork()) return 0;
  File f = SD.open(path, FILE_READ);
  int n = 0;
  if (f) {
    uint8_t hdr[8];
    if (f.readBytes((char*)hdr, 8) == 8) {
      uint16_t ln;
      memcpy(&ln, hdr + 4, 2);
      if (ln > 0 && ln <= 64) n = f.read(s_rfLast, ln);
    }
    f.close();
  }
  sdEndWork();
  if (n > 0) s_rfLastLen = n;
  return n;
}

static void rfPlayback() {
  gfxHeader("RF PLAYBACK");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }
  if (s_rfLastLen == 0) {
    // SD-доступ при держимой шине 'C' невозможен (арбитр запрещает вложенное
    // владение): отпускаем 'C', считаем/грузим, берём обратно.
    int c = 0;
    busGive('C');
    if (sdReady() && sdBeginWork()) { c = rfCapCount(); sdEndWork(); }
    gfxNote(c > 0 ? "loading last cap" : "no cap in RAM/SD");
    if (c > 0) {
      int n = 0;
      for (int i = c - 1; i >= 0 && n == 0; i--) n = rfLoadFile(i);
      if (!busTake('C')) { gfxNote("bus lost"); return; }
      if (n == 0) { busGive('C'); return; }
    } else if (!busTake('C')) { gfxNote("bus lost"); return; }
  }
  if (s_rfLastLen == 0) { gfxNote("nothing to play"); busGive('C'); return; }
  gfxNote("long=stop after burst");
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  ELECHOUSE_cc1101.SetTx();
  int reps = 0;
  for (int k = 0; k < 8; k++) {
    ELECHOUSE_cc1101.SendData(s_rfLast, s_rfLastLen, 10);
    reps++;
    gfxStatus("sent %d/%d len=%d", reps, 8, s_rfLastLen);
    if (wfStopRequested()) break;
  }
  ELECHOUSE_cc1101.SpiStrobe(0x39);
  busGive('C');
}

// ---------- 3. Перебор популярных сигналов ----------
// Заглушка-каркас: честный перебор берётся из списка (реестр кодов шлагбаумов
// с GitHub — отдельный этап, файл /rf/codes.bin на SD). Пока: проба каналов 0..8
// 2-FSK 433.92 короткими преамбулами (проверка TRX-тракта, не «взлом шлагбаума»).
static void rfSweep() {
  gfxHeader("RF SWEEP");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }
  gfxNote("ch0-8 433.92 long=stop");
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  wfBeginBusy();
  uint8_t pat[8] = { 0xAA, 0xAA, 0xAA, 0x2D, 0xD5, 0x55, 0x55, 0x2D };
  for (int ch = 0; ch <= 8 && wfBusy && !wfStopRequested(); ch++) {
    ELECHOUSE_cc1101.setChannel(ch);
    ELECHOUSE_cc1101.SetTx();
    for (int k = 0; k < 4; k++) ELECHOUSE_cc1101.SendData(pat, 8, 5);
    ELECHOUSE_cc1101.SpiStrobe(0x39);
    gfxStatus("ch=%d tx4", ch);
    delay(50);
  }
  wfEndBusy();
  busGive('C');
  gfxNote("real codes: /rf/codes.bin (TODO)");
}
