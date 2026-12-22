#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Collects the license texts of the third-party parts included in our packages.

Sources are the qt_attribution.json files in the Qt source code, which are also the basis of
https://doc.qt.io/qt-6/licenses-used-in-qt.html, and the list WEITERE. Run again after every
change of the Qt version or of the modules in use:

    python3 scripts/drittanbieter.py 6.12.1
"""
import json
import pathlib
import posixpath
import sys
import urllib.request

# Qt Quick only needs these two source packages. The included qtsvg lists no parts of its own.
REPOS = ("qtbase", "qtdeclarative")
DABEI = ("src/", "util/gradientgen/")
# Not in the packages: test tools, SQLite driver, Gradle scripts and Qt Quick Controls.
NICHT_DABEI = ("src/testlib/", "src/testinternal/", "src/3rdparty/sqlite/", "src/3rdparty/gradle/",
               "src/quickcontrols/")
GITHUB = "https://raw.githubusercontent.com/"
EMSCRIPTEN = GITHUB + "emscripten-core/emscripten/5.0.5/"  # same as in build.yml
XCB = "https://gitlab.freedesktop.org/xorg/lib/{}/-/raw/{}/COPYING"
ANDROIDX = """androidx.core 1.17.0 samt Abhängigkeiten (nur Android)
Lizenz: Apache License 2.0
Dazu gehören weitere Teile von androidx, die Kotlin-Standardbibliothek, kotlinx.coroutines,
org.jetbrains:annotations, JSpecify und Guava ListenableFuture.
Copyright (C) The Android Open Source Project
Copyright (C) JetBrains s.r.o. and Kotlin Programming Language contributors
Copyright (C) The JSpecify Authors
Copyright (C) The Guava Authors"""

# Parts that are not listed in the qt_attribution.json files. The URLs point to fixed versions.
WEITERE = [
    # Qt's build.gradle pulls in androidx.core.
    (ANDROIDX, "https://www.apache.org/licenses/LICENSE-2.0.txt"),
    ("Boost, in der Kotlin-Standardbibliothek (nur Android)\nLizenz: Boost Software License 1.0",
     GITHUB + "JetBrains/kotlin/v1.9.21/license/third_party/boost_LICENSE.txt"),
    # C and C++ runtime: on Android, Qt adds libc++_shared.so from the NDK.
    *((f"LLVM {name} (nur Android und Browser)\nLizenz: Apache License 2.0 with LLVM Exceptions",
       f"{EMSCRIPTEN}system/lib/{name}/LICENSE.TXT")
      for name in ("libcxx", "libcxxabi", "libunwind", "compiler-rt")),
    ("LLVM libc (nur Browser)\nLizenz: Apache License 2.0 with LLVM Exceptions",
     EMSCRIPTEN + "system/lib/llvm-libc/LICENSE.TXT"),
    ("Emscripten 5.0.5 (nur Browser)\nLizenz: MIT oder University of Illinois/NCSA", EMSCRIPTEN + "LICENSE"),
    ("musl (nur Browser)\nLizenz: MIT", EMSCRIPTEN + "system/lib/libc/musl/COPYRIGHT"),
    # Runtime of MinGW 15.1.0. The versions are in the name of the package that Qt ships:
    # x86_64-15.1.0-release-posix-seh-msvcrt-rt_v12-rev0-runtime.7z
    ("GCC 15.1.0, libgcc und libstdc++ (nur Windows)\n"
     "Lizenz: GNU General Public License 3 oder später (siehe LICENSE) mit GCC Runtime Library Exception 3.1\n"
     "Quellcode: https://ftp.gnu.org/gnu/gcc/gcc-15.1.0/",
     GITHUB + "gcc-mirror/gcc/releases/gcc-15.1.0/COPYING.RUNTIME"),
    ("winpthreads aus MinGW-w64 12.0.0 (nur Windows)\nLizenz: MIT und BSD-3-Clause",
     GITHUB + "mingw-w64/mingw-w64/v12.0.0/mingw-w64-libraries/winpthreads/COPYING"),
    ("MinGW-w64 12.0.0, Startcode und C-Laufzeit (nur Windows)\nLizenz: gemeinfrei, MIT, BSD und andere freie Lizenzen",
     GITHUB + "mingw-w64/mingw-w64/v12.0.0/COPYING.MinGW-w64-runtime/COPYING.MinGW-w64-runtime.txt"),
    # The ICU version is in the Qt source package under coin/provisioning, Ubuntu 24.04 lists the others.
    ("ICU 73.2 (nur Linux)\nLizenz: Unicode License", GITHUB + "unicode-org/icu/release-73-2/icu4c/LICENSE"),
    *((f"{name} (nur Linux)\nLizenz: MIT", XCB.format(name, stand)) for name, stand in (
        ("libxcb-cursor", "xcb-util-cursor-0.1.4"), ("libxcb-image", "0.4.0"),
        # 0.4.0 has the license text only in its source files.
        ("libxcb-keysyms", "xcb-util-keysyms-0.4.1"),
        ("libxcb-render-util", "0.3.9"), ("libxcb-util", "0.4.0"), ("libxcb-wm", "0.4.1"))),
    ("libxkbcommon-x11 1.6.0 (nur Linux)\nLizenz: MIT", GITHUB + "xkbcommon/libxkbcommon/xkbcommon-1.6.0/LICENSE"),
    # The launcher in the AppImage links these parts statically, see its Makefile.
    ("AppImage type2-runtime 20251108 (nur Linux)\nLizenz: MIT\n"
     "Quellcode: https://github.com/AppImage/type2-runtime/tree/20251108",
     GITHUB + "AppImage/type2-runtime/20251108/LICENSE"),
    ("libfuse 3.15.0, verändert, im AppImage-Startprogramm (nur Linux)\n"
     "Lizenz: GNU Lesser General Public License 2.1\n"
     "Quellcode: https://github.com/libfuse/libfuse/releases/tag/fuse-3.15.0\n"
     "Änderung und Bauanleitung: https://github.com/AppImage/type2-runtime/tree/20251108",
     GITHUB + "libfuse/libfuse/fuse-3.15.0/LGPL2.txt"),
    *((f"{name}, im AppImage-Startprogramm (nur Linux)\nLizenz: {lizenz}", GITHUB + pfad) for name, lizenz, pfad in (
        ("squashfuse 0.5.2", "BSD-2-Clause", "vasi/squashfuse/0.5.2/LICENSE"),
        ("Zstandard", "BSD-3-Clause", "facebook/zstd/v1.5.6/LICENSE"),
        ("zlib", "zlib", "madler/zlib/v1.3.1/LICENSE"),
        ("mimalloc", "MIT", "microsoft/mimalloc/v2.1.7/LICENSE"),
        ("musl", "MIT", "kraj/musl/v1.2.5/COPYRIGHT"))),
]


def lade(url):
    with urllib.request.urlopen(url) as antwort:
        return antwort.read().decode("utf-8", "replace")


def liste(wert):
    return wert if isinstance(wert, list) else [wert] if wert else []


def teile(repo, version):
    roh = f"https://raw.githubusercontent.com/qt/{repo}/v{version}/"
    baum = json.loads(lade(f"https://api.github.com/repos/qt/{repo}/git/trees/v{version}?recursive=1"))
    assert not baum["truncated"]
    pfade = {eintrag["path"] for eintrag in baum["tree"]}
    for pfad in sorted(pfade):
        if not pfad.endswith("/qt_attribution.json") or not pfad.startswith(DABEI) \
                or pfad.startswith(NICHT_DABEI):
            continue
        ordner = posixpath.dirname(pfad)
        for teil in liste(json.loads(lade(roh + pfad), strict=False)):
            # Some entries are relative to "Path", others to the folder of the qt_attribution.json.
            basen = (posixpath.join(ordner, teil.get("Path", "")), ordner)
            dateien = [next(weg for basis in basen
                            if (weg := posixpath.normpath(posixpath.join(basis, datei))) in pfade)
                       for datei in liste(teil.get("LicenseFile")) + teil.get("LicenseFiles", [])]
            if not dateien:
                kennungen = teil["LicenseId"].replace("(", "").replace(")", "").split()
                dateien = [f"LICENSES/{k}.txt" for k in kennungen if k not in ("AND", "OR", "WITH")]
            text = "\n\n".join(lade(roh + datei).strip() for datei in dateien)
            kopf = [f"{teil['Name']} {teil.get('Version', '')}".strip(), f"Lizenz: {teil['License']}"]
            yield "\n".join(kopf + liste(teil.get("Copyright"))), text


def main():
    version = sys.argv[1]
    texte = {}
    for repo in REPOS:
        for kopf, text in teile(repo, version):
            texte.setdefault(text, []).append(kopf)
    for kopf, url in WEITERE:
        texte.setdefault(lade(url).strip(), []).append(kopf)

    trenner = "=" * 80
    bloecke = [f"Drittanbieter-Software in den Paketen mit Qt {version}, erzeugt mit scripts/drittanbieter.py"]
    bloecke += ["\n\n".join(koepfe) + "\n\n" + "-" * 80 + "\n" + text for text, koepfe in texte.items()]
    ziel = pathlib.Path(__file__).parent.parent / "licenses/drittanbieter.txt"
    ausgabe = f"\n\n{trenner}\n".join(bloecke) + "\n"
    ziel.write_text("\n".join(zeile.rstrip() for zeile in ausgabe.splitlines()) + "\n", encoding="utf-8")
    print(f"{ziel.name}: {sum(map(len, texte.values()))} Teile, {len(texte)} Lizenztexte")


main()
