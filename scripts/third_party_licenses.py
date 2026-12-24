#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Collects the license texts of the third-party parts included in our packages.

Sources are the qt_attribution.json files in the Qt source code, which are also the basis of
https://doc.qt.io/qt-6/licenses-used-in-qt.html, and the list EXTRA. Run again after every
change of the Qt version or of the modules in use:

    python3 scripts/third_party_licenses.py 6.12.1
"""
import json
import pathlib
import posixpath
import re
import sys
import urllib.request

# Qt Quick with Controls and Dialogs only needs these two source packages. Qt Svg, which is also
# included, lists no parts of its own.
REPOS = ("qtbase", "qtdeclarative")
INCLUDED = ("src/", "util/gradientgen/")
# Not in the packages: test tools, SQLite driver and Gradle scripts.
EXCLUDED = ("src/testlib/", "src/testinternal/", "src/3rdparty/sqlite/", "src/3rdparty/gradle/")
ROOT = pathlib.Path(__file__).parent.parent
VERSIONS = dict(re.findall(r"set\((STOCKFISH\w*VERSION) (\S+)\)",
                           (ROOT / "cmake/StockfishVersion.cmake").read_text(encoding="utf-8")))
STOCKFISH = f"official-stockfish/Stockfish/sf_{VERSIONS['STOCKFISH_VERSION']}/"
GITHUB = "https://raw.githubusercontent.com/"
EMSCRIPTEN = GITHUB + "emscripten-core/emscripten/5.0.5/"  # same as in build.yml
XCB = "https://gitlab.freedesktop.org/xorg/lib/{}/-/raw/{}/COPYING"
ANDROIDX = """androidx.core 1.17.0 with dependencies (only Android)
License: Apache License 2.0
This includes further parts of androidx, the Kotlin standard library, kotlinx.coroutines,
org.jetbrains:annotations, JSpecify and Guava ListenableFuture.
Copyright (C) The Android Open Source Project
Copyright (C) JetBrains s.r.o. and Kotlin Programming Language contributors
Copyright (C) The JSpecify Authors
Copyright (C) The Guava Authors"""

# Parts that are not listed in the qt_attribution.json files. The URLs point to fixed versions.
EXTRA = [
    # Same commit as in core/CMakeLists.txt.
    ("chess-library 0.9.13\nLicense: MIT\nSource code: https://github.com/Disservin/chess-library",
     GITHUB + "Disservin/chess-library/19b1ba5988df79135383892bd9c5131a7d2ce7b8/LICENSE"),
    # Same commit as in core/CMakeLists.txt.
    ("Names of chess openings from lichess-org/chess-openings, 2026-11-20\nLicense: CC0 1.0 Universal",
     GITHUB + "lichess-org/chess-openings/48a8c0e733facfdc9a3723fe882e51ec28014074/COPYING.txt"),
    # Same version as in engine/update/CMakeLists.txt.
    ("miniz 3.1.2 (only Linux, Windows and macOS)\nLicense: MIT\nSource code: https://github.com/richgel999/miniz",
     GITHUB + "richgel999/miniz/3.1.2/LICENSE"),
    # Same versions as in cmake/WebRtc.cmake.
    ("libdatachannel 0.25.0 (not in the browser)\nLicense: Mozilla Public License 2.0\n"
     "Copyright (C) 2019-2026 Paul-Louis Ageneau and contributors\n"
     "Source code: https://github.com/paullouisageneau/libdatachannel/tree/v0.25.0",
     GITHUB + "paullouisageneau/libdatachannel/v0.25.0/LICENSE"),
    ("libjuice 1.7.6, in libdatachannel (not in the browser)\nLicense: Mozilla Public License 2.0\n"
     "Copyright (C) 2020-2026 Paul-Louis Ageneau and contributors\n"
     "This includes picohash by Kazuho Oku, public domain.\n"
     "Source code: https://github.com/paullouisageneau/libjuice/tree/v1.7.6",
     GITHUB + "paullouisageneau/libjuice/v1.7.6/LICENSE"),
    ("usrsctp, commit 6a768c46 of 2026-11-22, in libdatachannel (not in the browser)\n"
     "License: BSD 3-clause \"New\" or \"Revised\" License\nSource code: https://github.com/sctplab/usrsctp",
     GITHUB + "sctplab/usrsctp/6a768c4618ca2442cfda21064075f84ff94c1863/LICENSE.md"),
    ("plog, commit 94899e0b, in libdatachannel (not in the browser)\nLicense: MIT\n"
     "Source code: https://github.com/SergiusTheBest/plog",
     GITHUB + "SergiusTheBest/plog/94899e0b926ac1b0f4750bfbd495167b4a6ae9ef/LICENSE"),
    ("Mbed TLS 4.1.2 with TF-PSA-Crypto (not in the browser)\n"
     "License: Apache License 2.0 or GNU General Public License 2 or later\n"
     "Copyright (C) The Mbed TLS Contributors, INRIA and Microsoft Corporation, Arm Limited\n"
     "Source code: https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-4.1.2",
     "https://www.apache.org/licenses/LICENSE-2.0.txt"),
    (f"Stockfish {VERSIONS['STOCKFISH_VERSION']}\nLicense: GNU General Public License 3 or later\n"
     "Copyright (C) 2004-2026 The Stockfish developers\n"
     f"Source code: https://github.com/official-stockfish/Stockfish/tree/sf_{VERSIONS['STOCKFISH_VERSION']}",
     GITHUB + STOCKFISH + "Copying.txt"),
    (f"Stockfish.js {VERSIONS['STOCKFISH_WEB_VERSION']} (only browser)\nLicense: GNU General Public License 3\n"
     f"Source code: https://github.com/nmrugg/stockfish.js/tree/v{VERSIONS['STOCKFISH_WEB_VERSION']}",
     GITHUB + STOCKFISH + "Copying.txt"),
    ("incbin, in Stockfish\nLicense: Unlicense", GITHUB + STOCKFISH + "src/incbin/UNLICENCE"),
    # Android: same version as in cmake/AndroidOpenSsl.cmake. The AppImage contains the one of Ubuntu 24.04.
    ("OpenSSL 3.5.10 (only Android) and 3.0.13 (only Linux)\nLicense: Apache License 2.0\n"
     "Copyright (C) The OpenSSL Project Authors\n"
     "Source code: https://github.com/openssl/openssl/releases/tag/openssl-3.5.10\n"
     "Source code: https://launchpad.net/ubuntu/noble/+source/openssl",
     GITHUB + "openssl/openssl/openssl-3.5.10/LICENSE.txt"),
    # Statically linked into the official programs, "strings" shows the compiler versions.
    ("GCC 15.2.0, libgcc and libstdc++, in Stockfish (only Linux and Windows)\n"
     "License: GNU General Public License 3 or later (see LICENSE) with GCC Runtime Library Exception 3.1\n"
     "Source code: https://ftp.gnu.org/gnu/gcc/gcc-15.2.0/",
     GITHUB + "gcc-mirror/gcc/releases/gcc-15.2.0/COPYING.RUNTIME"),
    # Qt's build.gradle pulls in androidx.core.
    (ANDROIDX, "https://www.apache.org/licenses/LICENSE-2.0.txt"),
    ("Boost, in the Kotlin standard library (only Android)\nLicense: Boost Software License 1.0",
     GITHUB + "JetBrains/kotlin/v1.9.21/license/third_party/boost_LICENSE.txt"),
    # C and C++ runtime: on Android, Qt adds libc++_shared.so from the NDK.
    *((f"LLVM {name} (only Android and browser)\nLicense: Apache License 2.0 with LLVM Exceptions",
       f"{EMSCRIPTEN}system/lib/{name}/LICENSE.TXT")
      for name in ("libcxx", "libcxxabi", "libunwind", "compiler-rt")),
    ("LLVM libc (only browser)\nLicense: Apache License 2.0 with LLVM Exceptions",
     EMSCRIPTEN + "system/lib/llvm-libc/LICENSE.TXT"),
    ("Emscripten 5.0.5 (only browser)\nLicense: MIT or University of Illinois/NCSA", EMSCRIPTEN + "LICENSE"),
    ("musl (only browser)\nLicense: MIT", EMSCRIPTEN + "system/lib/libc/musl/COPYRIGHT"),
    # Runtime of MinGW 15.1.0. The versions are in the name of the package that Qt ships:
    # x86_64-15.1.0-release-posix-seh-msvcrt-rt_v12-rev0-runtime.7z
    ("GCC 15.1.0, libgcc and libstdc++ (only Windows)\n"
     "License: GNU General Public License 3 or later (see LICENSE) with GCC Runtime Library Exception 3.1\n"
     "Source code: https://ftp.gnu.org/gnu/gcc/gcc-15.1.0/",
     GITHUB + "gcc-mirror/gcc/releases/gcc-15.1.0/COPYING.RUNTIME"),
    ("winpthreads from MinGW-w64 12.0.0 (only Windows)\nLicense: MIT and BSD-3-Clause",
     GITHUB + "mingw-w64/mingw-w64/v12.0.0/mingw-w64-libraries/winpthreads/COPYING"),
    ("MinGW-w64 12.0.0, startup code and C runtime (only Windows)\nLicense: public domain, MIT, BSD and other free licenses",
     GITHUB + "mingw-w64/mingw-w64/v12.0.0/COPYING.MinGW-w64-runtime/COPYING.MinGW-w64-runtime.txt"),
    # The ICU version is in the Qt source package under coin/provisioning, Ubuntu 24.04 lists the others.
    ("ICU 73.2 (only Linux)\nLicense: Unicode License", GITHUB + "unicode-org/icu/release-73-2/icu4c/LICENSE"),
    *((f"{name} (only Linux)\nLicense: MIT", XCB.format(name, tag)) for name, tag in (
        ("libxcb-cursor", "xcb-util-cursor-0.1.4"), ("libxcb-image", "0.4.0"),
        # 0.4.0 has the license text only in its source files.
        ("libxcb-keysyms", "xcb-util-keysyms-0.4.1"),
        ("libxcb-render-util", "0.3.9"), ("libxcb-util", "0.4.0"), ("libxcb-wm", "0.4.1"))),
    ("libxkbcommon-x11 1.6.0 (only Linux)\nLicense: MIT", GITHUB + "xkbcommon/libxkbcommon/xkbcommon-1.6.0/LICENSE"),
    # The launcher in the AppImage links these parts statically, see its Makefile.
    ("AppImage type2-runtime 20251108 (only Linux)\nLicense: MIT\n"
     "Source code: https://github.com/AppImage/type2-runtime/tree/20251108",
     GITHUB + "AppImage/type2-runtime/20251108/LICENSE"),
    ("libfuse 3.15.0, modified, in the AppImage launcher (only Linux)\n"
     "License: GNU Lesser General Public License 2.1\n"
     "Source code: https://github.com/libfuse/libfuse/releases/tag/fuse-3.15.0\n"
     "Changes and build instructions: https://github.com/AppImage/type2-runtime/tree/20251108",
     GITHUB + "libfuse/libfuse/fuse-3.15.0/LGPL2.txt"),
    *((f"{name}, in the AppImage launcher (only Linux)\nLicense: {license_id}", GITHUB + path) for name, license_id, path in (
        ("squashfuse 0.5.2", "BSD-2-Clause", "vasi/squashfuse/0.5.2/LICENSE"),
        ("Zstandard", "BSD-3-Clause", "facebook/zstd/v1.5.6/LICENSE"),
        ("zlib", "zlib", "madler/zlib/v1.3.1/LICENSE"),
        ("mimalloc", "MIT", "microsoft/mimalloc/v2.1.7/LICENSE"),
        ("musl", "MIT", "kraj/musl/v1.2.5/COPYRIGHT"))),
]

# Separate file, because these long texts only concern the Android package.
ANDROID = [
    (f"Android Bionic {name}, in Stockfish\nLicense: BSD and other free licenses",
     f"{GITHUB}aosp-mirror/platform_bionic/ndk-r27c/{name}/NOTICE") for name in ("libc", "libm")
]


def fetch(url):
    with urllib.request.urlopen(url) as response:
        return response.read().decode("utf-8", "replace")


def as_list(value):
    return value if isinstance(value, list) else [value] if value else []


def parts(repo, version):
    raw = f"https://raw.githubusercontent.com/qt/{repo}/v{version}/"
    tree = json.loads(fetch(f"https://api.github.com/repos/qt/{repo}/git/trees/v{version}?recursive=1"))
    assert not tree["truncated"]
    paths = {entry["path"] for entry in tree["tree"]}
    for path in sorted(paths):
        if not path.endswith("/qt_attribution.json") or not path.startswith(INCLUDED) \
                or path.startswith(EXCLUDED):
            continue
        folder = posixpath.dirname(path)
        for part in as_list(json.loads(fetch(raw + path), strict=False)):
            # Some entries are relative to "Path", others to the folder of the qt_attribution.json.
            bases = (posixpath.join(folder, part.get("Path", "")), folder)
            files = [next(candidate for base in bases
                          if (candidate := posixpath.normpath(posixpath.join(base, file))) in paths)
                     for file in as_list(part.get("LicenseFile")) + part.get("LicenseFiles", [])]
            if not files:
                ids = part["LicenseId"].replace("(", "").replace(")", "").split()
                files = [f"LICENSES/{k}.txt" for k in ids if k not in ("AND", "OR", "WITH")]
            text = "\n\n".join(fetch(raw + file).strip() for file in files)
            header = [f"{part['Name']} {part.get('Version', '')}".strip(), f"License: {part['License']}"]
            yield "\n".join(header + as_list(part.get("Copyright"))), text


def collect(parts_with_url, texts):
    project_license = (ROOT / "LICENSE").read_text(encoding="utf-8").strip()
    for header, url in parts_with_url:
        text = fetch(url).strip()
        if text == project_license:
            text = "See LICENSE, it contains the same text."
        texts.setdefault(text, []).append(header)


def write(name, title, texts):
    separator = "=" * 80
    blocks = [f"{title}, generated with scripts/third_party_licenses.py"]
    blocks += ["\n\n".join(headers) + "\n\n" + "-" * 80 + "\n" + text for text, headers in texts.items()]
    output = f"\n\n{separator}\n".join(blocks) + "\n"
    (ROOT / "licenses" / name).write_text(
        "\n".join(line.rstrip() for line in output.splitlines()) + "\n", encoding="utf-8")
    print(f"{name}: {sum(map(len, texts.values()))} parts, {len(texts)} license texts")


def main():
    version = sys.argv[1]
    texts = {}
    for repo in REPOS:
        for header, text in parts(repo, version):
            texts.setdefault(text, []).append(header)
    collect(EXTRA, texts)
    write("third-party.txt", f"Third-party software in the packages with Qt {version}", texts)

    texts = {}
    collect(ANDROID, texts)
    write("third-party-android.txt", "Further third-party software in the Android package", texts)


main()
