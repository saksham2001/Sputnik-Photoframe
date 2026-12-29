# Sputnik Photoframe

![Walnut frame with a red sun, snowcapped mountain and sailboat on the E6 display](renders/hero.webp)

A miniature wall frame for **Sputnik Rev B.3** and the [Waveshare 1.54″ Spectra 6 module, SKU 35486](https://docs.waveshare.com/1.54inch_e-Paper_E). The **86 × 112 mm** frame sits **12.8 mm** off the wall, including the raised moulding. The 27 mm square picture sits 10 mm above centre, leaving a wider lower margin for the electronics.

[Ten works](#artwork) rotate every five minutes by default. Each lives in flash as a 28,800-byte print. The E6 holds the picture with its driver off. Playback works offline on USB-C or battery.

![Three finishes showing poppies, a seaside village and a cat on a rooftop](renders/trio.webp)

## Change the interval

<img src="renders/settings.png" width="220" align="right" alt="Sputnik gallery with The Starry Night, artist, museum link and interval controls">

1. When the picture is steady, tap the little brown key in the bottom inner ridge, just left of centre. It presses **PTT** on Sputnik. Keep the external antenna attached.
2. Join **Sputnik Frame** with the private password in `firmware/.frame-key` on the computer used to flash it. Stay connected if your phone warns that the network has no internet.
3. Open [192.168.4.1](http://192.168.4.1/). Swipe through the gallery, choose **5–1380 minutes** and tap **Save & sleep**.

Browsing leaves the panel alone. Museum links need internet access. Wi-Fi switches off after saving or after three minutes. The interval survives power loss.

The ESP32 enters deep sleep between pictures, including on USB. The settings page is offline during sleep. The next change is timed from the start of the last one. Away from a computer, it also uses light sleep while waiting for the display. A shorter interval can trigger a change when settings close if the new deadline has passed.

<br clear="right">

## Print

Print all four parts from the same revision at 100% in the supplied orientation. Start with a 0.4 mm nozzle, 0.16 mm layers and four walls.

| Part | Finish | Print face |
| --- | --- | --- |
| [Frame](enclosure/frame.stl) | Walnut brown | Raised moulding up |
| [Mat](enclosure/mat.stl) | Warm ivory | Both bevels up |
| [Back](enclosure/back.stl) | Matching brown | Keyhole against the bed |
| [PTT key](enclosure/button.stl) | Same brown as the frame | Broad T profile flat, solid infill |

The ribs and mitre lines print in one piece. The key prints on its side without supports. Remove any brim and first-layer lip. The 1.4 mm mat fits inside the moulding. Wood grain and ink colours are simulated.

![Bottom profile showing the shallow frame and USB-C opening](renders/profile.webp)

[Four-part STEP assembly](enclosure/sputnik.step) · [Parametric source](enclosure/frame.py) · Rebuild with Python 3.13, CadQuery 2.8.0 and `python3 enclosure/frame.py`.

![Exploded view with the display above Sputnik and the optional battery to its left. The key fits between the switch and lower moulding](renders/parts.webp)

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

Replace the example port with Sputnik’s USB port. Flashing replaces the current firmware. If the board is asleep, hold **PTT** while connecting power to keep it awake for programming. If needed, hold **BOOT** instead while connecting USB to enter the bootloader.

```sh
python3 gallery.py --flash /dev/cu.usbmodem101
```

For your own photos, preview the crop, then flash. This example sets a one-hour default. A saved web setting takes priority.

```sh
python3 gallery.py --preview previews ~/Pictures/Frame
python3 gallery.py --minutes 60 --flash /dev/cu.usbmodem101 ~/Pictures/Frame
```

[gallery.py](gallery.py) accepts 1–64 files in playback order or a folder sorted by filename. It centre-crops to 240 × 240 and dithers to six inks. Use `--rotate 90`, `180` or `270` clockwise. A cold start returns to picture one. An optional [catalog.json](art/catalog.json) beside the images supplies titles, artists and HTTPS links. Otherwise the page uses filenames. Keep the generated key and firmware binary private.

**Test before closing.** Unplug USB, connect the display, then restore power. The panel flashes for about 27 seconds. The first print is *The Starry Night*. USB serial reports the result at 115200 baud, then disappears during deep sleep. Use [an observer that leaves reset alone](https://github.com/espressif/esp-idf/issues/8889) such as ESP-IDF Monitor with `--no-reset`. A serial reset restarts the gallery. The [display driver](firmware/panel.h) expects BUSY to go low, then high, as in [Waveshare’s example](https://github.com/waveshareteam/1.54inch_e-Paper_E/blob/c47e06cfe0e156e765216183837ad49ad8538c02/example/ESP32-S3/EPD_1in54e.cpp). After a timeout, it powers down and retries at the next interval. Allow at least three minutes between manual refreshes, including resets.

## Artwork

The gallery pairs four original six-ink prints with six public-domain works cropped for the square panel. *Far Shore* uses the red sun and sailboat shown above. *Poppies*, *Caldera* and *Rooftops* explore flowers, architecture and silhouettes.

| Print | Artist | Image source |
| --- | --- | --- |
| [The Starry Night](https://www.moma.org/collection/works/79802) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Van_Gogh_-_Starry_Night_-_Google_Art_Project.jpg) |
| [Almond Blossom](https://www.vangoghmuseum.nl/en/collection/s0176V1962) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Vincent_van_Gogh_-_Almond_blossom_-_Google_Art_Project.jpg) |
| [Mona Lisa](https://collections.louvre.fr/en/ark:/53355/cl010062370) | Leonardo da Vinci | [Commons](https://commons.wikimedia.org/wiki/File:Mona_Lisa,_by_Leonardo_da_Vinci,_from_C2RMF_retouched.jpg) |
| [Girl with a Pearl Earring](https://www.mauritshuis.nl/en/our-collection/artworks/670-girl-with-a-pearl-earring) | Johannes Vermeer | [Commons](https://commons.wikimedia.org/wiki/File:Meisje_met_de_parel.jpg) |
| [Sunflowers](https://www.vangoghmuseum.nl/en/collection/s0031V1962) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Vincent_van_Gogh_-_Sunflowers_-_VGM_F458.jpg) |
| [The Great Wave off Kanagawa](https://www.metmuseum.org/art/collection/search/45434) | Katsushika Hokusai | [Commons](https://commons.wikimedia.org/wiki/File:Great_Wave_off_Kanagawa2.jpg) |

## Assemble and hang

<img src="renders/back.webp" width="410" alt="Rear keyhole, recessed screws and bottom USB-C opening">

Use low-profile M2 screws. Test the 1.65 mm pilots on scrap and form the threads before mounting electronics. The blind holes are shallow, so check screw lengths before tightening.

1. **Display** · Lay the back flat with the keyhole at the top. Remove the module’s screws and brass posts. Connect the harness and seat the display face up on the four upper posts, flex left and cable right. Use **four M2 × 4 mm** screws with heads up to Ø4 × 1.6 mm. Check the 43 × 28 mm hole pattern, 4.6 mm space below the carrier and 3.8 mm above the posts for the entire carrier and glass.
2. **Sputnik** · Place the board below the display, USB-C down. Use **two M2 × 4 mm** screws with **0.5 mm nylon washers** under the heads. Tuck the wires into the right channel. Use a slim USB-C plug with a body up to **13 × 6 mm**.
3. **Power** · USB-C alone works. For cordless use, tape a protected 1S LiPo up to **20 × 30.5 × 6 mm** vertically to the left of Sputnik, leads down. Keep it clear of the mat supports. Route the leads above the small stop beside PTT so the key cannot pinch them. Verify B+ and B− polarity and compatibility with [4.2 V charging](https://www.ti.com/product/BQ24074) at about 200 mA. Rev B.3 has no cell temperature sensing.
4. **Mat** · Rest it bevels up on the six supports. The wide margin goes below the display, with the notch over PTT. Check that the mat clears the glass.

### Fit the hidden key

<img src="renders/lift.webp" width="410" alt="The printed key above SW2 and the adjacent travel stop"> <img src="renders/button.webp" width="410" alt="The brown key blends into the bottom inner ridge">

1. Lay the moulding face down. From behind, slide the **5.6 × 1.76 mm** cap through the slot, bevel toward the outside edge. Both wings should lie flat against the back of the moulding. The short central nose points toward the board.
2. Hold the cap in place with low-tack tape across the front. Lower the moulding onto the tray. The wings pass through the mat notch. The nose sits above [SW2](https://components.omron.com/system/files/2023-01/datasheet_pdf/A162-E1.pdf), and the left wing sits over the printed stop. No glue, wires or extra spring are needed.
3. Fasten from behind with **four M2 × 10 mm** screws with heads up to Ø4 × 1.3 mm. Remove the tape and check that a light press clicks and releases. The switch returns the key.

Allow **0.25 mm** free play above the switch and **0.50 mm** total stroke. If the key binds, clear the slot before adjusting the nose. For a switch that stays pressed, increase `GAP` in [frame.py](enclosure/frame.py). If the key hits the stop before it clicks, decrease `GAP`. Reprint only the key and retest in 0.05 mm steps.

Hang from a suitable wall screw with a 3 mm shank and 7 mm head. Leave about 2.8 mm under the head and lower the frame 10 mm onto the slot.

**Prototype status** · The gallery has run on Rev B.3. The four meshes are watertight. The key travel was checked in CAD against a 1.6 mm PCB and the nominal switch model. The renders use simplified electronics and omit the display harness and antenna lead. Verify the printed fit, connector clearance and battery runtime on the bench.
