#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Update.h>

#include "display.h"
#include "web_page.h"

namespace {

constexpr char FIRMWARE_VERSION[] = "0.5.2";
constexpr char AP_PASSWORD[] = "deskbot-setup";
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr int TOUCH_PIN = 13;
constexpr uint32_t TOUCH_DEBOUNCE_MS = 70;
constexpr uint32_t TOUCH_LONG_PRESS_MS = 700;
constexpr uint32_t PET_FRAME_MS = 2500;
constexpr uint8_t PAGE_COUNT = 10;
constexpr uint8_t SCREENSAVER_EYES = 0;
constexpr uint8_t SCREENSAVER_CLOCK = 1;
constexpr uint8_t SCREENSAVER_MOCHI_CLOCK = 2;
constexpr uint8_t CLOCK_STYLE_MODERN = 0;
constexpr uint8_t CLOCK_STYLE_SEGMENT = 1;
constexpr uint8_t CLOCK_STYLE_TERMINAL = 2;
constexpr uint8_t CLOCK_STYLE_FLIP = 3;
constexpr uint8_t CLOCK_STYLE_MAX = CLOCK_STYLE_FLIP;
constexpr uint32_t MOCHI_FACE_MS = 2800;
constexpr uint8_t MOCHI_FACE_COUNT = 24;

struct Config {
  String ssid;
  String password;
  String youtubeKey;
  String youtubeChannel;
  String openaiKey;
  String timezone = "WIB-7";
  String currency = "usd";
  float latitude = -6.200000f;
  float longitude = 106.816666f;
  uint8_t brightness = 180;
  uint16_t refreshSeconds = 300;
  bool showBtc = true;
  bool showYoutube = true;
  bool showAi = true;
  bool showWeather = true;
  bool showSystem = true;
  String bridgeToken;
  String otaPassword;
  String pageOrder = "0123456789";
  uint8_t focusWorkMinutes = 25;
  uint8_t focusBreakMinutes = 5;
  bool showFocus = true;
  bool showPet = true;
  bool showRemote = true;
  bool showNotice = true;
  uint16_t screensaverSeconds = 60;
  uint8_t screensaverMode = SCREENSAVER_CLOCK;
  uint8_t clockStyle = CLOCK_STYLE_MODERN;
  bool showScreensaver = true;
  bool darkMode = true;
};

struct Metrics {
  bool btcValid = false;
  double btcPrice = 0;
  double btcChange = 0;

  bool youtubeValid = false;
  uint64_t youtubeSubscribers = 0;
  uint64_t youtubeViews = 0;
  uint64_t youtubeLatestLikes = 0;
  bool youtubeLatestLikesValid = false;
  String youtubeError;
  bool aiValid = false;
  double aiDailyCost = 0;

  bool weatherValid = false;
  double temperature = 0;
  int humidity = 0;
  int weatherCode = -1;

  String lastError;
  uint32_t lastUpdated = 0;
  bool remoteValid = false;
  double pcCpuPercent = 0;
  double pcMemoryPercent = 0;
  double pcGpuPercent = 0;
  bool pcGpuValid = false;
  String aiStatus;
  double aiUsed = 0;
  double aiLimit = 0;
  bool roomValid = false;
  double roomTemperature = 0;
  int roomHumidity = 0;
  int roomAqi = -1;
  String homeStatus;
  String musicTitle;
  String musicArtist;
  String taskText;

  bool noticeValid = false;
  String noticeTitle;
  String noticeText;
  uint32_t noticeUntil = 0;
};

Config config;
Metrics metrics;
WebServer server(80);
int lastFetchStatus = 0;
String lastFetchFailure;
deskbot::Display lcd;
String apSsid;
bool setupMode = false;
uint32_t nextFetchAt = 0;
uint8_t activePage = 0;
bool touchPressed = false;
uint32_t touchStartedAt = 0;
uint32_t touchEdgeAt = 0;
bool displayDirty = true;
bool dashboardRemoteDirty = false;
int lastRenderedMinute = -1;
bool wifiScreenDrawn = false;
bool touchLongTriggered = false;
uint32_t nextPetFrameAt = 0;
bool otaReady = false;
enum FocusState : uint8_t { FOCUS_IDLE, FOCUS_WORK, FOCUS_BREAK };
FocusState focusState = FOCUS_IDLE;
uint32_t focusEndsAt = 0;
uint32_t lastFocusRenderSecond = 0;
uint32_t lastActivityAt = 0;
uint32_t nextMochiFaceAt = 0;
uint8_t mochiFace = 0;
bool screensaverActive = false;
bool screensaverCanvasDrawn = false;
int lastClockSecond = -1;
bool wokeFromScreensaver = false;
String renderedClockTime;
String renderedClockSecond;
String renderedClockDate;
uint8_t renderedClockStyle = 255;
String renderedClockRemote;
bool webOtaUploadStarted = false;
bool webOtaUploadComplete = false;
String webOtaUploadError;


void drawRobotEyes(bool fullFrame, bool showClock);
void drawDigitalClockScreensaver(bool fullFrame);

uint16_t color(uint8_t r, uint8_t g, uint8_t b) {
  if (!config.darkMode) {
    if (r == 9 && g == 17 && b == 28) return lcd.color565(245, 248, 252);
    if (r == 7 && g == 13 && b == 24) return lcd.color565(245, 248, 252);
    if (r == 82 && g == 225 && b == 208) return lcd.color565(0, 137, 123);
    if (r == 140 && g == 164 && b == 184) return lcd.color565(92, 108, 120);
    if (r == 234 && g == 244 && b == 255) return lcd.color565(24, 35, 48);
    if (r == 247 && g == 189 && b == 85) return lcd.color565(171, 102, 0);
    if (r == 255 && g == 119 && b == 119) return lcd.color565(190, 40, 40);
    if (r == 39 && g == 68 && b == 90) return lcd.color565(190, 205, 215);
    if (r == 117 && g == 235 && b == 190) return lcd.color565(0, 125, 84);
    if (r == 111 && g == 180 && b == 255) return lcd.color565(24, 94, 170);
    if (r == 30 && g == 58 && b == 79) return lcd.color565(190, 205, 215);
  }
  return lcd.color565(r, g, b);
}

String htmlEscape(const String &input) {
  String output;
  output.reserve(input.length() + 8);
  for (size_t i = 0; i < input.length(); ++i) {
    switch (input[i]) {
      case '&': output += "&amp;"; break;
      case '<': output += "&lt;"; break;
      case '>': output += "&gt;"; break;
      case '\"': output += "&quot;"; break;
      case '\'': output += "&#39;"; break;
      default: output += input[i]; break;
    }
  }
  return output;
}

String checked(bool value) {
  return value ? "checked" : "";
}
const char *clockStyleName() {
  switch (config.clockStyle) {
    case CLOCK_STYLE_SEGMENT: return "segment";
    case CLOCK_STYLE_TERMINAL: return "terminal";
    case CLOCK_STYLE_FLIP: return "flip";
    default: return "modern";
  }
}

void normalizeConfig() {
  config.currency.toLowerCase();
  if (config.currency != "usd" && config.currency != "idr" &&
      config.currency != "eur" && config.currency != "sgd") {
    config.currency = "usd";
  }
  if (config.refreshSeconds < 60) config.refreshSeconds = 60;
  if (config.refreshSeconds > 3600) config.refreshSeconds = 3600;
  if (config.brightness < 10) config.brightness = 10;
  if (config.brightness > 255) config.brightness = 255;
  if (config.latitude < -90 || config.latitude > 90) config.latitude = -6.2f;
  if (config.longitude < -180 || config.longitude > 180) config.longitude = 106.816666f;
  if (config.timezone.isEmpty()) config.timezone = "WIB-7";
  if (config.focusWorkMinutes < 1 || config.focusWorkMinutes > 120) config.focusWorkMinutes = 25;
  if (config.focusBreakMinutes < 1 || config.focusBreakMinutes > 60) config.focusBreakMinutes = 5;
  if (config.screensaverSeconds > 3600) config.screensaverSeconds = 60;
  if (config.screensaverMode > SCREENSAVER_MOCHI_CLOCK) config.screensaverMode = SCREENSAVER_CLOCK;
  if (config.clockStyle > CLOCK_STYLE_MAX) config.clockStyle = CLOCK_STYLE_MODERN;
  String cleaned;
  bool seen[PAGE_COUNT] = {};
  for (size_t i = 0; i < config.pageOrder.length(); ++i) {
    const char page = config.pageOrder[i];
    if (page >= '0' && page < '0' + PAGE_COUNT && !seen[page - '0']) {
      cleaned += page;
      seen[page - '0'] = true;
    }
  }
  if (!seen[0]) cleaned = "0" + cleaned;
  config.pageOrder = cleaned;
}

void loadConfig() {
  Preferences prefs;
  prefs.begin("deskbot", true);
  config.ssid = prefs.getString("ssid", "");
  config.password = prefs.getString("pass", "");
  config.youtubeKey = prefs.getString("yt_key", "");
  config.youtubeChannel = prefs.getString("yt_chan", "");
  config.openaiKey = prefs.getString("oa_key", "");
  config.bridgeToken = prefs.getString("bridge_token", "");
  config.otaPassword = prefs.getString("ota_pass", "");
  config.pageOrder = prefs.getString("pages", "0123456789");
  config.focusWorkMinutes = prefs.getUChar("focus_work", 25);
  config.focusBreakMinutes = prefs.getUChar("focus_break", 5);
  config.timezone = prefs.getString("tz", "WIB-7");
  config.currency = prefs.getString("currency", "usd");
  config.latitude = prefs.getFloat("lat", -6.2f);
  config.longitude = prefs.getFloat("lon", 106.816666f);
  config.brightness = prefs.getUChar("bright", 180);
  config.refreshSeconds = prefs.getUShort("refresh", 300);
  config.showBtc = prefs.getBool("show_btc", true);
  config.showYoutube = prefs.getBool("show_yt", true);
  config.showAi = prefs.getBool("show_ai", true);
  config.showWeather = prefs.getBool("show_wx", true);
  config.showSystem = prefs.getBool("show_sys", true);
  config.showFocus = prefs.getBool("show_focus", true);
  config.showPet = prefs.getBool("show_pet", true);
  config.showRemote = prefs.getBool("show_remote", true);
  config.showNotice = prefs.getBool("show_notice", true);
  config.screensaverSeconds = prefs.getUShort("screen_secs", 60);
  config.screensaverMode = prefs.getUChar("screen_mode", SCREENSAVER_CLOCK);
  config.clockStyle = prefs.getUChar("clock_style", CLOCK_STYLE_MODERN);
  config.showScreensaver = prefs.getBool("screensaver", true);
  config.darkMode = prefs.getBool("dark_mode", true);
  prefs.end();
  normalizeConfig();
}

void saveConfig() {
  Preferences prefs;
  prefs.begin("deskbot", false);
  prefs.putString("ssid", config.ssid);
  prefs.putString("pass", config.password);
  prefs.putString("yt_key", config.youtubeKey);
  prefs.putString("yt_chan", config.youtubeChannel);
  prefs.putString("oa_key", config.openaiKey);
  prefs.putString("bridge_token", config.bridgeToken);
  prefs.putString("ota_pass", config.otaPassword);
  prefs.putString("tz", config.timezone);
  prefs.putString("currency", config.currency);
  prefs.putFloat("lat", config.latitude);
  prefs.putFloat("lon", config.longitude);
  prefs.putUChar("bright", config.brightness);
  prefs.putUShort("refresh", config.refreshSeconds);
  prefs.putString("pages", config.pageOrder);
  prefs.putUChar("focus_work", config.focusWorkMinutes);
  prefs.putUChar("focus_break", config.focusBreakMinutes);
  prefs.putBool("show_btc", config.showBtc);
  prefs.putBool("show_yt", config.showYoutube);
  prefs.putBool("show_ai", config.showAi);
  prefs.putBool("show_wx", config.showWeather);
  prefs.putBool("show_sys", config.showSystem);
  prefs.putBool("show_focus", config.showFocus);
  prefs.putBool("show_pet", config.showPet);
  prefs.putBool("show_remote", config.showRemote);
  prefs.putBool("show_notice", config.showNotice);
  prefs.putUShort("screen_secs", config.screensaverSeconds);
  prefs.putUChar("screen_mode", config.screensaverMode);
  prefs.putUChar("clock_style", config.clockStyle);
  prefs.putBool("screensaver", config.showScreensaver);
  prefs.putBool("dark_mode", config.darkMode);
  prefs.end();
}

String urlEncode(const String &input) {
  const char hex[] = "0123456789ABCDEF";
  String output;
  output.reserve(input.length() + 12);
  for (size_t i = 0; i < input.length(); ++i) {
    const unsigned char c = static_cast<unsigned char>(input[i]);
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      output += static_cast<char>(c);
    } else {
      output += '%';
      output += hex[c >> 4];
      output += hex[c & 0x0F];
    }
  }
  return output;
}

// shortcut: certificate pinning omitted, upgrade before deploying on untrusted Wi-Fi.
bool fetchJson(const String &url, JsonDocument &document, const String &bearer = "") {
  lastFetchStatus = 0;
  lastFetchFailure = "";
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (!http.begin(client, url)) {
    lastFetchFailure = "begin";
    return false;
  }
  http.setTimeout(7000);
  http.useHTTP10(true);
  http.addHeader("Accept", "application/json");
  if (!bearer.isEmpty()) http.addHeader("Authorization", "Bearer " + bearer);

  const int status = http.GET();
  lastFetchStatus = status;
  if (status != HTTP_CODE_OK) {
    lastFetchFailure = "http";
    http.end();
    return false;
  }
  const DeserializationError error = deserializeJson(document, http.getStream());
  http.end();
  if (error) lastFetchFailure = "json";
  return !error;
}

uint64_t jsonCount(JsonVariantConst value) {
  const String text = value.as<String>();
  return strtoull(text.c_str(), nullptr, 10);
}

String compactNumber(double value) {
  if (value >= 1000000000.0) return String(value / 1000000000.0, 1) + "B";
  if (value >= 1000000.0) return String(value / 1000000.0, 1) + "M";
  if (value >= 1000.0) return String(value / 1000.0, 1) + "k";
  return String(static_cast<uint32_t>(value));
}

String formatPrice(double value) {
  String currency = config.currency;
  currency.toUpperCase();
  if (value < 1.0) return currency + " " + String(value, 4);
  if (value < 1000.0) return currency + " " + String(value, 2);
  return currency + " " + compactNumber(value);
}

String formatPercent(double value) {
  return String(value >= 0 ? "+" : "") + String(value, 1) + "%";
}

String formatUptime() {
  const uint32_t seconds = millis() / 1000;
  if (seconds >= 86400) return String(seconds / 86400) + "d";
  if (seconds >= 3600) return String(seconds / 3600) + "h";
  return String(seconds / 60) + "m";
}

const char *weatherName(int code) {
  if (code == 0) return "Clear";
  if (code <= 3) return "Cloud";
  if (code <= 48) return "Fog";
  if (code <= 57) return "Drizzle";
  if (code <= 67) return "Rain";
  if (code <= 77) return "Snow";
  if (code <= 82) return "Showers";
  return "Storm";
}

bool localDayStart(time_t &start) {
  struct tm localTime;
  if (!getLocalTime(&localTime, 1000)) return false;
  localTime.tm_hour = 0;
  localTime.tm_min = 0;
  localTime.tm_sec = 0;
  start = mktime(&localTime);
  return start > 0;
}
bool pageEnabled(uint8_t page) {
  switch (page) {
    case 0: return true;
    case 1: return config.showBtc;
    case 2: return config.showYoutube;
    case 3: return config.showAi;
    case 4: return config.showWeather;
    case 5: return config.showSystem;
    case 6: return config.showFocus;
    case 7: return config.showPet;
    case 8: return config.showRemote;
    case 9: return config.showNotice;
    default: return false;
  }
}

uint8_t firstEnabledPage() {
  for (size_t i = 0; i < config.pageOrder.length(); ++i) {
    const uint8_t page = static_cast<uint8_t>(config.pageOrder[i] - '0');
    if (pageEnabled(page)) return page;
  }
  return 0;
}

uint8_t nextEnabledPage(uint8_t current) {
  if (config.pageOrder.isEmpty()) return 0;
  const int start = config.pageOrder.indexOf(static_cast<char>('0' + current));
  const int length = config.pageOrder.length();
  for (int offset = 1; offset <= length; ++offset) {
    const int position = (start < 0 ? offset - 1 : start + offset) % length;
    const uint8_t page = static_cast<uint8_t>(config.pageOrder[position] - '0');
    if (pageEnabled(page)) return page;
  }
  return current;
}

void wakeScreensaver() {
  lastActivityAt = millis();
  if (!screensaverActive) return;
  screensaverActive = false;
  mochiFace = 0;
  nextMochiFaceAt = 0;
  screensaverCanvasDrawn = false;
  lastClockSecond = -1;
  activePage = 0;
  displayDirty = true;
}

void activatePage(uint8_t page) {
  wakeScreensaver();
  activePage = pageEnabled(page) ? page : firstEnabledPage();
  nextPetFrameAt = activePage == 7 ? millis() + PET_FRAME_MS : 0;
  displayDirty = true;
}

void setNotice(const String &title, const String &message, uint32_t ttlSeconds = 30) {
  wakeScreensaver();
  metrics.noticeTitle = title;
  metrics.noticeText = message;
  metrics.noticeValid = true;
  metrics.noticeUntil = millis() + ttlSeconds * 1000UL;
  displayDirty = true;
}

String focusStateName() {
  if (focusState == FOCUS_WORK) return "WORK";
  if (focusState == FOCUS_BREAK) return "BREAK";
  return "IDLE";
}

String focusCountdown() {
  if (focusState == FOCUS_IDLE) return "00:00";
  const int32_t remaining = static_cast<int32_t>(focusEndsAt - millis());
  const uint32_t seconds = remaining > 0 ? static_cast<uint32_t>(remaining) / 1000UL : 0;
  String output;
  if (seconds / 60 < 10) output += "0";
  output += String(seconds / 60);
  output += ":";
  if (seconds % 60 < 10) output += "0";
  output += String(seconds % 60);
  return output;
}

void startFocusWork() {
  focusState = FOCUS_WORK;
  focusEndsAt = millis() + static_cast<uint32_t>(config.focusWorkMinutes) * 60000UL;
  setNotice("FOCUS", "Work session started", 8);
}

void toggleFocus() {
  if (focusState == FOCUS_IDLE) {
    startFocusWork();
  } else {
    focusState = FOCUS_IDLE;
    focusEndsAt = 0;
    setNotice("FOCUS", "Timer stopped", 8);
  }
}

void updateFocus() {
  if (focusState == FOCUS_IDLE) return;
  if (static_cast<int32_t>(millis() - focusEndsAt) < 0) return;

  if (focusState == FOCUS_WORK) {
    focusState = FOCUS_BREAK;
    focusEndsAt = millis() + static_cast<uint32_t>(config.focusBreakMinutes) * 60000UL;
    setNotice("BREAK", "Work session complete", 15);
  } else {
    focusState = FOCUS_IDLE;
    focusEndsAt = 0;
    setNotice("DONE", "Break complete", 15);
  }
}

void updateNotice() {
  if (metrics.noticeValid && metrics.noticeUntil != 0 &&
      static_cast<int32_t>(millis() - metrics.noticeUntil) >= 0) {
    metrics.noticeValid = false;
    displayDirty = true;
  }
}

void updatePetAnimation() {
  if (activePage != 7 || static_cast<int32_t>(millis() - nextPetFrameAt) < 0) return;
  nextPetFrameAt = millis() + PET_FRAME_MS;
  displayDirty = true;
}
void updateScreensaver() {
  if (!config.showScreensaver || config.screensaverSeconds == 0) return;
  const uint32_t now = millis();
  if (!screensaverActive &&
      now - lastActivityAt >= static_cast<uint32_t>(config.screensaverSeconds) * 1000UL) {
    screensaverActive = true;
    mochiFace = 0;
    nextMochiFaceAt = now + MOCHI_FACE_MS;
    screensaverCanvasDrawn = false;
    lastClockSecond = -1;
    displayDirty = true;
  }
  if (!screensaverActive) return;
  if (config.screensaverMode == SCREENSAVER_CLOCK ||
      config.screensaverMode == SCREENSAVER_MOCHI_CLOCK) {
    struct tm localTime;
    const int second = getLocalTime(&localTime, 10) ? localTime.tm_sec : (now / 1000UL) % 60;
    if (second != lastClockSecond) {
      lastClockSecond = second;
      displayDirty = true;
    }
    if (config.screensaverMode == SCREENSAVER_CLOCK) return;
  }
  if (static_cast<int32_t>(now - nextMochiFaceAt) >= 0) {
    mochiFace = (mochiFace + 1) % MOCHI_FACE_COUNT;
    nextMochiFaceAt = now + MOCHI_FACE_MS;
    displayDirty = true;
  }
}


bool fetchBitcoinFromBinance() {
  if (config.currency != "usd") return false;

  JsonDocument document;
  const String url = "https://data-api.binance.vision/api/v3/ticker/24hr?symbol=BTCUSDT";
  if (!fetchJson(url, document)) return false;

  const double price = document["lastPrice"].as<double>();
  if (price <= 0) return false;
  metrics.btcPrice = price;
  metrics.btcChange = document["priceChangePercent"].as<double>();
  metrics.btcValid = true;
  return true;
}

void fetchBitcoin() {
  JsonDocument document;
  const String url = "https://api.coingecko.com/api/v3/simple/price?ids=bitcoin&vs_currencies=" +
                     urlEncode(config.currency) + "&include_24hr_change=true";
  if (!fetchJson(url, document)) {
    if (fetchBitcoinFromBinance()) return;
    metrics.lastError = "BTC request failed";
    return;
  }

  JsonObject bitcoin = document["bitcoin"].as<JsonObject>();
  const String changeKey = config.currency + "_24h_change";
  if (bitcoin.isNull() || bitcoin[config.currency.c_str()].isNull()) {
    if (fetchBitcoinFromBinance()) return;
    metrics.lastError = "BTC data missing";
    return;
  }
  metrics.btcPrice = bitcoin[config.currency.c_str()].as<double>();
  metrics.btcChange = bitcoin[changeKey].isNull() ? bitcoin["usd_24h_change"].as<double>() :
                      bitcoin[changeKey].as<double>();
  metrics.btcValid = true;
}

void fetchYouTube() {
  metrics.youtubeValid = false;
  metrics.youtubeLatestLikesValid = false;
  metrics.youtubeError = "";
  if (config.youtubeKey.isEmpty() || config.youtubeChannel.isEmpty()) {
    metrics.youtubeError = "not configured";
    metrics.lastError = "YouTube not configured";
    return;
  }

  String selector;
  if (config.youtubeChannel.startsWith("@")) {
    selector = "&forHandle=" + urlEncode(config.youtubeChannel);
  } else {
    selector = "&id=" + urlEncode(config.youtubeChannel);
  }

  JsonDocument channelDocument;
  const String channelUrl = "https://youtube.googleapis.com/youtube/v3/channels?part=statistics,contentDetails" +
                            selector + "&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(channelUrl, channelDocument)) {
    metrics.youtubeError = "channel " + lastFetchFailure + " " + String(lastFetchStatus);
    metrics.lastError = "YouTube channel failed";
    return;
  }

  JsonArray items = channelDocument["items"].as<JsonArray>();
  if (items.isNull() || items.size() == 0) {
    metrics.youtubeError = "channel missing";
    metrics.lastError = "YouTube channel missing";
    return;
  }

  JsonObject channel = items[0];
  JsonObject statistics = channel["statistics"].as<JsonObject>();
  metrics.youtubeSubscribers = jsonCount(statistics["subscriberCount"]);
  metrics.youtubeViews = jsonCount(statistics["viewCount"]);
  metrics.youtubeValid = true;

  const String uploads = channel["contentDetails"]["relatedPlaylists"]["uploads"].as<String>();
  if (uploads.isEmpty()) {
    metrics.youtubeError = "uploads playlist missing";
    return;
  }

  JsonDocument playlistDocument;
  const String playlistUrl = "https://youtube.googleapis.com/youtube/v3/playlistItems?part=contentDetails&playlistId=" +
                             urlEncode(uploads) + "&maxResults=1&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(playlistUrl, playlistDocument)) {
    metrics.youtubeError = "latest video request failed";
    return;
  }
  JsonArray playlistItems = playlistDocument["items"].as<JsonArray>();
  if (playlistItems.isNull() || playlistItems.size() == 0) {
    metrics.youtubeError = "latest video missing";
    return;
  }

  const String videoId = playlistItems[0]["contentDetails"]["videoId"].as<String>();
  if (videoId.isEmpty()) {
    metrics.youtubeError = "latest video id missing";
    return;
  }
  JsonDocument videoDocument;
  const String videoUrl = "https://youtube.googleapis.com/youtube/v3/videos?part=statistics&id=" +
                          urlEncode(videoId) + "&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(videoUrl, videoDocument)) {
    metrics.youtubeError = "latest video stats failed";
    return;
  }
  JsonArray videos = videoDocument["items"].as<JsonArray>();
  if (videos.isNull() || videos.size() == 0) {
    metrics.youtubeError = "latest video stats missing";
    return;
  }
  metrics.youtubeLatestLikes = jsonCount(videos[0]["statistics"]["likeCount"]);
  metrics.youtubeLatestLikesValid = true;
}

void fetchOpenAICost() {
  if (config.openaiKey.isEmpty()) {
    metrics.lastError = "OpenAI not configured";
    return;
  }

  time_t start;
  if (!localDayStart(start)) {
    metrics.lastError = "Clock not ready";
    return;
  }

  const String url = "https://api.openai.com/v1/organization/costs?start_time=" +
                     String(static_cast<long>(start)) + "&bucket_width=1d&limit=1";
  JsonDocument document;
  if (!fetchJson(url, document, config.openaiKey)) {
    metrics.lastError = "OpenAI cost failed";
    return;
  }

  double total = 0;
  JsonArray buckets = document["data"].as<JsonArray>();
  for (JsonObject bucket : buckets) {
    JsonArray results = bucket["results"].as<JsonArray>();
    for (JsonObject result : results) {
      total += result["amount"]["value"].as<double>();
    }
  }
  metrics.aiDailyCost = total;
  metrics.aiValid = true;
}

void fetchWeather() {
  const String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(config.latitude, 6) +
                     "&longitude=" + String(config.longitude, 6) +
                     "&current=temperature_2m,relative_humidity_2m,weather_code&timezone=auto";
  JsonDocument document;
  if (!fetchJson(url, document)) {
    metrics.lastError = "Weather request failed";
    return;
  }

  JsonObject current = document["current"].as<JsonObject>();
  if (current.isNull()) {
    metrics.lastError = "Weather data missing";
    return;
  }
  metrics.temperature = current["temperature_2m"].as<double>();
  metrics.humidity = current["relative_humidity_2m"].as<int>();
  metrics.weatherCode = current["weather_code"].as<int>();
  metrics.weatherValid = true;
}

void refreshMetrics() {
  metrics.lastError = "";
  if (config.showBtc) fetchBitcoin();
  if (config.showYoutube) fetchYouTube();
  if (config.showAi) fetchOpenAICost();
  if (config.showWeather) fetchWeather();
  metrics.lastUpdated = millis();
}
bool bridgeAuthorized() {
  if (config.bridgeToken.isEmpty()) return true;
  return server.hasHeader("X-DeskBot-Token") &&
         server.header("X-DeskBot-Token") == config.bridgeToken;
}

void handleTelemetry() {
  if (!bridgeAuthorized()) {
    server.send(401, "application/json", "{\"error\":\"unauthorized\"}");
    return;
  }

  JsonDocument document;
  const DeserializationError error = deserializeJson(document, server.arg("plain"));
  if (error) {
    server.send(400, "application/json", "{\"error\":\"invalid_json\"}");
    return;
  }

  const bool hadRemote = metrics.remoteValid;
  JsonObjectConst pc = document["pc"].as<JsonObjectConst>();
  if (!pc.isNull()) {
    metrics.pcCpuPercent = pc["cpu_percent"].as<double>();
    metrics.pcMemoryPercent = pc["memory_percent"].as<double>();
    metrics.pcGpuValid = !pc["gpu_percent"].isNull();
    if (metrics.pcGpuValid) metrics.pcGpuPercent = pc["gpu_percent"].as<double>();
  }

  JsonObjectConst ai = document["ai"].as<JsonObjectConst>();
  if (!ai.isNull()) {
    metrics.aiStatus = ai["status"].as<String>();
    metrics.aiUsed = ai["used"].as<double>();
    metrics.aiLimit = ai["limit"].as<double>();
  }

  JsonObjectConst room = document["room"].as<JsonObjectConst>();
  if (!room.isNull()) {
    metrics.roomTemperature = room["temperature"].as<double>();
    metrics.roomHumidity = room["humidity"].as<int>();
    metrics.roomAqi = room["aqi"].isNull() ? -1 : room["aqi"].as<int>();
    metrics.roomValid = true;
  }

  JsonObjectConst home = document["home"].as<JsonObjectConst>();
  if (!home.isNull()) metrics.homeStatus = home["status"].as<String>();

  JsonObjectConst music = document["music"].as<JsonObjectConst>();
  if (!music.isNull()) {
    metrics.musicTitle = music["title"].as<String>();
    metrics.musicArtist = music["artist"].as<String>();
  }

  JsonObjectConst task = document["task"].as<JsonObjectConst>();
  if (!task.isNull()) metrics.taskText = task["text"].as<String>();

  JsonObjectConst notice = document["notification"].as<JsonObjectConst>();
  if (!notice.isNull()) {
    const String title = notice["title"].as<String>();
    const String message = notice["message"].as<String>();
    uint32_t ttl = notice["ttl"].as<uint32_t>();
    if (ttl < 5) ttl = 30;
    if (ttl > 3600) ttl = 3600;
    setNotice(title.isEmpty() ? "NOTICE" : title, message, ttl);
    if (config.showNotice) activatePage(9);
  }

  metrics.remoteValid = true;
  metrics.lastUpdated = millis();
  if (screensaverActive || activePage != 0 || !hadRemote) {
    displayDirty = true;
  } else {
    dashboardRemoteDirty = true;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}


void drawSetupScreen() {
  const uint16_t bg = color(9, 17, 28);
  const uint16_t cyan = color(82, 225, 208);
  const uint16_t muted = color(140, 164, 184);
  lcd.fillScreen(bg);
  lcd.setTextColor(cyan, bg);
  lcd.setTextSize(2);
  lcd.drawString("SETUP", 4, 4);
  lcd.setTextSize(1);
  lcd.setTextColor(muted, bg);
  lcd.drawString("Wi-Fi: " + apSsid, 4, 31);
  lcd.drawString("Pass: deskbot-setup", 4, 47);
  lcd.drawString("Open 192.168.4.1", 4, 63);
  lcd.drawString("Configure then restart", 4, 79);
  lcd.drawRect(0, 0, lcd.width(), lcd.height(), cyan);
}
String pcMonitorShort() {
  if (!metrics.remoteValid) return "--";
  const String gpu = metrics.pcGpuValid ? String(metrics.pcGpuPercent, 0) : "--";
  return "C" + String(metrics.pcCpuPercent, 0) + " R" +
         String(metrics.pcMemoryPercent, 0) + " G" + gpu;
}

String pcMonitorLong() {
  const String cpu = metrics.remoteValid ? String(metrics.pcCpuPercent, 0) : "--";
  const String ram = metrics.remoteValid ? String(metrics.pcMemoryPercent, 0) : "--";
  const String gpu = metrics.remoteValid && metrics.pcGpuValid ? String(metrics.pcGpuPercent, 0) : "--";
  return "CPU " + cpu + "% RAM " + ram + "% GPU " + gpu + "%";
}

void drawDashboard() {
  const uint16_t bg = color(9, 17, 28);
  const uint16_t white = color(234, 244, 255);
  const uint16_t muted = color(140, 164, 184);
  const uint16_t cyan = color(82, 225, 208);
  const uint16_t amber = color(247, 189, 85);
  const uint16_t red = color(255, 119, 119);
  const uint16_t line = color(39, 68, 90);

  String timeText = "--:--";
  String dateText = "--";
  struct tm localTime;
  if (getLocalTime(&localTime, 10)) {
    char timeBuffer[8];
    char dateBuffer[12];
    strftime(timeBuffer, sizeof(timeBuffer), "%H:%M", &localTime);
    strftime(dateBuffer, sizeof(dateBuffer), "%d %b", &localTime);
    timeText = timeBuffer;
    dateText = dateBuffer;
  }

  String labels[6];
  String values[6];
  uint16_t rowColors[6];
  int rowCount = 0;

  if (config.showBtc) {
    labels[rowCount] = "BTC";
    values[rowCount] = metrics.btcValid ? formatPrice(metrics.btcPrice) + " " + formatPercent(metrics.btcChange) : "SET / --";
    rowColors[rowCount++] = metrics.btcValid ? cyan : red;
  }
  if (config.showYoutube) {
    labels[rowCount] = "YT";
    if (metrics.youtubeValid) {
      values[rowCount] = compactNumber(metrics.youtubeSubscribers) + "S/" + compactNumber(metrics.youtubeViews) + "V";
      if (metrics.youtubeLatestLikesValid) values[rowCount] += "/" + compactNumber(metrics.youtubeLatestLikes) + "L";
    } else {
      values[rowCount] = "SET / --";
    }
    rowColors[rowCount++] = metrics.youtubeValid ? amber : red;
  }
  if (config.showAi) {
    labels[rowCount] = "AI";
    values[rowCount] = metrics.aiValid ? "USD " + String(metrics.aiDailyCost, 2) + "/day" : "SET / --";
    rowColors[rowCount++] = metrics.aiValid ? amber : red;
  }
  if (config.showWeather) {
    labels[rowCount] = "WX";
    values[rowCount] = metrics.weatherValid ? String(metrics.temperature, 0) + "C " + String(metrics.humidity) + "% " + weatherName(metrics.weatherCode) : "--";
    rowColors[rowCount++] = metrics.weatherValid ? cyan : red;
  }
  if (config.showSystem) {
    labels[rowCount] = "SYS";
    values[rowCount] = String(WiFi.RSSI()) + "dBm " + compactNumber(ESP.getFreeHeap());
    rowColors[rowCount++] = cyan;
  }
  if (metrics.remoteValid) {
    labels[rowCount] = "PC";
    values[rowCount] = pcMonitorShort();
    rowColors[rowCount++] = cyan;
  }

  lcd.fillScreen(bg);
  lcd.setTextColor(cyan, bg);
  lcd.setTextSize(2);
  lcd.drawString(timeText, 3, 2);
  lcd.setTextColor(muted, bg);
  lcd.setTextSize(1);
  lcd.drawString(dateText, 67, 5);
  lcd.drawString(String(WiFi.RSSI()) + "dBm", 122, 16);
  lcd.drawFastHLine(0, 27, lcd.width(), line);

  if (rowCount == 0) {
    lcd.setTextColor(red, bg);
    lcd.drawString("No widgets enabled", 8, 61);
    return;
  }

  const int availableHeight = static_cast<int>(lcd.height()) - 31;
  const int rowHeight = min(22, max(17, availableHeight / rowCount));
  for (int i = 0; i < rowCount; ++i) {
    const int y = 30 + i * rowHeight;
    lcd.drawFastHLine(0, y, lcd.width(), line);
    lcd.setTextColor(rowColors[i], bg);
    lcd.drawString(labels[i], 3, y + 5);
    lcd.setTextColor(white, bg);
    lcd.drawString(values[i], 36, y + 5);
  }

  if (!metrics.lastError.isEmpty()) {
    lcd.setTextColor(red, bg);
    lcd.drawString("!", 151, 5);
  }
}
void drawDashboardRemoteRow() {
  if (!metrics.remoteValid) return;
  const uint16_t bg = color(9, 17, 28);
  const uint16_t white = color(234, 244, 255);
  const uint16_t cyan = color(82, 225, 208);
  const uint16_t line = color(39, 68, 90);
  int rowIndex = 0;
  if (config.showBtc) ++rowIndex;
  if (config.showYoutube) ++rowIndex;
  if (config.showAi) ++rowIndex;
  if (config.showWeather) ++rowIndex;
  if (config.showSystem) ++rowIndex;
  const int rowCount = rowIndex + 1;
  const int availableHeight = static_cast<int>(lcd.height()) - 31;
  const int rowHeight = min(22, max(17, availableHeight / rowCount));
  const int y = 30 + rowIndex * rowHeight;
  lcd.fillRect(0, y + 1, lcd.width(), rowHeight - 1, bg);
  lcd.drawFastHLine(0, y, lcd.width(), line);
  lcd.setTextSize(1);
  lcd.setTextColor(cyan, bg);
  lcd.drawString("PC", 3, y + 5);
  lcd.setTextColor(white, bg);
  lcd.drawString(pcMonitorShort(), 36, y + 5);
}

void drawDetailRow(int y, const char *label, const String &value, uint16_t valueColor) {
  const uint16_t bg = color(9, 17, 28);
  const uint16_t muted = color(140, 164, 184);
  lcd.setTextSize(1);
  lcd.setTextColor(muted, bg);
  lcd.drawString(label, 4, y);
  lcd.setTextSize(2);
  lcd.setTextColor(valueColor, bg);
  lcd.drawString(value, 4, y + 11);
}

String clipped(const String &value, size_t maxLength) {
  return value.length() <= maxLength ? value : value.substring(0, maxLength - 3) + "...";
}

void drawWrappedText(const String &text, int x, int y, int maxChars, int maxLines) {
  int cursor = 0;
  for (int line = 0; line < maxLines && cursor < static_cast<int>(text.length()); ++line) {
    int end = min(cursor + maxChars, static_cast<int>(text.length()));
    if (end < static_cast<int>(text.length())) {
      const int space = text.lastIndexOf(' ', end);
      if (space > cursor) end = space;
    }
    String part = text.substring(cursor, end);
    part.trim();
    lcd.drawString(part, x, y + line * 12);
    cursor = end;
    while (cursor < static_cast<int>(text.length()) && text[cursor] == ' ') ++cursor;
  }
}

void drawMetricPage(uint8_t page) {
  const uint16_t bg = color(9, 17, 28);
  const uint16_t cyan = color(82, 225, 208);
  const uint16_t white = color(234, 244, 255);
  const uint16_t amber = color(247, 189, 85);
  const uint16_t line = color(39, 68, 90);
  const char *title = "DETAIL";

  lcd.fillScreen(bg);
  lcd.setTextSize(2);
  lcd.setTextColor(cyan, bg);
  if (page == 1) title = "BITCOIN";
  if (page == 2) title = "YOUTUBE";
  if (page == 3) title = "OPENAI";
  if (page == 4) title = "WEATHER";
  if (page == 5) title = "SYSTEM";
  if (page == 6) title = "FOCUS";
  if (page == 7) title = "DESKPET";
  if (page == 8) title = "REMOTE";
  if (page == 9) title = "NOTICE";
  lcd.drawString(title, 4, 3);
  lcd.setTextSize(1);
  lcd.setTextColor(white, bg);
  lcd.drawString("TAP NEXT", 107, 8);
  lcd.drawFastHLine(0, 27, lcd.width(), line);

  if (page == 1) {
    drawDetailRow(32, "PRICE", metrics.btcValid ? formatPrice(metrics.btcPrice) : "not configured", cyan);
    drawDetailRow(63, "24H CHANGE", metrics.btcValid ? formatPercent(metrics.btcChange) : "--", metrics.btcChange >= 0 ? cyan : color(255, 119, 119));
    drawDetailRow(94, "SOURCE", "CoinGecko", white);
  } else if (page == 2) {
    drawDetailRow(32, "SUBSCRIBERS", metrics.youtubeValid ? compactNumber(metrics.youtubeSubscribers) : "not configured", amber);
    drawDetailRow(63, "CHANNEL VIEWS", metrics.youtubeValid ? compactNumber(metrics.youtubeViews) : "--", white);
    drawDetailRow(94, "LATEST LIKES", metrics.youtubeLatestLikesValid ? compactNumber(metrics.youtubeLatestLikes) : "--", amber);
  } else if (page == 3) {
    drawDetailRow(32, "TODAY COST", metrics.aiValid ? "USD " + String(metrics.aiDailyCost, 2) : "not configured", amber);
    drawDetailRow(63, "WINDOW", "local day", white);
    drawDetailRow(94, "SOURCE", "OpenAI", white);
  } else if (page == 4) {
    drawDetailRow(32, "TEMPERATURE", metrics.weatherValid ? String(metrics.temperature, 1) + " C" : "--", cyan);
    drawDetailRow(63, "HUMIDITY", metrics.weatherValid ? String(metrics.humidity) + "%" : "--", cyan);
    drawDetailRow(94, "CONDITION", metrics.weatherValid ? weatherName(metrics.weatherCode) : "not configured", white);
  } else if (page == 5) {
    drawDetailRow(32, "RSSI", String(WiFi.RSSI()) + " dBm", cyan);
    drawDetailRow(63, "FREE HEAP", compactNumber(ESP.getFreeHeap()), white);
    drawDetailRow(94, "UPTIME", formatUptime(), white);
  } else if (page == 6) {
    drawDetailRow(32, "STATE", focusStateName(), focusState == FOCUS_WORK ? cyan : amber);
    drawDetailRow(63, "REMAINING", focusCountdown(), white);
    drawDetailRow(94, "HOLD", "START / STOP", white);
  } else if (page == 7) {
    const int eyeHeight = (millis() / PET_FRAME_MS) % 2 == 0 ? 20 : 4;
    lcd.fillRect(28, 47, 32, eyeHeight, cyan);
    lcd.fillRect(100, 47, 32, eyeHeight, cyan);
    lcd.fillRect(60, 90, 40, 4, amber);
    lcd.setTextColor(white, bg);
    lcd.drawString("TAP FOR NEXT PAGE", 37, 111);
  } else if (page == 8) {
    const String pc = pcMonitorShort();
    String ai = metrics.aiStatus.isEmpty() ? "--" : metrics.aiStatus;
    if (metrics.aiLimit > 0) ai += " " + String(metrics.aiUsed, 0) + "/" + String(metrics.aiLimit, 0);
    ai = clipped(ai, 18);
    const String room = metrics.roomValid ? String(metrics.roomTemperature, 1) + " C " +
                        String(metrics.roomHumidity) + "%" : "--";
    drawDetailRow(32, "PC", pc, cyan);
    drawDetailRow(63, "AI", ai, amber);
    drawDetailRow(94, "ROOM", room, white);
    lcd.setTextSize(1);
    lcd.setTextColor(white, bg);
    const String footer = !metrics.homeStatus.isEmpty() ? "HOME " + clipped(metrics.homeStatus, 20) :
                          metrics.musicTitle.isEmpty() ? "NO REMOTE DATA" :
                          "MUSIC " + clipped(metrics.musicTitle, 18);
    lcd.drawString(footer, 4, 119);
  } else {
    lcd.setTextSize(1);
    lcd.setTextColor(amber, bg);
    lcd.drawString(metrics.noticeValid ? clipped(metrics.noticeTitle, 24) : "NO ACTIVE NOTICE", 4, 35);
    lcd.setTextColor(white, bg);
    drawWrappedText(metrics.noticeValid ? metrics.noticeText : "POST JSON to /api/notify", 4, 53, 25, 5);
  }
}

void drawMochiEye(int x, int y, int width, int height, uint16_t fill) {
  lcd.fillRoundRect(x, y, width, height, min(9, height / 2), fill);
}

void drawMochiHeart(int x, int y, uint16_t fill) {
  lcd.fillCircle(x - 5, y - 3, 6, fill);
  lcd.fillCircle(x + 5, y - 3, 6, fill);
  lcd.fillTriangle(x - 11, y - 1, x + 11, y - 1, x, y + 12, fill);
}

void drawMochiStar(int x, int y, int radius, uint16_t fill) {
  lcd.fillTriangle(x, y - radius, x - radius / 2, y + radius / 2, x + radius / 2, y + radius / 2, fill);
  lcd.fillTriangle(x, y + radius, x - radius / 2, y - radius / 2, x + radius / 2, y - radius / 2, fill);
}

void drawRobotEyes(bool fullFrame, bool showClock) {
  const uint16_t bg = color(7, 13, 24);
  const uint16_t white = lcd.color565(245, 248, 252);
  const uint16_t faceInk = lcd.color565(4, 7, 12);
  const uint16_t pink = lcd.color565(255, 105, 170);
  const uint16_t red = lcd.color565(255, 70, 80);
  const uint16_t blue = lcd.color565(84, 190, 255);
  const uint16_t yellow = lcd.color565(255, 220, 90);
  const uint16_t green = lcd.color565(120, 235, 130);
  const uint16_t line = color(30, 58, 79);

  if (fullFrame || !screensaverCanvasDrawn) {
    lcd.fillScreen(bg);
    lcd.drawRoundRect(3, 2, lcd.width() - 6, lcd.height() - 4, 8, line);
    lcd.setTextSize(1);
    lcd.setTextColor(color(234, 244, 255), bg);
    lcd.drawString("DESKBOT / MOCHI", 8, 7);
    screensaverCanvasDrawn = true;
  } else {
    lcd.fillRect(12, 20, 136, 100, bg);
  }

  lcd.fillRoundRect(20, showClock ? 20 : 22, 120, showClock ? 72 : 78, 22, faceInk);
  switch (mochiFace) {
    case 0: // default
      drawMochiEye(43, 45, 25, 29, white);
      drawMochiEye(92, 45, 25, 29, white);
      break;
    case 1: // police
      lcd.fillCircle(48, 35, 8, red);
      lcd.fillCircle(112, 35, 8, blue);
      drawMochiEye(43, 48, 24, 25, white);
      drawMochiEye(93, 48, 24, 25, white);
      break;
    case 2: // smile
      lcd.drawFastHLine(45, 54, 20, white);
      lcd.drawFastHLine(95, 54, 20, white);
      lcd.fillRoundRect(61, 68, 38, 18, 8, white);
      lcd.fillRoundRect(68, 68, 24, 9, 4, faceInk);
      break;
    case 3: // pong
      lcd.fillRoundRect(47, 45, 7, 28, 3, white);
      lcd.fillRoundRect(106, 45, 7, 28, 3, white);
      lcd.drawFastVLine(79, 48, 22, white);
      lcd.drawFastVLine(81, 76, 10, white);
      break;
    case 4: // crying
      drawMochiEye(43, 45, 25, 25, white);
      drawMochiEye(92, 45, 25, 25, white);
      lcd.fillCircle(55, 78, 7, blue);
      lcd.fillTriangle(48, 78, 62, 78, 55, 92, blue);
      lcd.fillCircle(104, 78, 7, blue);
      lcd.fillTriangle(97, 78, 111, 78, 104, 92, blue);
      break;
    case 5: // stars
      drawMochiStar(55, 59, 17, yellow);
      drawMochiStar(105, 59, 17, yellow);
      break;
    case 6: // title
      lcd.setTextSize(2);
      lcd.setTextColor(white, faceInk);
      lcd.drawString("MOCHI", 47, 54);
      break;
    case 7: // raspberry
      lcd.drawLine(43, 48, 66, 59, white);
      lcd.drawLine(66, 48, 43, 59, white);
      lcd.drawLine(94, 48, 117, 59, white);
      lcd.drawLine(117, 48, 94, 59, white);
      lcd.fillRoundRect(67, 68, 26, 16, 8, red);
      lcd.fillCircle(80, 80, 4, pink);
      break;
    case 8: // revs
      lcd.drawCircle(55, 63, 18, white);
      lcd.drawCircle(105, 63, 18, white);
      lcd.drawLine(55, 63, 65, 53, red);
      lcd.drawLine(105, 63, 115, 55, yellow);
      lcd.drawFastHLine(44, 84, 22, blue);
      lcd.drawFastHLine(94, 84, 22, blue);
      break;
    case 9: // glitch
      lcd.fillRect(38, 43, 35, 5, red);
      lcd.fillRect(87, 72, 35, 5, blue);
      drawMochiEye(45, 53, 20, 18, white);
      drawMochiEye(96, 53, 20, 18, white);
      lcd.fillRect(70, 48, 18, 4, pink);
      break;
    case 10: // Dasai
      lcd.setTextSize(2);
      lcd.setTextColor(red, faceInk);
      lcd.drawString("DASAI!", 43, 54);
      break;
    case 11: // upside down
      drawMochiEye(43, 66, 25, 22, white);
      drawMochiEye(92, 66, 25, 22, white);
      lcd.drawFastHLine(63, 43, 34, pink);
      break;
    case 12: // sleepy
      lcd.drawLine(43, 56, 67, 49, white);
      lcd.drawLine(93, 49, 117, 56, white);
      lcd.fillRoundRect(72, 69, 16, 9, 4, blue);
      lcd.fillCircle(80, 80, 3, white);
      break;
    case 13: // sakura
      drawMochiEye(43, 45, 25, 29, white);
      drawMochiEye(92, 45, 25, 29, white);
      lcd.fillCircle(35, 43, 4, pink);
      lcd.fillCircle(126, 44, 4, pink);
      lcd.fillCircle(39, 84, 4, pink);
      lcd.fillCircle(121, 84, 4, pink);
      break;
    case 14: // distracted
      drawMochiEye(42, 45, 26, 29, white);
      drawMochiEye(94, 49, 22, 25, white);
      lcd.fillCircle(62, 57, 5, faceInk);
      lcd.fillCircle(98, 60, 5, faceInk);
      break;
    case 15: // turbo
      lcd.fillCircle(55, 62, 18, white);
      lcd.fillCircle(105, 62, 18, white);
      lcd.fillCircle(55, 62, 10, faceInk);
      lcd.fillCircle(105, 62, 10, faceInk);
      lcd.drawLine(43, 62, 67, 62, blue);
      lcd.drawLine(93, 62, 117, 62, blue);
      break;
    case 16: // rainbow
      lcd.fillRoundRect(41, 44, 25, 30, 9, pink);
      lcd.fillRoundRect(68, 44, 25, 30, 9, yellow);
      lcd.fillRoundRect(95, 44, 25, 30, 9, green);
      lcd.fillRoundRect(68, 78, 24, 6, 3, yellow);
      break;
    case 17: // laugh
      lcd.drawLine(43, 48, 66, 69, white);
      lcd.drawLine(66, 48, 43, 69, white);
      lcd.drawLine(94, 48, 117, 69, white);
      lcd.drawLine(117, 48, 94, 69, white);
      lcd.fillRoundRect(63, 68, 34, 20, 9, red);
      lcd.fillRoundRect(70, 68, 20, 8, 4, white);
      break;
    case 18: // sneeze
      lcd.drawLine(43, 56, 66, 50, white);
      lcd.drawLine(94, 50, 117, 56, white);
      drawMochiStar(80, 77, 8, blue);
      lcd.drawFastHLine(39, 77, 15, yellow);
      lcd.drawFastHLine(106, 77, 15, yellow);
      break;
    case 19: // yawn
      lcd.drawFastHLine(45, 55, 21, white);
      lcd.drawFastHLine(94, 55, 21, white);
      lcd.fillCircle(80, 75, 14, white);
      lcd.fillCircle(80, 78, 8, red);
      break;
    case 20: // cookie
      drawMochiEye(44, 45, 24, 28, white);
      drawMochiEye(92, 45, 24, 28, white);
      lcd.fillCircle(80, 78, 13, yellow);
      lcd.fillCircle(75, 74, 2, faceInk);
      lcd.fillCircle(84, 82, 2, faceInk);
      lcd.fillCircle(87, 73, 2, faceInk);
      break;
    case 21: // love
      drawMochiHeart(55, 58, red);
      drawMochiHeart(105, 58, red);
      lcd.fillCircle(80, 79, 6, pink);
      break;
    case 22: // smirk
      drawMochiEye(43, 48, 24, 22, white);
      lcd.drawFastHLine(96, 53, 22, white);
      lcd.drawLine(67, 78, 80, 72, white);
      lcd.drawLine(80, 72, 97, 78, white);
      break;
    default: // squint / angry
      lcd.drawLine(42, 54, 66, 62, white);
      lcd.drawLine(94, 62, 118, 54, white);
      lcd.drawLine(43, 43, 65, 48, red);
      lcd.drawLine(95, 48, 117, 43, red);
      break;
  }
  if (showClock) {
    String timeText = "--:--";
    struct tm localTime;
    if (getLocalTime(&localTime, 10)) {
      char timeBuffer[6];
      strftime(timeBuffer, sizeof(timeBuffer), "%H:%M", &localTime);
      timeText = timeBuffer;
    }
    lcd.setTextColor(white, bg);
    lcd.setTextSize(2);
    lcd.drawString(timeText, 50, 96);
    lcd.setTextSize(1);
    lcd.drawString(pcMonitorShort(), 47, 116);
  }
}

void drawSegmentBar(int16_t x, int16_t y, int16_t width, int16_t height,
                    bool active, uint16_t on, uint16_t off) {
  lcd.fillRoundRect(x, y, width, height, min(4, height / 2), active ? on : off);
}

void drawSevenSegmentDigit(int16_t x, int16_t y, int16_t width, int16_t height,
                           int16_t thickness, char digit, uint16_t on, uint16_t off) {
  static const uint8_t masks[] = {
      0x3f, 0x06, 0x5b, 0x4f, 0x66,
      0x6d, 0x7d, 0x07, 0x7f, 0x6f
  };
  const uint8_t mask = digit >= '0' && digit <= '9' ? masks[digit - '0'] : 0;
  const int16_t middle = y + height / 2 - thickness / 2;
  const int16_t verticalHeight = height / 2 - thickness;
  drawSegmentBar(x + thickness / 2, y, width - thickness, thickness, mask & 0x01, on, off);
  drawSegmentBar(x + width - thickness, y + thickness / 2, thickness, verticalHeight, mask & 0x02, on, off);
  drawSegmentBar(x + width - thickness, middle + thickness / 2, thickness, verticalHeight, mask & 0x04, on, off);
  drawSegmentBar(x + thickness / 2, y + height - thickness, width - thickness, thickness, mask & 0x08, on, off);
  drawSegmentBar(x, middle + thickness / 2, thickness, verticalHeight, mask & 0x10, on, off);
  drawSegmentBar(x, y + thickness / 2, thickness, verticalHeight, mask & 0x20, on, off);
  drawSegmentBar(x + thickness / 2, middle, width - thickness, thickness, mask & 0x40, on, off);
}

void drawClockDate(const String &dateText, uint16_t colorValue, uint16_t bg, int16_t x, int16_t y) {
  lcd.setTextSize(1);
  lcd.setTextColor(colorValue, bg);
  lcd.drawString(dateText, x, y);
}

void drawClockRemote(const String &remoteText, uint16_t colorValue, uint16_t bg, int16_t x, int16_t y) {
  lcd.setTextSize(1);
  lcd.setTextColor(colorValue, bg);
  lcd.drawString(remoteText, x, y);
}

void drawModernClock(const String &timeText, const String &secondText, const String &dateText,
                    const String &remoteText, uint16_t bg, uint16_t cyan, uint16_t white, uint16_t muted,
                    bool timeChanged, bool secondChanged, bool dateChanged, bool remoteChanged) {
  if (timeChanged) {
    lcd.fillRect(16, 30, 112, 42, bg);
    lcd.setTextColor(cyan, bg);
    lcd.setTextSize(4);
    lcd.drawString(timeText, 20, 34);
  }
  if (secondChanged) {
    lcd.fillRect(115, 78, 43, 20, bg);
    lcd.setTextColor(white, bg);
    lcd.setTextSize(2);
    lcd.drawString(":" + secondText, 119, 82);
  }
  if (dateChanged) {
    lcd.fillRect(45, 89, 70, 12, bg);
    drawClockDate(dateText, muted, bg, 49, 91);
  }
  if (remoteChanged) {
    lcd.fillRect(8, 102, 144, 12, bg);
    drawClockRemote(remoteText, muted, bg, 11, 105);
  }
}

void drawSegmentClock(const String &timeText, const String &secondText, const String &dateText,
                      const String &remoteText, uint16_t bg, uint16_t cyan, uint16_t white, uint16_t muted,
                      bool timeChanged, bool secondChanged, bool dateChanged, bool remoteChanged) {
  const uint16_t off = color(18, 31, 44);
  const int16_t digitWidth = 24;
  const int16_t digitHeight = 42;
  const int16_t thickness = 5;
  const int16_t y = 34;
  const int16_t positions[] = {8, 37, 81, 110};
  if (timeChanged) {
    const char digits[] = {timeText[0], timeText[1], timeText[3], timeText[4]};
    for (uint8_t i = 0; i < 4; ++i) {
      drawSevenSegmentDigit(positions[i], y, digitWidth, digitHeight, thickness,
                            digits[i], cyan, off);
    }
    lcd.fillCircle(71, 50, 3, white);
    lcd.fillCircle(71, 65, 3, white);
  }
  if (secondChanged) {
    lcd.fillRect(56, 79, 54, 15, bg);
    lcd.setTextSize(1);
    lcd.setTextColor(white, bg);
    lcd.drawString("SEC " + secondText, 61, 82);
  }
  if (dateChanged) {
    lcd.fillRect(45, 96, 75, 12, bg);
    drawClockDate(dateText, muted, bg, 49, 99);
  }
  if (remoteChanged) {
    lcd.fillRect(8, 109, 144, 12, bg);
    drawClockRemote(remoteText, muted, bg, 11, 112);
  }
}

void drawTerminalClock(const String &timeText, const String &secondText, const String &dateText,
                       const String &remoteText, uint16_t bg, uint16_t cyan, uint16_t white,
                       uint16_t muted, uint16_t line, bool frameChanged, bool timeChanged,
                       bool dateChanged, bool remoteChanged) {
  if (frameChanged) {
    lcd.drawRect(12, 30, 136, 67, line);
    lcd.setTextSize(1);
    lcd.setTextColor(muted, bg);
    lcd.drawString("deskbot@local:~$ clock", 18, 36);
    lcd.setTextColor(white, bg);
    lcd.drawString("> local time", 25, 78);
  }
  if (timeChanged) {
    lcd.fillRect(28, 48, 112, 21, bg);
    lcd.setTextColor(cyan, bg);
    lcd.setTextSize(2);
    lcd.drawString(timeText + ":" + secondText, 32, 51);
  }
  if (dateChanged) {
    lcd.fillRect(45, 103, 75, 12, bg);
    drawClockDate(dateText, muted, bg, 49, 105);
  }
  if (remoteChanged) {
    lcd.fillRect(8, 113, 144, 12, bg);
    drawClockRemote(remoteText, muted, bg, 11, 116);
  }
}

void drawFlipClock(const String &timeText, const String &secondText, const String &dateText,
                   const String &remoteText, uint16_t bg, uint16_t amber, uint16_t white,
                   uint16_t muted, uint16_t line, bool timeChanged, bool secondChanged,
                   bool dateChanged, bool remoteChanged) {
  const uint16_t card = color(20, 38, 52);
  const int16_t positions[] = {8, 38, 88, 118};
  if (timeChanged) {
    const char digits[] = {timeText[0], timeText[1], timeText[3], timeText[4]};
    for (uint8_t i = 0; i < 4; ++i) {
      lcd.fillRoundRect(positions[i], 34, 30, 44, 4, card);
      lcd.drawRoundRect(positions[i], 34, 30, 44, 4, line);
      lcd.drawLine(positions[i] + 1, 56, positions[i] + 28, 56, line);
      lcd.setTextColor(amber, card);
      lcd.setTextSize(3);
      lcd.drawString(String(digits[i]), positions[i] + 7, 44);
    }
    lcd.fillCircle(76, 49, 3, white);
    lcd.fillCircle(76, 64, 3, white);
  }
  if (secondChanged) {
    lcd.fillRect(48, 83, 65, 13, bg);
    lcd.setTextSize(1);
    lcd.setTextColor(muted, bg);
    lcd.drawString("SECONDS " + secondText, 52, 86);
  }
  if (dateChanged) {
    lcd.fillRect(47, 98, 70, 12, bg);
    drawClockDate(dateText, white, bg, 49, 101);
  }
  if (remoteChanged) {
    lcd.fillRect(8, 111, 144, 12, bg);
    drawClockRemote(remoteText, muted, bg, 11, 114);
  }
}

void drawDigitalClockScreensaver(bool fullFrame) {
  const uint16_t bg = color(7, 13, 24);
  const uint16_t cyan = color(82, 225, 208);
  const uint16_t white = color(234, 244, 255);
  const uint16_t muted = color(140, 164, 184);
  const uint16_t amber = color(247, 189, 85);
  const uint16_t line = color(30, 58, 79);
  String timeText = "--:--";
  String secondText = "--";
  String dateText = "TIME NOT SYNCED";
  struct tm localTime;
  if (getLocalTime(&localTime, 10)) {
    char timeBuffer[6];
    char secondBuffer[3];
    char dateBuffer[16];
    strftime(timeBuffer, sizeof(timeBuffer), "%H:%M", &localTime);
    strftime(secondBuffer, sizeof(secondBuffer), "%S", &localTime);
    strftime(dateBuffer, sizeof(dateBuffer), "%a %d %b", &localTime);
    timeText = timeBuffer;
    secondText = secondBuffer;
    dateText = dateBuffer;
  }
  const String remoteText = pcMonitorLong();
  const bool frameChanged = fullFrame || config.clockStyle != renderedClockStyle;
  const bool timeChanged = frameChanged || timeText != renderedClockTime;
  const bool secondChanged = frameChanged || secondText != renderedClockSecond;
  const bool dateChanged = frameChanged || dateText != renderedClockDate;
  const bool remoteChanged = frameChanged || remoteText != renderedClockRemote;
  if (fullFrame) {
    lcd.fillScreen(bg);
    lcd.drawRoundRect(3, 2, lcd.width() - 6, lcd.height() - 4, 8, line);
    screensaverCanvasDrawn = true;
  } else if (frameChanged) {
    lcd.fillRect(8, 25, 144, 96, bg);
  }

  switch (config.clockStyle) {
    case CLOCK_STYLE_SEGMENT:
      drawSegmentClock(timeText, secondText, dateText, remoteText, bg, cyan, white, muted,
                       timeChanged, secondChanged, dateChanged, remoteChanged);
      break;
    case CLOCK_STYLE_TERMINAL:
      drawTerminalClock(timeText, secondText, dateText, remoteText, bg, cyan, white, muted, line,
                        frameChanged, timeChanged, dateChanged, remoteChanged);
      break;
    case CLOCK_STYLE_FLIP:
      drawFlipClock(timeText, secondText, dateText, remoteText, bg, amber, white, muted, line,
                    timeChanged, secondChanged, dateChanged, remoteChanged);
      break;
    default:
      drawModernClock(timeText, secondText, dateText, remoteText, bg, cyan, white, muted,
                      timeChanged, secondChanged, dateChanged, remoteChanged);
      break;
  }
  renderedClockTime = timeText;
  renderedClockSecond = secondText;
  renderedClockDate = dateText;
  renderedClockRemote = remoteText;
  renderedClockStyle = config.clockStyle;
}

void drawActivePage() {
  if (screensaverActive) {
    if (config.screensaverMode == SCREENSAVER_CLOCK) drawDigitalClockScreensaver(!screensaverCanvasDrawn);
    else drawRobotEyes(!screensaverCanvasDrawn, config.screensaverMode == SCREENSAVER_MOCHI_CLOCK);
  } else if (activePage == 0) drawDashboard();
  else drawMetricPage(activePage);
}


void handleTouch() {
  const uint32_t now = millis();
  const bool pressed = digitalRead(TOUCH_PIN) == HIGH;
  if (pressed == touchPressed || now - touchEdgeAt < TOUCH_DEBOUNCE_MS) return;

  touchEdgeAt = now;
  touchPressed = pressed;
  if (pressed) {
    const bool wasScreensaver = screensaverActive;
    wakeScreensaver();
    if (wasScreensaver) {
      wokeFromScreensaver = true;
      drawActivePage();
      displayDirty = false;
      return;
    }
    touchStartedAt = now;
    touchLongTriggered = false;
    return;
  }

  if (wokeFromScreensaver) {
    wokeFromScreensaver = false;
    return;
  }

  const uint32_t held = now - touchStartedAt;
  if (activePage == 6 && held >= TOUCH_LONG_PRESS_MS) {
    touchLongTriggered = true;
    toggleFocus();
    drawActivePage();
    displayDirty = false;
    return;
  }

  if (!touchLongTriggered && held >= TOUCH_DEBOUNCE_MS) {
    activatePage(nextEnabledPage(activePage));
    drawActivePage();
    displayDirty = false;
  }
}


String settingsPage() {
  String page = FPSTR(SETTINGS_HTML);
  page.replace("{{MODE}}", setupMode ? "setup AP" : "Wi-Fi client");
  page.replace("{{IP}}", setupMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString());
  page.replace("{{VERSION}}", FIRMWARE_VERSION);
  page.replace("{{SSID}}", htmlEscape(config.ssid));
  page.replace("{{YT_CHANNEL}}", htmlEscape(config.youtubeChannel));
  page.replace("{{LAT}}", String(config.latitude, 6));
  page.replace("{{LON}}", String(config.longitude, 6));
  page.replace("{{TZ}}", htmlEscape(config.timezone));
  page.replace("{{REFRESH}}", String(config.refreshSeconds));
  page.replace("{{BRIGHTNESS}}", String(config.brightness));
  page.replace("{{AP_SSID}}", htmlEscape(apSsid));
  page.replace("{{AP_PASSWORD}}", AP_PASSWORD);
  page.replace("{{YT_STATUS}}", config.youtubeKey.isEmpty() ? "not saved" : "saved");
  page.replace("{{AI_STATUS}}", config.openaiKey.isEmpty() ? "not saved" : "saved");
  page.replace("{{BRIDGE_STATUS}}", config.bridgeToken.isEmpty() ? "open LAN" : "protected");
  page.replace("{{OTA_STATUS}}", config.otaPassword.isEmpty() ? "no password" : "password saved");
  page.replace("{{BRIDGE_TOKEN}}", config.bridgeToken.isEmpty() ? "" : "saved");
  page.replace("{{OTA_PASSWORD}}", config.otaPassword.isEmpty() ? "" : "saved");
  page.replace("{{PAGE_ORDER}}", htmlEscape(config.pageOrder));
  page.replace("{{FOCUS_WORK}}", String(config.focusWorkMinutes));
  page.replace("{{FOCUS_BREAK}}", String(config.focusBreakMinutes));
  page.replace("{{SCREENSAVER_SECONDS}}", String(config.screensaverSeconds));
  page.replace("{{SCREEN_MODE_CLOCK}}", config.screensaverMode == SCREENSAVER_CLOCK ? "selected" : "");
  page.replace("{{SCREEN_MODE_EYES}}", config.screensaverMode == SCREENSAVER_EYES ? "selected" : "");
  page.replace("{{SCREEN_MODE_MOCHI_CLOCK}}", config.screensaverMode == SCREENSAVER_MOCHI_CLOCK ? "selected" : "");
  page.replace("{{CLOCK_STYLE_MODERN}}", config.clockStyle == CLOCK_STYLE_MODERN ? "selected" : "");
  page.replace("{{CLOCK_STYLE_SEGMENT}}", config.clockStyle == CLOCK_STYLE_SEGMENT ? "selected" : "");
  page.replace("{{CLOCK_STYLE_TERMINAL}}", config.clockStyle == CLOCK_STYLE_TERMINAL ? "selected" : "");
  page.replace("{{CLOCK_STYLE_FLIP}}", config.clockStyle == CLOCK_STYLE_FLIP ? "selected" : "");
  page.replace("{{THEME_DARK}}", config.darkMode ? "selected" : "");
  page.replace("{{THEME_LIGHT}}", config.darkMode ? "" : "selected");
  page.replace("{{THEME_CLASS}}", config.darkMode ? "" : "light");
  page.replace("{{SHOW_SCREENSAVER}}", checked(config.showScreensaver));
  page.replace("{{CUR_USD}}", config.currency == "usd" ? "selected" : "");
  page.replace("{{CUR_IDR}}", config.currency == "idr" ? "selected" : "");
  page.replace("{{CUR_EUR}}", config.currency == "eur" ? "selected" : "");
  page.replace("{{CUR_SGD}}", config.currency == "sgd" ? "selected" : "");
  page.replace("{{SHOW_BTC}}", checked(config.showBtc));
  page.replace("{{SHOW_YOUTUBE}}", checked(config.showYoutube));
  page.replace("{{SHOW_AI}}", checked(config.showAi));
  page.replace("{{SHOW_WEATHER}}", checked(config.showWeather));
  page.replace("{{SHOW_SYSTEM}}", checked(config.showSystem));
  page.replace("{{SHOW_FOCUS}}", checked(config.showFocus));
  page.replace("{{SHOW_PET}}", checked(config.showPet));
  page.replace("{{SHOW_REMOTE}}", checked(config.showRemote));
  page.replace("{{SHOW_NOTICE}}", checked(config.showNotice));
  return page;
}

void handleSettings() {
  server.send(200, "text/html; charset=utf-8", settingsPage());
}

void handleSave() {
  if (server.hasArg("ssid")) config.ssid = server.arg("ssid");
  if (server.hasArg("wifi_password") && !server.arg("wifi_password").isEmpty()) config.password = server.arg("wifi_password");
  if (server.hasArg("youtube_channel")) config.youtubeChannel = server.arg("youtube_channel");
  if (server.hasArg("youtube_key") && !server.arg("youtube_key").isEmpty()) config.youtubeKey = server.arg("youtube_key");
  if (server.hasArg("openai_key") && !server.arg("openai_key").isEmpty()) config.openaiKey = server.arg("openai_key");
  if (server.hasArg("bridge_token") && !server.arg("bridge_token").isEmpty()) config.bridgeToken = server.arg("bridge_token");
  if (server.hasArg("ota_password") && !server.arg("ota_password").isEmpty()) config.otaPassword = server.arg("ota_password");
  if (server.hasArg("currency")) config.currency = server.arg("currency");
  if (server.hasArg("timezone")) config.timezone = server.arg("timezone");
  if (server.hasArg("latitude")) config.latitude = server.arg("latitude").toFloat();
  if (server.hasArg("longitude")) config.longitude = server.arg("longitude").toFloat();
  if (server.hasArg("refresh")) config.refreshSeconds = static_cast<uint16_t>(server.arg("refresh").toInt());
  if (server.hasArg("brightness")) config.brightness = static_cast<uint8_t>(server.arg("brightness").toInt());
  if (server.hasArg("page_order")) config.pageOrder = server.arg("page_order");
  if (server.hasArg("focus_work")) config.focusWorkMinutes = static_cast<uint8_t>(server.arg("focus_work").toInt());
  if (server.hasArg("focus_break")) config.focusBreakMinutes = static_cast<uint8_t>(server.arg("focus_break").toInt());
  if (server.hasArg("screensaver_seconds")) config.screensaverSeconds = static_cast<uint16_t>(server.arg("screensaver_seconds").toInt());
  if (server.hasArg("screensaver_mode")) {
    const String mode = server.arg("screensaver_mode");
    config.screensaverMode = mode == "eyes" ? SCREENSAVER_EYES :
                             mode == "mochi_clock" ? SCREENSAVER_MOCHI_CLOCK : SCREENSAVER_CLOCK;
  }
  if (server.hasArg("clock_style")) {
    const String style = server.arg("clock_style");
    config.clockStyle = style == "segment" ? CLOCK_STYLE_SEGMENT :
                        style == "terminal" ? CLOCK_STYLE_TERMINAL :
                        style == "flip" ? CLOCK_STYLE_FLIP : CLOCK_STYLE_MODERN;
  }
  if (server.hasArg("theme")) config.darkMode = server.arg("theme") != "light";
  config.showBtc = server.hasArg("show_btc");
  config.showYoutube = server.hasArg("show_youtube");
  config.showAi = server.hasArg("show_ai");
  config.showWeather = server.hasArg("show_weather");
  config.showSystem = server.hasArg("show_system");
  config.showFocus = server.hasArg("show_focus");
  config.showPet = server.hasArg("show_pet");
  config.showRemote = server.hasArg("show_remote");
  config.showNotice = server.hasArg("show_notice");
  config.showScreensaver = server.hasArg("show_screensaver");
  normalizeConfig();
  saveConfig();

  server.send(200, "text/html; charset=utf-8", "<meta name='viewport' content='width=device-width'><body style='font:18px system-ui;padding:2rem;background:#09111c;color:#eaf4ff'><h1>Saved</h1><p>DeskBot akan restart dan mencoba Wi-Fi baru.</p></body>");
  delay(800);
  ESP.restart();
}

void handleRestart() {
  server.send(200, "text/plain; charset=utf-8", "Restarting DeskBot...");
  delay(300);
  ESP.restart();
}
bool webOtaAuthorized() {
  return config.otaPassword.isEmpty() ||
         (server.hasHeader("X-DeskBot-OTA-Password") &&
          server.header("X-DeskBot-OTA-Password") == config.otaPassword);
}

void handleOtaUpload() {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    webOtaUploadStarted = false;
    webOtaUploadComplete = false;
    webOtaUploadError = "";
    if (!webOtaAuthorized()) {
      webOtaUploadError = "OTA password rejected";
      return;
    }
    String filename = upload.filename;
    filename.toLowerCase();
    if (!filename.endsWith(".bin")) {
      webOtaUploadError = "Only .bin firmware files are accepted";
      return;
    }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Update.printError(Serial);
      webOtaUploadError = "Not enough OTA partition space";
      return;
    }
    webOtaUploadStarted = true;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!webOtaUploadStarted || !webOtaUploadError.isEmpty()) return;
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
      Update.abort();
      webOtaUploadStarted = false;
      webOtaUploadError = "Firmware write failed";
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (!webOtaUploadStarted || !webOtaUploadError.isEmpty()) return;
    if (!Update.end(true)) {
      Update.printError(Serial);
      webOtaUploadError = "Firmware validation failed";
      return;
    }
    webOtaUploadStarted = false;
    webOtaUploadComplete = true;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (webOtaUploadStarted) Update.abort();
    webOtaUploadStarted = false;
    webOtaUploadError = "Firmware upload aborted";
  }
}

void handleOtaComplete() {
  if (!webOtaUploadError.isEmpty()) {
    const int status = webOtaUploadError == "OTA password rejected" ? 403 : 400;
    server.send(status, "text/plain; charset=utf-8", webOtaUploadError);
    return;
  }
  if (!webOtaUploadComplete) {
    server.send(400, "text/plain; charset=utf-8", "Firmware upload incomplete");
    return;
  }
  server.send(200, "text/plain; charset=utf-8", "Firmware accepted. DeskBot is restarting.");
  delay(500);
  ESP.restart();
}

void handleStatus() {
  String json = "{\"version\":\"" + String(FIRMWARE_VERSION) +
                "\",\"wifi\":\"" + (setupMode ? "setup" : "connected") +
                "\",\"rssi\":" + String(WiFi.RSSI()) +
                ",\"free_heap\":" + String(ESP.getFreeHeap()) +
                ",\"uptime_ms\":" + String(millis()) +
                ",\"btc_valid\":" + (metrics.btcValid ? "true" : "false") +
                ",\"btc_price\":" + String(metrics.btcPrice, 2) +
                ",\"btc_change\":" + String(metrics.btcChange, 2) +
                ",\"currency\":\"" + config.currency + "\"" +
                ",\"screensaver_mode\":\"" + String(config.screensaverMode == SCREENSAVER_CLOCK ? "clock" :
                    config.screensaverMode == SCREENSAVER_MOCHI_CLOCK ? "mochi_clock" : "eyes") + "\"" +
                ",\"clock_style\":\"" + String(clockStyleName()) + "\"" +
                ",\"theme\":\"" + String(config.darkMode ? "dark" : "light") + "\"" +
                ",\"remote_valid\":" + (metrics.remoteValid ? "true" : "false") +
                ",\"pc_cpu_percent\":" + String(metrics.pcCpuPercent, 1) +
                ",\"pc_memory_percent\":" + String(metrics.pcMemoryPercent, 1) +
                ",\"pc_gpu_valid\":" + (metrics.pcGpuValid ? "true" : "false") +
                ",\"pc_gpu_percent\":" + String(metrics.pcGpuPercent, 1) +
                ",\"youtube_valid\":" + (metrics.youtubeValid ? "true" : "false") +
                ",\"youtube_subscribers\":" + String(metrics.youtubeSubscribers) +
                ",\"youtube_views\":" + String(metrics.youtubeViews) +
                ",\"youtube_likes_valid\":" + (metrics.youtubeLatestLikesValid ? "true" : "false") +
                ",\"youtube_likes\":" + String(metrics.youtubeLatestLikes) +
                ",\"youtube_error\":\"" + metrics.youtubeError + "\"" +
                ",\"http_status\":" + String(lastFetchStatus) +
                ",\"http_error\":\"" + lastFetchFailure + "\"" +
                ",\"last_error\":\"" + metrics.lastError + "\"}";
  server.send(200, "application/json", json);
}

void setupRoutes() {
  server.on("/", HTTP_GET, handleSettings);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/restart", HTTP_POST, handleRestart);
  server.on("/ota", HTTP_POST, handleOtaComplete, handleOtaUpload);
  server.on("/api/status", HTTP_GET, handleStatus);
  const char *headerKeys[] = {"X-DeskBot-Token", "X-DeskBot-OTA-Password"};
  server.collectHeaders(headerKeys, 2);
  server.on("/api/telemetry", HTTP_POST, handleTelemetry);
  server.on("/api/notify", HTTP_POST, handleTelemetry);
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302, "text/plain", "redirect"); });
}

void makeApName() {
  const uint32_t chipId = static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFF);
  apSsid = "DeskBot-" + String(chipId, HEX);
  apSsid.toUpperCase();
}

void startSetupAP() {
  makeApName();
  setupMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid.c_str(), AP_PASSWORD);
  server.begin();
  drawSetupScreen();
  Serial.println("Setup AP: " + apSsid);
  Serial.println("Setup password: " + String(AP_PASSWORD));
  Serial.println("Open http://192.168.4.1/");
}

void setupOta() {
  ArduinoOTA.setHostname("deskbot-display");
  if (!config.otaPassword.isEmpty()) ArduinoOTA.setPassword(config.otaPassword.c_str());
  ArduinoOTA.onStart([]() { Serial.println("OTA start"); });
  ArduinoOTA.onEnd([]() { Serial.println("OTA complete"); });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("OTA %u%%\n", progress * 100 / total);
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("OTA error: %u\n", error);
  });
  ArduinoOTA.begin();
  otaReady = true;
  Serial.println("OTA ready: deskbot-display.local");
}
bool connectWiFi() {
  if (config.ssid.isEmpty()) return false;
  setupMode = false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("deskbot-display");
  WiFi.begin(config.ssid.c_str(), config.password.c_str());
  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < WIFI_TIMEOUT_MS) {
    lcd.fillScreen(color(9, 17, 28));
    lcd.setTextColor(color(82, 225, 208));
    lcd.setTextSize(2);
    lcd.drawString("Wi-Fi", 31, 38);
    lcd.setTextSize(1);
    lcd.setTextColor(color(140, 164, 184));
    lcd.drawString("connecting...", 27, 67);
    delay(250);
  }
  if (WiFi.status() != WL_CONNECTED) return false;

  configTzTime(config.timezone.c_str(), "pool.ntp.org", "time.nist.gov");
  Serial.println("Wi-Fi connected: " + WiFi.localIP().toString());
  server.begin();
  setupOta();
  return true;
}

void handleSerialCommands() {
  if (!Serial.available()) return;
  String command = Serial.readStringUntil('\n');
  command.trim();
  if (!command.startsWith("WIFI ")) return;

  const int separator = command.indexOf(' ', 5);
  if (separator <= 5 || separator >= static_cast<int>(command.length()) - 1) {
    Serial.println("WIFI command format: WIFI <ssid> <password>");
    return;
  }

  config.ssid = command.substring(5, separator);
  config.password = command.substring(separator + 1);
  saveConfig();
  Serial.println("Wi-Fi credentials saved; restarting.");
  delay(200);
  ESP.restart();
}
} // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  loadConfig();
  lastActivityAt = millis();
  activePage = firstEnabledPage();

  lcd.init();
  lcd.setRotation(3); // Hardware rotated left 90 degrees.
  lcd.setBrightness(config.brightness);
  lcd.setTextWrap(false);
  pinMode(TOUCH_PIN, INPUT);

  setupRoutes();
  if (!connectWiFi()) startSetupAP();
  if (!setupMode) {
    refreshMetrics();
    nextFetchAt = millis() + static_cast<uint32_t>(config.refreshSeconds) * 1000UL;
    drawActivePage();
    displayDirty = false;
  }
}

void loop() {
  server.handleClient();
  handleSerialCommands();
  if (otaReady) ArduinoOTA.handle();

  if (setupMode) {
    delay(20);
    return;
  }
  handleTouch();
  updateFocus();
  updateNotice();
  updatePetAnimation();
  if (activePage == 6 && focusState != FOCUS_IDLE) {
    const uint32_t focusSecond = millis() / 1000UL;
    if (focusSecond != lastFocusRenderSecond) {
      lastFocusRenderSecond = focusSecond;
      displayDirty = true;
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (!wifiScreenDrawn) {
      lcd.fillScreen(color(9, 17, 28));
      lcd.setTextColor(color(255, 119, 119));
      lcd.setTextSize(2);
      lcd.drawString("NO WIFI", 20, 55);
      lcd.setTextSize(1);
      lcd.drawString("reconnecting...", 23, 84);
      wifiScreenDrawn = true;
    }
    WiFi.reconnect();
    delay(1000);
    return;
  }
  wifiScreenDrawn = false;
  updateScreensaver();

  struct tm currentTime;
  if (getLocalTime(&currentTime, 10) && currentTime.tm_min != lastRenderedMinute) {
    lastRenderedMinute = currentTime.tm_min;
    displayDirty = true;
  }
  if (millis() >= nextFetchAt) {
    refreshMetrics();
    nextFetchAt = millis() + static_cast<uint32_t>(config.refreshSeconds) * 1000UL;
    displayDirty = true;
  }
  if (displayDirty) {
    drawActivePage();
    displayDirty = false;
    dashboardRemoteDirty = false;
  } else if (dashboardRemoteDirty && !screensaverActive && activePage == 0) {
    drawDashboardRemoteRow();
    dashboardRemoteDirty = false;
  }
  delay(5);
}
