#pragma once
#include <stdbool.h>

extern volatile bool g_stopRecording;
extern bool g_lastRecTooShort;   // set true when a recording was discarded for being too short

bool record();
bool playWavFile(const char* path);
// Boot repair of stale WAV headers after a power cut; returns files fixed.
int  repairWavHeaders();
