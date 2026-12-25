import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import run


class SimulatorTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        for name, _, _ in run.REGIONS:
            (self.root / name).write_bytes(name.encode())

    def test_flash_image_contains_original_files_at_exact_offsets(self):
        destination = self.root / "flash.bin"
        run.build_flash_image(self.root, destination)
        self.assertEqual(destination.stat().st_size, run.FLASH_SIZE)
        with destination.open("rb") as image:
            for name, start, _ in run.REGIONS:
                data = (self.root / name).read_bytes()
                image.seek(start)
                self.assertEqual(image.read(len(data)), data)
                self.assertEqual(image.read(1), b"\xff")

    def test_empty_missing_and_oversized_images_are_rejected(self):
        destination = self.root / "flash.bin"
        path = self.root / "partitions.bin"
        path.write_bytes(b"")
        with self.assertRaises(ValueError):
            run.build_flash_image(self.root, destination)
        path.write_bytes(b"x" * 0x1001)
        with self.assertRaises(ValueError):
            run.build_flash_image(self.root, destination)
        path.unlink()
        with self.assertRaises(FileNotFoundError):
            run.build_flash_image(self.root, destination)

    def test_simulator_requires_all_boot_messages_and_no_firmware_errors(self):
        fake = self.root / "qemu"
        command = [
            sys.executable, str(Path(run.__file__)), "--images", str(self.root),
            "--qemu", str(fake), "--timeout", "0.5",
        ]

        def execute(lines):
            fake.write_text(
                "#!/usr/bin/env python3\nimport time\n"
                + "".join(f"print({line!r}, flush=True)\n" for line in lines)
                + "time.sleep(10)\n"
            )
            fake.chmod(0o755)
            return subprocess.run(command, capture_output=True, text=True)

        self.assertEqual(execute(run.EXPECTED).returncode, 0)
        self.assertNotEqual(execute(run.EXPECTED[:-1]).returncode, 0)
        self.assertNotEqual(execute((*run.EXPECTED, "assert failed:")).returncode, 0)
        fake.write_text(
            "#!/usr/bin/env python3\n"
            + "".join(f"print({line!r}, flush=True)\n" for line in run.EXPECTED)
        )
        fake.chmod(0o755)
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)

    def test_existing_flash_image_is_booted_without_remerging(self):
        destination = self.root / "flash.bin"
        run.build_flash_image(self.root, destination)
        fake = self.root / "qemu"
        fake.write_text(
            "#!/usr/bin/env python3\nimport time\n"
            + "".join(f"print({line!r}, flush=True)\n" for line in run.EXPECTED)
            + "time.sleep(10)\n"
        )
        fake.chmod(0o755)
        command = [sys.executable, str(Path(run.__file__)), "--flash", str(destination),
                   "--qemu", str(fake), "--timeout", "0.5"]
        (self.root / "bootloader.bin").unlink()
        self.assertEqual(subprocess.run(command, capture_output=True).returncode, 0)
        destination.write_bytes(b"short")
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)

    def test_interpreter_mode_requires_its_own_self_test(self):
        fake = self.root / "qemu"
        fake.write_text(
            "#!/usr/bin/env python3\nimport time\n"
            + "".join(f"print({line!r}, flush=True)\n" for line in run.EXPECTED)
            + "time.sleep(10)\n"
        )
        fake.chmod(0o755)
        command = [sys.executable, str(Path(run.__file__)), "--images", str(self.root),
                   "--qemu", str(fake), "--timeout", "0.5", "--expect-bocfel"]
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
        fake.write_text(
            "#!/usr/bin/env python3\nimport time\n"
            + "".join(f"print({line!r}, flush=True)\n"
                      for line in (*run.EXPECTED, "Bocfel interpreter self-test passed"))
            + "time.sleep(10)\n"
        )
        self.assertEqual(subprocess.run(command, capture_output=True).returncode, 0)


if __name__ == "__main__":
    unittest.main()
