#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generates the icons for Windows, macOS, iOS and Android from assets/icons/app.svg.

Needs rsvg-convert (librsvg) and magick (ImageMagick). Run after every change to app.svg and
commit the results in packaging/:

    python3 scripts/rasterformate.py
"""
import copy
import pathlib
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

SVG = "http://www.w3.org/2000/svg"
REPO = pathlib.Path(__file__).parent.parent
PAKETE = REPO / "packaging"

ET.register_namespace("", SVG)
original = ET.parse(REPO / "assets/icons/app.svg").getroot()


def png(svg, pixel):
    return subprocess.run(["rsvg-convert", "-w", str(pixel), "-h", str(pixel)],
                          input=ET.tostring(svg), stdout=subprocess.PIPE, check=True).stdout


def ausschnitt(viewbox, grund=True, figur=True):
    """Icon without rounded corners and margin, because iOS and Android crop it themselves."""
    svg = copy.deepcopy(original)
    svg.set("viewBox", viewbox)
    # Structure of app.svg: defs, background with clip-path, knight, eye.
    _, hintergrund, *springer = list(svg)
    del hintergrund.attrib["clip-path"]
    for teil in ([] if grund else [hintergrund]) + ([] if figur else springer):
        svg.remove(teil)
    return svg


def ico(ziel):
    with tempfile.TemporaryDirectory() as ordner:
        bilder = []
        for pixel in (16, 24, 32, 48, 64, 256):
            bilder.append(pathlib.Path(ordner, f"{pixel}.png"))
            bilder[-1].write_bytes(png(original, pixel))
        subprocess.run(["magick", *bilder, ziel], check=True)


def icns(ziel):
    # Type and edge length, see https://en.wikipedia.org/wiki/Apple_Icon_Image_format
    arten = {b"ic11": 32, b"ic12": 64, b"ic07": 128, b"ic13": 256, b"ic08": 256, b"ic14": 512,
             b"ic09": 512, b"ic10": 1024}
    inhalt = b""
    for art, pixel in arten.items():
        daten = png(original, pixel)
        inhalt += art + struct.pack(">I", len(daten) + 8) + daten
    ziel.write_bytes(b"icns" + struct.pack(">I", len(inhalt) + 8) + inhalt)


ico(PAKETE / "windows/app.ico")
icns(PAKETE / "macos/app.icns")
(PAKETE / "ios/Assets.xcassets/AppIcon.appiconset/AppIcon.png").write_bytes(
    png(ausschnitt("64 64 896 896"), 1024))
# Of 108 dp only the middle 66 dp are safely visible, depending on the device.
# https://developer.android.com/develop/ui/views/launch/icon_design_adaptive
android = PAKETE / "android/res/mipmap-xxxhdpi"
(android / "ic_launcher_background.png").write_bytes(png(ausschnitt("64 64 896 896", figur=False), 432))
(android / "ic_launcher_foreground.png").write_bytes(
    png(ausschnitt("-94 -103 1212 1212", grund=False), 432))
