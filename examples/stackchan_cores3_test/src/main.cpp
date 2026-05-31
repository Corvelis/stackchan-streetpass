#include <Arduino.h>
#include <M5Unified.h>
#include <StackChanStreetPass.h>

namespace {
constexpr uint32_t kSerialBaud = 115200;
constexpr size_t kLineBufferSize = 768;

StackChanStreetPass streetpass;
char lineBuffer[kLineBufferSize] = {};
size_t lineLength = 0;
bool lineOverflow = false;
uint32_t encounterNotifyCount = 0;

enum class ViewMode : uint8_t {
  Latest,
  List,
  Profile,
};

ViewMode viewMode = ViewMode::Latest;

void drawButton(int32_t x, int32_t y, int32_t w, int32_t h, const char* label, bool active = false) {
  const uint16_t fill = active ? TFT_DARKGREEN : TFT_DARKGREY;
  const uint16_t outline = active ? TFT_GREEN : TFT_LIGHTGREY;
  M5.Display.fillRoundRect(x, y, w, h, 4, fill);
  M5.Display.drawRoundRect(x, y, w, h, 4, outline);
  M5.Display.setTextColor(TFT_WHITE, fill);
  M5.Display.setTextDatum(middle_center);
  M5.Display.drawString(label, x + w / 2, y + h / 2);
  M5.Display.setTextDatum(top_left);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
}

bool touchIn(const m5::touch_detail_t& touch, int32_t x, int32_t y, int32_t w, int32_t h) {
  return touch.x >= x && touch.x < x + w && touch.y >= y && touch.y < y + h;
}

const char* nextViewLabel() {
  switch (viewMode) {
    case ViewMode::Latest:
      return "List";
    case ViewMode::List:
      return "Profile";
    case ViewMode::Profile:
      return "Latest";
  }
  return "View";
}

void cycleView() {
  switch (viewMode) {
    case ViewMode::Latest:
      viewMode = ViewMode::List;
      break;
    case ViewMode::List:
      viewMode = ViewMode::Profile;
      break;
    case ViewMode::Profile:
      viewMode = ViewMode::Latest;
      break;
  }
}

void drawLatest() {
  M5.Display.println();
  M5.Display.println("[Latest]");
  const StreetPassRecord* latest = streetpass.storedCount() > 0
                                       ? streetpass.recordAt(streetpass.storedCount() - 1)
                                       : nullptr;
  if (latest == nullptr) {
    M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
    M5.Display.println("WAITING FOR PASS");
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.println("No encounters yet.");
    return;
  }

  M5.Display.setTextColor(TFT_GREEN, TFT_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.println("PASSED");
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.printf("id:%lu seen:%u %s\n",
                    static_cast<unsigned long>(latest->recordId),
                    static_cast<unsigned>(latest->seenCount),
                    latest->unread ? "NEW" : "seen");
  M5.Display.printf("rssi: %s%d\n", latest->rssiMax <= -127 ? "unknown " : "", latest->rssiMax);
  M5.Display.printf("name: %s\n", latest->peerName.c_str());
  M5.Display.printf("msg: %s\n", latest->peerMessage.c_str());
}

void drawList() {
  M5.Display.println();
  M5.Display.println("[List]");
  const uint8_t stored = streetpass.storedCount();
  if (stored == 0) {
    M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
    M5.Display.println("No encounters yet.");
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    return;
  }

  const uint8_t count = min<uint8_t>(stored, 3);
  for (uint8_t i = 0; i < count; ++i) {
    const StreetPassRecord* record = streetpass.recordAt(stored - 1 - i);
    if (record == nullptr) {
      continue;
    }
    M5.Display.setTextColor(record->unread ? TFT_GREEN : TFT_WHITE, TFT_BLACK);
    M5.Display.printf("%c #%lu %s\n",
                      record->unread ? '*' : ' ',
                      static_cast<unsigned long>(record->recordId),
                      record->peerName.c_str());
    M5.Display.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    M5.Display.printf("   %s\n", record->peerMessage.c_str());
  }
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
}

void drawProfile() {
  const StreetPassProfile& profile = streetpass.profile();
  M5.Display.println();
  M5.Display.println("[Profile]");
  M5.Display.printf("enabled:%d share:%d seq:%lu\n",
                    profile.enabled,
                    profile.shareProfile,
                    static_cast<unsigned long>(profile.cardSeq));
  M5.Display.printf("name: %s\n", profile.name.c_str());
  M5.Display.printf("message: %s\n", profile.message.c_str());
}

void drawScreen() {
  JsonDocument statusDoc;
  JsonObject status = statusDoc.to<JsonObject>();
  streetpass.writeStatus(status);

  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setCursor(0, 0);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setTextSize(1);

  M5.Display.println("StackChan StreetPass Test");
  M5.Display.println("-------------------------");
  M5.Display.printf("BLE: %s scan:%d adv:%d pause:%d\n",
                    status["bleReady"] | false ? "ready" : "init",
                    status["scanActive"] | false,
                    status["advertising"] | false,
                    status["paused"] | false);
  M5.Display.printf("Records: %u unread:%u unsynced:%u\n",
                    static_cast<unsigned>(streetpass.storedCount()),
                    static_cast<unsigned>(streetpass.unreadCount()),
                    static_cast<unsigned>(streetpass.unsyncedCount()));
  M5.Display.printf("Exchange events: %lu\n", static_cast<unsigned long>(encounterNotifyCount));

  if (viewMode == ViewMode::Latest) {
    drawLatest();
  } else if (viewMode == ViewMode::List) {
    drawList();
  } else {
    drawProfile();
  }

  M5.Display.println();
  M5.Display.println("Tap buttons below");
  drawButton(8, 204, 144, 30, "Mark Read", streetpass.unreadCount() > 0);
  drawButton(168, 204, 144, 30, nextViewLabel(), viewMode != ViewMode::Latest);
}

void sendJsonResponse(JsonDocument& response) {
  serializeJson(response, Serial);
  Serial.println();
}

void handleJsonLine(const char* line) {
  JsonDocument request;
  JsonDocument response;
  DeserializationError error = deserializeJson(request, line);
  if (error) {
    response["type"] = "error";
    response["error"] = "invalid_json";
    response["detail"] = error.c_str();
    sendJsonResponse(response);
    return;
  }

  const char* type = request["type"] | "";
  if (strcmp(type, "ping") == 0) {
    response["type"] = "pong";
    const char* requestId = request["requestId"] | "";
    if (requestId[0] != '\0') {
      response["requestId"] = requestId;
    }
    response["timestampMs"] = millis();
    sendJsonResponse(response);
    return;
  }

  if (streetpass.handleJsonCommand(request, response, millis())) {
    sendJsonResponse(response);
    drawScreen();
    return;
  }

  response["type"] = "error";
  response["error"] = "unsupported_type";
  response["requestType"] = type;
  sendJsonResponse(response);
}

void updateSerialJson() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      if (!lineOverflow && lineLength > 0) {
        lineBuffer[lineLength] = '\0';
        handleJsonLine(lineBuffer);
      }
      lineLength = 0;
      lineOverflow = false;
      continue;
    }
    if (lineLength + 1 >= sizeof(lineBuffer)) {
      lineOverflow = true;
      continue;
    }
    if (!lineOverflow) {
      lineBuffer[lineLength++] = c;
    }
  }
}

void updateTouch() {
  auto touch = M5.Touch.getDetail();
  if (!touch.wasClicked()) {
    return;
  }
  if (touchIn(touch, 8, 204, 144, 30)) {
    streetpass.markAllRead();
    drawScreen();
    return;
  }
  if (touchIn(touch, 168, 204, 144, 30)) {
    cycleView();
    drawScreen();
  }
}

void onEncounter(const StreetPassRecord& record) {
  (void)record;
  ++encounterNotifyCount;
  drawScreen();
}
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(kSerialBaud);
  delay(300);

  M5.Display.setRotation(1);
  M5.Display.setTextScroll(false);

  StackChanStreetPassConfig streetpassConfig;
  streetpassConfig.deviceName = "StackChan StreetPass";
  streetpassConfig.source = "stackchan";
  streetpass.setEncounterCallback(onEncounter);
  const bool ok = streetpass.begin(streetpassConfig);

  drawScreen();
  Serial.printf("{\"type\":\"streetpass.test.boot\",\"ok\":%s}\n", ok ? "true" : "false");
}

void loop() {
  M5.update();
  const uint32_t now = millis();

  streetpass.update(now);
  updateSerialJson();
  updateTouch();

  if (M5.BtnA.wasPressed()) {
    streetpass.markAllRead();
    drawScreen();
  }
  if (M5.BtnB.wasPressed()) {
    cycleView();
    drawScreen();
  }

  delay(10);
}
