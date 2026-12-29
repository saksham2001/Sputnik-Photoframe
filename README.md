# Sputnik Photoframe

A 27 mm square painting in an **86 × 112 × 12.8 mm** wall frame. Ten [artworks](#artwork) rotate every five minutes by default. The ESP32 sleeps between changes. Tap the hidden button to choose a painting or add a photo from your phone.

[Flash](#flash) · [Connect](#connect) · [Gallery](#gallery) · [Wiring](#wiring) · [Print and assemble](#print-and-assemble)

![Walnut frame with Far Shore on the six-colour display](renders/hero.webp)

## Flash

You’ll need **Sputnik Rev B.3** (ESP32-S3 N16R8), its antenna and the [Waveshare 1.54″ Spectra 6 module, SKU 35486](https://docs.waveshare.com/1.54inch_e-Paper_E) with the 240 × 240 panel and SPI driver.

1. [Download the project](https://github.com/saksham2001/Sputnik-Photoframe/archive/refs/heads/main.zip), unzip it and open a terminal in the folder containing `gallery.py`.
2. Install [uv](https://docs.astral.sh/uv/getting-started/installation/) and [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/). On macOS with Homebrew, run `brew install uv arduino-cli`.
3. Disconnect other ESP boards. For the first flash, leave the battery and display unplugged. Hold **BOOT** while connecting Sputnik over USB-C with a data cable. Release BOOT after two seconds.
4. Run the command below. Check the detected port and enter **y** to replace the firmware.

```sh
uv run -q gallery.py --flash
```

The first build downloads the ESP32 tools. Allow several minutes and about 7 GB of disk space.

After upload, disconnect USB, [wire the display](#wiring) and reconnect power. The panel flashes for about 30 seconds before *The Starry Night* settles. USB disappears in deep sleep. Leave at least three minutes between manual refreshes, including resets.

## Connect

Run this in the same folder to see your **frame password**.

```sh
uv run -q gallery.py --show-key
```

1. With the picture steady, tap **PTT**. On the assembled frame, press the bottom inner ridge just left of centre.
2. Join **Sputnik Frame** on your phone with the frame password. Stay connected when it reports no internet. Open [192.168.4.1](http://192.168.4.1/) within three minutes.
3. Enter your **2.4 GHz home Wi-Fi** name and password. Tap **Connect frame**, note its IP address and return your phone to home Wi-Fi.
4. When the light turns **cyan**, open [sputnik.local](http://sputnik.local/) or the IP from setup. Sign in as **`frame`** with the **frame password**.

Next time, just tap PTT and open [sputnik.local](http://sputnik.local/). The gallery closes after five minutes. To change networks, hold PTT for four seconds while the frame sleeps. Use a trusted network that allows devices to reach each other over HTTP.

## Gallery

<p align="center">
  <img src="renders/settings.webp" width="31%" alt="The Starry Night and interval controls">
  <img src="renders/collection.webp" width="31%" alt="Museum highlights and photo import">
  <img src="renders/crop.webp" width="31%" alt="Crop preview of The Bedroom">
</p>

- **Frame** · Swipe to preview a work or tap **Show next**. Set the interval from 5 minutes to 23 hours.
- **Rotation** · Choose the lineup. **Save & sleep** turns off Wi-Fi. Your next print appears at the scheduled change.
- **+ Add art** · Search the [Art Institute of Chicago](https://www.artic.edu/collection), browse [16 highlights](art/chicago/catalog.json) or pick a photo. Drag and zoom the crop, tap **Add to frame**, then **Save & sleep**.

The phone handles search and cropping. Sputnik stores up to 32 extra prints. Adding or removing a print changes storage immediately. Playback works offline, even after power loss.

<details>
<summary>Status light and troubleshooting</summary>

| Light | Meaning |
| --- | --- |
| White | Starting up |
| Violet | Setup or connecting to Wi-Fi |
| Cyan | Gallery ready |
| Blue | Refreshing. On battery the light goes out early. |
| Green | Refresh complete on USB |
| Amber | Battery charging confirmed |
| Red | Wi-Fi or display error |

If the page times out, tap PTT and try the IP from setup. If the panel stays blank, check **BUSY** and **PWR** against the diagram. A single selected print stays on display without refreshing. Keep at least two selected for daily changes.

For another upload, close your serial monitor and reconnect with BOOT held. If you know the port, `uv run -q gallery.py --flash COM7` skips detection and confirmation. Substitute your own port.

</details>

## Wiring

Disconnect USB and the battery. Remove the old LCD. Set the display driver to four-wire SPI (`BS = 0`). Use the nine-wire harness and follow the module labels.

![Nine connections on Sputnik, USB-C down, with an enlarged view of BUSY](renders/wiring.svg)

**BUSY** goes directly to **GPIO38**, [module pad 31](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf#page=10). Count five pads up the right edge from the bottom, USB-C down. This keeps DEBUG free. Strain-relieve the wire. Connect **PWR to BL** and **VCC to VCC** separately.

## Print and assemble

![Side profile with the USB-C opening](renders/profile.webp)

Print at 100% in the supplied orientation. Start with a 0.4 mm nozzle, 0.16 mm layers and four walls.

| Part | Print face | Finish |
| --- | --- | --- |
| [Frame](enclosure/frame.stl) | Moulding up | Walnut brown |
| [Mat](enclosure/mat.stl) | Bevels up | Warm ivory |
| [Back](enclosure/back.stl) | Keyhole on bed | Walnut brown |
| [PTT key](enclosure/button.stl) | Broad T flat, solid infill | Match frame |

[STEP assembly](enclosure/sputnik.step) · [CadQuery source](enclosure/frame.py)

![Display, mat, controller, optional cell and button in assembly order](renders/parts.webp)

1. **Display** · Remove the module screws and brass posts. Seat the driver face up on the four upper posts, flex left. Use four low-profile M2 × 4 mm screws.
2. **Sputnik** · Mount USB-C down with two M2 × 4 mm screws and 0.5 mm nylon washers. Route the harness on the right.
3. **Power** · USB-C is enough. For battery use, secure a protected 1S LiPo up to 20 × 30.5 × 6 mm in the left bay, leads clear of PTT. Check polarity and compatibility with [4.2 V charging](https://www.ti.com/product/BQ24074) at about 200 mA. Rev B.3 has no cell temperature sensing.
4. **Mat** · Face the bevels out, wide margin down, notch over PTT. Check clearance over the glass.

<p>
  <img src="renders/lift.webp" width="49%" alt="Key above SW2 and its travel stop">
  <img src="renders/button.webp" width="49%" alt="Button flush with the inner moulding">
</p>

5. **Button** · Lay the frame face down. Slip the cap through from behind, bevel out. Keep the wings flat and the nose over SW2. Hold it with low-tack tape while lowering the frame. The switch provides the return spring.
6. **Close** · Fit four M2 × 10 mm screws from behind. Remove the tape and test that the key clicks and releases. Hang by the [rear keyhole](renders/back.webp) on a 3 mm screw with a 7 mm head and 2.8 mm clearance.

<details>
<summary>Fit and CAD notes</summary>

The enclosure has been checked in CAD. Test the physical fit before tightening the screws. The renders omit the harness and antenna lead. The 48 × 33 mm carrier has a 43 × 28 mm mounting pattern. Allow 4.6 mm behind the board and 3.8 mm above the posts. Use screw heads no larger than Ø4 × 1.6 mm and test the 1.65 mm pilots on scrap.

The key has 0.25 mm free play and 0.50 mm travel. Clear any brim first. If the switch stays pressed, increase `GAP` in [frame.py](enclosure/frame.py). If it hits the stop without clicking, decrease it. Reprint the key in 0.05 mm steps. Rebuild with Python 3.13, CadQuery 2.8.0 and `python3 enclosure/frame.py`.

</details>

## Artwork

![Poppies, Caldera and Rooftops in three finishes](renders/trio.webp)

The [built-in collection](art/catalog.json) pairs six public-domain works with four original prints, *Far Shore*, *Poppies*, *Caldera* and *Rooftops*.

<details>
<summary>Artists and image credits</summary>

| Print | Artist | Image source |
| --- | --- | --- |
| [The Starry Night](https://www.moma.org/collection/works/79802) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Van_Gogh_-_Starry_Night_-_Google_Art_Project.jpg) |
| [Almond Blossom](https://www.vangoghmuseum.nl/en/collection/s0176V1962) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Vincent_van_Gogh_-_Almond_blossom_-_Google_Art_Project.jpg) |
| [Mona Lisa](https://collections.louvre.fr/en/ark:/53355/cl010062370) | Leonardo da Vinci | [Commons](https://commons.wikimedia.org/wiki/File:Mona_Lisa,_by_Leonardo_da_Vinci,_from_C2RMF_retouched.jpg) |
| [Girl with a Pearl Earring](https://www.mauritshuis.nl/en/our-collection/artworks/670-girl-with-a-pearl-earring) | Johannes Vermeer | [Commons](https://commons.wikimedia.org/wiki/File:Meisje_met_de_parel.jpg) |
| [Sunflowers](https://www.vangoghmuseum.nl/en/collection/s0031V1962) | Vincent van Gogh | [Commons](https://commons.wikimedia.org/wiki/File:Vincent_van_Gogh_-_Sunflowers_-_VGM_F458.jpg) |
| [The Great Wave off Kanagawa](https://www.metmuseum.org/art/collection/search/45434) | Katsushika Hokusai | [Commons](https://commons.wikimedia.org/wiki/File:Great_Wave_off_Kanagawa2.jpg) |

</details>

<details>
<summary>Custom builds and fixed Wi-Fi</summary>

```sh
uv run -q gallery.py --build
uv run -q gallery.py --preview previews ./photos
uv run -q gallery.py ./photos --minutes 60 --flash
```

Supply 1–64 files in playback order or a folder sorted by filename. Use `--rotate 90`, `180` or `270` for clockwise rotation. A neighbouring [catalog.json](art/catalog.json) supplies titles, artists and links. Saved intervals and selections take priority. Keep the [partition layout](firmware/sketch.yaml) and leave `ffat` unmounted to preserve imported prints.

To skip setup, put `constexpr Home kHome{"your-ssid", "your-password"};` in a local `firmware/wifi_private.h` before flashing. Even a long press will use that network. Remove the header and reflash to restore phone setup.

Keep `firmware/.frame-key`, `wifi_private.h`, generated headers and binaries private. A fresh download generates a new frame password on build. Copy your existing `.frame-key` before building to keep it.

</details>
