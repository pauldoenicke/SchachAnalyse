#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generates the icons for Windows, macOS, iOS and Android from assets/icons/app.svg.

Needs rsvg-convert (librsvg) and magick (ImageMagick). Run after every change to app.svg and
commit the results in packaging/:

    python3 scripts/raster_icons.py
"""
import copy
import pathlib
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

SVG = "http://www.w3.org/2000/svg"
REPO = pathlib.Path(__file__).parent.parent
PACKAGING = REPO / "packaging"

ET.register_namespace("", SVG)
original = ET.parse(REPO / "assets/icons/app.svg").getroot()


def png(svg, pixel):
    return subprocess.run(["rsvg-convert", "-w", str(pixel), "-h", str(pixel)],
                          input=ET.tostring(svg), stdout=subprocess.PIPE, check=True).stdout


def crop(viewbox, background=True, piece=True):
    """Icon without rounded corners and margin, because iOS and Android crop it themselves."""
    svg = copy.deepcopy(original)
    svg.set("viewBox", viewbox)
    # Structure of app.svg: defs, background with clip-path, knight, eye.
    _, backdrop, *knight = list(svg)
    del backdrop.attrib["clip-path"]
    for part in ([] if background else [backdrop]) + ([] if piece else knight):
        svg.remove(part)
    return svg


def ico(target):
    with tempfile.TemporaryDirectory() as folder:
        images = []
        for pixel in (16, 24, 32, 48, 64, 256):
            images.append(pathlib.Path(folder, f"{pixel}.png"))
            images[-1].write_bytes(png(original, pixel))
        subprocess.run(["magick", *images, target], check=True)


def icns(target):
    # Type and edge length, see https://en.wikipedia.org/wiki/Apple_Icon_Image_format
    types = {b"ic11": 32, b"ic12": 64, b"ic07": 128, b"ic13": 256, b"ic08": 256, b"ic14": 512,
             b"ic09": 512, b"ic10": 1024}
    contents = b""
    for kind, pixel in types.items():
        data = png(original, pixel)
        contents += kind + struct.pack(">I", len(data) + 8) + data
    target.write_bytes(b"icns" + struct.pack(">I", len(contents) + 8) + contents)


ico(PACKAGING / "windows/app.ico")
icns(PACKAGING / "macos/app.icns")
(PACKAGING / "ios/Assets.xcassets/AppIcon.appiconset/AppIcon.png").write_bytes(
    png(crop("64 64 896 896"), 1024))
# Of 108 dp only the middle 66 dp are safely visible, depending on the device.
# https://developer.android.com/develop/ui/views/launch/icon_design_adaptive
android = PACKAGING / "android/res/mipmap-xxxhdpi"
(android / "ic_launcher_background.png").write_bytes(png(crop("64 64 896 896", piece=False), 432))
(android / "ic_launcher_foreground.png").write_bytes(
    png(crop("-94 -103 1212 1212", background=False), 432))
