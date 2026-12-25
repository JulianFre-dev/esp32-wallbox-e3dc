#pragma once
#include <Arduino.h>

namespace wb_marstek {

  void begin();
  void tick();

  bool isConnected();

  uint16_t batterySoc();
  int32_t batteryPowerW();
  float batteryTemp();
  float batteryCapacityWh();
  float ratedCapacityWh();

  uint32_t totalChargedWh();
  uint32_t totalDischargedWh();

}
