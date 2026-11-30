#include <Arduino.h>
#include <Adafruit_GC9A01A.h>
#include "stm32wlxx.h"
#include "cefalon_frames.h"

namespace {
Adafruit_GC9A01A tft(PA8, PA7, PA4, PA5, PA15);
constexpr uint16_t kSize = 240;
constexpr uint16_t kHistorySize = 4096;
constexpr uint16_t kHistoryMask = kHistorySize - 1;
constexpr uint16_t kStarBright = 0x7F3A;
constexpr uint16_t kStarDim = 0x5269;
constexpr uint16_t kViaColor = 0xFE73;
constexpr uint16_t kPathColor = 0xA445;
constexpr uint16_t kLocalColor = 0x5E9F;
constexpr uint32_t kDataPin = 1UL << 4;
constexpr uint32_t kClockPin = 1UL << 5;
constexpr uint8_t kNodeId = CEFALON_NODE_ID;
constexpr uint8_t kNodes[] = {1, 2, 3};
constexpr uint8_t kValidBits = 0x1F;
constexpr uint32_t kPeerTimeoutMs = 16000;
constexpr uint32_t kFrequencyHz = 916800000;
constexpr uint8_t kBeaconTag[] = {0x43, 0x46, 0x03};
static_assert(kNodeId >= 1 && kNodeId <= 3, "Invalid Cefalon node ID");

struct Star {
  int16_t x;
  int16_t y;
};
constexpr Star kStars[] = {{120, 218}, {41, 76}, {199, 76}, {24, 133}, {216, 133}};
// The paths run in the margins around the dashboard and stop at each star's rim.
constexpr Star kRoute12[] = {{115, 218}, {84, 218}, {54, 213}, {40, 190},
                             {40, 127}, {35, 108}, {37, 92}, {40, 81}};
constexpr Star kRoute23[] = {{43, 71}, {54, 57}, {70, 43}, {89, 35},
                             {151, 35}, {170, 43}, {186, 57}, {197, 71}};
constexpr Star kRoute13[] = {{125, 218}, {156, 218}, {186, 213}, {200, 190},
                             {200, 127}, {205, 108}, {203, 92}, {200, 81}};

struct Route {
  uint8_t origin;
  uint8_t relay;
  uint8_t destination;
};

bool sameRoute(Route a, Route b) {
  return a.origin == b.origin && a.relay == b.relay && a.destination == b.destination;
}

uint8_t history[kHistorySize];
uint8_t displayedMask = 0;
uint8_t displayedDirect = 0;
uint8_t displayedVia = 0;
uint8_t heardVia = 0;
Route selectedRoute{};
struct Reception {
  bool seen;
  uint32_t seenAt;
  int16_t rssi;
  int8_t snr;
  uint8_t sender;
};
Reception directPeers[5];
Reception relayedPeers[5];
struct NeighborReport {
  uint32_t seenAt;
  uint8_t mask;
  bool seen;
};
NeighborReport reports[3];
struct Forward {
  Route route;
  uint32_t heardAt;
  uint32_t sendAt;
  uint8_t sequence;
  bool pending;
};
Forward forwards[3];
bool radioReady = false;
bool receiving = false;
bool transmitting = false;
uint32_t nextSendAt = 0;
uint32_t sentAt = 0;
uint8_t beaconSequence = 0;
Route txRoute{};
Route animationQueue[8] = {};
uint8_t animationRead = 0;
uint8_t animationWrite = 0;
Route activeAnimation{};
uint32_t animationStarted = 0;
uint32_t lastAnimationFrame = 0;
bool dotVisible = false;
Star dot{};
uint8_t ignoredDirect = 0;
uint32_t ignoreStarted = 0;

// The asset generator uses raw DEFLATE with fixed Huffman codes and a 4 KiB window.
class FrameDecoder {
 public:
  explicit FrameDecoder(const uint8_t *data) : data_(data) {}

  uint8_t next() {
    uint8_t index;
    if (copyLength_) {
      index = history[(position_ - distance_) & kHistoryMask];
      --copyLength_;
    } else {
      index = readIndex();
    }
    history[position_] = index;
    position_ = (position_ + 1) & kHistoryMask;
    return index;
  }

 private:
  uint16_t bits(uint8_t count) {
    while (available_ < count) {
      buffer_ |= uint32_t(*data_++) << available_;
      available_ += 8;
    }
    const uint16_t value = buffer_ & ((1UL << count) - 1);
    buffer_ >>= count;
    available_ -= count;
    return value;
  }

  uint16_t code(uint8_t count) {
    uint16_t value = 0;
    while (count--) value = (value << 1) | bits(1);
    return value;
  }

  uint8_t readIndex() {
    static constexpr uint16_t kLengthBase[] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    for (;;) {
      if (needBlock_) {
        bits(1);  // Final flag. The caller already knows the exact image size.
        storedBlock_ = bits(2) == 0;
        if (storedBlock_) {
          bits(available_ % 8);
          storedLength_ = bits(16);
          bits(16);  // Complement of stored length.
        }
        needBlock_ = false;
      }
      if (storedBlock_) {
        if (storedLength_) {
          --storedLength_;
          return bits(8);
        }
        needBlock_ = true;
        continue;
      }
      uint16_t symbol = code(7);
      if (symbol < 24) {
        symbol += 256;
      } else {
        symbol = (symbol << 1) | bits(1);
        if (symbol < 192) return symbol - 48;
        if (symbol >= 200) return ((symbol << 1) | bits(1)) - 256;
        symbol += 88;
      }
      if (symbol == 256) {
        needBlock_ = true;
        continue;
      }
      const uint8_t lengthCode = symbol - 257;
      const uint8_t extra = lengthCode < 8 || lengthCode == 28 ? 0 : (lengthCode - 4) / 4;
      copyLength_ = kLengthBase[lengthCode] + bits(extra) - 1;
      const uint8_t distanceCode = code(5);
      if (distanceCode < 4) {
        distance_ = distanceCode + 1;
      } else {
        const uint8_t distanceBits = distanceCode / 2 - 1;
        distance_ = ((2 + (distanceCode & 1)) << distanceBits) + 1 + bits(distanceBits);
      }
      return history[(position_ - distance_) & kHistoryMask];
    }
  }

  const uint8_t *data_;
  uint32_t buffer_ = 0;
  uint16_t position_ = 0;
  uint16_t distance_ = 0;
  uint16_t copyLength_ = 0;
  uint16_t storedLength_ = 0;
  uint8_t available_ = 0;
  bool needBlock_ = true;
  bool storedBlock_ = false;
};

// The existing software SPI wiring is PA4/PA5. Stream RGB565 MSB first
// through GPIOA while Adafruit keeps CS low and DC high for RAMWR.
void writePixel(uint16_t color) {
  for (uint8_t bit = 0; bit < 16; ++bit) {
    GPIOA->BSRR = (kClockPin << 16) | ((color & 0x8000) ? kDataPin : kDataPin << 16);
    __NOP();
    __NOP();
    GPIOA->BSRR = kClockPin;
    color <<= 1;
  }
  GPIOA->BSRR = kClockPin << 16;
}

void drawDashboard() {
  FrameDecoder decoder(cefalon::dashboardData);
  tft.startWrite();
  tft.setAddrWindow(0, 0, kSize, kSize);
  for (uint16_t y = 0; y < kSize; ++y) {
    for (uint16_t x = 0; x < kSize; ++x) {
      writePixel(cefalon::dashboardColors[decoder.next()]);
    }
  }
  tft.endWrite();
}

void drawStar(const Star &star, uint16_t color) {
  tft.drawCircle(star.x, star.y, 5, color);
  tft.fillCircle(star.x, star.y, 2, color == kStarDim ? GC9A01A_BLACK : color);
}

void drawPresence(uint8_t direct, uint8_t via, uint8_t changed) {
  for (uint8_t i = 0; i < sizeof(kStars) / sizeof(kStars[0]); ++i) {
    const uint8_t bit = 1U << i;
    if (!(changed & bit)) continue;
    const uint16_t color = i + 1 == kNodeId ? kLocalColor :
                           direct & bit ? kStarBright :
                           via & bit ? kViaColor : kStarDim;
    drawStar(kStars[i], color);
    if (i + 1 == kNodeId) tft.drawCircle(kStars[i].x, kStars[i].y, 7, kLocalColor);
  }
}

struct Leg {
  const Star *points;
  size_t count;
  bool reverse;

  Star at(size_t i) const { return points[reverse ? count - i - 1 : i]; }
};

Leg legBetween(uint8_t from, uint8_t to) {
  if (from == 1 || to == 1) {
    if (from == 2 || to == 2) return {kRoute12, 8, from > to};
    return {kRoute13, 8, from > to};
  }
  return {kRoute23, 8, from > to};
}

void drawLeg(Leg leg, uint16_t color) {
  for (size_t i = 1; i < leg.count; ++i) {
    const Star a = leg.at(i - 1), b = leg.at(i);
    tft.drawLine(a.x, a.y, b.x, b.y, color);
  }
}

void drawConstellationRoute(Route route, uint16_t color) {
  if (!route.origin) return;
  drawLeg(legBetween(route.origin, route.relay ? route.relay : route.destination), color);
  if (route.relay) drawLeg(legBetween(route.relay, route.destination), color);
}

void redrawRoute(Route previous, Route next) {
  drawConstellationRoute(previous, GC9A01A_BLACK);
  drawConstellationRoute(next, next.relay ? kPathColor : 0x246F);
  drawPresence(displayedDirect, displayedVia, 0x07);
}

void drawArrow(int16_t x, uint16_t color) {
  tft.drawFastHLine(x, 116, 10, color);
  tft.drawLine(x + 5, 113, x + 9, 116, color);
  tft.drawLine(x + 5, 119, x + 9, 116, color);
}

void drawRoute(Route route) {
  tft.fillRect(70, 113, 100, 8, 0x08A3);
  tft.setTextSize(1);
  tft.setTextColor(route.relay ? kViaColor : kLocalColor);
  if (!route.origin) {
    tft.setCursor(96, 113);
    tft.print("LoRa P2P");
    return;
  }
  tft.setCursor(route.relay ? 83 : 99, 113);
  tft.print("0"); tft.print(route.origin);
  drawArrow(route.relay ? 99 : 115, route.relay ? kViaColor : kLocalColor);
  if (route.relay) {
    tft.setCursor(114, 113);
    tft.print("0"); tft.print(route.relay);
    drawArrow(130, kViaColor);
  }
  tft.setCursor(route.relay ? 145 : 130, 113);
  tft.print("0"); tft.print(route.destination);
}

void drawLocalBadge() {
  tft.fillRoundRect(80, 52, 80, 10, 4, 0x1146);
  tft.drawRoundRect(80, 52, 80, 10, 4, 0x2471);
  tft.setTextColor(kLocalColor);
  tft.setTextSize(1);
  tft.setCursor(84, 54);
  tft.print("RAK 0");
  tft.print(kNodeId);
  tft.print(" LOCAL");
}

constexpr uint32_t kAnimationMs = 930;
Star travel[17];
size_t travelCount = 0;
int16_t travelLength = 0;

int16_t pathLength(Star a, Star b) {
  const int16_t dx = abs(a.x - b.x), dy = abs(a.y - b.y);
  return dx > dy ? dx + dy / 2 : dy + dx / 2;
}

void buildTravel(Route route) {
  travelCount = 0;
  travelLength = 0;
  const Leg first = legBetween(route.origin, route.relay ? route.relay : route.destination);
  for (size_t i = 0; i < first.count; ++i) travel[travelCount++] = first.at(i);
  if (route.relay) {
    travel[travelCount++] = kStars[route.relay - 1];
    const Leg second = legBetween(route.relay, route.destination);
    for (size_t i = 0; i < second.count; ++i) travel[travelCount++] = second.at(i);
  }
  for (size_t i = 1; i < travelCount; ++i) travelLength += pathLength(travel[i - 1], travel[i]);
}

Star travelPosition(uint32_t elapsed) {
  int16_t offset = travelLength * elapsed / kAnimationMs;
  for (size_t i = 1; i < travelCount; ++i) {
    const Star a = travel[i - 1], b = travel[i];
    const int16_t segment = pathLength(a, b);
    if (segment && offset <= segment)
      return {int16_t(a.x + (b.x - a.x) * offset / segment),
              int16_t(a.y + (b.y - a.y) * offset / segment)};
    offset -= segment;
  }
  return travel[travelCount - 1];
}

void restorePathUnderDot(Leg leg, uint16_t color) {
  for (size_t i = 1; i < leg.count; ++i) {
    Star a = leg.at(i - 1), b = leg.at(i);
    const bool steep = abs(b.y - a.y) > abs(b.x - a.x);
    if (steep) {
      int16_t v = a.x; a.x = a.y; a.y = v;
      v = b.x; b.x = b.y; b.y = v;
    }
    if (a.x > b.x) { const Star tmp = a; a = b; b = tmp; }
    const int16_t dx = b.x - a.x, dy = abs(b.y - a.y);
    const int16_t yStep = a.y < b.y ? 1 : -1;
    int16_t y = a.y, error = dx / 2;
    for (int16_t x = a.x; x <= b.x; ++x) {
      const Star pixel = steep ? Star{y, x} : Star{x, y};
      if (abs(pixel.x - dot.x) <= 2 && abs(pixel.y - dot.y) <= 2)
        tft.drawPixel(pixel.x, pixel.y, color);
      error -= dy;
      if (error < 0) { y += yStep; error += dx; }
    }
  }
}

void eraseDot() {
  if (!dotVisible) return;
  tft.fillCircle(dot.x, dot.y, 2, GC9A01A_BLACK);
  const uint16_t color = activeAnimation.relay ? kPathColor : 0x246F;
  const uint8_t next = activeAnimation.relay ? activeAnimation.relay : activeAnimation.destination;
  restorePathUnderDot(legBetween(activeAnimation.origin, next), color);
  if (activeAnimation.relay)
    restorePathUnderDot(legBetween(next, activeAnimation.destination), color);
  for (uint8_t i = 0; i < 3; ++i) {
    if (abs(kStars[i].x - dot.x) <= 9 && abs(kStars[i].y - dot.y) <= 9)
      drawPresence(displayedDirect, displayedVia, 1U << i);
  }
  dotVisible = false;
}

void queueAnimation(Route route) {
  const uint8_t next = (animationWrite + 1) % (sizeof(animationQueue) / sizeof(animationQueue[0]));
  if (next == animationRead) return;
  animationQueue[animationWrite] = route;
  animationWrite = next;
}

void animateRelay(uint32_t now) {
  if (!activeAnimation.origin) {
    if (animationRead == animationWrite) return;
    activeAnimation = animationQueue[animationRead];
    animationRead = (animationRead + 1) % (sizeof(animationQueue) / sizeof(animationQueue[0]));
    animationStarted = now;
    lastAnimationFrame = now - 45;
    buildTravel(activeAnimation);
    redrawRoute(selectedRoute, activeAnimation);
    drawRoute(activeAnimation);
    Serial.printf("CEFALON BALIZA | RAK %02u | %02u>%02u>%02u\r\n",
                  kNodeId, activeAnimation.origin, activeAnimation.relay,
                  activeAnimation.destination);
  }
  const uint32_t elapsed = now - animationStarted;
  if (elapsed >= kAnimationMs) {
    eraseDot();
    redrawRoute(activeAnimation, selectedRoute);
    activeAnimation = {};
    drawRoute(selectedRoute);
    return;
  }
  if (now - lastAnimationFrame < 45) return;
  lastAnimationFrame = now;
  eraseDot();
  dot = travelPosition(elapsed);
  tft.fillCircle(dot.x, dot.y, 2, 0xFFFF);
  dotVisible = true;
}

int peersCommand(SERIAL_PORT port, char *cmd, stParam *param) {
  if (port != SERIAL_UART2 || param->argc != 1 || strcmp(param->argv[0], "?"))
    return AT_PARAM_ERROR;
  Serial.printf("%s=%u,%u\r\n", cmd, kNodeId, displayedMask);
  return AT_OK;
}

int routeCommand(SERIAL_PORT port, char *cmd, stParam *param) {
  if (port != SERIAL_UART2 || param->argc != 1 || strcmp(param->argv[0], "?"))
    return AT_PARAM_ERROR;
  Serial.printf("%s=%u,%u,%u,%u,%u\r\n", cmd, kNodeId, displayedDirect, displayedVia, heardVia,
                selectedRoute.relay);
  return AT_OK;
}

// Temporary bench isolation: discard only one direct origin, retaining the
// over-the-air copies from the bridge. It expires automatically.
int isolateCommand(SERIAL_PORT port, char *, stParam *param) {
  if (port != SERIAL_UART2 || param->argc != 1)
    return AT_PARAM_ERROR;
  const char *value = param->argv[0];
  if (!value[0] || value[1] || value[0] < '0' || value[0] > '3' || value[0] - '0' == kNodeId)
    return AT_PARAM_ERROR;
  ignoredDirect = value[0] - '0';
  ignoreStarted = millis();
  if (ignoredDirect) directPeers[ignoredDirect - 1].seen = false;
  return AT_OK;
}

bool validNode(uint8_t node) { return node >= 1 && node <= 3; }
uint8_t nodeBit(uint8_t node) { return 1U << (node - 1); }

bool relayNeeded(Route route, uint32_t now) {
  const NeighborReport &destination = reports[route.destination - 1];
  return destination.seen && now - destination.seenAt < kPeerTimeoutMs &&
         !(destination.mask & nodeBit(route.origin));
}

void receivedBeacon(rui_lora_p2p_recv_t data) {
  if (data.BufferSize != sizeof(kBeaconTag) + 5 || !data.Buffer ||
      memcmp(data.Buffer, kBeaconTag, sizeof(kBeaconTag)) != 0) return;
  const uint8_t origin = data.Buffer[3];
  const uint8_t sender = data.Buffer[4];
  const uint8_t sequence = data.Buffer[5];
  const uint8_t destination = data.Buffer[6];
  const uint8_t advertised = data.Buffer[7];
  if (!validNode(origin) || !validNode(sender) || sender == kNodeId || sender == ignoredDirect) return;
  const bool forwarded = sender != origin;
  if (forwarded && (!validNode(destination) || destination == origin || destination == sender)) return;
  if (!forwarded && (destination != 0 || (advertised & ~0x07))) return;

  const uint32_t now = millis();
  directPeers[sender - 1] = {true, now, data.Rssi, data.Snr, sender};
  if (forwarded) {
    if (destination == kNodeId) {
      relayedPeers[origin - 1] = {true, now, data.Rssi, data.Snr, sender};
      queueAnimation({origin, sender, destination});
    }
    return;
  }
  reports[origin - 1] = {now, advertised, true};
  queueAnimation({origin, 0, kNodeId});
  const Route candidate{origin, kNodeId, uint8_t(6 - origin - kNodeId)};
  if (!relayNeeded(candidate, now)) return;
  Forward &entry = forwards[origin - 1];
  if (entry.route.origin && entry.sequence == sequence && now - entry.heardAt < kPeerTimeoutMs) return;
  entry = {candidate, now, now + 135 + 23U * origin, sequence, true};
}

void sentBeacon() {
  if (txRoute.origin) queueAnimation(txRoute);
  txRoute = {};
  transmitting = false;
}

bool startRadio() {
  if (api.lora.nwm.get() != 0) {
    if (api.lora.nwm.set()) api.system.reboot();
    return false;
  }
  if (!api.lora.pfreq.set(kFrequencyHz) || !api.lora.psf.set(7) ||
      !api.lora.pbw.set(0) || !api.lora.pcr.set(0) ||
      !api.lora.ppl.set(8) || !api.lora.ptp.set(5)) return false;
  api.lora.registerPRecvCallback(receivedBeacon);
  api.lora.registerPSendCallback(sentBeacon);
  nextSendAt = millis() + 750 * kNodeId;
  return true;
}

void serviceRadio(uint32_t now) {
  if (!radioReady) return;
  if (transmitting && now - sentAt < 1000) return;
  if (transmitting) txRoute = {};
  transmitting = false;
  Forward *forward = nullptr;
  for (uint8_t id : kNodes) {
    Forward &entry = forwards[id - 1];
    if (entry.pending && (now - entry.heardAt >= kPeerTimeoutMs || !relayNeeded(entry.route, now)))
      entry.pending = false;
    if (entry.pending && static_cast<int32_t>(now - entry.sendAt) >= 0) {
      forward = &entry;
      break;
    }
  }
  if (forward || static_cast<int32_t>(now - nextSendAt) >= 0) {
    if (receiving && !api.lora.precv(0)) return;
    receiving = false;
    const uint8_t sequence = forward ? forward->sequence : beaconSequence++;
    if (!forward) nextSendAt = now + 3900 + 271 * kNodeId + 31 * (sequence % 13);
    const uint8_t origin = forward ? forward->route.origin : kNodeId;
    const uint8_t destination = forward ? forward->route.destination : 0;
    uint8_t beacon[] = {kBeaconTag[0], kBeaconTag[1], kBeaconTag[2], origin, kNodeId, sequence,
                        destination, uint8_t(forward ? 0 : displayedDirect & 0x07)};
    sentAt = now;
    txRoute = forward ? forward->route : Route{};
    transmitting = true;
    if (api.lora.psend(sizeof(beacon), beacon, false)) {
      if (forward) forward->pending = false;
      return;
    }
    transmitting = false;
    txRoute = {};
    if (forward) forward->sendAt = now + 100;
  }
  if (!receiving) receiving = api.lora.precv(65534);
}

void updatePeers(uint32_t now) {
  uint8_t direct = 0, relayed = 0;
  const Reception *best = nullptr;
  for (uint8_t i = 0; i < 5; ++i) {
    const Reception &neighbor = directPeers[i];
    const Reception &relay = relayedPeers[i];
    if (neighbor.seen && now - neighbor.seenAt < kPeerTimeoutMs) {
      direct |= 1U << i;
      if (!best || neighbor.rssi > best->rssi) best = &neighbor;
    }
    if (relay.seen && now - relay.seenAt < kPeerTimeoutMs) relayed |= 1U << i;
  }
  const uint8_t via = relayed & ~direct;
  Route nextRoute{};
  for (uint8_t id : kNodes) {
    if (via & nodeBit(id)) {
      nextRoute = {id, relayedPeers[id - 1].sender, kNodeId};
      break;
    }
  }
  heardVia = relayed;
  const uint8_t changed = (direct ^ displayedDirect) | (via ^ displayedVia);
  const bool routeChanged = !sameRoute(nextRoute, selectedRoute);
  const Route previous = selectedRoute;
  selectedRoute = nextRoute;
  if (changed) {
    drawPresence(direct, via, changed);
    displayedDirect = direct;
    displayedVia = via;
    displayedMask = direct | via;
    Serial.printf("CEFALON P2P | nodo %02u | directos %u | indirectos %u\r\n", kNodeId, direct, via);
  }
  if (routeChanged && !activeAnimation.origin) {
    redrawRoute(previous, selectedRoute);
    drawRoute(selectedRoute);
  }
  static int lastRssi = 1000, lastSnr = 1000;
  const int rssi = best ? best->rssi : 0;
  const int snr = best ? best->snr : 0;
  if (rssi == lastRssi && snr == lastSnr) return;
  lastRssi = rssi;
  lastSnr = snr;
  tft.fillRect(48, 147, 60, 42, GC9A01A_BLACK);
  tft.setTextColor(0xE77E);
  tft.setTextSize(2);
  tft.setCursor(best ? 60 : 66, 152);
  if (best) tft.print(rssi);
  else tft.print("--");
  tft.setTextSize(1);
  tft.setCursor(53, 180);
  tft.print("SNR ");
  if (best) {
    tft.print(snr);
    tft.print(" dB");
  } else {
    tft.print("--");
  }
}

void showDashboard() {
  tft.sendCommand(GC9A01A_DISPOFF);
  const uint32_t drawStarted = millis();
  drawDashboard();
  drawLocalBadge();
  drawPresence(0, 0, kValidBits);
  drawRoute({});
  tft.sendCommand(GC9A01A_DISPON);
  Serial.printf("CEFALON P2P | panel listo | dibujo %lu ms\r\n",
                static_cast<unsigned long>(millis() - drawStarted));
}
}  // namespace

void setup() {
  Serial.begin(115200, RAK_AT_MODE);
  api.system.atMode.add("PEERS", "Read node ID and current LoRa P2P neighbor mask.",
                       "Cefalon neighbors", peersCommand);
  api.system.atMode.add("ROUTE", "Read ID, direct, selected relay, heard relay and relay ID.",
                       "Cefalon routes", routeCommand);
  api.system.atMode.add("ISOLATE", "Bench only: ignore a direct peer for 30s; 0 clears.",
                       "Cefalon bench isolation", isolateCommand);
  tft.begin();
  tft.setRotation(0);
  showDashboard();
  radioReady = startRadio();
  Serial.printf("CEFALON P2P | nodo %02u | radio %s\r\n", kNodeId, radioReady ? "OK" : "ERROR");
}

void loop() {
  const uint32_t now = millis();
  if (ignoredDirect && now - ignoreStarted >= 30000) ignoredDirect = 0;
  serviceRadio(now);
  updatePeers(millis());
  animateRelay(millis());
}
