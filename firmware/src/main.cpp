#include <Arduino.h>
#include "protection.h"
#include "web_portal.h"
#include "cloud.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nSafeGuard IoT - ESP32-S2");
  protectionBegin();   // sensing + protection run in their own task
  webBegin();          // AP + STA, HTTP server
  cloudBegin();        // reports to the cloud server (if CLOUD_URL is set)
}

void loop() {
  webLoop();
  delay(2);

  static uint32_t t = 0;
  if (millis() - t > 2000) {
    t = millis();
    Snapshot s;
    protectionGetSnapshot(s);
    Serial.printf("V %.2f %.2f | I %.3f %.3f | W %.1f %.1f | T %.1f %.1f | door %d %d %d | IR %d | emg:%d lock:%d\n",
                  s.volt[0].cur, s.volt[1].cur, s.curr[0].cur, s.curr[1].cur,
                  s.watt[0].cur, s.watt[1].cur, s.temp[0].cur, s.temp[1].cur,
                  s.doorOpen[0], s.doorOpen[1], s.doorOpen[2], s.irMv[0],
                  s.emergency, s.lockdown);
  }
}
