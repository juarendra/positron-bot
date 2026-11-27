#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>

#include "display.h"
#include "web_page.h"

namespace {

constexpr char FIRMWARE_VERSION[] = "0.1.0";
constexpr char AP_PASSWORD[] = "deskbot-setup";
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t RENDER_INTERVAL_MS = 1000;
constexpr int TOUCH_PIN = 13;
constexpr uint32_t TOUCH_DEBOUNCE_MS = 70;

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

  bool aiValid = false;
  double aiDailyCost = 0;

  bool weatherValid = false;
  double temperature = 0;
  int humidity = 0;
  int weatherCode = -1;

  String lastError;
  uint32_t lastUpdated = 0;
};

Config config;
Metrics metrics;
WebServer server(80);
deskbot::Display lcd;
String apSsid;
bool setupMode = false;
uint32_t nextFetchAt = 0;
uint32_t nextRenderAt = 0;
uint8_t activePage = 0;
bool touchPressed = false;
uint32_t touchStartedAt = 0;
uint32_t touchEdgeAt = 0;

uint16_t color(uint8_t r, uint8_t g, uint8_t b) {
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
}

void loadConfig() {
  Preferences prefs;
  prefs.begin("deskbot", true);
  config.ssid = prefs.getString("ssid", "");
  config.password = prefs.getString("pass", "");
  config.youtubeKey = prefs.getString("yt_key", "");
  config.youtubeChannel = prefs.getString("yt_chan", "");
  config.openaiKey = prefs.getString("oa_key", "");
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
  prefs.putString("tz", config.timezone);
  prefs.putString("currency", config.currency);
  prefs.putFloat("lat", config.latitude);
  prefs.putFloat("lon", config.longitude);
  prefs.putUChar("bright", config.brightness);
  prefs.putUShort("refresh", config.refreshSeconds);
  prefs.putBool("show_btc", config.showBtc);
  prefs.putBool("show_yt", config.showYoutube);
  prefs.putBool("show_ai", config.showAi);
  prefs.putBool("show_wx", config.showWeather);
  prefs.putBool("show_sys", config.showSystem);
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
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (!http.begin(client, url)) return false;
  http.setTimeout(7000);
  http.addHeader("Accept", "application/json");
  if (!bearer.isEmpty()) http.addHeader("Authorization", "Bearer " + bearer);

  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    http.end();
    return false;
  }
  const DeserializationError error = deserializeJson(document, http.getStream());
  http.end();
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

void fetchBitcoin() {
  JsonDocument document;
  const String url = "https://api.coingecko.com/api/v3/simple/price?ids=bitcoin&vs_currencies=" +
                     urlEncode(config.currency) + "&include_24hr_change=true";
  if (!fetchJson(url, document)) {
    metrics.lastError = "BTC request failed";
    return;
  }

  JsonObject bitcoin = document["bitcoin"].as<JsonObject>();
  if (bitcoin.isNull() || bitcoin[config.currency.c_str()].isNull()) {
    metrics.lastError = "BTC data missing";
    return;
  }
  metrics.btcPrice = bitcoin[config.currency.c_str()].as<double>();
  metrics.btcChange = bitcoin["usd_24h_change"].as<double>();
  metrics.btcValid = true;
}

void fetchYouTube() {
  if (config.youtubeKey.isEmpty() || config.youtubeChannel.isEmpty()) {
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
  const String channelUrl = "https://www.googleapis.com/youtube/v3/channels?part=statistics,contentDetails" +
                            selector + "&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(channelUrl, channelDocument)) {
    metrics.lastError = "YouTube channel failed";
    return;
  }

  JsonArray items = channelDocument["items"].as<JsonArray>();
  if (items.isNull() || items.size() == 0) {
    metrics.lastError = "YouTube channel missing";
    return;
  }

  JsonObject channel = items[0];
  JsonObject statistics = channel["statistics"].as<JsonObject>();
  metrics.youtubeSubscribers = jsonCount(statistics["subscriberCount"]);
  metrics.youtubeViews = jsonCount(statistics["viewCount"]);
  metrics.youtubeValid = true;

  const String uploads = channel["contentDetails"]["relatedPlaylists"]["uploads"].as<String>();
  if (uploads.isEmpty()) return;

  JsonDocument playlistDocument;
  const String playlistUrl = "https://www.googleapis.com/youtube/v3/playlistItems?part=contentDetails&playlistId=" +
                             urlEncode(uploads) + "&maxResults=1&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(playlistUrl, playlistDocument)) return;
  JsonArray playlistItems = playlistDocument["items"].as<JsonArray>();
  if (playlistItems.isNull() || playlistItems.size() == 0) return;

  const String videoId = playlistItems[0]["contentDetails"]["videoId"].as<String>();
  if (videoId.isEmpty()) return;
  JsonDocument videoDocument;
  const String videoUrl = "https://www.googleapis.com/youtube/v3/videos?part=statistics&id=" +
                          urlEncode(videoId) + "&key=" + urlEncode(config.youtubeKey);
  if (!fetchJson(videoUrl, videoDocument)) return;
  JsonArray videos = videoDocument["items"].as<JsonArray>();
  if (videos.isNull() || videos.size() == 0) return;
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

  String labels[5];
  String values[5];
  uint16_t rowColors[5];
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
  lcd.drawString(title, 4, 3);
  lcd.setTextSize(1);
  lcd.setTextColor(white, bg);
  lcd.drawString("TOUCH = NEXT", 91, 8);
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
  } else {
    drawDetailRow(32, "RSSI", String(WiFi.RSSI()) + " dBm", cyan);
    drawDetailRow(63, "FREE HEAP", compactNumber(ESP.getFreeHeap()), white);
    drawDetailRow(94, "UPTIME", formatUptime(), white);
  }
}

void drawActivePage() {
  if (activePage == 0) drawDashboard();
  else drawMetricPage(activePage);
}

void handleTouch() {
  const uint32_t now = millis();
  const bool pressed = digitalRead(TOUCH_PIN) == HIGH;
  if (pressed == touchPressed || now - touchEdgeAt < TOUCH_DEBOUNCE_MS) return;

  touchEdgeAt = now;
  touchPressed = pressed;
  if (pressed) {
    touchStartedAt = now;
    return;
  }

  if (now - touchStartedAt >= TOUCH_DEBOUNCE_MS) {
    activePage = (activePage + 1) % 6;
    drawActivePage();
    nextRenderAt = now + RENDER_INTERVAL_MS;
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
  page.replace("{{CUR_USD}}", config.currency == "usd" ? "selected" : "");
  page.replace("{{CUR_IDR}}", config.currency == "idr" ? "selected" : "");
  page.replace("{{CUR_EUR}}", config.currency == "eur" ? "selected" : "");
  page.replace("{{CUR_SGD}}", config.currency == "sgd" ? "selected" : "");
  page.replace("{{SHOW_BTC}}", checked(config.showBtc));
  page.replace("{{SHOW_YOUTUBE}}", checked(config.showYoutube));
  page.replace("{{SHOW_AI}}", checked(config.showAi));
  page.replace("{{SHOW_WEATHER}}", checked(config.showWeather));
  page.replace("{{SHOW_SYSTEM}}", checked(config.showSystem));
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
  if (server.hasArg("currency")) config.currency = server.arg("currency");
  if (server.hasArg("timezone")) config.timezone = server.arg("timezone");
  if (server.hasArg("latitude")) config.latitude = server.arg("latitude").toFloat();
  if (server.hasArg("longitude")) config.longitude = server.arg("longitude").toFloat();
  if (server.hasArg("refresh")) config.refreshSeconds = static_cast<uint16_t>(server.arg("refresh").toInt());
  if (server.hasArg("brightness")) config.brightness = static_cast<uint8_t>(server.arg("brightness").toInt());
  config.showBtc = server.hasArg("show_btc");
  config.showYoutube = server.hasArg("show_youtube");
  config.showAi = server.hasArg("show_ai");
  config.showWeather = server.hasArg("show_weather");
  config.showSystem = server.hasArg("show_system");
  normalizeConfig();
  saveConfig();

  server.send(200, "text/html; charset=utf-8", "<meta name='viewport' content='width=device-width'><body style='font:18px system-ui;padding:2rem;background:#09111c;color:#eaf4ff'><h1>Saved</h1><p>DeskBot akan restart dan mencoba Wi-Fi baru.</p></body>");
  delay(800);
  ESP.restart();
}

void handleStatus() {
  String json = "{\"version\":\"" + String(FIRMWARE_VERSION) +
                "\",\"wifi\":\"" + (setupMode ? "setup" : "connected") +
                "\",\"rssi\":" + String(WiFi.RSSI()) +
                ",\"free_heap\":" + String(ESP.getFreeHeap()) +
                ",\"uptime_ms\":" + String(millis()) + "}";
  server.send(200, "application/json", json);
}

void setupRoutes() {
  server.on("/", HTTP_GET, handleSettings);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/api/status", HTTP_GET, handleStatus);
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
  return true;
}

} // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  loadConfig();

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
  }
}

void loop() {
  server.handleClient();

  if (setupMode) {
    if (millis() >= nextRenderAt) {
      drawSetupScreen();
      nextRenderAt = millis() + 1000;
    }
    delay(5);
    return;
  }
  handleTouch();

  if (WiFi.status() != WL_CONNECTED) {
    lcd.fillScreen(color(9, 17, 28));
    lcd.setTextColor(color(255, 119, 119));
    lcd.setTextSize(2);
    lcd.drawString("NO WIFI", 20, 55);
    lcd.setTextSize(1);
    lcd.drawString("reconnecting...", 23, 84);
    WiFi.reconnect();
    delay(1000);
    return;
  }

  if (millis() >= nextFetchAt) {
    refreshMetrics();
    nextFetchAt = millis() + static_cast<uint32_t>(config.refreshSeconds) * 1000UL;
  }
  if (millis() >= nextRenderAt) {
    drawActivePage();
    nextRenderAt = millis() + RENDER_INTERVAL_MS;
  }
  delay(5);
}
