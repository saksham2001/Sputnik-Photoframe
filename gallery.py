"""Build an offline Sputnik slideshow for the 240 × 240 Waveshare E6 module."""

import argparse
import subprocess
from pathlib import Path

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent
BOARD = ("esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,FlashSize=16M,"
         "PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,EraseFlash=none")
SIZE = 240
MAX_IMAGES = 80  # Leave room for the sketch in the 3 MiB app partition.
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
                p for p in sorted(path.iterdir())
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
    return square.rotate(-rotation).quantize(
        palette=PALETTE, dither=Image.Dither.FLOYDSTEINBERG
    )


def pack(image):
    pixels = iter(image.tobytes())
    return bytes((CODES[left] << 4) | CODES[right] for left, right in zip(pixels, pixels))


def build(paths, header, rotation=0, preview=None, minutes=360):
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
    with header.open("w", encoding="ascii") as out:
        out.write("#pragma once\n")
        out.write(f"constexpr int kIntervalMinutes = {minutes};\n")
        out.write(f"static const uint8_t gallery[][{SIZE * SIZE // 2}] PROGMEM = {{\n")
        for data in frames:
            out.write("  {\n")
            for i in range(0, len(data), 24):
                out.write("    " + "".join(f"0x{b:02x}," for b in data[i:i + 24]) + "\n")
            out.write("  },\n")
        out.write("};\n")
    return len(frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="*", type=Path, default=[ROOT / "art"],
                        help="files in display order or folders in filename order (default art/)")
    parser.add_argument("--rotate", type=int, choices=(0, 90, 180, 270), default=0,
                        help="clockwise rotation in degrees")
    parser.add_argument("--preview", type=Path, metavar="DIR",
                        help="write numbered 240 × 240 PNG previews")
    parser.add_argument("--minutes", type=int, default=360,
                        help="minutes between frames, 5–1380 (default 360)")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--build", action="store_true", help="compile for Sputnik with Arduino CLI")
    action.add_argument("--flash", metavar="PORT", help="compile and upload to this USB port")
    args = parser.parse_args()
    try:
        count = build(args.paths, ROOT / "firmware/gallery.h", args.rotate, args.preview, args.minutes)
    except (OSError, ValueError, Image.DecompressionBombError) as error:
        parser.error(str(error))
    print(f"Packed {count} images into firmware/gallery.h", flush=True)
    if args.build or args.flash:
        command = ["arduino-cli", "compile", "--fqbn", BOARD]
        if args.flash:
            command.extend(["--upload", "--verify", "--port", args.flash])
        try:
            subprocess.run([*command, ROOT / "firmware"], check=True)
        except OSError as error:
            parser.error(str(error))
        except subprocess.CalledProcessError as error:
            raise SystemExit(error.returncode) from None


if __name__ == "__main__":
    main()
