/*
   CYD-YellowCheap-Esp32-PC-Monitor Dashboard
   !!! WIFI / UDP MODE !!!
   Vertical Layout, 24h Clock, Detailed RAM
*/

#include "secrets.h"
#include <AnimatedGIF.h>
#include <Arduino.h>
#include <ESPmDNS.h>
#include <FS.h>
#include <LittleFS.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiUDP.h>
#include <XPT2046_Touchscreen.h>
#include <math.h>
#include <time.h>

// --- CONFIGURATION ---
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320
#define COLOR_BLUE 0x153D
#define COLOR_GREEN 0x3FE2
#define COLOR_PURPLE 0xBE17
#define COLOR_ORANGE 0xFAE9

const char *ssid = SECRET_SSID;
const char *password = SECRET_PASS;
unsigned int localPort = 4210;

WebServer server(80);
WiFiUDP udp;
TFT_eSPI tft = TFT_eSPI();
AnimatedGIF gif;
File gifFile;
int gif_dx, gif_dy; // Offset for centering

enum ScreenState { SCREEN_DASH, SCREEN_GIF };
ScreenState activeScreen = SCREEN_DASH;

const char *GIF_PATH = "/animation.gif";

// PINS & PWM
#define TFT_BL 21
#define PWM_FREQ 5000
#define PWM_RES 8
#define PWM_CHAN 0

// HANDLERS FOR WIFI MANAGER
void handleRoot() {
  String html = "<html><body style='font-family:sans-serif;'>";
  html += "<h2>ESP32 Monitor Setup</h2>";
  html += "<form action='/save' method='POST'>";
  html += "SSID: <br><input type='text' name='s'><br><br>";
  html += "Password: <br><input type='password' name='p'><br><br>";
  html += "<input type='submit' value='Save Config'></form></body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  String s = server.arg("s");
  String p = server.arg("p");
  server.send(200, "text/plain", "WiFi Config Saved! Device will reboot.");
  Serial.println("New WiFi Configured: " + s);
  delay(2000);
  ESP.restart();
}

void handleUpload() {
  String html = "<html><body style='font-family:sans-serif; "
                "background:#121212; color:white; text-align:center;'>";
  html += "<h1>Upload GIF</h1>";
  html +=
      "<form method='POST' action='/doUpload' enctype='multipart/form-data'>";
  html += "<input type='file' name='f'><br><br>";
  html += "<input type='submit' value='Upload and Play'></form>";
  html += "<br><a href='/' style='color:#13A4EC;'>Back to Dashboard</a>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleDoUpload() {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    if (LittleFS.exists(GIF_PATH))
      LittleFS.remove(GIF_PATH);
    gifFile = LittleFS.open(GIF_PATH, "w");
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (gifFile)
      gifFile.write(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    if (gifFile)
      gifFile.close();
    server.sendHeader("Location", "/");
    server.send(303);
  }
}

// GIF Callbacks
void *GIFOpenFile(const char *fname, int32_t *pSize) {
  gifFile = LittleFS.open(fname, "r");
  if (gifFile) {
    *pSize = gifFile.size();
    return (void *)&gifFile;
  }
  return NULL;
}
void GIFCloseFile(void *pHandle) {
  File *f = static_cast<File *>(pHandle);
  if (f)
    f->close();
}
int32_t GIFReadFile(GIFFILE *pFile, uint8_t *pBuf, int32_t iLen) {
  int32_t iBytesRead;
  iBytesRead = iLen;
  File *f = static_cast<File *>(pFile->fHandle);
  f->seek(pFile->iPos);
  if ((pFile->iPos + iLen) > pFile->iSize)
    iBytesRead = pFile->iSize - pFile->iPos;
  if (iBytesRead <= 0)
    return 0;
  iBytesRead = (int32_t)f->read(pBuf, iBytesRead);
  pFile->iPos += iBytesRead;
  return iBytesRead;
}
int32_t GIFSeekFile(GIFFILE *pFile, int32_t iPos) {
  File *f = static_cast<File *>(pFile->fHandle);
  f->seek(iPos);
  pFile->iPos = (int32_t)f->position();
  return pFile->iPos;
}
void GIFDraw(GIFDRAW *pDraw) {
  uint8_t *s;
  uint16_t *d, *usPalette, usTemp[SCREEN_WIDTH];
  int x, y, iWidth, iX;

  iX = pDraw->iX + gif_dx;
  y = pDraw->iY + pDraw->y + gif_dy;
  iWidth = pDraw->iWidth;
  s = pDraw->pPixels;
  usPalette = pDraw->pPalette;

  // Horizontal clipping
  if (iX < 0) {
    s -= iX; // Skip pixels off-screen to the left
    iWidth += iX;
    iX = 0;
  }
  if (iX + iWidth > SCREEN_WIDTH) {
    iWidth = SCREEN_WIDTH - iX;
  }

  // Vertical clipping & sanity check
  if (y < 0 || y >= SCREEN_HEIGHT || iWidth <= 0)
    return;

  d = usTemp;
  if (pDraw->ucHasTransparency) {
    uint8_t ucTransparent = pDraw->ucTransparent;
    uint16_t *pEnd = d + iWidth;
    while (d < pEnd) {
      if (*s == ucTransparent) {
        *d = 0; // Transparent (rely on previous image background)
      } else {
        *d = usPalette[*s];
      }
      s++;
      d++;
    }
  } else {
    for (x = 0; x < iWidth; x++)
      d[x] = usPalette[s[x]];
  }
  tft.pushImage(iX, y, iWidth, 1, usTemp);
}

// ... Metrics & Expansion ...

// --- PERIPHERALS ---
#define XPT2046_IRQ 36
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK 25
#define XPT2046_CS 33
SPIClass touchscreenSPI = SPIClass(VSPI);
XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

// THEME COLORS
uint16_t cur_bg, cur_card, cur_text, cur_subtext;
bool isDarkMode = true;

// Metrics & Expansion
// Metrics & Expansion - Tracking old values for smart redraw
int cpu_usage = 0, cpu_temp = 0, gpu_usage = 0, gpu_temp = 0, ram_usage = 0;
int o_cpu = -1, o_ctemp = -1, o_gpu = -1, o_gtemp = -1, o_ram_p = -1;
float ram_used = 0.0, o_ram_u = -1.0;
int ram_total = 0, o_ram_t = -1;
String cur_time = "00:00", cur_date = "01/01/2026", o_time = "", o_date = "";
String weather_temp = "--", old_weather = "";
char song_name[32] = "No Media", old_song[32] = "";
unsigned long lastLoopHeartbeat = 0;
unsigned long lastTimeSync = 0;

void drawVectorIcon(int x, int y, int type, uint16_t color) {
  switch (type) {
  case 0: // SUN (Light Theme)
    tft.drawSmoothCircle(x + 13, y + 13, 5, color, color);
    for (int i = 0; i < 360; i += 45) {
      float rad = i * PI / 180.0;
      tft.drawLine(x + 13 + cos(rad) * 7, y + 13 + sin(rad) * 7,
                   x + 13 + cos(rad) * 10, y + 13 + sin(rad) * 10, color);
    }
    break;
  case 1: // MOON (Dark Theme)
    tft.drawSmoothCircle(x + 13, y + 13, 7, color, color);
    tft.fillSmoothCircle(x + 17, y + 10, 6, isDarkMode ? 0x3186 : 0x7BEF);
    break;
  case 2: // DASHBOARD (Monitor)
    tft.drawRoundRect(x + 4, y + 6, 18, 12, 2, color);
    tft.drawLine(x + 10, y + 18, x + 16, y + 18, color);
    tft.drawLine(x + 13, y + 18, x + 13, y + 20, color);
    break;
  case 3: // PLAY (GIF Mode)
    tft.fillTriangle(x + 8, y + 6, x + 8, y + 20, x + 19, y + 13, color);
    break;
  }
}

void updateLocalTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return;
  }
  char timeBuf[6];
  char dateBuf[12];
  strftime(timeBuf, sizeof(timeBuf), "%H:%M", &timeinfo);
  strftime(dateBuf, sizeof(dateBuf), "%d/%m/%Y", &timeinfo);
  cur_time = String(timeBuf);
  cur_date = String(dateBuf);
}

void handleDashboard() {
  String html = "<html><head><meta name='viewport' "
                "content='width=device-width, initial-scale=1'><style>";
  html += "body{font-family:sans-serif; text-align:center; background:#121212; "
          "color:white; padding:20px;}";
  html +=
      ".btn{background:#13A4EC; border:none; color:white; padding:15px 32px; "
      "font-size:16px; margin:10px; border-radius:8px; cursor:pointer;}";
  html += "input[type=range]{width:200px;}</style></head><body>";
  html += "<h1>ESP-Monitor Dashboard</h1>";
  html += "<p>CPU: " + String(cpu_usage) + "% | GPU: " + String(gpu_usage) +
          "%</p>";
  html += "<button class='btn' "
          "onclick=\"fetch('/"
          "toggleTheme').then(()=>location.reload())\">Toggle Theme</button>";
  html += "<button class='btn' style='background:#f39c12' "
          "onclick=\"location.href='/upload'\">Manage GIFs</button><br><br>";
  html += "Brightness: <br><input type='range' min='10' max='255' value='255' "
          "onchange=\"fetch('/setBrightness?v='+this.value)\">";
  html += "<br><br><a href='/setup' style='color:#7BEF;'>WiFi Config</a>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleToggleTheme() {
  isDarkMode = !isDarkMode;
  applyTheme();
  server.send(200, "text/plain", "OK");
}

void handleSetBrightness() {
  if (server.hasArg("v")) {
    int v = server.arg("v").toInt();
    ledcWrite(TFT_BL, v);
  }
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);

  // 0. File System
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS Mount Failed");
  }

  // Backlight Setup (LEDC API for Core 3.x)
  ledcAttach(TFT_BL, PWM_FREQ, PWM_RES);
  ledcWrite(TFT_BL, 255); // Full brightness initially

  // 1. Initial Screen Feedback
  tft.init();
  tft.invertDisplay(false); // Normal colors (set true if colors are negative)
  tft.setRotation(0);
  tft.fillScreen(0x0000);
  tft.setTextColor(0xFFFF);

  // 2. WiFi Connection
  if (!WiFi.config(local_IP, gateway, subnet, primaryDNS, secondaryDNS)) {
    Serial.println("STA Failed to configure");
  }

  WiFi.begin(ssid, password);
  int retry = 0;
  tft.drawCentreString("CONNECTING WIFI...", 120, 150, 2);
  while (WiFi.status() != WL_CONNECTED && retry < 15) {
    delay(500);
    Serial.print(".");
    retry++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());

    // mDNS setup
    if (MDNS.begin("espmonitor"))
      Serial.println("mDNS started");
    tft.fillScreen(0x0000);
    tft.setTextColor(COLOR_GREEN);
    tft.drawCentreString("CONNECTED!", 120, 150, 2);
    tft.setTextColor(0xFFFF);
    tft.drawCentreString("espmonitor.local", 120, 180, 2);
    tft.drawCentreString(WiFi.localIP().toString(), 120, 200, 2);
    delay(2000);

    // Register Web Dashboard Routes
    server.on("/", handleDashboard);
    server.on("/toggleTheme", handleToggleTheme);
    server.on("/setBrightness", handleSetBrightness);
    server.on("/setup", handleRoot); // WiFi config still accessible
    server.on("/save", handleSave);
    server.on("/upload", handleUpload);
    server.on("/doUpload", HTTP_POST, []() {}, handleDoUpload);
    server.begin();

    // NTP Setup
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);
    Serial.println("NTP Configured");
  } else {
    Serial.println("\nWiFi connection failed! Starting AP mode.");
    // AP Mode fallback
    WiFi.softAP("ESP32-MONITOR-SETUP");
    tft.fillScreen(0x001F); // Blue
    tft.drawCentreString("WIFI FAILED!", 120, 100, 2);
    tft.drawCentreString("CONNECT TO:", 120, 140, 2);
    tft.setTextColor(COLOR_ORANGE);
    tft.drawCentreString("ESP32-MONITOR-SETUP", 120, 170, 2);
    tft.setTextColor(0xFFFF);
    tft.drawCentreString("THEN GO TO 192.168.4.1", 120, 210, 1);

    server.on("/", handleRoot);
    server.on("/save", handleSave);
    server.begin();
    while (1) {
      server.handleClient();
      delay(10);
    } // Wait for config
  }

  // 3. UDP Start
  udp.begin(localPort);

  // 4. Peripherals
  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  touchscreen.setRotation(0);

  applyTheme();
}

void applyTheme() {
  if (isDarkMode) {
    cur_bg = 0x0000;
    cur_card = 0x1125;
    cur_text = 0xFFFF;
    cur_subtext = 0x7BEF;
  } else {
    cur_bg = 0xF77E;
    cur_card = 0xFFFF;
    cur_text = 0x10E4;
    cur_subtext = 0x8410;
  }

  if (activeScreen == SCREEN_GIF) {
    tft.fillScreen(0x0000); // Black background for GIF
  } else {
    tft.fillScreen(cur_bg);
    old_weather = "";
    old_song[0] = '\0';
    o_cpu = -1;
    o_gpu = -1;
    o_ram_p = -1;
    o_time = "";
    o_date = "";
    drawStaticUI();
    updateDisplay();
  }
}

void drawCard(int x, int y, int w, int h, String title) {
  tft.fillRoundRect(x, y, w, h, 10, cur_card);
  if (title != "") {
    tft.setTextColor(cur_subtext);
    tft.setTextSize(1);
    tft.drawString(title, x + 12, y + 10);
  }
}

void drawStaticUI() {
  // Header
  tft.setTextColor(cur_text);
  tft.setTextSize(2);
  tft.drawString("SYSTEM", 15, 8);
  tft.drawString("MONITOR", 15, 26);
  tft.fillRoundRect(15, 48, 30, 4, 2, COLOR_BLUE);

  // Top Icons (Header)
  // 1. Lamp Icon (Theme)
  int lampX = 175, lampY = 12;
  uint16_t lampBoxCol = isDarkMode ? 0x3186 : 0x7BEF;
  tft.fillRoundRect(lampX, lampY, 26, 26, 4, lampBoxCol);
  drawVectorIcon(lampX, lampY, isDarkMode ? 1 : 0, 0xFFFF);

  // 2. Screen Icon (Mode)
  int scrX = 205, scrY = 12;
  tft.fillRoundRect(scrX, scrY, 26, 26, 4,
                    activeScreen == SCREEN_GIF ? COLOR_ORANGE : 0x3186);
  drawVectorIcon(scrX, scrY, activeScreen == SCREEN_GIF ? 3 : 2, 0xFFFF);

  // Cards placement (Strict Grid)
  drawCard(10, 60, 220, 60, "CPU");
  drawCard(10, 125, 220, 60, "GPU");
  drawCard(10, 190, 220, 45, "");  // RAM (Dynamic title)
  drawCard(10, 240, 110, 35, "");  // Weather (No Title)
  drawCard(125, 240, 105, 35, ""); // Media (No Title)
  drawCard(10, 280, 220, 35, "");  // Clock/Date
}

void updateBrightness() {
  if (cur_time == o_time)
    return;
  int hour = cur_time.substring(0, 2).toInt();
  if (hour >= 22 || hour < 6) {
    ledcWrite(TFT_BL, 40);
  } else {
    ledcWrite(TFT_BL, 255);
  }
}

void updateDisplay() {
  updateBrightness();

  // CPU
  if (cpu_usage != o_cpu || cpu_temp != o_ctemp) {
    tft.setTextColor(cur_text, cur_card);
    tft.setTextSize(2);
    tft.drawRightString(String(cpu_usage) + "%", 218, 70, 1);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_BLUE, cur_card);
    tft.drawString(String(cpu_temp) + " " + (char)247 + "C", 22, 100);
    o_cpu = cpu_usage;
    o_ctemp = cpu_temp;
  }

  // GPU
  if (gpu_usage != o_gpu || gpu_temp != o_gtemp) {
    tft.setTextColor(cur_text, cur_card);
    tft.setTextSize(2);
    tft.drawRightString(String(gpu_usage) + "%", 218, 135, 1);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_GREEN, cur_card);
    tft.drawString(String(gpu_temp) + " " + (char)247 + "C", 22, 165);
    o_gpu = gpu_usage;
    o_gtemp = gpu_temp;
  }

  // RAM
  if (ram_usage != o_ram_p || ram_used != o_ram_u || ram_total != o_ram_t) {
    tft.setTextColor(cur_subtext, cur_card);
    tft.setTextSize(1);
    tft.drawString("RAM " + String(ram_used, 1) + "/" + String(ram_total) +
                       " " + "GB",
                   22, 200);
    tft.setTextColor(cur_text, cur_card);
    tft.drawRightString(String(ram_usage) + "%", 218, 200, 1);
    int ramX = 22, ramY = 218, ramW = 196, ramH = 6;
    tft.fillRoundRect(ramX, ramY, ramW, ramH, 3, cur_bg);
    tft.fillRoundRect(ramX, ramY, map(ram_usage, 0, 100, 0, ramW), ramH, 3,
                      COLOR_PURPLE);
    o_ram_p = ram_usage;
    o_ram_u = ram_used;
    o_ram_t = ram_total;
  }

  // WEATHER (Smart Redraw)
  if (weather_temp != old_weather) {
    tft.fillRoundRect(12, 242, 106, 31, 8, cur_card);
    tft.setTextColor(cur_text, cur_card);
    tft.setTextSize(1);
    tft.drawString(weather_temp + " " + (char)247 + "C", 22, 253, 1);
    old_weather = weather_temp;
  }

  // MEDIA (Smart Redraw)
  if (strcmp(song_name, old_song) != 0) {
    tft.fillRoundRect(127, 242, 101, 31, 8, cur_card);
    tft.setTextColor(cur_text, cur_card);
    tft.drawString(song_name, 137, 253, 1);
    strncpy(old_song, song_name, sizeof(old_song));
  }

  // CLOCK
  if (cur_time != o_time || cur_date != o_date) {
    tft.fillRoundRect(12, 282, 216, 31, 8, cur_card);
    tft.setTextColor(cur_subtext, cur_card);
    tft.drawString(cur_date, 22, 292);
    tft.setTextColor(cur_text, cur_card);
    tft.drawRightString(cur_time, 218, 292, 1);
    o_time = cur_time;
    o_date = cur_date;
  }
}

void checkTouch() {
  if (touchscreen.touched()) {
    if (activeScreen == SCREEN_GIF) {
      activeScreen = SCREEN_DASH;
      applyTheme();
      delay(300);
      return;
    }
    TS_Point p = touchscreen.getPoint();
    int tx = map(p.x, 200, 3700, 0, SCREEN_WIDTH);
    int ty = map(p.y, 240, 3800, 0, SCREEN_HEIGHT);

    // Theme Icon (Lamp) - Around 175,12
    if (tx > 170 && tx < 200 && ty < 50) {
      isDarkMode = !isDarkMode;
      applyTheme();
      delay(300);
    }
    // Screen Icon (Mode) - Around 205,12
    if (tx > 200 && tx < 235 && ty < 50) {
      activeScreen = (activeScreen == SCREEN_DASH) ? SCREEN_GIF : SCREEN_DASH;
      if (activeScreen == SCREEN_GIF) {
        gif.begin(LITTLE_ENDIAN_PIXELS);
      }
      applyTheme();
      delay(300);
    }
  }
}

void parseData(char *data) {
  auto getParam = [&](const char *key, char *target, int maxLen) {
    char searchKey[16];
    snprintf(searchKey, sizeof(searchKey), "%s:", key);
    char *p = strstr(data, searchKey);
    if (p) {
      p += strlen(searchKey);
      char *comma = strchr(p, ',');
      char *nl = strchr(p, '\n');
      char *end = (comma && (!nl || comma < nl)) ? comma : nl;
      int len = end ? (end - p) : strlen(p);
      if (len >= maxLen)
        len = maxLen - 1;
      strncpy(target, p, len);
      target[len] = '\0';
    }
  };

  char buf[64];
  getParam("CPU", buf, 64);
  if (buf[0])
    cpu_usage = atoi(buf);
  getParam("CTEMP", buf, 64);
  if (buf[0])
    cpu_temp = atoi(buf);
  getParam("GPU", buf, 64);
  if (buf[0])
    gpu_usage = atoi(buf);
  getParam("GTEMP", buf, 64);
  if (buf[0])
    gpu_temp = atoi(buf);
  getParam("RAM", buf, 64);
  if (buf[0])
    ram_usage = atoi(buf);
  getParam("RAM_U", buf, 64);
  if (buf[0])
    ram_used = atof(buf);
  getParam("RAM_T", buf, 64);
  if (buf[0])
    ram_total = atoi(buf);

  /*
  getParam("TIME", buf, 64);
  if (buf[0])
    cur_time = String(buf);
  getParam("DATE", buf, 64);
  if (buf[0])
    cur_date = String(buf);
  */
  getParam("WX", buf, 64);
  if (buf[0])
    weather_temp = String(buf);
  getParam("SONG", buf, 64);
  if (buf[0])
    strncpy(song_name, buf, sizeof(song_name) - 1);

  updateDisplay();
}

void loop() {
  if (activeScreen == SCREEN_GIF) {
    if (gif.open(GIF_PATH, GIFOpenFile, GIFCloseFile, GIFReadFile, GIFSeekFile,
                 GIFDraw)) {
      gif_dx = (SCREEN_WIDTH - gif.getCanvasWidth()) / 2;
      gif_dy = (SCREEN_HEIGHT - gif.getCanvasHeight()) / 2;
      tft.setSwapBytes(true); // Fix GIF colors
      while (activeScreen == SCREEN_GIF) {
        if (!gif.playFrame(true, NULL)) {
          gif.reset(); // Loop GIF
        }
        server.handleClient();
        checkTouch();
        yield();
      }
      tft.setSwapBytes(false); // Restore for UI
      gif.close();
    } else {
      // Fallback if GIF fails to open
      tft.setTextColor(0xF800);
      tft.drawCentreString("NO GIF FOUND", 120, 150, 2);
      server.handleClient();
      checkTouch();
      delay(100);
    }
    return;
  }

  int packetSize = udp.parsePacket();
  if (packetSize > 0) {
    if (packetSize > 511)
      packetSize = 511; // Hard limit
    char pBuf[512];
    int len = udp.read(pBuf, 511);
    if (len > 0) {
      pBuf[len] = 0;
      parseData(pBuf);
    }
  }

  server.handleClient();
  checkTouch();

  // Heartbeat to Serial for debugging
  if (millis() - lastLoopHeartbeat > 2000) {
    Serial.println("Loop Heartbeat: " + String(millis()));
    lastLoopHeartbeat = millis();
  }

  // Update time every second from internal RTC
  if (millis() - lastTimeSync > 1000) {
    updateLocalTime();
    lastTimeSync = millis();
  }

  delay(1); // Anti-starvation yield
}
