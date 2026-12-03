// PEPEW Clock v1.4.7 signed release updater - experimental OTA candidate.
#pragma once
#include <Arduino.h>
void clockOtaEarlyBoot(const char *version);
void clockOtaStart();
void clockOtaFatalBootFailure();
void clockOtaSuspend(bool suspended);
void clockOtaHealthTick(bool selfTestsAndWorkerOK);
// Called from the OTA task before and after transferring a signed firmware image.
// The implementation must synchronously quiesce Stratum and price HTTPS traffic.
// Return false from start=true to defer the update safely.
using ClockOtaTransferHook = bool (*)(bool start);
void clockOtaSetTransferHook(ClockOtaTransferHook hook);
