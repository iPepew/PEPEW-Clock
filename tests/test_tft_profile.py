#!/usr/bin/env python3
"""Display-only source regression checks; hardware validation still required."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'PEPEWMiner/PEPEWMiner.ino').read_text()
driver=(root/'PEPEWMiner/pepew_display.h').read_text()
assert 'prefs.getUChar("tft_mode",PepewTft::NORMAL)' in src
assert 'prefs.putUChar("tft_mode",uint8_t(next))' in src
assert 'profile_not_changed; enable DEVICE TFT first' in src
assert src.count('tft.begin(tftProfile)')==2 # boot and six-hour recovery
assert 'tft.setRotation(' not in src
assert 'if(displayEnabled()) {\n    SPI.begin(TFT_SCK,15,TFT_MOSI,TFT_CS);\n    tft.begin(tftProfile);drawHeader();' in src
assert 'if(displayEnabled() && now-lastTftRecovery>=21600000UL)' in src
assert driver.count('panel.setRotation(PepewTft::rotation(profile));')==2
assert 'Adafruit_GFX(320,240)' in driver and 'uint16_t row[320]' in driver
assert 'else panel.drawRGBBitmap(x,y,p,w,h)' in driver
assert 'pepew_display' not in (root/'PEPEWMiner/clock_ota.cpp').read_text()
assert 'if(PepewTft::forcedLandscape(profile))panel.landscapeBounds();' in driver
assert 'void landscapeBounds() { _width=320; _height=240; }' in driver
assert 'PepewTft::map(r,profile)' in driver
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
assert 'displaySettings(html);' in lan
assert 'management->on("/display-mode",HTTP_POST,saveDisplayMode);' in lan
assert 'inline void saveDisplayMode(){\n  if(!verifiedPost())return;' in lan
assert 'displayModeRequest.store(int8_t(next));' in lan
assert 'LanDiagnostics::displayModeRequest.exchange(-1)' in src
assert 'LanDiagnostics::displayMode.store(uint8_t(tftProfile));' in src
assert 'source=LAN rebooting_to_apply=1' in src
assert 'Backlight is hardware powered' in lan
print("TFT persisted profiles, boot/reinit, alternate bounds and authenticated LAN display controls PASS")
