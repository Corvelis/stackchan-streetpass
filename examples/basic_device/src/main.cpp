#include <Arduino.h>
#include <StackChanStreetPass.h>

StackChanStreetPass streetpass;

void setup() {
  Serial.begin(115200);
  delay(200);

  StackChanStreetPassConfig config;
  config.deviceName = "StreetPass Example";
  config.source = "basic-device";
  streetpass.begin(config);
}

void loop() {
  streetpass.update(millis());
  delay(20);
}

