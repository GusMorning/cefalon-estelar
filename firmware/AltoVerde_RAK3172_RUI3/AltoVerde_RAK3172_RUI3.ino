#include <Arduino.h>
#include "node_config.h"
#if ENABLE_LORAWAN
#include "secrets.h"
#endif

#if NODE_ID == 1 || NODE_ID == 4
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#endif

// Sketch RUI3 para RAK3172-E. La lectura es sintética mientras no se defina
// el cableado real de sensores de la PCB. RAK 4 solo reporta posición virtual.
#if UPLINK_INTERVAL_MS < 60000UL
#error "Usa un intervalo de al menos 60 s; el perfil de laboratorio recomendado es 5 min"
#endif

namespace {
constexpr uint8_t kPayloadVersion = 1;
constexpr uint8_t kFPort = 10;
constexpr uint8_t kPayloadSize = 7;
constexpr uint32_t kJoinRetrySeconds = 30;
constexpr uint32_t kStaggerPerNodeMs = 4000;
#if !ENABLE_LORAWAN
constexpr uint32_t kLocalReportIntervalMs = 5000;
#endif

struct NodeProfile {
  const char *name;
  uint8_t role;
  uint16_t baseline;
};

// role 1: nivel embalse (% x100); 2: aguas abajo (cm);
// role 3: caudal (m³/s x100); 4: compuerta virtual (% x100); 5: redundancia (% x100).
constexpr NodeProfile kProfiles[] = {
    {"RAK-01", 1, 6400},
    {"RAK-02", 2, 380},
    {"RAK-03", 3, 1840},
    {"RAK-04", 4, 0},
    {"RAK-05", 5, 6300},
};
constexpr NodeProfile kNode = kProfiles[NODE_ID - 1];

#if ENABLE_LORAWAN
uint8_t gJoinEui[8] = JOIN_EUI_BYTES;
uint8_t gDeviceEui[8];
uint8_t gAppKey[16];
#endif
bool gJoined = false;
#if NODE_ID == 1 || NODE_ID == 4
constexpr uint8_t kOledWidth = 128;
constexpr uint8_t kOledHeight = 64;
constexpr uint8_t kOledPageCount = 3;
constexpr uint32_t kButtonDebounceMs = 35;
Adafruit_SSD1306 gOled(kOledWidth, kOledHeight, &Wire, -1);
bool gOledReady = false;
uint32_t gLastOledMs = 0;
uint8_t gOledPage = 0;
struct ButtonState {
  uint8_t pin;
  bool lastReading;
  bool stableState;
  uint32_t changedAt;
};
ButtonState gButtons[] = {
    {(uint8_t)OLED_BUTTON_NEXT_PIN, HIGH, HIGH, 0},
    {(uint8_t)OLED_BUTTON_PREV_PIN, HIGH, HIGH, 0},
};
uint16_t sampleValue(uint16_t sequence);
#endif
uint16_t gSequence = 0;
uint32_t gLastUplinkMs = 0;
bool gHaveUplinkSchedule = false;
bool gConfigurationOk = true;

#if ENABLE_LORAWAN
void loadNodeCredentials() {
#if NODE_ID == 1
  const uint8_t deviceEui[8] = DEV_EUI_1_BYTES;
  const uint8_t appKey[16] = APP_KEY_1_BYTES;
#elif NODE_ID == 2
  const uint8_t deviceEui[8] = DEV_EUI_2_BYTES;
  const uint8_t appKey[16] = APP_KEY_2_BYTES;
#elif NODE_ID == 3
  const uint8_t deviceEui[8] = DEV_EUI_3_BYTES;
  const uint8_t appKey[16] = APP_KEY_3_BYTES;
#elif NODE_ID == 4
  const uint8_t deviceEui[8] = DEV_EUI_4_BYTES;
  const uint8_t appKey[16] = APP_KEY_4_BYTES;
#else
  const uint8_t deviceEui[8] = DEV_EUI_5_BYTES;
  const uint8_t appKey[16] = APP_KEY_5_BYTES;
#endif
  memcpy(gDeviceEui, deviceEui, sizeof(gDeviceEui));
  memcpy(gAppKey, appKey, sizeof(gAppKey));

  bool deviceEuiSet = false;
  bool appKeySet = false;
  for (uint8_t i = 0; i < sizeof(gDeviceEui); ++i) deviceEuiSet |= gDeviceEui[i] != 0;
  for (uint8_t i = 0; i < sizeof(gAppKey); ++i) appKeySet |= gAppKey[i] != 0;

  if (!deviceEuiSet || !appKeySet) {
    Serial.println("Faltan credenciales OTAA reales en secrets.h; radio no iniciada.");
    gConfigurationOk = false;
  }
}
#endif

#if NODE_ID == 1 || NODE_ID == 4
void drawOled() {
  if (!gOledReady) return;
  gOled.clearDisplay();
  gOled.setTextColor(SSD1306_WHITE);
  gOled.setTextSize(1);
  gOled.setCursor(0, 0);
  gOled.print("ALTO VERDE  ");
  gOled.print(kNode.name);
  gOled.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  gOled.setTextSize(1);
  gOled.setCursor(100, 0);
  gOled.print(gOledPage + 1);
  gOled.print("/3");

  if (gOledPage == 0 && NODE_ID == 1) {
    const uint16_t value = sampleValue(gSequence);
    gOled.setCursor(0, 17);
    gOled.print("NIVEL DEL EMBALSE");
    gOled.setTextSize(2);
    gOled.setCursor(0, 31);
    gOled.print(value / 100);
    gOled.print('.');
    if ((value % 100) < 10) gOled.print('0');
    gOled.print(value % 100);
    gOled.print(" %");
  } else if (gOledPage == 0) {
    gOled.setCursor(0, 17);
    gOled.print("COMPUERTA VIRTUAL");
    gOled.setTextSize(2);
    gOled.setCursor(0, 31);
    gOled.print("CERRADA");
    gOled.setTextSize(1);
    gOled.setCursor(0, 48);
    gOled.print("POSICION: 0 %");
  } else if (gOledPage == 1) {
    gOled.setCursor(0, 18);
    gOled.print("NODO: ");
    gOled.print(kNode.name);
    gOled.setCursor(0, 32);
    gOled.print("ROL: ");
    if (NODE_ID == 1) gOled.print("Nivel embalse");
    else gOled.print("Compuerta virtual");
    gOled.setCursor(0, 46);
    gOled.print("LECTURA #");
    gOled.print(gSequence);
  } else {
    gOled.setCursor(0, 17);
    gOled.print("ENLACE LoRaWAN");
    gOled.setTextSize(2);
#if ENABLE_LORAWAN
    gOled.setCursor(0, 31);
    gOled.print(!gConfigurationOk ? "CONFIG" : (gJoined ? "ONLINE" : "JOIN..."));
#else
    gOled.setCursor(0, 31);
    gOled.print("LOCAL");
#endif
    gOled.setTextSize(1);
    gOled.setCursor(0, 49);
    gOled.print("TX: cada 5 min");
  }

  gOled.setTextSize(1);
  gOled.setCursor(0, 56);
  gOled.print("A:SIG  B:ANT   PA0/PA1");
  gOled.display();
}

void beginOledButtons() {
  for (ButtonState &button : gButtons) {
    pinMode(button.pin, INPUT_PULLUP);
    button.lastReading = digitalRead(button.pin);
    button.stableState = button.lastReading;
    button.changedAt = millis();
  }
}

void pollOledButtons() {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < 2; ++i) {
    ButtonState &button = gButtons[i];
    const bool reading = digitalRead(button.pin);
    if (reading != button.lastReading) {
      button.lastReading = reading;
      button.changedAt = now;
    }
    if ((uint32_t)(now - button.changedAt) >= kButtonDebounceMs &&
        reading != button.stableState) {
      button.stableState = reading;
      if (reading == LOW) {
        gOledPage = i == 0 ? (gOledPage + 1) % kOledPageCount
                           : (gOledPage + kOledPageCount - 1) % kOledPageCount;
        drawOled();
      }
    }
  }
}

bool beginOled() {
  Wire.begin(); // RUI3: I2C1 por defecto, PA12=SCL y PA11=SDA.
  const uint8_t candidates[] = {OLED_I2C_ADDRESS, 0x3C, 0x3D};
  uint8_t foundAddress = 0;
  for (uint8_t i = 0; i < sizeof(candidates); ++i) {
    const uint8_t address = candidates[i];
    bool alreadyChecked = false;
    for (uint8_t j = 0; j < i; ++j) alreadyChecked |= candidates[j] == address;
    if (alreadyChecked) continue;
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      foundAddress = address;
      break;
    }
  }
  if (foundAddress == 0 || !gOled.begin(SSD1306_SWITCHCAPVCC, foundAddress)) {
    Serial.println("OLED SSD1306 no detectada en 0x3C/0x3D; sigo sin pantalla.");
    return false;
  }
  Serial.printf("OLED SSD1306 encontrada en 0x%02X\r\n", foundAddress);
  gOledReady = true;
  beginOledButtons();
  drawOled();
  return true;
}
#endif

void onJoin(int32_t status) {
  gJoined = status == 0;
  Serial.printf("[JOIN] %s: %s (%ld)\r\n", kNode.name,
                gJoined ? "conectado" : "fallo", (long)status);
#if NODE_ID == 1 || NODE_ID == 4
  drawOled();
#endif
}

void onSend(int32_t status) {
  Serial.printf("[TX] %s: estado MAC %ld\r\n", kNode.name, (long)status);
}

void onReceive(SERVICE_LORA_RECEIVE_T *data) {
  if (data == nullptr || data->BufferSize == 0) return;
  // El laboratorio no acciona GPIO ni acepta órdenes de actuador por downlink.
  Serial.printf("[RX] FPort %u, %u bytes (sin acción de control)\r\n",
                data->Port, data->BufferSize);
}

uint16_t sampleValue(uint16_t sequence) {
  // Variación pequeña y repetible para que el decoder y el dashboard tengan
  // lecturas cambiantes sin depender de sensores conectados.
  const int8_t phase = (int8_t)(sequence % 7) - 3;
  int32_t value = kNode.baseline;
  switch (NODE_ID) {
    case 1: value += phase * 5; break;   // ±0.15 %
    case 2: value += phase; break;       // ±3 cm
    case 3: value += phase * 5; break;   // ±0.15 m³/s
    case 4: value = 0; break;            // sin salida física
    case 5: value += phase * 5; break;   // ±0.15 %
  }
  if (value < 0) value = 0;
  if (value > 65535) value = 65535;
  return (uint16_t)value;
}

void sendTelemetry() {
  const uint16_t value = sampleValue(gSequence);
  const uint8_t payload[kPayloadSize] = {
      kPayloadVersion,
      NODE_ID,
      kNode.role,
      (uint8_t)(value >> 8),
      (uint8_t)(value & 0xFF),
      (uint8_t)(gSequence >> 8),
      (uint8_t)(gSequence & 0xFF),
  };

  Serial.printf("[UPLINK] %s valor=%u seq=%u\r\n", kNode.name, value, gSequence);
  if (api.lorawan.send(kPayloadSize, (uint8_t *)payload, kFPort, false, 0)) {
    ++gSequence;
  } else {
    Serial.println("[TX] solicitud rechazada por la MAC");
  }
}
} // namespace

void setup() {
  Serial.begin(115200, RAK_AT_MODE);
  delay(500);
  Serial.println("\r\nAlto Verde | Nodo LoRaWAN RAK3172 | RUI3");
  Serial.printf("Perfil: %s | uplink cada %lu ms\r\n", kNode.name,
                (unsigned long)UPLINK_INTERVAL_MS);
  Serial.println("Lecturas sintéticas; RAK-04 no acciona hardware.");
#if NODE_ID == 1 || NODE_ID == 4
  beginOled();
#endif

#if ENABLE_LORAWAN
  loadNodeCredentials();
  if (!gConfigurationOk) return;

  if (!api.lorawan.appeui.set(gJoinEui, sizeof(gJoinEui)) ||
      !api.lorawan.appkey.set(gAppKey, sizeof(gAppKey)) ||
      !api.lorawan.deui.set(gDeviceEui, sizeof(gDeviceEui))) {
    Serial.println("No se pudieron aplicar las credenciales OTAA.");
    gConfigurationOk = false;
    return;
  }
  if (!api.lorawan.band.set(LORAWAN_BAND_ID)) {
    Serial.println("No se pudo configurar la banda regional.");
    gConfigurationOk = false;
    return;
  }
#if LORAWAN_CHANNEL_MASK != 0
  uint16_t channelMask = LORAWAN_CHANNEL_MASK;
  if (!api.lorawan.mask.set(&channelMask)) {
    Serial.println("No se pudo aplicar la máscara de canales del gateway.");
    gConfigurationOk = false;
    return;
  }
#endif
  if (!api.lorawan.deviceClass.set(RAK_LORA_CLASS_A) ||
      !api.lorawan.njm.set(RAK_LORA_OTAA) ||
      !api.lorawan.adr.set(true) ||
      !api.lorawan.cfm.set(false)) {
    Serial.println("No se pudo inicializar el perfil LoRaWAN OTAA Clase A.");
    gConfigurationOk = false;
    return;
  }

  api.lorawan.registerJoinCallback(onJoin);
  api.lorawan.registerSendCallback(onSend);
  api.lorawan.registerRecvCallback(onReceive);

  // Reintentos automáticos, espaciados para evitar colisiones entre los cinco nodos.
  delay((uint32_t)NODE_ID * kStaggerPerNodeMs);
  if (!api.lorawan.join(1, 1, kJoinRetrySeconds, 0)) {
    Serial.println("La MAC no pudo iniciar el join OTAA.");
    gConfigurationOk = false;
    return;
  }
  Serial.println("Join OTAA iniciado.");
#else
  Serial.println("Radio LoRaWAN deshabilitada; no se une ni transmite.\r\n"
                 "Lecturas locales de demostracion en OLED/monitor serie.");
#endif
}

void loop() {
#if NODE_ID == 1 || NODE_ID == 4
  if (gOledReady) pollOledButtons();
  if (gOledReady && (uint32_t)(millis() - gLastOledMs) >= 1000UL) {
    gLastOledMs = millis();
#if ENABLE_LORAWAN
    gJoined = gConfigurationOk && api.lorawan.njs.get() != 0;
#else
    gJoined = false;
#endif
    drawOled();
  }
#endif
#if ENABLE_LORAWAN
  if (!gConfigurationOk || api.lorawan.njs.get() == 0) {
    delay(250);
    return;
  }

  const uint32_t now = millis();
  if (!gHaveUplinkSchedule) {
    gLastUplinkMs = now - UPLINK_INTERVAL_MS + (uint32_t)NODE_ID * kStaggerPerNodeMs;
    gHaveUplinkSchedule = true;
  }
  if ((uint32_t)(now - gLastUplinkMs) >= UPLINK_INTERVAL_MS) {
    gLastUplinkMs = now;
    sendTelemetry();
  }
  delay(25);
#else
  static uint32_t lastLocalReport = 0;
  const uint32_t now = millis();
  if ((uint32_t)(now - lastLocalReport) >= kLocalReportIntervalMs) {
    lastLocalReport = now;
    const uint16_t value = sampleValue(gSequence++);
#if NODE_ID == 1 || NODE_ID == 4
    Serial.printf("[LOCAL] %s valor=%u seq=%u OLED=%s (sin transmision)\r\n",
                  kNode.name, value, gSequence - 1,
                  gOledReady ? "DETECTADA" : "NO DETECTADA");
#else
    Serial.printf("[LOCAL] %s valor=%u seq=%u (sin transmision)\r\n",
                  kNode.name, value, gSequence - 1);
#endif
  }
  delay(25);
#endif
}
