import struct
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
NAMES = ("02-keyboard.bmp", "02-keyboard-numbers.bmp", "02-keyboard-symbols.bmp")


class KeyboardMockupTest(unittest.TestCase):
    def test_generated_images_match_repository(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            executable = output / "keyboard_mockup"
            subprocess.run([
                "c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic",
                "-I", str(ROOT / "src/graphics"),
                str(ROOT / "tools/keyboard_mockup.cpp"),
                str(ROOT / "src/graphics/canvas.cpp"),
                str(ROOT / "src/graphics/font.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable), str(output)], check=True)
            images = []
            for name in NAMES:
                data = (output / name).read_bytes()
                self.assertEqual(data, (ROOT / "docs/mockups" / name).read_bytes(), name)
                self.assertEqual(data[:2], b"BM")
                self.assertEqual(struct.unpack_from("<ii", data, 18), (800, 480))
                self.assertEqual(struct.unpack_from("<H", data, 28)[0], 1)
                images.append(data)
            self.assertEqual(len(set(images)), 3)


if __name__ == "__main__":
    unittest.main()
