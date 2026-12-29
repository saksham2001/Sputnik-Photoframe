# /// script
# requires-python = ">=3.10"
# dependencies = ["Pillow>=10"]
# ///
"""Pack artwork and the web gallery, then optionally flash a Sputnik frame."""

import argparse
import json
import secrets
import subprocess
from pathlib import Path

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent
WEB = ROOT / "web"
ASSETS = {
    "kPage": "index.html",
    "kSetupPage": "setup.html",
    "kGalleryScript": "gallery.js",
    "kArtScript": "art.js",
}
SIZE = 240
MAX_IMAGES = 64  # Leave room for Wi-Fi and the web server in the 3 MiB app partition.
EXTENSIONS = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".tif", ".tiff"}

# The controller skips code 4. Keep Pillow's palette indices separate.
INKS = {0: "000000", 1: "ffffff", 2: "ffff00", 3: "ff0000", 5: "0000ff", 6: "00ff00"}
CODES = tuple(INKS)
PALETTE = Image.new("P", (1, 1))
PALETTE.putpalette(bytes.fromhex(" ".join(INKS.values())))


def sources(paths):
    images = []
    for path in paths:
        if path.is_dir():
            images.extend(
                p
                for p in sorted(path.iterdir())
                if p.is_file() and not p.name.startswith(".") and p.suffix.lower() in EXTENSIONS
            )
        else:
            images.append(path)
    if not 1 <= len(images) <= MAX_IMAGES:
        raise ValueError(f"expected 1–{MAX_IMAGES} images, found {len(images)}")
    return images


def convert(path, rotation=0):
    with Image.open(path) as source:
        image = ImageOps.exif_transpose(source).convert("RGBA")
    paper = Image.new("RGB", image.size, "white")
    paper.paste(image, mask=image.getchannel("A"))
    square = ImageOps.fit(paper, (SIZE, SIZE), method=Image.Resampling.LANCZOS)
    return square.rotate(-rotation).quantize(palette=PALETTE, dither=Image.Dither.FLOYDSTEINBERG)


def pack(image):
    pixels = iter(image.tobytes())
    return bytes((CODES[left] << 4) | CODES[right] for left, right in zip(pixels, pixels))


def catalog(images):
    """Keep captions in playback order, including mixed folders and individual files."""
    folders = {}
    works = []
    for image in images:
        path = image.parent / "catalog.json"
        if path not in folders:
            folders[path] = json.loads(path.read_text(encoding="utf8")) if path.exists() else {}
        entry = folders[path].get(image.name, {})
        url = entry.get("url", "")
        if url and not url.startswith("https://"):
            raise ValueError(f"expected an HTTPS link for {image.name}")
        works.append(
            {
                "title": entry.get("title", image.stem),
                "artist": entry.get("artist", ""),
                "url": url,
            }
        )
    # Safe to embed in a script even if filenames contain HTML.
    return json.dumps(works, separators=(",", ":")).translate(
        {ord(c): f"\\u{ord(c):04x}" for c in "<>&"}
    )


def setup_key(path, *, create=True):
    """Reuse this checkout's key for both the setup network and the gallery."""
    if not path.exists():
        if not create:
            raise ValueError("No key here. Run this in the folder used to flash the frame.")
        path.touch(mode=0o600, exist_ok=False)
        path.write_text(secrets.token_hex(6) + "\n", encoding="ascii")
    key = path.read_text(encoding="ascii").strip()
    if not (12 <= len(key) <= 63 and key.isalnum()):
        raise ValueError(f"{path} must contain 12–63 ASCII letters or digits")
    return key


def build(paths, header, rotation=0, preview=None, minutes=5):
    if not 5 <= minutes <= 1380:
        raise ValueError("choose a refresh interval of 5–1380 minutes")
    images = sources(paths)
    if preview:
        if any(p.parent.resolve() == preview.resolve() for p in images):
            raise ValueError("choose a separate preview directory from the input images")
        preview.mkdir(parents=True, exist_ok=True)

    frames = []
    for i, path in enumerate(images, 1):
        frame = convert(path, rotation)
        frames.append(pack(frame))
        if preview:
            frame.convert("RGB").save(preview / f"frame-{i:02}.png")

    header.parent.mkdir(parents=True, exist_ok=True)
    works = catalog(images)
    key = setup_key(header.parent / ".frame-key")
    header.touch(mode=0o600)
    header.chmod(0o600)
    with header.open("w", encoding="utf-8", newline="\n") as out:
        out.write("#pragma once\n")
        for name, filename in ASSETS.items():
            source = (WEB / filename).read_text(encoding="utf-8")
            out.write(f'const char {name}[] PROGMEM = R"WEB({source})WEB";\n')
        out.write(f"const char kWorks[] PROGMEM = {json.dumps(works)};\n")
        out.write(f'constexpr char kSetupKey[] = "{key}";\n')
        out.write(f"constexpr int kIntervalMinutes = {minutes};\n")
        out.write(f"static const uint8_t gallery[][{SIZE * SIZE // 2}] PROGMEM = {{\n")
        for data in frames:
            out.write("  {\n")
            for i in range(0, len(data), 24):
                out.write("    " + "".join(f"0x{b:02x}," for b in data[i : i + 24]) + "\n")
            out.write("  },\n")
        out.write("};\n")
    return len(frames)


def usb_ports():
    result = subprocess.run(
        ["arduino-cli", "board", "list", "--json"], check=True, stdout=subprocess.PIPE
    )
    matches = []
    for device in json.loads(result.stdout).get("detected_ports") or []:
        port = device.get("port") or {}
        usb = port.get("properties") or {}
        identity = (usb.get("vid", "").lower(), usb.get("pid", "").lower())
        if (
            port.get("protocol") == "serial"
            and port.get("address")
            and identity == ("0x303a", "0x1001")
        ):
            matches.append(port["address"])
    return matches


def choose_port():
    # Other Espressif boards share this USB identity. Never write on detection alone.
    while not (ports := usb_ports()):
        print("Hold BOOT while connecting Sputnik with a USB data cable. Release after 2 seconds.")
        if input("Press Enter to look again or type q to quit. ").strip():
            raise SystemExit("Cancelled.")
    if len(ports) > 1:
        raise ValueError(f"Multiple ESP boards found ({', '.join(ports)}). Use --flash PORT.")
    print(f"Found an ESP board on {ports[0]}. Check that it is Sputnik.")
    if input("Replace its firmware? [y/N] ").strip().lower() not in ("y", "yes"):
        raise SystemExit("Cancelled.")
    return ports[0]


def compile_firmware(port):
    sketch = ROOT / "firmware"
    profile = ["--profile", "sputnik"]
    print("Building for Sputnik. The first build downloads the ESP32 tools.", flush=True)
    subprocess.run(["arduino-cli", "compile", *profile, sketch], check=True)
    if port is None:
        return
    if port == "auto":
        port = choose_port()
    subprocess.run(
        ["arduino-cli", "upload", *profile, "--verify", "--port", port, sketch], check=True
    )
    print("Upload complete. To see your frame password, run this command.")
    print("uv run -q gallery.py --show-key")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "paths",
        nargs="*",
        type=Path,
        default=[ROOT / "art"],
        help="files in display order or folders in filename order (default art/)",
    )
    parser.add_argument(
        "--rotate",
        type=int,
        choices=(0, 90, 180, 270),
        default=0,
        help="clockwise rotation in degrees",
    )
    parser.add_argument(
        "--preview", type=Path, metavar="DIR", help="write numbered 240 × 240 PNG previews"
    )
    parser.add_argument(
        "--minutes",
        type=int,
        default=5,
        help="initial interval, 5–1380 minutes (default 5). Saved web settings take priority.",
    )
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--build", action="store_true", help="compile for Sputnik with Arduino CLI")
    action.add_argument(
        "--flash",
        nargs="?",
        const="auto",
        metavar="PORT",
        help="compile, then find Sputnik or upload directly to PORT",
    )
    action.add_argument("--show-key", action="store_true", help="show the current frame password")
    args = parser.parse_args()
    try:
        if args.show_key:
            print(setup_key(ROOT / "firmware/.frame-key", create=False))
            return
        count = build(
            args.paths, ROOT / "firmware/gallery.h", args.rotate, args.preview, args.minutes
        )
        print(f"Packed {count} images and the gallery in firmware/gallery.h", flush=True)
        if args.build or args.flash:
            compile_firmware(args.flash)
    except FileNotFoundError as error:
        if error.filename == "arduino-cli":
            parser.error("Install Arduino CLI and make sure arduino-cli is on PATH.")
        parser.error(str(error))
    except (KeyboardInterrupt, EOFError):
        raise SystemExit("Cancelled.") from None
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.returncode) from None
    except (OSError, ValueError, Image.DecompressionBombError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
