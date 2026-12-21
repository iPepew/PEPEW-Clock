# v1.8.3 — Display orientation & alternate panel addressing

Owner-requested hotfix based on v1.8.2 hardware photographs. Both old software-rotation commands applied and color-swapped correctly, but each left a roughly 80-pixel band unpainted and the UI on its side. A slower SPI clock alone did not help. This suggests alternate panel address dimensions, but the exact controller and the fix are not yet verified on physical hardware.

## New local Settings → Display

Choose a saved profile in the authenticated LAN panel. The same selection is available over USB Serial at 115200 baud (newline). A changed profile restarts the board; Wi-Fi, pool, wallet and mining configuration are retained. The normal profile and all v1.8.2 saved values remain unchanged.

| USB command | Intended use |
|---|---|
| `DISPLAY LANDSCAPE` | Standard landscape (alias for NORMAL). |
| `DISPLAY LANDSCAPEFLIP` | Standard landscape upside down (alias for FLIP). |
| `DISPLAY PORTRAIT` | Portrait, 240×180 centered on 240×320 native area. |
| `DISPLAY PORTRAITFLIP` | Portrait upside down. |
| `DISPLAY PORTRAIT SWAP` | Portrait with red/blue correction. |
| `DISPLAY PORTRAITFLIP SWAP` | Flipped portrait with red/blue correction. |
| `DISPLAY ROTATE 90` | First trial for the reported alternate module: MADCTL rotation 2 with independent 320×240 drawing bounds and the previously working software color swap. |
| `DISPLAY ROTATE 270` | Opposite alternate landscape trial: hardware rotation 0. |
| `DISPLAY ROTATE 0` | Alternate full-bounds trial: hardware rotation 3. |
| `DISPLAY ROTATE 180` | Alternate full-bounds trial: hardware rotation 1. |
| `DISPLAY STATUS` | Report the stored profile. |
| `DISPLAY NORMAL` | Restore the legacy working native profile (10 MHz). |

The alternate angle labels describe trials relative to the photographed COMPAT SWAP image, not guaranteed orientations on all module variants. Start with ROTATE 90 on that module, then ROTATE 270 if necessary. Existing COMPAT/COMPATFLIP, SAFE and color-swapped modes remain available. Native portrait mode fits the original UI without stretching; it is not a reflowed portrait layout. The UI offers no brightness slider because the existing LED pin is directly powered at 3.3 V; software cannot control physical brightness without suitable PWM hardware. HEADLESS does not initialize SPI or accept display changes.

New geometry tests prove the full 320×240 logical area stays addressable in alternate profiles, and that portrait fit covers all 43,200 destination pixels. Real display orientation, colors, and blank-region elimination still require a physical trial.
