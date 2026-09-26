#pragma once

void  batteryInit();
float readBatteryVoltage();
int   batteryPercentFromVoltage(float v);
int   readBatteryPercent();
bool  isBatteryCharging();
void  drawBatteryRing(int percent);
