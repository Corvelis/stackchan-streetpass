#include "StackChanStreetPass.h"

#include <LittleFS.h>
#include <cstring>

static StackChanStreetPass* activeInstance = nullptr;

class StackChanStreetPassScanCallbacks : public NimBLEScanCallbacks {
public:
  void onDiscovered(const NimBLEAdvertisedDevice* advertisedDevice) override {
    if (activeInstance != nullptr) {
      activeInstance->rememberAdvertisedDevice(advertisedDevice, millis());
    }
  }

  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    (void)advertisedDevice;
  }
};

class StackChanStreetPassServerCallbacks : public NimBLEServerCallbacks {
public:
  void onConnect(NimBLEServer* server, NimBLEConnInfo& connInfo) override {
    (void)server;
    (void)connInfo;
    if (activeInstance != nullptr) {
      activeInstance->inboundConnectedEvent_ = true;
    }
  }

  void onDisconnect(NimBLEServer* server, NimBLEConnInfo& connInfo, int reason) override {
    (void)server;
    (void)connInfo;
    if (activeInstance != nullptr) {
      activeInstance->inboundDisconnectReason_ = reason;
      activeInstance->inboundDisconnectedEvent_ = true;
    }
  }
};

class StackChanStreetPassEncounterWriteCallbacks : public NimBLECharacteristicCallbacks {
public:
  void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& connInfo) override {
    (void)connInfo;
    if (activeInstance == nullptr || characteristic == nullptr) {
      return;
    }
    if (activeInstance->inboundWritePending_) {
      return;
    }
    std::string value = characteristic->getValue();
    const size_t length = min(value.size(), sizeof(activeInstance->inboundWriteBuffer_) - 1);
    memcpy(activeInstance->inboundWriteBuffer_, value.data(), length);
    activeInstance->inboundWriteBuffer_[length] = '\0';
    activeInstance->inboundWriteLength_ = length;
    activeInstance->inboundWritePending_ = true;
  }
};

StackChanStreetPassScanCallbacks scanCallbacks;
StackChanStreetPassServerCallbacks serverCallbacks;
StackChanStreetPassEncounterWriteCallbacks encounterWriteCallbacks;

bool StackChanStreetPass::begin(const StackChanStreetPassConfig& config) {
  config_ = config;
  if (config_.autoMountLittleFS && !LittleFS.begin(true)) {
    Serial.println("[streetpass] LittleFS mount failed");
    return false;
  }
  controller_.begin(&preferences_);
  activeInstance = this;
  if (config_.autoStartBle && controller_.enabled()) {
    beginBle();
  }
  begun_ = true;
  return true;
}

void StackChanStreetPass::update(unsigned long now) {
  if (!begun_) {
    return;
  }
  controller_.update(now);
  updateBle(now);
}

void StackChanStreetPass::setBusyCallback(BusyCallback callback) {
  busyCallback_ = callback;
}

void StackChanStreetPass::setEncounterCallback(EncounterCallback callback) {
  encounterCallback_ = callback;
}

bool StackChanStreetPass::enabled() const {
  return controller_.enabled();
}

const StackChanStreetPassProfile& StackChanStreetPass::profile() const {
  return controller_.profile();
}

uint8_t StackChanStreetPass::storedCount() const {
  return controller_.storedCount();
}

uint8_t StackChanStreetPass::unreadCount() const {
  return controller_.unreadCount();
}

uint8_t StackChanStreetPass::unsyncedCount() const {
  return controller_.unsyncedCount();
}

const StackChanStreetPassRecord* StackChanStreetPass::recordAt(uint8_t index) const {
  return controller_.recordAt(index);
}

bool StackChanStreetPass::recordPublicCard(const char* publicCardJson, int rssi, unsigned long now) {
  const bool ok = controller_.recordPublicCard(publicCardJson, rssi, now);
  if (ok) {
    notifyLatestEncounter();
  }
  return ok;
}

bool StackChanStreetPass::syncTime(uint32_t unixTime, const char* timezone, unsigned long now) {
  return controller_.syncTime(unixTime, timezone, now);
}

bool StackChanStreetPass::handleJsonCommand(JsonDocument& request, JsonDocument& response, unsigned long now) {
  const char* type = request["type"] | "";
  const uint16_t beforeNameHash = nameHash(controller_.profile().name);
  const bool handled = controller_.handleJsonCommand(request, response, now);
  if (!handled) {
    return false;
  }

  if (strcmp(type, "streetpass.profile.set") == 0 &&
      beforeNameHash != nameHash(controller_.profile().name)) {
    clearCandidates();
    restartAdvertising();
  }
  if (strcmp(type, "streetpass.encounters.delete") == 0 && (response["deletedCount"] | 0) > 0) {
    clearCandidates();
  }
  return true;
}

void StackChanStreetPass::writeStatus(JsonObject target) const {
  controller_.writeStatus(target);
  target["bleReady"] = bleReady_;
  target["scanActive"] = scanActive_;
  target["advertising"] = advertising_;
  target["exchangeInProgress"] = exchangeInProgress_;
  target["gattServerConnected"] = gattServerConnected_;
  target["peerToken"] = peerToken();
  target["paused"] = busy();
  target["pauseReason"] = busy() ? "host" : "";
}

void StackChanStreetPass::markAllRead() {
  controller_.markAllRead();
}

bool StackChanStreetPass::busy() const {
  return busyCallback_ != nullptr && busyCallback_();
}

void StackChanStreetPass::beginBle() {
  if (bleReady_) {
    return;
  }

  activeInstance = this;
  NimBLEDevice::init(config_.deviceName == nullptr ? "StackChan StreetPass" : config_.deviceName);
  NimBLEDevice::setPower(ESP_PWR_LVL_P3);

  gattServer_ = NimBLEDevice::createServer();
  gattServer_->setCallbacks(&serverCallbacks);
  NimBLEService* service = gattServer_->createService(STREETPASS_SERVICE_UUID);
  infoCharacteristic_ = service->createCharacteristic(STREETPASS_INFO_UUID, NIMBLE_PROPERTY::READ);
  publicCardCharacteristic_ = service->createCharacteristic(STREETPASS_PUBLIC_CARD_UUID, NIMBLE_PROPERTY::READ);
  encounterWriteCharacteristic_ = service->createCharacteristic(STREETPASS_ENCOUNTER_WRITE_UUID, NIMBLE_PROPERTY::WRITE);
  encounterWriteCharacteristic_->setCallbacks(&encounterWriteCallbacks);
  updateGattCharacteristics();
  gattServer_->start();

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks, true);
  scan->setActiveScan(false);
  scan->setInterval(80);
  scan->setWindow(80);

  bleReady_ = true;
  nextScanMs_ = millis() + 2000;
  updateAdvertising();
  Serial.println("[streetpass] BLE scan ready");
}

void StackChanStreetPass::updateBle(unsigned long now) {
  if (!config_.autoStartBle) {
    return;
  }

  const bool enabled = controller_.enabled();
  if (enabled != lastEnabled_) {
    lastEnabled_ = enabled;
    Serial.printf("[streetpass] %s\n", enabled ? "enabled" : "disabled");
  }

  if (!enabled) {
    if (bleReady_ && scanActive_) {
      NimBLEDevice::getScan()->stop();
      scanActive_ = false;
    }
    stopAdvertising("disabled");
    paused_ = false;
    settleUntilMs_ = 0;
    return;
  }

  if (!bleReady_) {
    beginBle();
    return;
  }

  NimBLEScan* scan = NimBLEDevice::getScan();
  const bool isBusy = busy();
  updateInboundEvents(now, !isBusy);

  if (isBusy) {
    if (scanActive_) {
      scan->stop();
      scanActive_ = false;
    }
    stopAdvertising("host");
    if (!paused_) {
      Serial.println("[streetpass] paused reason=host");
    }
    paused_ = true;
    nextScanMs_ = now + kScanBusyIntervalMs;
    return;
  }
  if (paused_) {
    paused_ = false;
    nextScanMs_ = now;
    settleUntilMs_ = 0;
    Serial.println("[streetpass] resumed");
  }

  if (gattServerConnected_) {
    if (scanActive_) {
      scan->stop();
      scanActive_ = false;
    }
    nextScanMs_ = now + 1000;
    return;
  }

  if (settleUntilMs_ != 0 && now < settleUntilMs_) {
    if (scanActive_) {
      scan->stop();
      scanActive_ = false;
    }
    nextScanMs_ = settleUntilMs_;
    return;
  }
  if (settleUntilMs_ != 0 && now >= settleUntilMs_) {
    settleUntilMs_ = 0;
  }

  updateAdvertising();

  if (scanActive_ && now - scanStartedMs_ >= kScanDurationMs) {
    scan->stop();
    scanActive_ = false;
    restartAdvertising();
    nextScanMs_ = now + kScanIdleIntervalMs;
    Serial.printf("[streetpass] scan stop next=%lums\n", kScanIdleIntervalMs);
  }

  if (!scanActive_ && now >= nextScanMs_) {
    const bool started = scan->start(0, false, false);
    if (started) {
      scanStartedMs_ = now;
      scanActive_ = true;
      Serial.println("[streetpass] scan start");
    } else {
      nextScanMs_ = now + kScanIdleIntervalMs;
      Serial.println("[streetpass] scan start failed");
    }
  }

  if (exchangeInProgress_ || now < nextExchangeMs_) {
    return;
  }

  for (uint8_t i = 0; i < kCandidateCount; ++i) {
    Candidate& candidate = candidates_[i];
    if (!candidate.active || !candidate.exchangeQueued) {
      continue;
    }
    exchangeInProgress_ = true;
    if (scanActive_) {
      scan->stop();
      scanActive_ = false;
      restartAdvertising();
      nextScanMs_ = now + kScanIdleIntervalMs;
      delay(kConnectPrepareMs);
    }
    exchangeCandidate(candidate, now);
    exchangeInProgress_ = false;
    nextExchangeMs_ = now + 1000;
    return;
  }
}

void StackChanStreetPass::updateInboundEvents(unsigned long now, bool processWrites) {
  if (inboundConnectedEvent_) {
    inboundConnectedEvent_ = false;
    gattServerConnected_ = true;
    if (scanActive_) {
      NimBLEDevice::getScan()->stop();
      scanActive_ = false;
    }
    Serial.println("[streetpass] inbound GATT connected");
  }

  if (processWrites && inboundWritePending_) {
    char body[sizeof(inboundWriteBuffer_)] = {};
    const size_t length = min(static_cast<size_t>(inboundWriteLength_), sizeof(body) - 1);
    memcpy(body, inboundWriteBuffer_, length);
    inboundWritePending_ = false;
    inboundWriteLength_ = 0;
    const bool ok = recordPublicCard(body, -127, now);
    Serial.printf("[streetpass] encounter write received bytes=%u ok=%d\n",
                  static_cast<unsigned>(length),
                  ok ? 1 : 0);
    if (ok) {
      forceNextExchange_ = false;
    }
  }

  if (inboundDisconnectedEvent_) {
    const int reason = inboundDisconnectReason_;
    inboundDisconnectedEvent_ = false;
    gattServerConnected_ = false;
    settleUntilMs_ = now + kGattSettleMs;
    nextScanMs_ = settleUntilMs_;
    nextExchangeMs_ = settleUntilMs_;
    Serial.printf("[streetpass] inbound GATT disconnected reason=%d\n", reason);
  }
}

void StackChanStreetPass::rememberAdvertisedDevice(const NimBLEAdvertisedDevice* device, unsigned long now) {
  if (!bleReady_ || device == nullptr || !controller_.enabled()) {
    return;
  }
  const bool hasStreetPassManufacturer = device->haveManufacturerData() &&
                                         manufacturerData(device->getManufacturerData());
  if (!hasStreetPassManufacturer) {
    return;
  }

  const String address = String(device->getAddress().toString().c_str());
  const String advertisedName = device->haveName() ? String(device->getName().c_str()) : String();
  const String key = advertisementKey(device);
  uint32_t token = 0;
  const bool hasToken = peerTokenFromAdvertisement(device, token);
  const bool normalShouldInitiate = !hasToken || shouldInitiate(token, address);
  Candidate* candidate = nullptr;
  Candidate* empty = nullptr;
  uint8_t oldestIndex = 0;
  for (uint8_t i = 0; i < kCandidateCount; ++i) {
    Candidate& item = candidates_[i];
    if (!item.active && empty == nullptr) {
      empty = &item;
    }
    if (item.active && item.address == address) {
      candidate = &item;
      break;
    }
    if (item.lastSeenMs < candidates_[oldestIndex].lastSeenMs) {
      oldestIndex = i;
    }
  }
  if (candidate == nullptr) {
    candidate = empty != nullptr ? empty : &candidates_[oldestIndex];
    *candidate = Candidate();
    candidate->active = true;
    candidate->address = address;
    candidate->name = advertisedName;
    candidate->advertisementKey = key;
    candidate->bleAddress = device->getAddress();
    candidate->addressType = device->getAddressType();
    candidate->peerToken = token;
    candidate->hasPeerToken = hasToken;
    candidate->firstSeenMs = static_cast<uint32_t>(now);
    candidate->rssiMax = device->getRSSI();
    Serial.printf("[streetpass] seen addr=%s type=%u rssi=%d token=%08lx initiate=%d\n",
                  candidate->address.c_str(),
                  static_cast<unsigned>(candidate->addressType),
                  static_cast<int>(candidate->rssiMax),
                  static_cast<unsigned long>(token),
                  (normalShouldInitiate || forceNextExchange_) ? 1 : 0);
  }
  if (advertisedName.length() > 0 || key.length() > 0) {
    const bool advertisementChanged = candidate->advertisementKey.length() > 0 && candidate->advertisementKey != key;
    candidate->name = advertisedName;
    candidate->advertisementKey = key;
    if (advertisementChanged) {
      candidate->firstSeenMs = static_cast<uint32_t>(now);
      candidate->seenCount = 0;
      candidate->lastAttemptMs = 0;
      candidate->exchangeQueued = false;
      Serial.printf("[streetpass] adv changed addr=%s key=%s\n",
                    candidate->address.c_str(),
                    candidate->advertisementKey.c_str());
    }
  }
  candidate->peerToken = token;
  candidate->hasPeerToken = hasToken;

  candidate->lastSeenMs = static_cast<uint32_t>(now);
  candidate->seenCount = min<uint16_t>(static_cast<uint16_t>(candidate->seenCount + 1), 65535);
  candidate->rssiMax = max<int8_t>(candidate->rssiMax, device->getRSSI());

  if (!normalShouldInitiate && forceNextExchange_ &&
      candidate->lastSeenMs - candidate->firstSeenMs < kForcePassiveGraceMs) {
    candidate->exchangeQueued = false;
    return;
  }

  if (!normalShouldInitiate && !forceNextExchange_) {
    candidate->exchangeQueued = false;
    return;
  }

  const bool ready = candidate->seenCount >= kObserveMinCount &&
                     candidate->lastSeenMs - candidate->firstSeenMs >= kObserveMinMs &&
                     candidate->rssiMax >= kRssiMinDbm &&
                     (candidate->lastAttemptMs == 0 || now - candidate->lastAttemptMs >= kConnectRetryMs);
  if (ready && !candidate->exchangeQueued) {
    candidate->exchangeQueued = true;
    nextExchangeMs_ = now;
    Serial.printf("[streetpass] candidate ready addr=%s seen=%u rssi=%d\n",
                  candidate->address.c_str(),
                  static_cast<unsigned>(candidate->seenCount),
                  static_cast<int>(candidate->rssiMax));
  }
}

bool StackChanStreetPass::exchangeCandidate(Candidate& candidate, unsigned long now) {
  if (!candidate.active || candidate.address.length() == 0) {
    return false;
  }
  if (gattServerConnected_) {
    candidate.exchangeQueued = false;
    nextExchangeMs_ = now + 1000;
    Serial.printf("[streetpass] exchange deferred inbound addr=%s\n", candidate.address.c_str());
    return false;
  }

  candidate.lastAttemptMs = static_cast<uint32_t>(now);
  candidate.exchangeQueued = false;
  Serial.printf("[streetpass] exchange start addr=%s rssi=%d\n",
                candidate.address.c_str(),
                static_cast<int>(candidate.rssiMax));
  const bool resumeAdvertising = advertising_;
  if (resumeAdvertising) {
    stopAdvertising("exchange");
    delay(kConnectPrepareMs);
  }
  auto finishExchange = [&](bool result) {
    settleUntilMs_ = millis() + kGattSettleMs;
    nextScanMs_ = settleUntilMs_;
    nextExchangeMs_ = settleUntilMs_;
    return result;
  };

  NimBLEClient* client = gattClient_;
  if (client != nullptr && client->isConnected()) {
    client->disconnect();
  }
  if (client == nullptr) {
    client = NimBLEDevice::createClient();
    gattClient_ = client;
  }
  if (client == nullptr) {
    Serial.println("[streetpass] create client failed");
    return finishExchange(false);
  }
  client->setConnectTimeout(5000);
  client->setConnectionParams(24, 40, 0, 80);

  bool ok = false;
  String publicCard;
  bool connected = client->connect(candidate.bleAddress, true, false, false);
  if (!connected) {
    const int firstError = client->getLastError();
    Serial.printf("[streetpass] connect failed addr=%s type=%u err=%d\n",
                  candidate.address.c_str(),
                  static_cast<unsigned>(candidate.addressType),
                  firstError);
  }

  if (!connected) {
    Serial.printf("[streetpass] exchange skipped addr=%s err=%d\n",
                  candidate.address.c_str(),
                  client->getLastError());
    return finishExchange(false);
  }

  NimBLERemoteService* service = client->getService(STREETPASS_SERVICE_UUID);
  if (service == nullptr) {
    Serial.println("[streetpass] service not found");
  } else {
    NimBLERemoteCharacteristic* card = service->getCharacteristic(STREETPASS_PUBLIC_CARD_UUID);
    if (card == nullptr || !card->canRead()) {
      Serial.println("[streetpass] public card not readable");
    } else {
      NimBLEAttValue value = card->readValue();
      publicCard = String(value.c_str()).substring(0, value.length());
      ok = recordPublicCard(publicCard.c_str(), candidate.rssiMax, now);
      Serial.printf("[streetpass] public card read bytes=%u ok=%d\n",
                    static_cast<unsigned>(value.length()),
                    ok ? 1 : 0);
    }

    NimBLERemoteCharacteristic* write = service->getCharacteristic(STREETPASS_ENCOUNTER_WRITE_UUID);
    if (write != nullptr && write->canWrite()) {
      const StreetPassProfile& profile = controller_.profile();
      JsonDocument receipt;
      receipt["v"] = STREETPASS_PROTOCOL_VERSION;
      receipt["type"] = "encounter.card";
      receipt["receivedOk"] = ok;
      receipt["profileId"] = profile.profileId;
      receipt["name"] = profile.name;
      receipt["message"] = profile.message;
      receipt["cardSeq"] = profile.cardSeq;
      receipt["timestampMs"] = static_cast<uint32_t>(now);
      String body;
      serializeJson(receipt, body);
      write->writeValue(body.c_str(), body.length(), false);
    }
  }
  client->disconnect();

  if (ok) {
    forceNextExchange_ = false;
    Serial.printf("[streetpass] exchanged addr=%s card=%s\n",
                  candidate.address.c_str(),
                  publicCard.c_str());
    candidate.firstSeenMs = static_cast<uint32_t>(now);
    candidate.lastSeenMs = static_cast<uint32_t>(now);
    candidate.seenCount = 0;
    candidate.exchangeQueued = false;
  } else {
    forceNextExchange_ = false;
  }
  return finishExchange(ok);
}

void StackChanStreetPass::updateGattCharacteristics() {
  if (infoCharacteristic_ != nullptr) {
    const String info = makeInfoJson();
    infoCharacteristic_->setValue(reinterpret_cast<const uint8_t*>(info.c_str()), info.length());
  }
  if (publicCardCharacteristic_ != nullptr) {
    const String card = makePublicCardJson();
    publicCardCharacteristic_->setValue(reinterpret_cast<const uint8_t*>(card.c_str()), card.length());
  }
}

void StackChanStreetPass::updateAdvertising() {
  if (!bleReady_) {
    return;
  }

  const StreetPassProfile& profile = controller_.profile();
  const bool shouldAdvertise = profile.enabled && profile.shareProfile;
  const uint32_t token = peerToken();
  const bool needsRefresh = shouldAdvertise &&
                            (!advertising_ ||
                             advertisedCardSeq_ != profile.cardSeq ||
                             advertisedPeerToken_ != token ||
                             advertisedEnabled_ != shouldAdvertise);
  if (!shouldAdvertise) {
    if (advertising_) {
      stopAdvertising("profile_off");
    }
    return;
  }
  if (!needsRefresh) {
    return;
  }

  updateGattCharacteristics();
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->stop();
  adv->clearData();
  const String name = makeAdvertisementName();
  const uint16_t hash = nameHash(profile.name);
  uint8_t manufacturer[10] = {
    0xff, 0xff, 'S', 'P',
    static_cast<uint8_t>(token & 0xff),
    static_cast<uint8_t>((token >> 8) & 0xff),
    static_cast<uint8_t>((token >> 16) & 0xff),
    static_cast<uint8_t>((token >> 24) & 0xff),
    static_cast<uint8_t>(hash & 0xff),
    static_cast<uint8_t>((hash >> 8) & 0xff)
  };
  adv->setName(name.c_str());
  adv->setManufacturerData(manufacturer, sizeof(manufacturer));
  adv->setMinInterval(160);
  adv->setMaxInterval(320);
  adv->enableScanResponse(true);
  adv->start();
  advertising_ = true;
  advertisedEnabled_ = true;
  advertisedCardSeq_ = profile.cardSeq;
  advertisedPeerToken_ = token;
  Serial.printf("[streetpass] advertising started name=%s token=%08lx\n",
                name.c_str(),
                static_cast<unsigned long>(token));
}

void StackChanStreetPass::restartAdvertising() {
  if (!bleReady_) {
    return;
  }
  advertising_ = false;
  advertisedEnabled_ = false;
  advertisedPeerToken_ = 0;
  updateAdvertising();
}

void StackChanStreetPass::stopAdvertising(const char* reason) {
  if (!bleReady_ || !advertising_) {
    return;
  }
  NimBLEDevice::getAdvertising()->stop();
  advertising_ = false;
  advertisedEnabled_ = false;
  advertisedPeerToken_ = 0;
  Serial.printf("[streetpass] advertising stopped reason=%s\n", reason == nullptr ? "" : reason);
}

void StackChanStreetPass::clearCandidates() {
  for (uint8_t i = 0; i < kCandidateCount; ++i) {
    candidates_[i] = Candidate();
  }
  forceNextExchange_ = true;
  nextExchangeMs_ = millis();
  nextScanMs_ = millis();
  Serial.println("[streetpass] BLE candidates cleared");
}

String StackChanStreetPass::makeInfoJson() const {
  const StreetPassProfile& profile = controller_.profile();
  JsonDocument doc;
  doc["v"] = STREETPASS_PROTOCOL_VERSION;
  doc["role"] = "stackchan";
  doc["name"] = "Stack-chan";
  doc["cardSeq"] = profile.cardSeq;
  doc["caps"] = "public_card,encounter_write";
  String body;
  serializeJson(doc, body);
  return body;
}

String StackChanStreetPass::makePublicCardJson() const {
  const StreetPassProfile& profile = controller_.profile();
  JsonDocument doc;
  doc["v"] = STREETPASS_PROTOCOL_VERSION;
  doc["profileId"] = profile.shareProfile ? profile.profileId : "";
  doc["cardSeq"] = profile.cardSeq;
  doc["name"] = profile.shareProfile ? profile.name : "";
  doc["message"] = profile.shareProfile ? profile.message : "";
  doc["source"] = config_.source == nullptr ? "stackchan" : config_.source;
  String body;
  serializeJson(doc, body);
  return body;
}

String StackChanStreetPass::makeAdvertisementName() const {
  return String("STC-") + String(controller_.profile().cardSeq);
}

uint32_t StackChanStreetPass::fnv1a(const String& value) const {
  uint32_t hash = 2166136261UL;
  for (size_t i = 0; i < value.length(); ++i) {
    hash ^= static_cast<uint8_t>(value[i]);
    hash *= 16777619UL;
  }
  return hash;
}

uint16_t StackChanStreetPass::nameHash(const String& value) const {
  const uint32_t hash = fnv1a(value);
  return static_cast<uint16_t>((hash >> 16) ^ (hash & 0xffff));
}

uint32_t StackChanStreetPass::peerToken() const {
  const StreetPassProfile& currentProfile = controller_.profile();
  uint32_t token = fnv1a(currentProfile.profileId);
  if (token == 0) {
    token = 1;
  }
  return token;
}

bool StackChanStreetPass::manufacturerData(const std::string& manufacturer) const {
  return manufacturer.length() >= 10 &&
         static_cast<uint8_t>(manufacturer[2]) == 'S' &&
         static_cast<uint8_t>(manufacturer[3]) == 'P';
}

bool StackChanStreetPass::peerTokenFromAdvertisement(const NimBLEAdvertisedDevice* device, uint32_t& token) const {
  token = 0;
  if (device == nullptr || !device->haveManufacturerData()) {
    return false;
  }
  const std::string manufacturer = device->getManufacturerData();
  if (!manufacturerData(manufacturer)) {
    return false;
  }
  token = static_cast<uint32_t>(static_cast<uint8_t>(manufacturer[4])) |
          (static_cast<uint32_t>(static_cast<uint8_t>(manufacturer[5])) << 8) |
          (static_cast<uint32_t>(static_cast<uint8_t>(manufacturer[6])) << 16) |
          (static_cast<uint32_t>(static_cast<uint8_t>(manufacturer[7])) << 24);
  return token != 0;
}

bool StackChanStreetPass::shouldInitiate(uint32_t otherPeerToken, const String& peerAddress) const {
  const uint32_t ownToken = peerToken();
  if (otherPeerToken == 0 || ownToken == 0) {
    return true;
  }
  if (ownToken != otherPeerToken) {
    return ownToken < otherPeerToken;
  }

  const String ownAddress = String(NimBLEDevice::getAddress().toString().c_str());
  if (ownAddress.length() == 0 || peerAddress.length() == 0) {
    return true;
  }
  return ownAddress < peerAddress;
}

String StackChanStreetPass::bytesToHexString(const std::string& data) const {
  static const char* hex = "0123456789abcdef";
  String out;
  out.reserve(data.length() * 2);
  for (size_t i = 0; i < data.length(); ++i) {
    const uint8_t value = static_cast<uint8_t>(data[i]);
    out += hex[value >> 4];
    out += hex[value & 0x0f];
  }
  return out;
}

String StackChanStreetPass::advertisementKey(const NimBLEAdvertisedDevice* device) const {
  if (device == nullptr) {
    return "";
  }

  if (device->haveManufacturerData()) {
    const std::string manufacturer = device->getManufacturerData();
    if (manufacturerData(manufacturer)) {
      char buffer[16];
      snprintf(buffer,
               sizeof(buffer),
               "sp-name:%02x%02x",
               static_cast<unsigned>(static_cast<uint8_t>(manufacturer[8])),
               static_cast<unsigned>(static_cast<uint8_t>(manufacturer[9])));
      return String(buffer);
    }
  }

  String key = device->haveName() ? String(device->getName().c_str()) : String();
  if (device->haveManufacturerData()) {
    key += "|m:";
    key += bytesToHexString(device->getManufacturerData());
  }
  return key;
}

void StackChanStreetPass::notifyLatestEncounter() {
  if (encounterCallback_ == nullptr || controller_.storedCount() == 0) {
    return;
  }
  const StreetPassRecord* latest = controller_.recordAt(controller_.storedCount() - 1);
  if (latest != nullptr) {
    encounterCallback_(*latest);
  }
}
