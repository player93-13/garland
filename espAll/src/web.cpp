#ifdef ESP32
#include <AsyncTCP.h>
#include "AsyncUDP.h"
#elif defined(ESP8266)
#include <ESPAsyncTCP.h>
#include <ESPAsyncUDP.h>
#endif
#include "AsyncJson.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include "palette.h"
#include "anim.h"
#include "config.h"
#include "web.h"
#include "validate.h"
#include "storage_parse.h"

#define JSONpalFile "/pallete.json"

// Wiring handed in by the composition root (main.cpp) via WebServerSetup().
// No extern globals in this file anymore (E3): engine, state, custom
// palette storage, rounds and the video exchange all come through g_app.
static GarlandApp *g_app = nullptr;

AsyncWebServer server(80); // Create a webserver object that listens for HTTP request on port 80
AsyncWebSocket ws("/ws");
AsyncUDP udp;

// B13: accumulated /calibrate request body (single request at a time, as
// served by ESPAsyncWebServer body handlers).
static CalibrateBodyAssembler calibrateBody;
static bool calibrateBodyRejectedResponded = false; // send the 400 only once per body

void handleSendCommand(AsyncWebServerRequest *request);
void handleNewPal(AsyncWebServerRequest *request);
void handleDelPal(AsyncWebServerRequest *request);
void handleCalibrate(AsyncWebServerRequest *request);
void handleCalibrateBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
void addNePalToFile(long id, String palName, String colors);
void deletePal(int id);
void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len);
void wsRunColor(Color c);

void WebServerSetup(GarlandApp &app)
{
  g_app = &app;
  if (udp.listen(3265)) { // прием видеокадра
    udp.onPacket([](AsyncUDPPacket packet) {
      // Engine-owned double buffer: writes the inactive frame, oversize dropped.
      // The web layer only publishes; it never touches the readable buffer.
      if (g_app != nullptr)
        g_app->video.receive(packet.data(), packet.length());
      });
  }

  server.on("/heap", HTTP_GET, [](AsyncWebServerRequest *request) { request->send(200, "text/plain", String(ESP.getFreeHeap())); });
  server.serveStatic(JSONpalFile, LittleFS, JSONpalFile).setCacheControl("no-cache");
  server.serveStatic(CalibrationFileName, LittleFS, CalibrationFileName).setCacheControl("no-cache");
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html").setCacheControl("max-age=604800");
  server.onNotFound([](AsyncWebServerRequest *request) { request->send(404); });
  server.on("/effset", HTTP_POST, handleSendCommand);
  server.on("/newpal", HTTP_POST, handleNewPal); // Создание новой палитры
  server.on("/delpal", HTTP_POST, handleDelPal); // Удаление custom - палитры
  server.on("/calibrate", HTTP_POST, handleCalibrate, nullptr, handleCalibrateBody);
  server.on("/calibrate_save", HTTP_POST, handleCalibrate, nullptr, handleCalibrateBody);

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  server.begin(); // Actually start the server
#ifdef DEBUG
  Serial.println("HTTP server started");
#endif
}

int char2int(char input)
{
  if (input >= '0' && input <= '9')
    return input - '0';
  if (input >= 'A' && input <= 'F')
    return input - 'A' + 10;
  if (input >= 'a' && input <= 'f')
    return input - 'a' + 10;
  return 0;
}

void hex2bin(const char *src, byte *target)
{
  while (*src && src[1])
  {
    *(target++) = char2int(*src) * 16 + char2int(src[1]);
    src += 2;
  }
}

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len)
{
  if (type == WS_EVT_DATA)
  {
    AwsFrameInfo *info = (AwsFrameInfo *)arg;
    if (info->final && info->index == 0 && info->len == len)
    {
      if (info->opcode == WS_TEXT)
      {
        Color _c;
        if (parseWsColor(data, len, _c))
        {
          wsRunColor(_c);
        }
      }
    }
  }
}

void wsRunColor(Color _c)
{
  g_app->customPalette.numColors = 1;
  g_app->customColors[0] = _c;

  g_app->anim.setAnim(ANIM_FILL_ID);
  g_app->anim.setPaletteById(PALCUSTOM_ID);
}

// Single read/write path for pallete.json (E3): every operation reads the
// document once through here and, when it writes, serializes it once here.
// A failed read returns false and callers must not write (E0 behavior).
static bool readPaletteDocument(JsonDocument &doc)
{
  File _f = LittleFS.open(JSONpalFile, "r");
  if (!_f)
    return false;
  DeserializationError _error = deserializeJson(doc, _f);
  _f.close();
  if (_error) {
#ifdef DEBUG
    Serial.print(F("deserializeJson() failed: "));
    Serial.println(_error.c_str());
#endif
    return false;
  }
  return true;
}

static bool writePaletteDocument(JsonDocument &doc)
{
  File _fw = LittleFS.open(JSONpalFile, "w");
  if (!_fw)
    return false;
  serializeJson(doc, _fw);
  _fw.close();
#ifdef DEBUG
  Serial.print(JSONpalFile);
  Serial.println(" updated.");
#endif
  return true;
}

void loadCustomPal(GarlandApp &app, int pId)
{
  JsonDocument _doc;
  if (!readPaletteDocument(_doc))
  {
    app.customPalette.numColors = 0; // B16 guard yields black instead of a stale palette
    return;
  }
  int pindex = -1;
  for (int i = 0; i < _doc.size(); i++)
  {
    int pid = _doc[i]["id"];
    if (pid == pId)
    {
      pindex = i;
      break;
    }
  }
  if (pindex == -1)
  {
    app.customPalette.numColors = 0; // B16 guard yields black instead of a stale palette
    return;
  }

  int leng = clampCustomColorCount((int)_doc[pindex]["colors"].size(), kCustomPaletteCapacity); // B4
  app.customPalette.numColors = leng;
  for (int j = 0; j < leng; j++)
  {
    char str[7];
    for (int i = 0; i < 6; i++)
    {
      String temp = _doc[pindex]["colors"][j];
      str[i] = temp[i];
    }
    str[6] = '\0';
    byte color[3] = {0, 0, 0}; // short/non-string entries stay deterministic black
    hex2bin(str, color);

    Color _c;
    _c.r = color[0];
    _c.g = color[1];
    _c.b = color[2];

    app.customColors[j] = _c;
  }
}

void handleSendCommand(AsyncWebServerRequest *request)
{
  if (request->hasParam("b1", true) && request->hasParam("b2", true))
  {
    int aId = request->getParam("b1", true)->value().toInt();
    int pId = request->getParam("b2", true)->value().toInt();
    if (aId < 0 || aId > 101)
      aId = 101; // avoid (byte) truncation in setAnim wrapping to a valid anim

    g_app->state.animId = aId;
    g_app->state.palId = pId;

    EffectParams params;
    params.speed = g_app->state.speed; // absent "speed" field keeps the previous speed
    if (request->hasParam("speed", true))
    {
      params.speed = clampSpeed(request->getParam("speed", true)->value().toFloat());
      g_app->state.speed = params.speed;
    }
    SaveConfig(g_app->state);

    if (pId > kCustomPaletteIdThreshold)
    {
      loadCustomPal(*g_app, pId);
      pId = PALCUSTOM_ID;
    }

    g_app->anim.setAnim(aId, params);
    g_app->anim.setPaletteById(pId);

    request->send(200);
    return;
  }

  request->send(400);
}

void handleNewPal(AsyncWebServerRequest *request)
{
  if (request->hasParam("palname", true) && request->hasParam("sc", true))
  {
    String palname = request->getParam("palname", true)->value();
    String sc = request->getParam("sc", true)->value();
    long id = random(101, 10000000);
#ifdef DEBUG
    Serial.print("http post [newpal] palname:");
    Serial.print(palname);
    Serial.print(", sc:");
    Serial.println(sc);
#endif

    addNePalToFile(id, palname, sc);

    request->redirect("/");
    return;
  }

  request->send(400);
}

void handleDelPal(AsyncWebServerRequest *request)
{
  if (request->hasParam("id", true))
  {
    int id = request->getParam("id", true)->value().toInt();

#ifdef DEBUG
    Serial.print("http post [delpal] id:");
    Serial.println(id);
#endif

    deletePal(id);

    request->redirect("/");
    return;
  }

  request->send(400);
}

void handleCalibrate(AsyncWebServerRequest *request)
{

}

void handleCalibrateBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
  // B13: the body may arrive in several chunks; only parse (and act on) the
  // complete assembled body. Oversize/out-of-order bodies are dropped (400)
  // and the previous rounds/calibration are kept.
  if (index == 0)
    calibrateBodyRejectedResponded = false; // first chunk of a new body
  CalibrateBodyAssembler::AppendResult result = calibrateBody.append(data, len, index, total);
  if (result == CalibrateBodyAssembler::AppendResult::Incomplete)
    return; // wait for the remaining chunks, no response yet
  if (result == CalibrateBodyAssembler::AppendResult::Rejected)
  {
    calibrateBody.reset();
    if (!calibrateBodyRejectedResponded)
    {
      calibrateBodyRejectedResponded = true;
#ifdef DEBUG
      Serial.println(F("calibrate body rejected (oversize/out-of-order)"));
#endif
      request->send(400);
    }
    return; // remaining chunks of this body are dropped silently
  }

  uint16_t newCount = g_app->roundsCount;
  if (!parseCalibrationText(calibrateBody.text(), calibrateBody.length(), g_app->rounds, kRoundsCapacity, newCount))
  {
    calibrateBody.reset();
    request->send(400); // keep previous rounds/calibration on corrupt body (B15)
    return;
  }
  g_app->roundsCount = newCount;

  if (request->url() == "/calibrate_save")
  {
    SaveCalibration(calibrateBody.bytes(), calibrateBody.length()); // full assembled body
    calibrateBody.reset();
    request->redirect("/");
    return;
  }

  calibrateBody.reset();
  g_app->anim.setAnim(ANIM_CALIBRATE_ID);
  request->send(200);
}

void addNePalToFile(long id, String palName, String colors)
{
  JsonDocument _doc;
  if (!readPaletteDocument(_doc))
    return; // broken file: no write (E0 behavior)

  JsonDocument _newP;
  _newP["id"] = id;
  _newP["name"] = palName;
  JsonArray _colrs = _newP["colors"].to<JsonArray>();
  for (int i = 0; i < colors.length(); i += 6)
  {
    _colrs.add(colors.substring(i, i + 6));
  }

  _doc.add(_newP);
  writePaletteDocument(_doc);
}

void deletePal(int id)
{
  JsonDocument _doc;
  if (!readPaletteDocument(_doc))
    return; // broken file: no write (E0 behavior)

  for (int i = 0; i < _doc.size(); i++)
  {
    int pid = _doc[i]["id"];
    if (pid == id)
    {
      _doc.remove(i);
      break;
    }
  }
  writePaletteDocument(_doc);
}
