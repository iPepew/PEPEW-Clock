// PEPEW Clock: signed OTA state and TFT progress (all labels in English).
#pragma once
#include <Arduino.h>

// The OTA task runs on Core 0; the main Arduino loop owns the TFT on Core 1.
// Read-only UI snapshots are atomically published as byte-sized values.
enum ClockOtaUiStage : uint8_t {
  OTA_UI_IDLE = 0,
  OTA_UI_AVAILABLE,
  OTA_UI_STOPPING,
  OTA_UI_PREPARING,
  OTA_UI_DOWNLOADING,
  OTA_UI_VERIFYING,
  OTA_UI_RESTARTING,
  OTA_UI_FAILED,
  OTA_UI_SUCCESS
};
ClockOtaUiStage clockOtaGetUiStage();
uint8_t clockOtaGetUiProgress();

void clockOtaEarlyBoot(const char *version);
void clockOtaStart();
void clockOtaFatalBootFailure();
void clockOtaSuspend(bool suspended);
void clockOtaHealthTick(bool selfTestsAndWorkerOK);

// Called before/after firmware transfer. Must synchronously stop Stratum
// and wait for any active market-price HTTPS connection to finish.
using ClockOtaTransferHook = bool (*)(bool start);
void clockOtaSetTransferHook(ClockOtaTransferHook hook);
