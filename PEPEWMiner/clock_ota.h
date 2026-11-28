// PEPEW Clock v1.4.7 signed release updater - experimental OTA candidate.
#pragma once
#include <Arduino.h>
void clockOtaEarlyBoot(const char *version);
void clockOtaStart();
void clockOtaFatalBootFailure();
void clockOtaSuspend(bool suspended);
void clockOtaHealthTick(bool selfTestsAndWorkerOK);