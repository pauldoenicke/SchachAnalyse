# Plan

**Stand:** Umsetzung am 22.12.2026 freigegeben, Paket 1 ist in Arbeit. Alles Weitere zum Stand in der [Übergabe](handover.md).

## Ziel

Partien im Stil der Chess.com-Analyse auswerten: mit der neuesten Stockfish-Version, Zugklassen, Genauigkeit und Coach-Erklärungen. Dazu Spielen gegen einen Freund per Raumcode mit gemeinsamer Analyse. Läuft auf macOS, Linux, Windows, Android, iPhone und im Browser, das Aussehen ist anpassbar.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Technik | Qt 6.12.1, C++20, QML, CMake |
| Browser | Qt for WebAssembly, Single-Thread-Variante. Dadurch sind keine COOP/COEP-Header nötig, Stockfish rechnet in einem eigenen Web Worker |
| Handy | Native Apps aus demselben Code: `.apk` für Android, `.ipa` für iPhone und iPad, siehe „Handy“ |
| Verteilung | Installierbare Pakete nur über GitHub Releases, zur privaten Installation. Keine Veröffentlichung in App Store, Play Store oder anderen Stores |
| Lizenz | GPL-3.0-or-later (`SPDX-License-Identifier: GPL-3.0-or-later` in jeder Quelldatei), passend zu Stockfish und Qt for WebAssembly |
| Schachlogik | `Disservin/chess-library` (MIT), auf einen Commit festgelegt |
| Signierung | Desktop vorerst ohne Zertifikate. Die `.ipa` bleibt unsigniert, signiert wird beim Installieren. Android installiert nur signierte APKs, dafür genügt technisch ein selbst erzeugter Schlüssel. Zur Entwicklerprüfung von Google siehe „Handy“ |
| Figuren | Eigene Sätze plus Import eines Ordners mit zwölf SVG/PNG-Dateien. Die Figuren von Chess.com sind geschützt und werden nicht mitgeliefert |

## Lizenzen

Die App steht unter GPL-3.0-or-later und kann damit Open Source werden. Geprüft am 22.12.2026:

| Baustein | Lizenz | Folge |
|---|---|---|
| Stockfish, `stockfish` von npm | GPL-3.0 | Lizenztext und passenden Quellcode verlinken. Für iOS auch eigene Änderungen am Quellcode veröffentlichen |
| Qt für Desktop, Android und iOS | LGPL-3.0, einzelne Module GPL-3.0 | passt zu GPL-3.0 |
| Qt for WebAssembly | GPL-3.0 | verlangt eine GPL-kompatible App |
| `Disservin/chess-library` | MIT | Lizenztext beilegen |
| Schrift Figtree | OFL-1.1 | Lizenztext beilegen |
| `chess.js` (nur im Entwurf) | BSD-2-Clause | vom CDN geladen, nicht im Repo |
| androidx, Kotlin, JSpecify, Guava (Android) | Apache-2.0, Boost-Anteil BSL-1.0 | Text liegt bei |
| LLVM-Laufzeit (Android, Browser) | Apache-2.0 mit LLVM-Ausnahme | Text liegt bei |
| Emscripten, musl (Browser) | MIT/NCSA, MIT | Text liegt bei |
| ICU, xcb-util, libxkbcommon-x11 (Linux) | Unicode, MIT | Text liegt bei |
| AppImage-Runtime mit squashfuse, zstd, zlib, mimalloc, musl | MIT, BSD, zlib | Text liegt bei |
| libfuse 3.15.0 in der AppImage-Runtime, verändert | LGPL-2.1 | Text und Links zu Quellcode und Änderung liegen bei |
| libgcc, libstdc++ 15.1.0 (Windows) | GPL-3.0-or-later mit GCC Runtime Library Exception 3.1 | Text und Link zum Quellcode liegen bei |
| MinGW-w64-Laufzeit 12 mit winpthreads (Windows) | MIT, BSD, gemeinfreie Teile | Text liegt bei |
| Laufzeit von MSVC | proprietär | nicht verwenden, Windows wird mit MinGW gebaut |
| Icons und Figuren | eigene Arbeit, GPL-3.0-or-later | – |

- Jedes Paket, das einen Baustein einführt, legt dessen Lizenztext sofort bei, also Qt ab Paket 1 und Stockfish ab Paket 3. Pakete können schon nach Paket 1 entstehen. Paket 12 zeigt alle Texte unter „Über SchachAnalyse“.
- Grafiken, Figuren, Sounds und Marken von Chess.com sind ausgeschlossen. Der Name Chess.com erscheint nur beschreibend, etwa beim Import.
- CI durchsucht jeden PR samt Historie mit gitleaks nach Zugangsdaten.
- Vor dem Umstellen auf öffentlich: Historie erneut prüfen, Secret Scanning und Push Protection in GitHub einschalten.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `core/` | Stellung, Züge, PGN/FEN, Bewertung, Coach. Ohne GUI, auch vom Server genutzt |
| `engine/` | Schnittstelle `Engine` mit UCI-Prozess (Desktop, Android), eingebauter Bibliothek (iOS) und Web Worker (Browser) |
| `sources/` | Schnittstelle `GameSource` mit Chess.com-PubAPI, Links, PGN/FEN |
| `room/` | Client für Räume, Partie und Präsentation |
| `server/` | Raumserver (Qt WebSockets) |
| `app/` | QML-Oberfläche, Themes, Einstellungen, Plattformintegration (Menüs, Dateien, Teilen, Zurück-Geste) |
| `tests/` | Tests, gleich gegliedert wie die Module: `tests/core/`, `tests/app/` und so weiter |
| `packaging/` | Je System ein Ordner mit allem, was nur zum Paketieren gehört |
| `cmake/`, `scripts/` | CMake-Module und Hilfsskripte |
| `assets/`, `licenses/` | Icons, Figuren und Sounds, Lizenztexte |

- Abhängigkeiten zeigen nur in eine Richtung: `app/` nutzt `core/`, `engine/`, `sources/` und `room/`, nie umgekehrt. `core/` kennt keine Oberfläche und kein Netzwerk.
- In `app/` liegt C++ unter `src/` und QML unter `qml/`, dort nach Ansicht getrennt, zum Beispiel `board/`, `analysis/`, `room/`, `settings/`.
- Ein Ordner entsteht erst mit dem Paket, das ihn braucht.

## Desktop

Die Desktop-App ist eine eigene native Qt-Anwendung, keine Webseite in einem Fenster. Der Browser bekommt dieselbe Oberfläche aus demselben Code.

- **Menü:** auf macOS in der Systemleiste, sonst im Fenster. Alle Funktionen sind dort mit Tastenkürzel zu finden.
- **Dateien:** PGN öffnen, speichern und ins Fenster ziehen. PGN-Dateien lassen sich per Doppelklick mit der App öffnen.
- **Fenster:** frei skalierbar ab 480 × 640, Vollbild. Größe, Position und zuletzt geöffnete Partien bleiben erhalten.
- **Leistung:** Stockfish läuft als nativer Prozess mit mehreren Threads. Threads und Speicher sind einstellbar.
- **Offline:** Analyse, Coach und PGN funktionieren ohne Internet. Nur Chess.com-Abruf, Räume und Updates brauchen es.
- **Im Browser anders:** Dateien über Auswahl und Download, kein Doppelklick auf PGN, Stockfish langsamer.

## Handy

Die Handy-Versionen sind dieselbe Qt-App mit demselben QML. Das Layout folgt im Hochformat L3 und im Querformat H2, die Bedienung H1 bis H7 aus den [UI-Regeln](ui-rules.md).

**Android**

- **Build:** Qt 6.12.1 für `arm64_v8a`, laut Qt mit NDK r30 und JDK 21. Läuft ab Android 10 (API 29), denn dafür ist das offizielle Stockfish gebaut. Das Ergebnis ist eine APK am GitHub-Release.
- **Engine:** Stockfish 19 gibt es offiziell als `stockfish-android-arm64-universal.tar.gz` (rund 80 MB). Android verbietet Apps, Programme aus ihrem Datenordner zu starten. Stockfish liegt deshalb als `libstockfish.so` unter `libs/arm64-v8a` in der APK und startet aus `nativeLibraryDir`. Dafür muss `QT_ANDROID_LEGACY_PACKAGING` auf `TRUE` stehen, sonst wird die Datei nicht entpackt. `QT_ANDROID_EXTRA_LIBS` passt nicht, es lädt Dateien als Bibliothek. Neue Versionen kommen nur mit einem App-Release. Paket 3 weist den Start mit einer Release-APK auf einem echten Gerät nach.
- **Offen, Geräte mit 16-KB-Speicherseiten:** Das offizielle Stockfish ist auf 4-KB-Seiten ausgerichtet und startet dort voraussichtlich nicht. Abhilfe wäre ein eigener Bau aus dem Quellcode. Vor Paket 13 entscheiden.
- **Sparsam:** weniger Threads und Hash als auf dem Desktop. Im Hintergrund pausiert die Analyse.
- **Dateien:** PGN über „Öffnen mit“ und „Teilen“, Links von Chess.com ebenso über „Teilen“.
- **Signierung:** Der Schlüssel liegt nur in GitHub Secrets und als Sicherung beim Nutzer, nie im Repo. Alle Releases nutzen denselben, sonst lassen sich Updates nicht installieren. Fehlt er, veröffentlicht `release.yml` keine APK und bricht ab.
- **Entwicklerprüfung:** Google weitet sie 2027 weltweit auf alle Apps auf zertifizierten Geräten aus. Für private Nutzung bleiben laut Google drei Wege ohne Ausweisprüfung: Installation per ADB, der einmal freizuschaltende erweiterte Installationsweg oder ein Konto mit begrenzter Verteilung für bis zu 50 Geräte ([Übersicht](https://developer.android.com/developer-verification/guides)).

**iPhone und iPad**

- **Build:** Qt 6.12.1 für iOS, ab iOS 18, auf einem macOS-Runner von GitHub mit `xcodebuild` und `CODE_SIGNING_ALLOWED=NO`. Das Ergebnis ist eine **unsignierte `.ipa`** (ZIP mit `Payload/SchachAnalyse.app`) am GitHub-Release. Ein Apple-Zertifikat kommt nie ins Repo oder in die CI.
- **Installation:** Der Nutzer signiert die `.ipa` beim Installieren mit der eigenen Apple-ID, per Sideload-Werkzeug oder Xcode. Mit kostenloser Apple-ID läuft die App nach sieben Tagen ab und muss erneuert werden, erlaubt sind höchstens drei solche Apps je Gerät. Mit bezahltem Entwicklerkonto hält sie etwa ein Jahr. Paket 1 wählt ein gepflegtes Werkzeug, das auch unter Linux läuft, und weist nach, dass sich die unsignierte `.ipa` damit installieren lässt. Paket 13 beschreibt den Weg im README.
- **Engine:** iOS erlaubt keine eigenen Prozesse, `QProcess` gibt es dort nicht, und ein offizielles Stockfish für iOS auch nicht. Stockfish 19 wird deshalb aus dem Quellcode von `sf_19` als Bibliothek in die App gebaut und läuft in einem eigenen Thread. Paket 3 nutzt dafür die Klasse `Engine` aus `engine.h` mit ihren Rückrufen, nicht `main.cpp` oder die UCI-Schleife. FEN und Optionen werden vorher geprüft und Hash bleibt klein, denn Stockfish beendet bei manchen Fehlern den ganzen Prozess und damit die App. Neue Versionen kommen nur mit einem App-Release.
- **Rechte:** nur Funktionen, die eine kostenlose Apple-ID signieren kann, also keine Push-Nachrichten.
- **Dateien:** PGN über „Öffnen mit“, Links von Chess.com über die Zwischenablage. Eine eigene „Teilen“-Erweiterung entfällt vorerst, der Import selbst bleibt vollständig.
- **Rückfall:** Die Browser-Version läuft auch in Safari.

## Import

Ein Eingabefeld erkennt Benutzername, Partie-Link, PGN oder FEN.

- `https://api.chess.com/pub/player/{name}/games/{jahr}/{monat}` liefert PGN, Uhrzeiten, Elo und teils die Accuracy von Chess.com. CORS ist offen, der Abruf geht also auch im Browser (geprüft am 22.12.2026).
- Die PubAPI hat keinen Abruf per Partie-ID (404). `https://www.chess.com/callback/live/game/{id}` liefert Spieler und Datum, ist aber nicht offiziell. Damit wird das passende Monatsarchiv gefunden.
- Der Callback sendet keinen CORS-Header. Im Browser fragt die App bei Links deshalb nach dem Benutzernamen, ebenso auf Desktop und Handy, wenn der Callback ausfällt.
- Laufende Partien von Chess.com werden abgelehnt. Der Callback nennt das im Feld `isFinished`, die Archive enthalten nur beendete Partien.
- Links zu Daily-Partien sind noch ungeprüft.
- **Suche nach Benutzername** (Wunsch des Nutzers): `https://api.chess.com/pub/player/{name}/games/archives` listet alle Monate. Die App zeigt die Partien, neueste zuerst, und lädt ältere Monate nach. Filter: Gegner, Ergebnis, Farbe, Bedenkzeit, Datum. Suche und Filter liegen in `sources/`, die Ansicht dazu in `app/`.
- Anfragen nacheinander, mit ETag-Cache und Wartezeit nach 429.

## Bewertung

Stockfish-Wert und Elo ergeben erwartete Punkte von 0 bis 1. Der Verlust pro Zug bestimmt die Klasse, mit den von Chess.com veröffentlichten Schwellen:

| Klasse | Verlust |
|---|---|
| Bester Zug | 0,00 |
| Exzellent | bis 0,02 |
| Gut | bis 0,05 |
| Ungenauigkeit | bis 0,10 |
| Fehler | bis 0,20 |
| Patzer | über 0,20 |

- **Brillant:** gutes Figurenopfer, die Stellung ist danach nicht schlecht und war vorher nicht ohnehin völlig gewonnen.
- **Großartig:** einziger guter Zug, klarer Abstand zur zweitbesten Variante (MultiPV 2).
- **Verpasst:** Der Gegner macht einen Fehler, die Gewinnchance bleibt ungenutzt.
- **Theorie:** Stellung steht in der mitgelieferten Eröffnungsliste.
- **Genauigkeit:** Start mit der offenen Lichess-Formel, dann Abgleich mit den Accuracy-Werten der PubAPI. Die Formel von Chess.com (CAPS2) ist geheim, exakte Gleichheit ist nicht erreichbar.

Der Entwurf markiert drei Züge der Opernpartie als brillant. Bei bereits klar gewonnener Stellung (Txd7, Db8+) entscheidet später die Regel, nicht der Entwurf.

## Highlights auf dem Brett

- **Letzter Zug:** Start- und Zielfeld, in der Analyse in der Farbe der Zugklasse, in der Partie gelb.
- **Auswahl:** gewählte Figur, Punkte auf möglichen Feldern, Ringe um schlagbare Figuren.
- **Schach:** Der König im Schach oder Matt bekommt ein rotes Feld.
- **Eigene Markierungen:** Rechtsklick färbt ein Feld, Rechtsklick und Ziehen zeichnet einen Pfeil, beim Springer als Winkel. Umschalt, Alt und Strg wählen die Farbe, ein Linksklick löscht. Bei Touch übernimmt das ein Zeichenmodus.
- **Bester Zug:** Pfeil auf Knopfdruck.
- **Vorauszug (Premove):** nur in der Partie, rot markiert.
- Im Präsentationsmodus sieht die andere Person Markierungen und Pfeile sofort.

## Coach

- Nur für beendete Partien, zusammen mit der Präsentation bildet er den Teach-Modus. Als beendet gilt eine Partie mit Ergebnis 1-0, 0-1 oder ½-½ oder mit Matt, Patt oder Remis auf dem Brett.
- Offene PGN (`*`) und FEN-Stellungen bekommen nur die Engine-Bewertung.
- Regelbasiert und offline. Motive kommen aus Stellung und Engine-Varianten: hängende Figur, Gabel, Fesselung, Matt in n, verpasster Gewinn, Entwicklung, Königssicherheit, Opfer.
- Jeder Text nennt, was der Zug bewirkt, und bei schwachen Zügen, was besser war.
- Texte liegen als Vorlagen in Übersetzungsdateien, zuerst Deutsch, dann Englisch.

## Stockfish

- **Desktop:** Die App liefert Stockfish 19 mit, prüft GitHub auf neue Releases und fragt vor dem Download. Danach SHA-256 prüfen, Engine probeweise starten, umschalten. Die alte Version bleibt als Rückfall.
- **Android und iPhone:** in der App mitgeliefert, neue Versionen nur mit einem App-Release.
- **Browser:** `stockfish` von npm (19.0.2, GPL-3.0). Neue Versionen kommen mit einem App-Release.
- **Auswahl:** Der Nutzer wählt in den Einstellungen, welches Stockfish rechnet. Im Browser sind das „klein“ (1,2 MB, Voreinstellung) und „groß“ (79 MB, stärker, lädt erst nach der Auswahl, die Größe steht dabei). Auf dem Desktop kommen mit Paket 8 die installierten Versionen dazu. Auf Android und iPhone gibt es nur die mitgelieferte.
- Threads, Hash und MultiPV werden über UCI ausgelesen, auf iOS über die Klasse `Engine`. Analysen werden je Engine-Version gespeichert.
- Jedem Paket liegen Lizenztext und Link zum passenden Stockfish-Quellcode bei.

## Raum, Partie und Präsentation

Zwei Instanzen finden sich über einen Raumcode nur mit einem Vermittlungsserver. `server/` ist ein kleiner WebSocket-Dienst mit derselben Schachlogik wie die App.

- **Code:** sechs Zeichen ohne verwechselbare wie 0/O und 1/I, zufällig, mit Begrenzung der Fehlversuche. Der Raum läuft nach Inaktivität ab.
- **Raum:** zwei Plätze, Spitzname, kein Konto. Nichts wird dauerhaft gespeichert.
- **Partie:** Der Server prüft Züge und führt die Uhr. Aufgeben, Remis, Revanche und Wiederverbinden gehören dazu.
- **Fairness:** Die Analyse gibt es erst nach dem Ende durch Matt, Remis, Zeit oder Aufgabe. Bis dahin sind Engine, Bewertungsbalken, Coach und das Laden anderer Partien in beiden Apps gesperrt. Der Server meldet das Ende, erst dann öffnet die App die Analyse. Eine Trennung hebt die Sperre nicht auf. Fremde Programme kann die App nicht verhindern.
- **Präsentation:** nur für beendete Partien. Eine Person führt. Stellung, Varianten, Pfeile und markierte Felder erscheinen bei der anderen. Die Steuerung lässt sich übergeben, wer zuschaut kann sich frei umsehen und wieder folgen.
- **Analyse:** Die führende App rechnet und teilt das Ergebnis, damit beide dieselben Werte sehen. Geht sie auf dem Handy in den Hintergrund, pausiert die Analyse, und die andere Person sieht das.
- **Verbindung:** im Internet nur verschlüsselt (WSS). Die Serveradresse ist einstellbar.

## Arbeitspakete

Je Paket ein Subagent und ein Feature-Branch.

| Nr. | Paket | Braucht | Prüfung | Stand |
|---|---|---|---|---|
| 1 | CMake-Gerüst, leeres Fenster, `APP_VERSION`, CPack, `cmake --install` für den Browser, Android- und iOS-Build in `build.yml`, Signierung der Release-APK | – | Linux-Tests im PR grün. Paketbau auf `main` grün für alle sechs Ziele, APK startet im Emulator, `.ipa` auf dem iPhone des Nutzers | in Arbeit |
| 2 | `core/`: Züge, PGN, FEN | 1 | Perft-Tests, echte Partien | umgesetzt |
| 3 | `engine/` Desktop, Android, iOS und Browser | 1 | Bekannte Matts, Abbruch, Absturz, auf iOS zusätzlich Speicher und Laufzeit am Gerät | umgesetzt, auf Geräten offen |
| 4 | `app/`: Brett mit Highlights, Zugliste, Themes, responsives Layout, Touch-Bedienung | 2 | UI-Regeln samt H1 bis H5, Partie durchklickbar | umgesetzt, auf Geräten offen |
| 5 | `sources/`: PubAPI, Links, PGN/FEN | 2 | Tests mit gespeicherten Antworten | umgesetzt, Ansicht der Suche offen |
| 6 | Bewertung, Genauigkeit, Graph | 2, 3, 4 | Abweichung zur Accuracy der PubAPI messen | offen |
| 7 | Coach | 6 | Je Motiv eine Teststellung | offen |
| 8 | Stockfish-Aktualisierung | 3 | Falscher Hash, offline, Rückfall | offen |
| 9 | `server/` und `room/`: Raum und Partie | 2, 4 | Zwei Instanzen, Trennung, ungültige Züge, Analyse bis zum Ende gesperrt | offen |
| 10 | Präsentationsmodus | 6, 9 | Desktop, Handy und Browser im selben Raum | offen |
| 11 | Desktop-Integration: Menüs, Tastenkürzel, Dateien, Fensterzustand | 4, 5 | UI-Regeln D1 bis D5 auf drei Systemen | offen |
| 12 | Pakete mit Icons und Lizenzen, Web-Ausgabe | 1–11, 13 | Installation auf sauberem System, Android-Handy und iPhone, Update über die Vorversion | offen |
| 13 | Handy-Integration: Teilen und Öffnen, Zurück-Geste, Hintergrund, Wiederherstellen, Anleitung zur Installation der `.ipa` | 4, 5, 6, 9 | UI-Regeln H1 bis H7 auf einem Android-Handy und einem iPhone | offen |
| 14 | Dokumentation abschließen: README mit Bildern, `docs/building.md`, `docs/architecture.md` und `docs/code.md` vollständig, alles auf Englisch | 1–13 | Ein Agent ohne Vorwissen richtet das Projekt allein nach der Doku ein, baut und testet es | offen |
| 15 | Performance-Prüfung, danach Verbesserungen nach Absprache mit dem Nutzer | 1–14 | Messwerte vorher und nachher, Bericht mit Vorschlägen, Umsetzung nur nach OK | offen |

Nach Paket 1 können 2 und 3 parallel laufen, nach Paket 2 dann 4 und 5. Paket 13 kommt vor Paket 12, dann folgt Paket 14 und als letztes Paket 15.

**Tests**

Alle laufen in CTest, in jedem PR unter Linux, ohne Internet und ohne echte Wartezeiten. Diese Teile müssen abgedeckt sein:

| Bereich | Mindestens getestet |
|---|---|
| Regeln | Perft gegen bekannte Werte, Rochade, en passant, Umwandlung, Matt, Patt, Remis |
| PGN und FEN | einlesen und wieder ausgeben, Varianten, Kommentare, defekte Eingaben ohne Absturz |
| Engine | bekannte Matts, Abbruch, Absturz, keine Antwort |
| Import | gespeicherte Antworten von Chess.com, Fehler 404 und 429, offline, laufende Partie abgelehnt |
| Bewertung | Grenzwerte jeder Zugklasse, Genauigkeit gegen bekannte Partien |
| Coach | je Motiv eine Teststellung und eine Gegenprobe |
| Raum | ungültige Züge, Uhr, Trennung und Rückkehr, falsche Codes |
| **Fairness** | während einer Partie ist die Analyse auf keinem Weg erreichbar, auch nicht nach einer Trennung |
| Stockfish-Aktualisierung | falsche Prüfsumme, Abbruch, Rückfall auf die alte Version |
| Oberfläche | jede Ansicht lädt ohne QML-Fehler, Kernabläufe per simuliertem Klick und Touch |

**Inhalt der Dokumentation (Paket 14)**

- **README:** was die App kann, Bilder, Download und Installation je System (auch `.apk` und `.ipa` ohne Store), Schnellstart, Lizenz.
- **Entwicklerdoku:** Aufbau des Repos, Bauen und Testen je System, Schnittstellen `Engine` und `GameSource`, Raumserver betreiben, CI, Versionen und Releases, Mitarbeiten.

Jedes Paket hält seinen Teil schon in Stichpunkten fest, damit am Ende nichts aus dem Gedächtnis geschrieben wird. Beschrieben wird nur, was die App wirklich kann.

**Ablauf der Performance-Prüfung (Paket 15)**

1. **Messen, nichts ändern:** Startzeit, Bedienung und Bildrate, Laden großer PGN, Chess.com-Suche mit großer Historie, Analyse neben laufender Oberfläche, Arbeitsspeicher, Akku und Wärme am Handy, Paketgrößen, Ladezeit im Browser, CI-Dauer. Auf echten Geräten, soweit vorhanden.
2. **Bericht an den Nutzer:** je Fund Messwert, Ursache, Vorschlag, Aufwand und erwarteter Gewinn.
3. **Absprache:** Der Nutzer wählt aus, was umgesetzt wird.
4. **Umsetzen und nachmessen:** Verhalten bleibt gleich, alle Tests bleiben grün, Vergleich vorher und nachher.

## Offen

- **Zugriff für Freunde:** Bei einem privaten Repo sieht die Releases nur, wer Lesezugriff auf das Repo hat. Das gehört zur Entscheidung, ob es öffentlich wird.
- **Android-Entwicklerprüfung:** Vor dem ersten Android-Release wählt der Nutzer einen der drei Wege unter „Handy“.
- **Ort des Raumservers:** Für Partien über das Internet braucht er einen Host. Entscheidung vor Paket 9.
- **Ort der Browser-Version:** GitHub Pages braucht bei GitHub Free ein öffentliches Repo. Bis dahin liegt sie als ZIP am Release.

## CI und Release

- `ci.yml` hat nur einen Job, weil GitHub jeden Job auf volle Minuten aufrundet. Er übersetzt und testet jeden PR unter Linux, ohne Paket, mit `scripts/check.sh`. Dasselbe Skript läuft vorher lokal. Fehler, die nur andere Systeme betreffen, zeigen sich erst beim Paketbau auf `main`.
- `build.yml` („Build packages“) startet nur von Hand und nur von `main`, je System einzeln wählbar, und baut Pakete zum Testen. `release.yml` baut alle Systeme, bestimmt die nächste Version und legt Tag, Release und Prüfsummen an.
- Für die Pakete fehlen auf den GitHub-Rechnern laut Image-Listen NSIS (Windows, Inno Setup ist vorhanden) und `appimagetool` (Linux). Paket 1 legt das Werkzeug fest und installiert es in `build.yml`.
- Paket 1 ergänzt in `build.yml` einen Job für Android. Zum Release wird die APK mit dem Schlüssel des Nutzers signiert, sonst nur mit einer Debug-Signatur. `release.yml` muss die Secrets ausdrücklich an `build.yml` weitergeben. Auf den Runnern sind NDK 27 und JDK 17 voreingestellt, r30 und 21 also gezielt wählen.
- Paket 1 ergänzt außerdem einen Job für iOS auf `macos-latest`, der eine unsignierte `.ipa` baut. `install-qt-action@v4` kann Qt 6.12 für iOS noch nicht laden, weil die Archive neu aufgeteilt sind. Bis aqtinstall ein neues Release hat, `arch: ios_device` wählen und `aqtsource` auf den Commit `8e4ea78` von `miurahr/aqtinstall` festlegen.
- **Kosten bei privatem Repo** (Stand 22.12.2026): macOS kostet 0,062 $ je Minute, Linux 0,006 $. GitHub Free enthält 12 $ im Monat, das sind rund 190 macOS-Minuten. Je Paketbau laufen zwei macOS-Jobs (Desktop und iOS), deshalb startet er nur von Hand. Bei öffentlichen Repos sind die Standard-Runner kostenlos.
- App-Kennung auf allen Systemen: `io.github.pauldoenicke.schachanalyse`. Nach dem ersten Release nicht mehr ändern.
- Mit den App-Paketen erwartet `build.yml`: Testfälle in CTest, `CPACK_GENERATOR` für DMG, AppImage und EXE sowie eine Installationsregel für den Browser.
