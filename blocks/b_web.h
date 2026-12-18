// Блок WEB: файловый сервер для скачивания данных с SD карты.
// AP режим ONI-web, HTTP сервер, файловый браузер, скачивание.
// Зависимости: b_sd.h (SD), b_gfx.h (экран), b_wifi.h (wfStopRequested), b_settings.h (s_webPass).
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include "core.h"
#include "b_sd.h"
#include "b_gfx.h"
#include "b_encoder.h"
#include "b_wifi.h"
#include "b_settings.h"

static WebServer* webSrv = nullptr;
static bool webBusy = false;

static void webStop() {
  if (webSrv) {
    webSrv->close();
    delete webSrv;
    webSrv = nullptr;
  }
  WiFi.softAPdisconnect(true);
  logf("[web] stopped");
}

// Главная страница: список папок
static void webIndex() {
  if (!sdReady()) {
    webSrv->send(500, "text/html", "<h1>SD FAIL</h1>");
    return;
  }
  if (!sdBeginWork()) {
    webSrv->send(500, "text/html", "<h1>SD MOUNT FAIL</h1>");
    return;
  }
  
  String html = "<!DOCTYPE html><html><head><meta charset=utf-8>"
                "<meta name=viewport content='width=device-width,initial-scale=1'>"
                "<title>ONI Files</title>"
                "<style>body{font-family:sans-serif;padding:16px;max-width:600px;margin:0 auto}"
                "a{display:block;padding:12px;margin:8px 0;background:#2196F3;color:white;"
                "text-decoration:none;border-radius:4px}a:hover{background:#1976D2}"
                ".folder{background:#4CAF50}.folder:hover{background:#388E3C}"
                ".size{float:right;color:#666;font-size:0.9em}"
                "</style></head><body>"
                "<h1>ONI SD Card</h1>";
  
  // Корневые папки
  File root = SD.open("/");
  if (root) {
    while (File entry = root.openNextFile()) {
      if (entry.isDirectory()) {
        String name = entry.name();
        html += "<a href='?dir=" + name + "' class='folder'>📁 " + name + "</a>";
      }
      entry.close();
    }
    root.close();
  }
  
  html += "</body></html>";
  sdEndWork();
  webSrv->send(200, "text/html", html);
}

// Список файлов в папке
static void webListDir() {
  String dir = webSrv->arg("dir");
  if (dir.length() == 0) {
    webIndex();
    return;
  }
  
  if (!sdBeginWork()) {
    webSrv->send(500, "text/html", "<h1>SD MOUNT FAIL</h1>");
    return;
  }
  
  String path = "/" + dir;
  File d = SD.open(path.c_str());
  if (!d || !d.isDirectory()) {
    sdEndWork();
    webSrv->send(404, "text/html", "<h1>Dir not found</h1>");
    return;
  }
  
  String html = "<!DOCTYPE html><html><head><meta charset=utf-8>"
                "<meta name=viewport content='width=device-width,initial-scale=1'>"
                "<title>ONI Files: " + dir + "</title>"
                "<style>body{font-family:sans-serif;padding:16px;max-width:600px;margin:0 auto}"
                "a{display:block;padding:12px;margin:8px 0;background:#2196F3;color:white;"
                "text-decoration:none;border-radius:4px}a:hover{background:#1976D2}"
                ".back{background:#607D8B}.back:hover{background:#455A64}"
                ".size{float:right;color:#666;font-size:0.9em}"
                "</style></head><body>"
                "<h1>📁 " + dir + "</h1>"
                "<a href='/' class='back'>⬅ Back to root</a>";
  
  while (File entry = d.openNextFile()) {
    if (!entry.isDirectory()) {
      String name = entry.name();
      size_t sz = entry.size();
      String szStr;
      if (sz < 1024) szStr = String(sz) + " B";
      else if (sz < 1024*1024) szStr = String(sz/1024) + " KB";
      else szStr = String(sz/(1024*1024)) + " MB";
      
      html += "<a href='/download?file=" + dir + "/" + name + "'>"
              "📄 " + name + " <span class='size'>" + szStr + "</span></a>";
    }
    entry.close();
  }
  
  d.close();
  sdEndWork();
  html += "</body></html>";
  webSrv->send(200, "text/html", html);
}

// Скачивание файла
static void webDownload() {
  String file = webSrv->arg("file");
  if (file.length() == 0) {
    webSrv->send(400, "text/plain", "No file specified");
    return;
  }
  
  if (!sdBeginWork()) {
    webSrv->send(500, "text/plain", "SD mount fail");
    return;
  }
  
  String path = "/" + file;
  File f = SD.open(path.c_str(), FILE_READ);
  if (!f) {
    sdEndWork();
    webSrv->send(404, "text/plain", "File not found");
    return;
  }
  
  // Content-Disposition: attachment для скачивания
  String filename = path;
  int slash = filename.lastIndexOf('/');
  if (slash >= 0) filename = filename.substring(slash + 1);
  
  webSrv->sendHeader("Content-Disposition", "attachment; filename=\"" + filename + "\"");
  webSrv->streamFile(f, "application/octet-stream");
  f.close();
  sdEndWork();
}

// Главная функция для меню: запуск WEB + ожидание
static void webMode() {
  gfxHeader("WEB MODE");
  
  if (!sdReady()) {
    gfxNote("SD FAIL");
    return;
  }
  
  // AP режим с паролем из настроек
  WiFi.softAP("ONI-web", s_webPass, 1, 0, 8);
  IPAddress ip = WiFi.softAPIP();
  logf("[web] AP started, IP=%s pass='%s'", ip.toString().c_str(), s_webPass);
  
  webSrv = new WebServer(80);
  webSrv->on("/", webIndex);
  webSrv->on("/download", webDownload);
  webSrv->onNotFound(webListDir);
  webSrv->begin();
  
  webBusy = true;
  gfxRow(true, "AP: ONI-web");
  gfxRow(true, "IP: %s", ip.toString().c_str());
  gfxRow(true, "pass: %s", s_webPass);
  gfxNote("long=stop");
  
  while (webBusy && !wfStopRequested()) {
    webSrv->handleClient();
    delay(5);
  }
  
  webStop();
  gfxNote("STOP: web off");
}