#!/usr/bin/env python3
"""Merge the bootloader, partition table and application into a 32 MB image."""

import argparse
from pathlib import Path

from run import build_flash_image

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("images", type=Path, help="directory with the three build images")
parser.add_argument("output", type=Path, help="output flash image")
args = parser.parse_args()
build_flash_image(args.images, args.output)
