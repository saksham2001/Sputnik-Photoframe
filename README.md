# Sputnik Photoframe

![Walnut frame with a red sun, snowcapped mountain and sailboat on the E6 display](renders/hero.webp)

A miniature wall frame for **Sputnik Rev B.3** and the [Waveshare 1.54″ Spectra 6 module, SKU 35486](https://docs.waveshare.com/1.54inch_e-Paper_E). The 27 mm square picture sits 3 mm above centre in a bevelled mat. The frame measures **84 × 92 × 26.6 mm**.

Four [original prints](art/) rotate every six hours, entirely offline. The E6 holds each picture with the display powered down. Sputnik sleeps on battery and stays programmable on USB-C.

![Three finishes showing poppies, a seaside village and a cat on a rooftop](renders/trio.webp)

## Print

Print one of each at 100% in the supplied orientation. Start with a 0.4 mm nozzle, 0.16 mm layers and four walls.

| Part | Finish | Print face |
| --- | --- | --- |
| [Frame](enclosure/frame.stl) | Walnut brown | Raised moulding up |
| [Mat](enclosure/mat.stl) | Warm ivory | Smooth face on the bed |
| [Back](enclosure/back.stl) | Matching brown | Keyhole against the bed |

The ribs and mitre lines print in one piece. Wood grain and ink colours are simulated. Check the bridge above USB-C before fitting the board.

[STEP assembly](enclosure/sputnik.step) · [Parametric source](enclosure/frame.py) · Rebuild with Python 3.13, CadQuery 2.8.0 and `python3 enclosure/frame.py`.

![Exploded view from the keyhole back through the optional cell, Sputnik, display, mat and moulding](renders/parts.webp)

## Wire

Disconnect USB and the battery. Remove the old LCD. Use the **48 × 33 mm driver board** in four-wire SPI mode (BS = 0) and its nine-wire harness. Follow the pin labels on the module. Leave the harness unplugged at the display until the new firmware is installed.

![Sputnik component side with USB-C down. The diagram identifies all nine connections and enlarges the BUSY pad](renders/wiring.svg)

- **PWR** goes to **BL**. Supply **VCC** separately from Sputnik’s VCC pad (nominal 3.38 V).
- **BUSY** goes to **J7.6**, the upper-left gold contact below the two alignment holes. Use a fine wire and strain relief. Leave UART adapters disconnected and program through USB-C.

## Load the gallery

Use [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/) and Python 3.10+ from the repo root.

```sh
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install 'Pillow>=10'
INDEX=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$INDEX"
arduino-cli core install esp32:esp32@3.3.10 --additional-urls "$INDEX"
python3 gallery.py --build --preview previews
arduino-cli board list
```

Replace the example port with Sputnik’s USB port. Flashing replaces the current firmware.

```sh
python3 gallery.py --flash /dev/cu.usbmodem101
```

For your own photos, preview the crop, then flash. This example rotates hourly.

```sh
python3 gallery.py --preview previews ~/Pictures/Frame
python3 gallery.py --minutes 60 --flash /dev/cu.usbmodem101 ~/Pictures/Frame
```

[gallery.py](gallery.py) accepts 1–80 files in playback order or a folder sorted by filename. It centre-crops to 240 × 240 and dithers to six inks. Use `--rotate 90`, `180` or `270` clockwise. Set `--minutes` from 5 to 1380. A cold start returns to picture one.

**Test before closing.** Unplug USB, connect the display, then restore power. The panel flashes for about 27 seconds. The first print should show the red sun above the mountain. USB serial reports the result at 115200 baud. The [driver](firmware/firmware.ino) expects BUSY to go low, then high, as in [Waveshare’s example](https://github.com/waveshareteam/1.54inch_e-Paper_E/blob/c47e06cfe0e156e765216183837ad49ad8538c02/example/ESP32-S3/EPD_1in54e.cpp). After a timeout, it powers down and retries at the next interval. Allow at least three minutes between manual refreshes, including resets.

## Assemble and hang

<img src="renders/back.webp" width="410" alt="Rear keyhole, recessed screws and bottom USB-C opening">

1. Test the 1.65 mm (M2) and 2.05 mm (M2.5) pilots on scrap. Form threads before installing electronics.
2. Point the mat’s triangle up. From the front, the orange flex goes left and the harness exits right. Remove the module’s screws and brass posts. Check the **43 × 28 mm** hole spacing and **2.2 mm** allowance for glass and adhesive. Fasten the carrier to the mat from behind with **four M2 × 5 mm** screws. Centre the picture without pressing the glass.
3. Fasten Sputnik component side up, USB-C down, with **two M2 × 4 mm** screws. Use low heads no larger than Ø4 × 1.6 mm on both boards. Route the harness through the right side, clear of the flex and screw posts.
4. Power via USB-C or secure a protected 1S LiPo up to **20 × 30.5 × 6 mm** vertically at upper left with thin tape. Verify B+ and B− polarity, pouch clearance and the cell’s [4.2 V charge rating](https://www.ti.com/product/BQ24074) at about 200 mA. Rev B.3 has no cell temperature sensing.
5. Seat the mat in the back. Fit the frame with **four M2.5 × 20 mm** pan heads from the rear. Hang on a suitable wall screw with a 3 mm shank, 7 mm head and about 2.6 mm under the head. Lower the frame 10 mm to engage the slot.

**Prototype status** · The firmware compiles and the three print meshes are watertight. The renders use simplified electronics. Physical fit, panel orientation and battery runtime still need a bench check.
