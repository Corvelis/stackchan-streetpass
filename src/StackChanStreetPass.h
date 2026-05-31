#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <Preferences.h>

#include "StreetPassController.h"
#include "StreetPassProtocol.h"

struct StackChanStreetPassConfig {
  const char* deviceName = "StackChan StreetPass";
  const char* source = "stackchan";
  bool autoStartBle = true;
  bool autoMountLittleFS = true;
};

using StackChanStreetPassProfile = StreetPassProfile;
using StackChanStreetPassRecord = StreetPassRecord;

class StackChanStreetPass {
public:
  static constexpr uint8_t kMaxRecords = 30;

  using BusyCallback = bool (*)();
  using EncounterCallback = void (*)(const StackChanStreetPassRecord& record);

  bool begin(const StackChanStreetPassConfig& config = StackChanStreetPassConfig());
  void update(unsigned long now);

  void setBusyCallback(BusyCallback callback);
  void setEncounterCallback(EncounterCallback callback);

  bool enabled() const;
  const StackChanStreetPassProfile& profile() const;
  uint8_t storedCount() const;
  uint8_t unreadCount() const;
  uint8_t unsyncedCount() const;
  const StackChanStreetPassRecord* recordAt(uint8_t index) const;

  bool recordPublicCard(const char* publicCardJson, int rssi, unsigned long now);
  bool syncTime(uint32_t unixTime, const char* timezone, unsigned long now);
  bool handleJsonCommand(JsonDocument& request, JsonDocument& response, unsigned long now);
  void writeStatus(JsonObject target) const;
  void markAllRead();

private:
  static constexpr uint8_t kCandidateCount = 8;
  static constexpr unsigned long kScanDurationMs = 5000;
  static constexpr unsigned long kScanIdleIntervalMs = 12500;
  static constexpr unsigned long kScanBusyIntervalMs = 60000;
  static constexpr unsigned long kObserveMinMs = 1500;
  static constexpr uint8_t kObserveMinCount = 2;
  static constexpr int8_t kRssiMinDbm = -75;
  static constexpr unsigned long kConnectRetryMs = 3UL * 60UL * 60UL * 1000UL;
  static constexpr unsigned long kConnectPrepareMs = 300;
  static constexpr unsigned long kGattSettleMs = 1000;
  static constexpr unsigned long kForcePassiveGraceMs = 5000;

  struct Candidate {
    bool active = false;
    String address;
    String name;
    String advertisementKey;
    NimBLEAddress bleAddress;
    uint8_t addressType = 0;
    uint32_t peerToken = 0;
    bool hasPeerToken = false;
    uint32_t firstSeenMs = 0;
    uint32_t lastSeenMs = 0;
    uint32_t lastAttemptMs = 0;
    uint16_t seenCount = 0;
    int8_t rssiMax = -127;
    bool exchangeQueued = false;
  };

  bool busy() const;
  void beginBle();
  void updateBle(unsigned long now);
  void updateInboundEvents(unsigned long now, bool processWrites);
  void rememberAdvertisedDevice(const NimBLEAdvertisedDevice* device, unsigned long now);
  bool exchangeCandidate(Candidate& candidate, unsigned long now);
  void updateGattCharacteristics();
  void updateAdvertising();
  void restartAdvertising();
  void stopAdvertising(const char* reason);
  void clearCandidates();
  String makeInfoJson() const;
  String makePublicCardJson() const;
  String makeAdvertisementName() const;
  uint32_t fnv1a(const String& value) const;
  uint16_t nameHash(const String& value) const;
  uint32_t peerToken() const;
  bool manufacturerData(const std::string& manufacturer) const;
  bool peerTokenFromAdvertisement(const NimBLEAdvertisedDevice* device, uint32_t& token) const;
  bool shouldInitiate(uint32_t peerToken, const String& peerAddress) const;
  String advertisementKey(const NimBLEAdvertisedDevice* device) const;
  String bytesToHexString(const std::string& data) const;
  void notifyLatestEncounter();

  StackChanStreetPassConfig config_;
  Preferences preferences_;
  StreetPassController controller_;
  BusyCallback busyCallback_ = nullptr;
  EncounterCallback encounterCallback_ = nullptr;
  bool begun_ = false;

  bool bleReady_ = false;
  bool scanActive_ = false;
  bool exchangeInProgress_ = false;
  bool lastEnabled_ = false;
  bool advertising_ = false;
  bool paused_ = false;
  bool gattServerConnected_ = false;
  bool forceNextExchange_ = false;
  volatile bool inboundConnectedEvent_ = false;
  volatile bool inboundDisconnectedEvent_ = false;
  volatile int inboundDisconnectReason_ = 0;
  volatile bool inboundWritePending_ = false;
  volatile size_t inboundWriteLength_ = 0;
  char inboundWriteBuffer_[384] = {};
  unsigned long scanStartedMs_ = 0;
  unsigned long nextScanMs_ = 0;
  unsigned long nextExchangeMs_ = 0;
  unsigned long settleUntilMs_ = 0;
  uint32_t advertisedCardSeq_ = 0;
  uint32_t advertisedPeerToken_ = 0;
  bool advertisedEnabled_ = false;
  NimBLEServer* gattServer_ = nullptr;
  NimBLEClient* gattClient_ = nullptr;
  NimBLECharacteristic* infoCharacteristic_ = nullptr;
  NimBLECharacteristic* publicCardCharacteristic_ = nullptr;
  NimBLECharacteristic* encounterWriteCharacteristic_ = nullptr;
  Candidate candidates_[kCandidateCount];

  friend class StackChanStreetPassScanCallbacks;
  friend class StackChanStreetPassServerCallbacks;
  friend class StackChanStreetPassEncounterWriteCallbacks;
};
