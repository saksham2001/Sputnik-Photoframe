import re
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path

from PIL import Image

import gallery


class GalleryTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_art_round_trip_and_controller_codes(self):
        path = self.root / "art.png"
        image = Image.new("RGB", (240, 240))
        colors = [0x000000, 0xffffff, 0xffff00, 0xff0000, 0x0000ff, 0x00ff00]
        image.frombytes(b"".join(c.to_bytes(3, "big") for c in colors) * 9600)
        image.save(path)
        header = self.root / "gallery.h"
        gallery.build([path], header, preview=self.root / "preview")
        with Image.open(self.root / "preview/frame-01.png") as preview:
            self.assertEqual(preview.tobytes(), image.tobytes())
        source = header.read_text()
        self.assertIn("static const uint8_t gallery[][28800] PROGMEM", source)
        data = bytes.fromhex("".join(re.findall(r"0x([0-9a-f]{2}),", source)))
        self.assertEqual(data, bytes.fromhex("01 23 56") * 9600)

    def test_crop_exif_rotation_and_transparency(self):
        path = self.root / "wide.png"
        image = Image.new("RGBA", (480, 240), "black")
        image.paste("red", (120, 0, 240, 240))
        image.paste((0, 0, 255, 0), (240, 0, 360, 240))
        exif = image.getexif()
        exif[274] = 6  # Rotate clockwise to display upright.
        image.save(path, exif=exif)
        upright = gallery.pack(gallery.convert(path))
        self.assertEqual(upright, b"\x33" * 14400 + b"\x11" * 14400)
        rotated = gallery.pack(gallery.convert(path, 90))
        self.assertEqual(rotated, (b"\x11" * 60 + b"\x33" * 60) * 240)

    def test_dither_uses_only_valid_nibbles(self):
        path = self.root / "ramp.jpg"
        Image.linear_gradient("L").save(path)
        data = gallery.pack(gallery.convert(path))
        codes = {b >> 4 for b in data} | {b & 15 for b in data}
        self.assertTrue({0, 1} <= codes <= {0, 1, 2, 3, 5, 6})
        # Each source row has one shade. Dithering mixes adjacent pixels.
        self.assertTrue(any(b >> 4 != b & 15 for b in data))

    def test_gallery_interval_and_upload_opt_in(self):
        photo = self.root / "one.png"
        Image.new("RGB", (240, 240), "blue").save(photo)
        for minutes in (4, 1381):
            with self.assertRaises(ValueError):
                gallery.build([photo], self.root / "gallery.h", minutes=minutes)
        args = ["gallery.py", str(photo), "--minutes", "10"]
        with patch.object(gallery, "ROOT", self.root), patch("subprocess.run") as run:
            with patch("sys.argv", args):
                gallery.main()
            run.assert_not_called()
            header = self.root / "firmware/gallery.h"
            self.assertIn("kIntervalMinutes = 10;", header.read_text())
            with patch("sys.argv", args + ["--flash", "test-port"]):
                gallery.main()
            command = run.call_args.args[0]
            self.assertIn("--upload", command)
            self.assertEqual(command[command.index("--port") + 1], "test-port")

    def test_source_order_and_limits(self):
        with self.assertRaises(ValueError):
            gallery.sources([self.root])
        for name in ["b.JPG", "a.png", "notes.txt", ".hidden.png"]:
            (self.root / name).touch()
        first = self.root / "b.JPG"
        self.assertEqual(gallery.sources([first, self.root]),
                         [first, self.root / "a.png", first])
        with self.assertRaises(ValueError):
            gallery.sources([first] * 81)
