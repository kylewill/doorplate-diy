# Board profiles

A board profile owns everything hardware-specific — the MCU, the SPI bus, the
display platform and its pinout. `meeting-sign.yaml` owns everything else and
is identical for every board.

Pick one by editing a single line at the top of `meeting-sign.yaml`:

```yaml
packages:
  board: !include boards/waveshare-esp32-driver-board.yaml
```

| Profile | Hardware | Verified on hardware |
| --- | --- | --- |
| `waveshare-esp32-driver-board.yaml` | Waveshare ESP32 Driver Board + 4.2" B&W | no |
| `crowpanel-esp32s3-4.2.yaml` | Elecrow CrowPanel ESP32 Display 4.2(E) | yes |

## Adding a board

1. Copy the closest existing profile.
2. Set `esp32:` (board, plus `flash_size` if not 4 MB), the `spi:` pins, and
   the `display:` block for your panel.
3. End the display block with `lambda: !include ../display-lambda.yaml` — the
   layout is shared, so a new board never forks it.
4. Set `sleep_settle` (see below).
5. Run `make esphome-compile`. It picks up every profile in this directory
   automatically; there is no list to keep in sync.

## `sleep_settle`

E-paper keeps painting after the display driver returns. If the board enters
deep sleep and drops the panel's rails while that is still happening, the
image lands half-drawn or inverted — and the panel is bistable, so it stays
wrong until the next wake.

Some ESPHome drivers wait on BUSY before returning and some do not, and BUSY
itself can drop well before a refresh actually finishes. So the delay is belt
and braces: if a new board shows a partial or inverted frame, raise
`sleep_settle` before suspecting anything else.

## A matching controller does not mean a working driver

The CrowPanel is a 400×300 UC8176 — the same controller family ESPHome's
`4.20in` model targets — and that model still cannot drive it. Stock LUTs run
VDH/VDL at `0x2B` where Elecrow's use `0x3F`, so black reaches black and white
never clears. Hence `components/crowpanel_epaper/`.

If a panel you are adding draws *something* but not cleanly, suspect drive
voltages and waveform LUTs rather than wiring, and test with large areas of
solid black and solid white — partial failures are invisible in anything
subtler.
