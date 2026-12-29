import io
import json
import re
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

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
        colors = [0x000000, 0xFFFFFF, 0xFFFF00, 0xFF0000, 0x0000FF, 0x00FF00]
        image.frombytes(b"".join(c.to_bytes(3, "big") for c in colors) * 9600)
        image.save(path)
        header = self.root / "gallery.h"
        gallery.build([path], header, preview=self.root / "preview")
        with Image.open(self.root / "preview/frame-01.png") as preview:
            self.assertEqual(preview.tobytes(), image.tobytes())
        source = header.read_text(encoding="utf-8")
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
        with (
            patch.object(gallery, "ROOT", self.root),
            patch("subprocess.run") as run,
            patch("sys.stdout", new_callable=io.StringIO) as log,
        ):
            with patch("sys.argv", args):
                gallery.main()
            run.assert_not_called()
            header = self.root / "firmware/gallery.h"
            self.assertIn("kIntervalMinutes = 10;", header.read_text(encoding="utf-8"))
            with patch("sys.argv", args + ["--build"]):
                gallery.main()
            self.assertEqual(run.call_count, 1)
            self.assertEqual(run.call_args.args[0][1:4], ["compile", "--profile", "sputnik"])
            run.reset_mock()
            with patch("sys.argv", args + ["--flash", "test-port"]):
                gallery.main()
            self.assertEqual([c.args[0][1] for c in run.call_args_list], ["compile", "upload"])
            command = run.call_args.args[0]
            self.assertIn("--verify", command)
            self.assertEqual(command[command.index("--port") + 1], "test-port")
            key = (self.root / "firmware/.frame-key").read_text().strip()
            self.assertNotIn(key, log.getvalue())
            with patch("sys.argv", ["gallery.py", "--show-key"]):
                gallery.main()
            self.assertEqual(log.getvalue().splitlines()[-1], key)

    def test_usb_discovery_ignores_unrelated_serial_ports(self):
        def port(address, vid, pid):
            return {
                "port": {
                    "protocol": "serial",
                    "address": address,
                    "properties": {"vid": vid, "pid": pid},
                }
            }

        for address in ("COM7", "/dev/cu.usbmodem101", "/dev/ttyACM0"):
            ports = [port("unrelated", "0x303A", "0x0002"), port(address, "0x303a", "0x1001")]
            with (
                patch("subprocess.run") as run,
                patch("builtins.input", return_value="y"),
                patch("sys.stdout", new_callable=io.StringIO),
            ):
                run.return_value.stdout = json.dumps({"detected_ports": ports})
                self.assertEqual(gallery.choose_port(), address)

    def test_no_upload_on_ambiguous_port_cancel_or_compile_error(self):
        with (
            patch("subprocess.run") as run,
            patch("gallery.usb_ports") as ports,
            patch("builtins.input", return_value="q"),
            patch("sys.stdout", new_callable=io.StringIO),
        ):
            for devices, error in [
                ([], SystemExit),
                (["COM1"], SystemExit),
                (["COM1", "COM2"], ValueError),
            ]:
                ports.return_value = devices
                with self.assertRaises(error):
                    gallery.compile_firmware("auto")
            run.side_effect = subprocess.CalledProcessError(1, "compile")
            with self.assertRaises(subprocess.CalledProcessError):
                gallery.compile_firmware("COM1")
            self.assertTrue(all(c.args[0][1] == "compile" for c in run.call_args_list))

    def test_source_order_and_limits(self):
        with self.assertRaises(ValueError):
            gallery.sources([self.root])
        for name in ["b.JPG", "a.png", "notes.txt", ".hidden.png"]:
            (self.root / name).touch()
        first = self.root / "b.JPG"
        self.assertEqual(gallery.sources([first, self.root]), [first, self.root / "a.png", first])
        with self.assertRaises(ValueError):
            gallery.sources([first] * (gallery.MAX_IMAGES + 1))

    def test_bundled_catalog(self):
        folder = gallery.ROOT / "art"
        images = gallery.sources([folder])
        captions = json.loads((folder / "catalog.json").read_text())
        self.assertEqual({i.name for i in images}, set(captions))
        works = json.loads(gallery.catalog(images))
        for image, entry in zip(images, works):
            self.assertEqual(entry, captions[image.name])
            self.assertTrue(entry["artist"] and entry["url"].startswith("https://"))
            with Image.open(image) as src:
                self.assertEqual(src.size, (240, 240))
                self.assertEqual(
                    gallery.convert(image).convert("RGB").tobytes(), src.convert("RGB").tobytes()
                )

    def test_custom_catalog_in_playback_order(self):
        path = self.root / "catalog.json"
        info = {"title": "</script><em>Å & B", "artist": "Anna", "url": "https://example.org"}
        path.write_text(json.dumps({"b.png": info}))
        result = gallery.catalog([self.root / "b.png", self.root / "a.png"])
        self.assertNotIn("<", result)
        self.assertEqual(json.loads(result), [info, {"title": "a", "artist": "", "url": ""}])
        path.write_text(json.dumps({"b.png": {"url": "javascript:alert(1)"}}))
        with self.assertRaises(ValueError):
            gallery.catalog([self.root / "b.png"])

    def test_default_interval_and_private_key(self):
        path = self.root / "art.png"
        Image.new("RGB", (240, 240), "yellow").save(path)
        header = self.root / "gallery.h"
        with self.assertRaises(ValueError):
            gallery.setup_key(self.root / ".frame-key", create=False)
        gallery.build([path], header)
        key = (self.root / ".frame-key").read_text().strip()
        self.assertRegex(key, r"^[0-9a-f]{12}$")
        source = header.read_text(encoding="utf-8")
        self.assertIn("kIntervalMinutes = 5;", source)
        for filename in gallery.ASSETS.values():
            self.assertIn((gallery.WEB / filename).read_text(encoding="utf-8"), source)
        gallery.build([path], header, minutes=60)
        self.assertIn(f'kSetupKey[] = "{key}";', header.read_text(encoding="utf-8"))
