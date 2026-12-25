#pragma once
#include <Arduino.h>

namespace wb_e3dc {
  void begin();
  void tick();

  bool isConnected();

  int32_t pvPowerW();
  int32_t batteryPowerW();
  int32_t housePowerW();
  int32_t gridPowerW();
  uint16_t batterySoc();
  struct Snapshot {
    bool valid;
    int32_t pv;
    int32_t battery;
    int32_t house;
    int32_t grid;
    uint16_t soc;
  };

  Snapshot getSnapshot();
}