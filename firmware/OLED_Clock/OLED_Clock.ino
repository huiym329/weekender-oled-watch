/*
 * XIAO ESP32-C3 + SSD1306 128x64 I2C OLED
 * 功能：北京时间、日期星期、今日进度、周末倒计时，五个页面自动轮播。
 * 接线：OLED GND->GND, VCC->3V3(模块须支持3.3V), SDA->D4, SCL->D5。
 * 复制wifi_config.example.h为wifi_config.h，填写本地Wi-Fi配置。
 * 安装库：U8g2；WiFi/Wire/time 随 ESP32 开发板支持包提供。
 */
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <time.h>
#include <math.h>

// ===== 本地Wi-Fi配置；真实配置不要上传 =====
#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#include "wifi_config.example.h"
#endif

// ===== 一般不需要修改 =====
constexpr uint8_t OLED_SDA = 6;  // GPIO6 = 板上 D4
constexpr uint8_t OLED_SCL = 7;  // GPIO7 = 板上 D5
constexpr uint8_t OLED_ADDRESS = 0x3C; // 少数模块为 0x3D
constexpr long UTC_OFFSET_SECONDS = 8L * 3600L; // 北京时间 UTC+8
constexpr int DAYLIGHT_OFFSET_SECONDS = 0;      // 不使用夏令时
const char* NTP_SERVER_1 = "ntp.aliyun.com";
const char* NTP_SERVER_2 = "time.cloudflare.com";
const char* NTP_SERVER_3 = "pool.ntp.org";

// 数字15秒、指针10秒、日期5秒、今日进度8秒、周末倒计时8秒。
const uint32_t PAGE_DURATION_MS[] = {15000UL, 10000UL, 5000UL, 8000UL, 8000UL};
constexpr uint8_t PAGE_COUNT = sizeof(PAGE_DURATION_MS) / sizeof(PAGE_DURATION_MS[0]);
constexpr uint32_t WIFI_RETRY_MS = 30000UL;
constexpr uint32_t NTP_RETRY_MS = 60000UL;
constexpr uint32_t DRAW_INTERVAL_MS = 200UL;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(
    U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

const char* WEEKDAYS[] = {
    "星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};

bool wifiConfigured = false;
bool wasConnected = false;
bool ntpStarted = false;
bool clockWasReady = false;
volatile uint16_t lastWiFiReason = 0;
volatile bool hotspotAssociated = false;
volatile bool wifiRetryNeeded = false;
int targetHotspotState = 0; // 0未扫描，1找到，-1没找到，-2扫描失败。
int targetHotspotRssi = 0;
int targetHotspotChannel = 0;
uint8_t currentPage = 0;
uint32_t pageStartedAt = 0;
uint32_t lastWiFiAttempt = 0;
uint32_t lastNtpAttempt = 0;
uint32_t lastDrawAt = 0;

// 诊断信息只输出状态与原因码，不打印热点名称或密码。
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    hotspotAssociated = false;
    wifiRetryNeeded = true;
    lastWiFiReason = info.wifi_sta_disconnected.reason;
    Serial.printf("[WiFi] Disconnected, reason=%u\n", static_cast<unsigned int>(lastWiFiReason));
  } else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
    hotspotAssociated = true;
    wifiRetryNeeded = false;
    Serial.println("[WiFi] Associated with hotspot; waiting for DHCP.");
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    hotspotAssociated = true;
    lastWiFiReason = 0;
    Serial.println("[WiFi] DHCP OK; network ready.");
  }
}

void scanTargetHotspot() {
  Serial.println("[WiFi] Scanning 2.4 GHz for configured hotspot...");
  const int count = WiFi.scanNetworks(false, true);
  targetHotspotState = count < 0 ? -2 : -1;
  for (int i = 0; i < count; ++i) {
    if (WiFi.SSID(i) == WIFI_SSID) {
      if (targetHotspotState != 1 || WiFi.RSSI(i) > targetHotspotRssi) {
        targetHotspotRssi = WiFi.RSSI(i);
        targetHotspotChannel = WiFi.channel(i);
      }
      targetHotspotState = 1;
    }
  }
  if (targetHotspotState == 1) {
    Serial.printf("[WiFi] Target found, channel=%d, RSSI=%d dBm\n", targetHotspotChannel, targetHotspotRssi);
  } else if (targetHotspotState == -1) {
    Serial.println("[WiFi] Target NOT found. Check hotspot name, 2.4 GHz, signal, antenna.");
  } else {
    Serial.println("[WiFi] Scan failed. Connection will still be attempted.");
  }
  WiFi.scanDelete();
}

// 英文、数字居中；调用前先选字体。
void centerText(int baseline, const char* text) {
  int x = (128 - static_cast<int>(u8g2.getStrWidth(text))) / 2;
  u8g2.drawStr(x > 0 ? x : 0, baseline, text);
}

// 中文使用UTF-8和内置中文字库，不需要另外下载字体文件。
void chineseText(int x, int baseline, const char* text) {
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.drawUTF8(x, baseline, text);
}

void centerChinese(int baseline, const char* text) {
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  int x = (128 - static_cast<int>(u8g2.getUTF8Width(text))) / 2;
  u8g2.drawUTF8(x > 0 ? x : 0, baseline, text);
}

void startNtp(uint32_t now) {
  // 异步校时：不会一直卡在等待网络的循环里。
  configTime(UTC_OFFSET_SECONDS, DAYLIGHT_OFFSET_SECONDS,
             NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
  ntpStarted = true;
  lastNtpAttempt = now;
  Serial.println("NTP requested. Waiting for real time...");
}

void serviceNetwork(uint32_t now, bool clockReady) {
  if (!wifiConfigured) return;
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    Serial.println("Wi-Fi connected.");
    startNtp(now);
  }
  if (!connected && wasConnected) {
    Serial.println("Wi-Fi disconnected. Clock continues if already synced.");
    lastWiFiAttempt = now;
  }
  wasConnected = connected;

  // 仅在收到失败事件后重试，不打断正在关联或正在获取IP的连接。
  // 与setup中的setAutoReconnect(false)配套，避免两套重连逻辑竞争。
  if (!connected && !hotspotAssociated && wifiRetryNeeded &&
      static_cast<uint32_t>(now - lastWiFiAttempt) >= WIFI_RETRY_MS) {
    lastWiFiAttempt = now;
    wifiRetryNeeded = false;
    const bool accepted = WiFi.reconnect();
    // 如请求未能发起，保留重试资格；不额外制造断线事件。
    if (!accepted) wifiRetryNeeded = true;
    Serial.println("Retrying Wi-Fi...");
  }
  if (connected && !clockReady && ntpStarted &&
      static_cast<uint32_t>(now - lastNtpAttempt) >= NTP_RETRY_MS) {
    startNtp(now);
  }
}

void drawWaiting(uint32_t now) {
  u8g2.clearBuffer();
  centerChinese(13, "等待网络校时");
  u8g2.drawHLine(4, 18, 120);
  u8g2.setFont(u8g2_font_6x12_tf);
  if (!wifiConfigured) {
    centerText(34, "Set WIFI_SSID");
    centerText(49, "and WIFI_PASSWORD");
  } else if (WiFi.status() != WL_CONNECTED) {
    centerText(31, "Connecting Wi-Fi...");
    char status[24];
    if (targetHotspotState == 1) {
      snprintf(status, sizeof(status), "AP CH%d %ddBm", targetHotspotChannel, targetHotspotRssi);
    } else if (targetHotspotState == -1) {
      snprintf(status, sizeof(status), "AP not seen (2.4G)");
    } else {
      snprintf(status, sizeof(status), "AP scan pending/fail");
    }
    centerText(43, status);
    const uint16_t reason = lastWiFiReason;
    if (reason) snprintf(status, sizeof(status), "WiFi reason: %u", static_cast<unsigned int>(reason));
    else snprintf(status, sizeof(status), "WiFi reason: pending");
    centerText(54, status);
  } else {
    centerText(34, "Wi-Fi OK. NTP wait");
    centerText(49, "Internet required");
  }
  char line[24];
  snprintf(line, sizeof(line), "UP %lus  RETRY AUTO", static_cast<unsigned long>(now / 1000UL));
  centerText(63, line);
  u8g2.sendBuffer();
}

void drawDigital(const struct tm& t) {
  centerChinese(12, "北京时间");
  char text[24];
  snprintf(text, sizeof(text), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  u8g2.setFont(u8g2_font_logisoso24_tn);
  // 较宽的字符串自动换小一档字体，避免秒数在右侧被裁掉。
  if (u8g2.getStrWidth(text) > 124) u8g2.setFont(u8g2_font_logisoso20_tn);
  centerText(43, text);
  snprintf(text, sizeof(text), "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr(5, 62, text);
  chineseText(88, 62, WEEKDAYS[t.tm_wday]);
}

// 0份指向12点，15份指向3点；一圈共60份。
void drawHand(float units, int length) {
  constexpr float radiansPerUnit = 6.28318530718f / 60.0f;
  const float angle = units * radiansPerUnit - 1.57079632679f;
  int x = 31 + static_cast<int>(lroundf(cosf(angle) * length));
  int y = 32 + static_cast<int>(lroundf(sinf(angle) * length));
  u8g2.drawLine(31, 32, x, y);
}

void drawAnalog(const struct tm& t) {
  u8g2.drawCircle(31, 32, 29);
  for (int i = 0; i < 12; ++i) {
    const float angle = i * 0.5235987756f - 1.57079632679f;
    int inner = (i % 3 == 0) ? 23 : 26;
    u8g2.drawLine(31 + static_cast<int>(lroundf(cosf(angle) * inner)),
                  32 + static_cast<int>(lroundf(sinf(angle) * inner)),
                  31 + static_cast<int>(lroundf(cosf(angle) * 28)),
                  32 + static_cast<int>(lroundf(sinf(angle) * 28)));
  }
  drawHand((t.tm_hour % 12) * 5.0f + t.tm_min / 12.0f, 14);
  drawHand(t.tm_min + t.tm_sec / 60.0f, 21);
  drawHand(t.tm_sec, 25);
  u8g2.drawDisc(31, 32, 2);
  chineseText(70, 14, "北京时间");
  char text[16];
  u8g2.setFont(u8g2_font_6x12_tf);
  snprintf(text, sizeof(text), "%02d-%02d", t.tm_mon + 1, t.tm_mday);
  u8g2.drawStr(79, 30, text);
  chineseText(76, 45, WEEKDAYS[t.tm_wday]);
  u8g2.setFont(u8g2_font_6x12_tf);
  snprintf(text, sizeof(text), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  u8g2.drawStr(72, 62, text);
}

void drawCalendar(const struct tm& t) {
  char text[40];
  centerChinese(12, "日期与星期");
  u8g2.drawHLine(4, 17, 120);
  snprintf(text, sizeof(text), "%04d年%02d月%02d日", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  centerChinese(34, text);
  centerChinese(51, WEEKDAYS[t.tm_wday]);
  // 日期页不显示网络状态。
}

// 北京时间当天已过秒数：00:00:00为0，23:59:59为86399。
uint32_t secondsToday(const struct tm& t) {
  return static_cast<uint32_t>(t.tm_hour) * 3600UL +
         static_cast<uint32_t>(t.tm_min) * 60UL + t.tm_sec;
}

// 通用进度条：总宽120像素，值限制到0..total，避免越界。
void drawProgress(uint32_t value, uint32_t total) {
  constexpr uint16_t innerWidth = 116;
  u8g2.drawRFrame(4, 36, 120, 10, 2);
  if (total == 0) return;
  if (value > total) value = total;
  uint16_t filled = static_cast<uint16_t>(
      (static_cast<uint64_t>(value) * innerWidth) / total);
  if (filled > 0) u8g2.drawBox(6, 38, filled, 6);
}

void drawDayProgress(const struct tm& t) {
  centerChinese(12, "今天已过去");
  const uint32_t elapsed = secondsToday(t);
  // 截断到一位小数，午夜前不会因四舍五入提前显示100%。
  const uint32_t tenths = elapsed * 1000UL / 86400UL;
  char text[16];
  snprintf(text, sizeof(text), "%lu.%lu%%",
           static_cast<unsigned long>(tenths / 10UL),
           static_cast<unsigned long>(tenths % 10UL));
  u8g2.setFont(u8g2_font_helvB14_tf);
  centerText(31, text);
  drawProgress(elapsed, 86400UL);

  // 结合一天中的时段显示一句话，每句控制在屏幕宽度内。
  const char* message;
  if (t.tm_hour < 6) message = "夜深了，早点休息";
  else if (t.tm_hour < 12) message = "新的一天，开个好头";
  else if (t.tm_hour < 18) message = "半天已过，继续加油";
  else if (t.tm_hour < 22) message = "天快黑了，别卷太晚";
  else message = "今日辛苦，早点休息";
  centerChinese(62, message);
}

void drawWeekend(const struct tm& t) {
  // tm_wday: 周日0、周一1、...、周六6。
  // 转成周一0、...、周日6，周六与周日均视为周末。
  const uint8_t mondayIndex = (t.tm_wday + 6) % 7;
  if (mondayIndex >= 5) {
    centerChinese(12, "周末进行中");
    centerChinese(29, "今天就是周末");
    drawProgress(1, 1);
    centerChinese(62, t.tm_wday == 6 ? "快乐开机，烦恼关机" : "周日也要好好放松");
    return;
  }

  centerChinese(12, "距离周末");
  char text[24];
  // 按日历天数计算：周一5天、周二4天、...、周五1天。
  snprintf(text, sizeof(text), "还有 %u 天", static_cast<unsigned int>(5 - mondayIndex));
  centerChinese(29, text);
  // 周一00:00为空，周六00:00满格；工作日内随时间连续增长。
  const uint32_t elapsed = static_cast<uint32_t>(mondayIndex) * 86400UL + secondsToday(t);
  drawProgress(elapsed, 5UL * 86400UL);

  const char* messages[] = {
      "周一启动，慢慢加载", "周二稳住，持续输出", "翻过周三，胜利在望",
      "再坚持下，快乐将至", "周五已到，快乐预热"};
  centerChinese(62, messages[mondayIndex]);
}

void setup() {
  Serial.begin(115200); // 不等待串口，拔掉电脑串口窗口也能运行。
  Wire.begin(OLED_SDA, OLED_SCL);
  u8g2.setI2CAddress(OLED_ADDRESS << 1); // U8g2使用左移一位的地址。
  u8g2.begin();
  u8g2.setContrast(160);

  wifiConfigured = WIFI_SSID[0] != '\0' && strcmp(WIFI_SSID, "YOUR_WIFI_NAME") != 0;
  if (wifiConfigured) {
    WiFi.mode(WIFI_STA);
    drawWaiting(millis());
    scanTargetHotspot();
    WiFi.onEvent(onWiFiEvent);
    WiFi.setAutoReconnect(false); // 统一由serviceNetwork在失败后重试。
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lastWiFiAttempt = millis();
    Serial.println("Connecting to configured Wi-Fi (2.4 GHz)...");
  } else {
    Serial.println("Please configure wifi_config.h, then upload again.");
  }
  drawWaiting(millis());
}

void loop() {
  const uint32_t now = millis();
  struct tm localTime = {};
  // 超时设为0，尚未校时也不会每次卡住5秒。
  const bool clockReady = getLocalTime(&localTime, 0);
  serviceNetwork(now, clockReady);

  if (clockReady && !clockWasReady) {
    currentPage = 0;
    pageStartedAt = now;
    Serial.println("Clock ready: Beijing time UTC+8.");
  }
  clockWasReady = clockReady;
  if (clockReady && static_cast<uint32_t>(now - pageStartedAt) >= PAGE_DURATION_MS[currentPage]) {
    currentPage = (currentPage + 1) % PAGE_COUNT;
    pageStartedAt = now;
  }
  if (static_cast<uint32_t>(now - lastDrawAt) >= DRAW_INTERVAL_MS) {
    lastDrawAt = now;
    if (!clockReady) {
      drawWaiting(now);
    } else {
      u8g2.clearBuffer();
      if (currentPage == 0) drawDigital(localTime);
      else if (currentPage == 1) drawAnalog(localTime);
      else if (currentPage == 2) drawCalendar(localTime);
      else if (currentPage == 3) drawDayProgress(localTime);
      else drawWeekend(localTime);
      u8g2.sendBuffer();
    }
  }
  delay(10);
}
