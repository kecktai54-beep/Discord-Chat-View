#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

namespace {

constexpr char kApSsid[] = "ESP32-Discord-Setup";
constexpr char kDiscordApi[] = "https://discord.com/api/v10/channels/";
constexpr char kDiscordHost[] = "discord.com";
constexpr uint16_t kHttpsPort = 443;
constexpr size_t kMaxMessageLength = 2000;

const char kChatPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <meta name="theme-color" content="#232428">
  <title>ESP32 Discord Chat</title>
  <style>
    :root{color-scheme:dark;font:16px system-ui,sans-serif;background:#232428;color:#f2f3f5}
    *{box-sizing:border-box}body{margin:0;min-height:100vh;display:flex;justify-content:center}
    main{width:min(760px,100%);height:100vh;display:flex;flex-direction:column;padding:16px}
    header{padding:8px 0 16px;border-bottom:1px solid #41434a}
    h1{font-size:1.15rem;margin:0 0 5px}#status{font-size:.85rem;color:#b5bac1}
    #messages{flex:1;overflow:auto;padding:14px 0}
    .message{padding:9px 10px;margin-bottom:8px;background:#2b2d31;border-radius:8px;overflow-wrap:anywhere}
    .author{font-weight:700;color:#c9a7ff;margin-bottom:3px}.content{white-space:pre-wrap}
    form{display:flex;gap:8px;padding-top:12px;border-top:1px solid #41434a}
    textarea{flex:1;resize:none;min-height:48px;max-height:140px;padding:12px;border:0;border-radius:8px;background:#383a40;color:#fff;font:inherit}
    button{border:0;border-radius:8px;padding:0 18px;background:#5865f2;color:#fff;font-weight:700;font:inherit}
    button:disabled{opacity:.55}a{color:#c9a7ff}
  </style>
</head>
<body>
<main>
  <header><h1>ESP32 Discord Chat</h1><div id="status">Connecting…</div></header>
  <section id="messages" aria-live="polite"></section>
  <form id="send-form">
    <textarea id="message" maxlength="2000" placeholder="Message this channel…" required></textarea>
    <button id="send" type="submit">Send</button>
  </form>
</main>
<script>
const list=document.querySelector("#messages"),statusLine=document.querySelector("#status");
const form=document.querySelector("#send-form"),input=document.querySelector("#message"),send=document.querySelector("#send");
let previous="";
async function refresh(){
  try{
    const response=await fetch("/api/messages",{cache:"no-store"});
    if(!response.ok)throw new Error((await response.json()).error||"Could not load messages");
    const messages=await response.json();
    const key=JSON.stringify(messages);
    if(key!==previous){
      const nearBottom=list.scrollHeight-list.scrollTop-list.clientHeight<80;
      list.replaceChildren();
      for(const item of messages.slice().reverse()){
        const row=document.createElement("article"),author=document.createElement("div"),content=document.createElement("div");
        row.className="message";author.className="author";content.className="content";
        author.textContent=item.author?.username||"Unknown";content.textContent=item.content||"";
        row.append(author,content);list.append(row);
      }
      if(nearBottom)list.scrollTop=list.scrollHeight;
      previous=key;
    }
    statusLine.textContent="Connected · refreshes every 8 seconds";
  }catch(error){statusLine.textContent=error.message}
}
form.addEventListener("submit",async event=>{
  event.preventDefault();const message=input.value.trim();if(!message)return;
  send.disabled=true;statusLine.textContent="Sending…";
  try{
    const body=new URLSearchParams({message});
    const response=await fetch("/api/send",{method:"POST",headers:{"Content-Type":"application/x-www-form-urlencoded"},body});
    const result=await response.json();if(!response.ok)throw new Error(result.error||"Message could not be sent");
    input.value="";await refresh();
  }catch(error){statusLine.textContent=error.message}
  finally{send.disabled=false;input.focus()}
});
refresh();setInterval(refresh,8000);
</script>
</body>
</html>
)HTML";

const char kSetupPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <meta name="theme-color" content="#232428">
  <title>Set up ESP32 Discord Chat</title>
  <style>
    :root{color-scheme:dark;font:16px system-ui,sans-serif;background:#232428;color:#f2f3f5}
    *{box-sizing:border-box}body{margin:0;padding:24px;min-height:100vh;display:grid;place-items:center}
    main{width:min(440px,100%);padding:24px;background:#2b2d31;border-radius:12px}
    h1{font-size:1.35rem;margin-top:0}p{color:#b5bac1;line-height:1.5}
    label{display:block;margin:16px 0 6px;font-weight:650}
    input{width:100%;padding:12px;border:1px solid #41434a;border-radius:7px;background:#383a40;color:#fff;font:inherit}
    button{width:100%;margin-top:22px;padding:12px;border:0;border-radius:7px;background:#5865f2;color:white;font:inherit;font-weight:700}
    .note{font-size:.88rem}
  </style>
</head>
<body>
<main>
  <h1>Set up Discord Chat</h1>
  <p>Enter your Wi-Fi details and a Discord bot token with permission to view and send messages in the target channel.</p>
  <form method="post" action="/save">
    <label for="ssid">Wi-Fi network name</label>
    <input id="ssid" name="ssid" maxlength="32" value="%SSID%" required autocomplete="off">
    <label for="wifi_password">Wi-Fi password</label>
    <input id="wifi_password" name="wifi_password" type="password" maxlength="64" autocomplete="new-password">
    <label for="token">Discord bot token</label>
    <input id="token" name="token" type="password" maxlength="256" required autocomplete="off">
    <label for="channel">Discord channel ID</label>
    <input id="channel" name="channel" inputmode="numeric" maxlength="25" value="%CHANNEL%" required>
    <button type="submit">Save and restart</button>
  </form>
  <p class="note">The setup hotspot is open and this local setup page uses HTTP. Configure it only in a trusted place. Saved secrets are kept in ESP32 NVS and are never shown in the chat page.</p>
</main>
</body>
</html>
)HTML";

AsyncWebServer server(80);
DNSServer dnsServer;
Preferences preferences;
SemaphoreHandle_t discordMutex;
String wifiSsid;
String wifiPassword;
String discordToken;
String channelId;
bool setupMode = false;

bool allDigits(const String& value) {
  if (value.isEmpty()) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    if (!isDigit(value[i])) return false;
  }
  return true;
}

String authorizationValue() {
  if (discordToken.startsWith("Bot ") || discordToken.startsWith("Bearer ")) {
    return discordToken;
  }
  return "Bot " + discordToken;
}

bool prepareDiscordClient(WiFiClientSecure& client, HTTPClient& http, const String& url) {
  client.useBuiltinCACertBundle();
  client.setTimeout(15000);
  http.setTimeout(15000);
  http.setReuse(false);
  if (!http.begin(client, url)) return false;
  http.addHeader("Authorization", authorizationValue());
  http.addHeader("User-Agent", "ESP32DiscordChat/1.0");
  return true;
}

bool fetchMessages(String& result, int& status) {
  WiFiClientSecure client;
  HTTPClient http;
  const String url = String(kDiscordApi) + channelId + "/messages?limit=20";
  if (!prepareDiscordClient(client, http, url)) {
    status = 502;
    return false;
  }

  status = http.GET();
  if (status != HTTP_CODE_OK) {
    http.end();
    return false;
  }

  JsonDocument filter;
  filter[0]["author"]["username"] = true;
  filter[0]["content"] = true;
  JsonDocument messages;
  const DeserializationError error = deserializeJson(
      messages, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (error) {
    status = 502;
    return false;
  }

  serializeJson(messages, result);
  status = HTTP_CODE_OK;
  return true;
}

bool sendMessage(const String& message, int& status) {
  WiFiClientSecure client;
  HTTPClient http;
  const String url = String(kDiscordApi) + channelId + "/messages";
  if (!prepareDiscordClient(client, http, url)) {
    status = 502;
    return false;
  }

  JsonDocument payload;
  payload["content"] = message;
  String body;
  serializeJson(payload, body);
  http.addHeader("Content-Type", "application/json");
  status = http.POST(body);
  http.end();
  return status >= 200 && status < 300;
}

void startSetupAccessPoint() {
  setupMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(kApSsid);
  dnsServer.start(53, "*", WiFi.softAPIP());
  Serial.printf("Setup access point: %s (%s)\n", kApSsid,
                WiFi.softAPIP().toString().c_str());
}

String setupPageWithValues() {
  String page(kSetupPage);
  page.replace("%CHANNEL%", channelId);
  String escapedSsid;
  escapedSsid.reserve(wifiSsid.length());
  for (size_t i = 0; i < wifiSsid.length(); ++i) {
    const char character = wifiSsid[i];
    switch (character) {
      case '&': escapedSsid += F("&amp;"); break;
      case '<': escapedSsid += F("&lt;"); break;
      case '>': escapedSsid += F("&gt;"); break;
      case '"': escapedSsid += F("&quot;"); break;
      case '\'': escapedSsid += F("&#39;"); break;
      default: escapedSsid += character; break;
    }
  }
  page.replace("%SSID%", escapedSsid);
  return page;
}

void registerRoutes() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (setupMode) {
      request->send(200, "text/html; charset=utf-8", setupPageWithValues());
    } else {
      request->send(200, "text/html; charset=utf-8", kChatPage);
    }
  });

  server.on("/save", HTTP_POST, [](AsyncWebServerRequest* request) {
    if (!request->hasParam("ssid", true) ||
        !request->hasParam("wifi_password", true) ||
        !request->hasParam("token", true) ||
        !request->hasParam("channel", true)) {
      request->send(400, "text/plain", "Missing setup fields.");
      return;
    }

    const String newSsid = request->getParam("ssid", true)->value();
    const String newPassword = request->getParam("wifi_password", true)->value();
    const String newToken = request->getParam("token", true)->value();
    const String newChannel = request->getParam("channel", true)->value();
    if (newSsid.isEmpty() || newSsid.length() > 32 ||
        newPassword.length() > 64 || newToken.isEmpty() ||
        newToken.length() > 256 || newChannel.length() > 25 ||
        !allDigits(newChannel)) {
      request->send(400, "text/plain", "Please check the field values and try again.");
      return;
    }

    preferences.putString("ssid", newSsid);
    preferences.putString("wifi_password", newPassword);
    preferences.putString("discord_token", newToken);
    preferences.putString("channel_id", newChannel);
    request->send(200, "text/html; charset=utf-8",
                  "<!doctype html><meta name='viewport' content='width=device-width'>"
                  "<title>Saved</title><p>Saved. The ESP32 is restarting and will join your Wi-Fi.</p>");
    delay(700);
    ESP.restart();
  });

  server.on("/api/messages", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (setupMode) {
      request->send(503, "application/json", "{\"error\":\"Complete setup first.\"}");
      return;
    }
    if (xSemaphoreTake(discordMutex, pdMS_TO_TICKS(15000)) != pdTRUE) {
      request->send(503, "application/json", "{\"error\":\"Discord is busy. Try again.\"}");
      return;
    }
    String response;
    int status = 0;
    const bool success = fetchMessages(response, status);
    xSemaphoreGive(discordMutex);
    if (!success) {
      request->send(status == 401 || status == 403 ? status : 502, "application/json",
                    "{\"error\":\"Discord could not load messages. Check the bot token, "
                    "channel access, and connection.\"}");
      return;
    }
    request->send(200, "application/json", response);
  });

  server.on("/api/send", HTTP_POST, [](AsyncWebServerRequest* request) {
    if (setupMode) {
      request->send(503, "application/json", "{\"error\":\"Complete setup first.\"}");
      return;
    }
    if (!request->hasParam("message", true)) {
      request->send(400, "application/json", "{\"error\":\"Message is required.\"}");
      return;
    }
    String message = request->getParam("message", true)->value();
    message.trim();
    if (message.isEmpty() || message.length() > kMaxMessageLength) {
      request->send(400, "application/json", "{\"error\":\"Messages must contain 1-2000 characters.\"}");
      return;
    }
    if (xSemaphoreTake(discordMutex, pdMS_TO_TICKS(15000)) != pdTRUE) {
      request->send(503, "application/json", "{\"error\":\"Discord is busy. Try again.\"}");
      return;
    }
    int status = 0;
    const bool success = sendMessage(message, status);
    xSemaphoreGive(discordMutex);
    if (!success) {
      request->send(status == 401 || status == 403 ? status : 502, "application/json",
                    "{\"error\":\"Discord could not send the message. Check the bot token, "
                    "channel access, and connection.\"}");
      return;
    }
    request->send(200, "application/json", "{\"ok\":true}");
  });

  server.onNotFound([](AsyncWebServerRequest* request) {
    if (setupMode) {
      request->redirect("/");
    } else {
      request->send(404, "text/plain", "Not found");
    }
  });
}

}  // namespace

void setup() {
  Serial.begin(115200);
  preferences.begin("discord-chat", false);
  wifiSsid = preferences.getString("ssid", "");
  wifiPassword = preferences.getString("wifi_password", "");
  discordToken = preferences.getString("discord_token", "");
  channelId = preferences.getString("channel_id", "");
  discordMutex = xSemaphoreCreateMutex();
  if (discordMutex == nullptr) {
    Serial.println("Unable to create Discord request mutex.");
    return;
  }

  if (wifiSsid.isEmpty() || discordToken.isEmpty() || !allDigits(channelId)) {
    startSetupAccessPoint();
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSsid.c_str(), wifiPassword.c_str());
    Serial.printf("Connecting to Wi-Fi: %s\n", wifiSsid.c_str());
    const uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
      delay(250);
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("Chat page: http://%s/\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("Wi-Fi connection failed; starting setup access point.");
      startSetupAccessPoint();
    }
  }

  registerRoutes();
  server.begin();
}

void loop() {
  if (setupMode) dnsServer.processNextRequest();
  delay(2);
}
