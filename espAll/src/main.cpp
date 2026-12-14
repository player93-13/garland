#ifdef ESP32
#include <WiFi.h>
//#include <FS.h>
#include <LittleFS.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#endif

#include <WiFiManager.h> // https://github.com/tzapu/WiFiManager
#include "anim.h"
#include "config.h"
#include "web.h"
#include "engine_commands.h"
#include <ArduinoOTA.h>

typedef signed char         sint8_t;

//#define DEBUG
// Composition-root wiring only: the objects themselves are owned by their
// modules (anim in anim.cpp, State/rounds in config.cpp, PalCustom in
// anim.cpp); main passes references around in GarlandApp (config.h).
extern Anim anim;
extern LastState State;
extern Color PalCustom_[];
extern TreeRound rounds[];
extern uint16_t rounds_count;

WiFiManager wm;

// Wiring: references only, no copies. Function-local static (built on first
// call from setup(), after all globals exist) instead of file scope: avoids
// the cross-TU static init order on anim.videoExchange().
// The command mailbox (~1.7 KB, engine_commands.h) is allocated once on the
// heap at boot: ESP32-S2 static DRAM (dram0_0_seg) has no room left for it.
static GarlandApp &App()
{
  static EngineMailbox *commands = new EngineMailbox();
  static GarlandApp app{anim, State, PalCustom, PalCustom_, rounds, rounds_count, anim.videoExchange(), *commands};
  return app;
}

void setup() {
  // Composition root, top to bottom (E3): Serial -> power -> WiFiManager
  // autoConnect -> LittleFS.begin() (checked) -> config -> engine -> web -> OTA.
  // 1. Serial
  Serial.begin(115200);         // Start the Serial communication to send messages to the computer
  WiFi.mode(WIFI_STA);

  // 2. Power (PIN_PS_ON)
  pinMode(PIN_PS_ON, OUTPUT);
  digitalWrite(PIN_PS_ON, HIGH);

  GarlandApp &app = App();

  // 3. WiFi (saved credentials, otherwise the GarlandSetup config portal)
  //wm.resetSettings();
  //wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(60);
  bool connected = wm.autoConnect("GarlandSetup");
  if (connected) {
    Serial.println("connected...yeey :)");
  }
  else {
    Serial.println("Configportal running");
  }

  // 4. Filesystem, checked (B14: before any config/web file access)
  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed");
  }

  // 5. Config (lastState + custom palette load when palId is custom)
  LoadConfig(app);

  // 6. Engine
  AnimSetup(app);

  // 7-8. Web + OTA (only with a network connection, as before; on portal
  // timeout the engine above still runs from the saved config).
  if (connected) {
    WebServerSetup(app);
    ArduinoOTA.begin();
  }
}

void loop(void) {
  //wm.process();
  AnimApplyCommands(App()); // web commands land between frames, on this thread only
  anim.run();
  ArduinoOTA.handle();
}
