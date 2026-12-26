#include "wb_marstek.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ArduinoJson.h>

namespace {

  IPAddress marstekIP(192, 168, 178, 62);

  constexpr uint16_t PORT = 30000;
  constexpr uint32_t POLL_MS = 3000;
  constexpr uint32_t TIMEOUT_MS = 3000;
  constexpr uint32_t VALID_MS = 15000;

  WiFiUDP udp;

  bool started = false;
  bool pending = false;
  bool batteryValid = false;
  bool energyValid = false;

  uint32_t lastPoll = 0;
  uint32_t sentAt = 0;
  uint32_t lastBattery = 0;
  uint32_t lastEnergy = 0;
  uint32_t requestId = 0;

  uint8_t retryCount = 0;
  bool askBattery = true;
  bool requestedBattery = true;

  uint16_t soc = 0;
  int32_t power = 0;
  float temp = 0;
  float capacity = 0;
  float rated = 0;
  uint32_t charged = 0;
  uint32_t discharged = 0;

  void sendRequest() {
    JsonDocument doc;

    requestedBattery = askBattery;
    doc["id"] = ++requestId;
    doc["method"] = requestedBattery
      ? "Bat.GetStatus"
      : "ES.GetStatus";

    doc["params"]["id"] = 0;

    if (!udp.beginPacket(marstekIP, PORT)) {
      return;
    }

    serializeJson(doc, udp);

    if (udp.endPacket() == 1) {
      pending = true;
      sentAt = millis();
      askBattery = !askBattery;
    }
  }

  void readResponse() {
    int size = udp.parsePacket();

    if (size <= 0) return;

    if (udp.remoteIP() != marstekIP ||
        size > 2048) {
      while (udp.available()) udp.read();
      return;
    }

    char buffer[2049];
    int len = udp.read(buffer, size);

    if (len <= 0) return;

    JsonDocument doc;

    if (deserializeJson(doc, buffer, len)) {
      return;
    }

    if (!pending ||
        doc["id"].as<uint32_t>() != requestId) {
      return;
    }

  
    JsonObject result =
      doc["result"].as<JsonObject>();

    if (result.isNull()) return;

    if (requestedBattery) {
      if (!result["soc"].is<int>() ||
          !result["bat_temp"].is<float>() ||
          !result["bat_capacity"].is<float>() ||
          !result["rated_capacity"].is<float>()) {
        return;
      }

      int newSoc = result["soc"].as<int>();

      if (newSoc < 0 || newSoc > 100) {
        return;
      }

      soc = newSoc;
      temp = result["bat_temp"].as<float>();
      capacity = result["bat_capacity"].as<float>();
      rated = result["rated_capacity"].as<float>();

      batteryValid = true;
      lastBattery = millis();

    } else {
      if (!result["ongrid_power"].is<int32_t>() ||
          !result["total_grid_input_energy"].is<uint32_t>() ||
          !result["total_grid_output_energy"].is<uint32_t>()) {
        return;
      }

      power = result["ongrid_power"].as<int32_t>();
      charged = result["total_grid_input_energy"].as<uint32_t>();
      discharged = result["total_grid_output_energy"].as<uint32_t>();

      energyValid = true;
      lastEnergy = millis();
    }
    pending = false;
    retryCount = 0;  
  }
}

namespace wb_marstek {

  void begin() {
    // UDP wird erst bei aktiver WLAN-Verbindung gestartet.
  }

  void tick() {

    if (WiFi.status() != WL_CONNECTED) {
      if (started) udp.stop();

      started = false;
      pending = false;
      retryCount = 0;
      batteryValid = false;
      energyValid = false;
      return;
    }

    if (!started) {
      started = udp.begin(30001) == 1;
      if (!started) return;
    }

    readResponse();

    uint32_t now = millis();

   if (pending && now - sentAt >= TIMEOUT_MS) {
    pending = false;

    if (retryCount < 2) {
        retryCount++;
        askBattery = requestedBattery;
    } else {
        retryCount = 0;
    }
    }

    if (!pending && now - lastPoll >= POLL_MS) {
      lastPoll = now;
      sendRequest();
    }
  }

  bool isConnected() {
    return started &&
      WiFi.status() == WL_CONNECTED &&
      batteryValid &&
      energyValid &&
      millis() - lastBattery < VALID_MS &&
      millis() - lastEnergy < VALID_MS;
  }

  uint16_t batterySoc() { return soc; }
  int32_t batteryPowerW() { return power; }
  float batteryTemp() { return temp; }
  float batteryCapacityWh() { return capacity; }
  float ratedCapacityWh() { return rated; }

  uint32_t totalChargedWh() { return charged; }
  uint32_t totalDischargedWh() { return discharged; }
}
