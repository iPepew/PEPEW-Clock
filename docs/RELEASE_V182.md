# v1.8.2 — Display compatibility hotfix

A source-level display fix based on the owner’s 22 Dec 2026 report: ILI9341-family SPI module displays the UI rotated by 90°, clips the clock and leaves approximately 80 native rows uninitialized. This resembles portrait RAM addressing despite the native landscape request. The exact controller and electrical cause have not been independently verified.

## USB console (115200, newline)

After signed OTA updates to **v1.8.2**, send one command per line:

| Command | Effect |
|---|---|
| `DISPLAY STATUS` | Report the stored profile and SPI speed. |
| `DISPLAY SAFE` | Native 320×240 landscape, reduced SPI clock (5MHz). |
| `DISPLAY COMPAT SWAP` | Software landscape in portrait RAM, red/blue swap (try for the reported rotated module with swapped red/blue). |
| `DISPLAY COMPAT` | Same geometry without red/blue swap. |
| `DISPLAY COMPATFLIP SWAP` | Opposite software orientation with red/blue swap. |
| `DISPLAY COMPATFLIP` | Opposite software orientation without swap. |
| `DISPLAY FLIP` | Native landscape 180° opposite, 5MHz. |
| `DISPLAY NORMAL` | Restore the legacy native landscape, 10MHz (default). |

A changed profile is saved in NVS and reboots the device. Wi-Fi, pool, wallet and mining configuration are untouched. Do not select profiles during OTA transfer. HEADLESS does not initialize SPI or accept display profile changes.

Compatibility mode keeps all application coordinates 320×240, maps the entire rectangle into portrait RAM (240×320), and rotates sprites along with graphics; no framebuffer is allocated. Boot and periodic TFT recovery respect the same persisted profile. The default retains the previous driver, rotation and SPI frequency, with a second orientation write after a short settling delay. No automatic detection is claimed for a write-only panel.

Hardware check after update: verify that the whole screen is black before painting, clock digits and lower price panel fit, text reads in landscape, colors match existing devices, setup/QR screens remain readable, and mining/OTA/HEADLESS remain operational. Use NORMAL if a previously working panel does not need compatibility mode. This is an owner-requested urgent OTA trial; physical compatibility is unverified until tested.
