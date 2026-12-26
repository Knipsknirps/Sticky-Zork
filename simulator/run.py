#!/usr/bin/env python3
"""Boot the original Sticky firmware images in an ESP32-S3 QEMU machine."""

import argparse
import math
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

FLASH_SIZE = 32 * 1024 * 1024
REGIONS = (
    ("bootloader.bin", 0x0, 0x8000),
    ("partitions.bin", 0x8000, 0x9000),
    ("firmware.bin", 0x10000, 0x810000),
)
EXPECTED = (
    "Loaded app from partition at offset 0x10000",
    "Hardware diagnostic starting",
    "QEMU detected: physical display, touch and SD are not simulated",
    "Simulator smoke test ready",
)
FAILURES = (
    "assert failed:",
    "Guru Meditation Error",
    "abort() was called",
    "SHA-256 comparison failed",
    "Probe failed.",
)
GAME_HEAP_EXPECTED = (
    "sticky_heap early after heap init: internal=OK",
    "sticky_heap early after PSRAM heap registration: internal=OK",
    "sticky_heap early before constructors: internal=OK",
    "sticky_heap early before base patches: internal=OK",
    "sticky_heap early after base patches: internal=OK",
    "sticky_heap early after v6 patches: internal=OK",
    "sticky_heap early after constructors: internal=OK",
    "sticky_heap early after secondary init: internal=OK",
    "sticky_heap early app_main entry: internal=OK",
    "sticky_heap early after QEMU DMA pool: internal=OK",
)


def build_flash_image(image_dir: Path, destination: Path) -> None:
    image = bytearray(b"\xff") * FLASH_SIZE
    for filename, start, end in REGIONS:
        path = image_dir / filename
        size = path.stat().st_size
        if not size or size > end - start:
            raise ValueError(f"{filename} is empty or exceeds its flash region")
        contents = path.read_bytes()
        if len(contents) != size:
            raise ValueError(f"{filename} changed while reading")
        image[start : start + len(contents)] = contents
    destination.write_bytes(image)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--images", type=Path, default=Path("/firmware"))
    parser.add_argument("--flash", type=Path, help="boot an existing 32 MB merged image")
    parser.add_argument("--qemu", default="qemu-system-xtensa")
    parser.add_argument("--timeout", type=float, default=15)
    parser.add_argument("--game-heap", action="store_true", help="check the game-only early heap probes")
    args = parser.parse_args()
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be positive")

    try:
        with tempfile.TemporaryDirectory(prefix="sticky-zork-") as directory:
            flash = Path(directory) / "flash.bin"
            if args.flash:
                if args.flash.stat().st_size != FLASH_SIZE:
                    raise ValueError("merged flash image must be exactly 32 MB")
                shutil.copyfile(args.flash, flash)
            else:
                build_flash_image(args.images, flash)
            command = [
                args.qemu,
                "-nographic",
                "-machine",
                "esp32s3",
                "-m",
                "8M",
                "-no-reboot",
                "-drive",
                f"file={flash},if=mtd,format=raw",
            ]
            process = subprocess.Popen(
                command,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            try:
                output, _ = process.communicate(timeout=args.timeout)
                timed_out = False
            except subprocess.TimeoutExpired:
                process.terminate()
                try:
                    output, _ = process.communicate(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    output, _ = process.communicate()
                timed_out = True
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"Simulator error: {error}", file=sys.stderr)
        return 1

    log = output.decode("utf-8", errors="replace")
    print(log, end="" if log.endswith("\n") else "\n")
    expected = (*EXPECTED, *GAME_HEAP_EXPECTED) if args.game_heap else EXPECTED
    missing = [line for line in expected if line not in log]
    failures = [line for line in FAILURES if line in log]
    if args.game_heap and "internal=FAIL" in log:
        failures.append("internal=FAIL")
    if missing or failures or not timed_out:
        if missing:
            print(f"Missing expected output: {', '.join(missing)}", file=sys.stderr)
        if failures:
            print(f"Firmware errors: {', '.join(failures)}", file=sys.stderr)
        if not timed_out:
            print(f"QEMU exited unexpectedly with status {process.returncode}", file=sys.stderr)
        return 1

    print("ESP32-S3 firmware smoke test passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
