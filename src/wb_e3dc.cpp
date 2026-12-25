
#include "wb_e3dc.h"
#include <WiFi.h>
#include <ModbusIP_ESP8266.h>

namespace {

  // E3/DC S10 E Compact
  IPAddress e3dcIP(192, 168, 178, 32);
  constexpr uint16_t FIRST_REGISTER = 40067;
  constexpr uint16_t REGISTER_COUNT = 16;
  constexpr uint32_t POLL_INTERVAL_MS = 2000;

  ModbusIP mb;
  portMUX_TYPE snapshotMux = portMUX_INITIALIZER_UNLOCKED;
  wb_e3dc::Snapshot snapshot = {};

  uint16_t registers[REGISTER_COUNT] = {};
  bool requestPending = false;
  bool dataValid = false;

  uint32_t lastPoll = 0;
  uint32_t lastValidData = 0;
  uint32_t lastConnectAttempt = 0;

  int32_t pv = 0;
  int32_t battery = 0;
  int32_t house = 0;
  int32_t grid = 0;
  uint16_t soc = 0;
  void publishSnapshot() {
  portENTER_CRITICAL(&snapshotMux);
  snapshot = {dataValid, pv, battery, house, grid, soc};
  portEXIT_CRITICAL(&snapshotMux);
}

  int32_t readInt32(uint8_t index) {
    uint32_t raw =
      ((uint32_t)registers[index + 1] << 16) |
      (uint32_t)registers[index];

    return (int32_t)raw;
  }

  bool modbusCallback(
    Modbus::ResultCode event,
    uint16_t transactionId,
    void* data
  ) {
    requestPending = false;

    if (event != Modbus::EX_SUCCESS) {
      dataValid = false;
      publishSnapshot();
      return true;
    }

    pv      = readInt32(0);  // Register 40068
    battery = readInt32(2);  // Register 40070
    house   = readInt32(4);  // Register 40072
    grid    = readInt32(6);  // Register 40074
    soc     = registers[15]; // Register 40083

    lastValidData = millis ();
    dataValid = true;
    publishSnapshot();
    return true;
  }
}

namespace wb_e3dc {

  void begin() {
    mb.client();
  }

  void tick() {
    mb.task();

    if (millis() - lastValidData > 10000) {
    dataValid = false;
    publishSnapshot();
    }

    if (WiFi.status() != WL_CONNECTED) {
      dataValid = false;
      publishSnapshot();
      return;
    }

    if (!mb.isConnected(e3dcIP)) {
      dataValid = false;
      publishSnapshot();
      if (millis() - lastConnectAttempt >= 5000) {
        lastConnectAttempt = millis();
        mb.connect(e3dcIP);
      }
      return;
    }

    if (!requestPending &&
        millis() - lastPoll >= POLL_INTERVAL_MS) {

      lastPoll = millis();

      uint16_t transaction = mb.readHreg(
        e3dcIP,
        FIRST_REGISTER,
        registers,
        REGISTER_COUNT,
        modbusCallback,
        1
      );

      requestPending = (transaction != 0);
    }
  }

  bool isConnected() {
    return mb.isConnected(e3dcIP) && dataValid;
  }

  int32_t pvPowerW() {
    return pv;
  }

  int32_t batteryPowerW() {
    return battery;
  }

  int32_t housePowerW() {
    return house;
  }

  int32_t gridPowerW() {
    return grid;
  }

  uint16_t batterySoc() {
    return soc;
  }
    Snapshot getSnapshot() {
    portENTER_CRITICAL(&snapshotMux);
    Snapshot copy = snapshot;
    portEXIT_CRITICAL(&snapshotMux);
    return copy;
  }
}
