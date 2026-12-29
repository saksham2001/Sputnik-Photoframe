# Sputnik Photoframe

![Walnut frame with a red sun, snowcapped mountain and sailboat on the E6 display](renders/hero.webp)

A miniature wall frame for **Sputnik Rev B.3** and the [Waveshare 1.54″ Spectra 6 module, SKU 35486](https://docs.waveshare.com/1.54inch_e-Paper_E). The **86 × 112 mm** frame sits **12.8 mm** off the wall, including the raised moulding. The 27 mm square picture sits 10 mm above centre, leaving a wider lower margin for the electronics.

Four [original prints](art/) rotate every six hours, entirely offline. The E6 holds each picture with the display powered down. Sputnik sleeps on battery and stays programmable on USB-C.

![Three finishes showing poppies, a seaside village and a cat on a rooftop](renders/trio.webp)

## Print

Print one of each at 100% in the supplied orientation. Start with a 0.4 mm nozzle, 0.16 mm layers and four walls.

| Part | Finish | Print face |
| --- | --- | --- |
| [Frame](enclosure/frame.stl) | Walnut brown | Raised moulding up |
| [Mat](enclosure/mat.stl) | Warm ivory | Both bevels up |
| [Back](enclosure/back.stl) | Matching brown | Keyhole against the bed |

The ribs and mitre lines print in one piece. The 1.4 mm mat fits inside the moulding. Wood grain and ink colours are simulated.

![Bottom profile showing the shallow frame and USB-C opening](renders/profile.webp)

[STEP assembly](enclosure/sputnik.step) · [Parametric source](enclosure/frame.py) · Rebuild with Python 3.13, CadQuery 2.8.0 and `python3 enclosure/frame.py`.

![Exploded view with the display above Sputnik and the optional battery to its left, all mounted on the same back](renders/parts.webp)

## Wire

Disconnect USB and the battery. Remove the old LCD. Use the **48 × 33 mm driver board** in four-wire SPI mode (BS = 0) and its nine-wire harness. Follow the pin labels on the module. Leave the harness unplugged at the display until the new firmware is installed.

![Sputnik component side with USB-C down. The diagram identifies all nine connections and enlarges the BUSY pad](renders/wiring.svg)

- **PWR** goes to **BL**. Supply **VCC** separately from Sputnik’s VCC pad (nominal 3.38 V).
- **BUSY** goes directly to **GPIO38** on the ESP32-S3-WROOM-1U ([module pad 31](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf#page=10)). With USB-C down, count five pads up from the bottom of the module’s right edge. Use a fine insulated wire and add strain relief. This leaves DEBUG free.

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

Use low-profile M2 screws. Test the 1.65 mm pilots on scrap and form the threads before mounting electronics. The blind holes are shallow, so check screw lengths before tightening.

1. **Display** · Lay the back flat with the keyhole at the top. Remove the module’s screws and brass posts. Connect the harness and seat the display face up on the four upper posts, flex left and cable right. Use **four M2 × 4 mm** screws with heads up to Ø4 × 1.6 mm. Check the 43 × 28 mm hole pattern, 4.6 mm space below the carrier and 3.8 mm above the posts for the entire carrier and glass.
2. **Sputnik** · Place the board below the display, USB-C down. Use **two M2 × 4 mm** screws with **0.5 mm nylon washers** under the heads. Tuck the wires into the right channel. Use a slim USB-C plug with a body up to **13 × 6 mm**.
3. **Power** · USB-C alone works. For cordless use, tape a protected 1S LiPo up to **20 × 30.5 × 6 mm** vertically to the left of Sputnik, leads down. Keep it clear of the mat supports. Verify B+ and B− polarity and compatibility with [4.2 V charging](https://www.ti.com/product/BQ24074) at about 200 mA. Rev B.3 has no cell temperature sensing.
4. **Front** · Rest the mat bevels up on its six supports, wider margin at the bottom. Check the image alignment and make sure the mat clears the glass. Fit the moulding and fasten from behind with **four M2 × 10 mm** screws with heads up to Ø4 × 1.3 mm.
5. **Wall** · Use a suitable wall screw with a 3 mm shank and 7 mm head. Leave about 2.8 mm under the head and lower the frame 10 mm onto the slot.

**Prototype status** · The firmware compiles and the three print meshes are watertight. The fit checks use a 1.6 mm display carrier and estimated connector dimensions. The renders simplify the electronics. Check physical fit, panel orientation and battery runtime on the bench.
