; SPDX-License-Identifier: GPL-3.0-or-later
; Offers the app for PGN files. "Open with" and the settings of Windows list it, but only the user makes it the
; default: nothing here changes which program opens .pgn. HKA is the registry of the user or of the machine, depending
; on the installation. Everything is removed again, .pgn itself only if no other program has an entry there.

#define PgnType "SchachAnalyse.pgn"
#define Program "{app}\bin\SchachAnalyse.exe"

[Registry]
Root: HKA; Subkey: "Software\Classes\{#PgnType}"; ValueType: string; ValueData: "Schachpartie (PGN)"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\{#PgnType}\DefaultIcon"; ValueType: string; ValueData: "{#Program},0"
Root: HKA; Subkey: "Software\Classes\{#PgnType}\shell\open\command"; ValueType: string; ValueData: """{#Program}"" ""%1"""

Root: HKA; Subkey: "Software\Classes\.pgn"; Flags: uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\.pgn\OpenWithProgids"; ValueType: string; ValueName: "{#PgnType}"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty

Root: HKA; Subkey: "Software\SchachAnalyse"; Flags: uninsdeletekeyifempty
Root: HKA; Subkey: "Software\SchachAnalyse\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "SchachAnalyse"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\SchachAnalyse\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Schachpartien analysieren"
Root: HKA; Subkey: "Software\SchachAnalyse\Capabilities\FileAssociations"; ValueType: string; ValueName: ".pgn"; ValueData: "{#PgnType}"
Root: HKA; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "SchachAnalyse"; ValueData: "Software\SchachAnalyse\Capabilities"; Flags: uninsdeletevalue
