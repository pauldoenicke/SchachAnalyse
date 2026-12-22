# Plan

**Stand:** Planung abgeschlossen, App-Code noch nicht freigegeben. Nächster Schritt nach der Freigabe: Paket 1. Alles Weitere zum Stand in der [Übergabe](uebergabe.md).

## Ziel

Partien im Stil der Chess.com-Analyse auswerten: mit der neuesten Stockfish-Version, Zugklassen, Genauigkeit und Coach-Erklärungen. Dazu Spielen gegen einen Freund per Raumcode mit gemeinsamer Analyse. Läuft auf macOS, Linux, Windows und im Browser, das Aussehen ist anpassbar.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Technik | Qt 6.12.1, C++20, QML, CMake |
| Browser | Qt for WebAssembly, Single-Thread-Variante. Dadurch sind keine COOP/COEP-Header nötig, Stockfish rechnet in einem eigenen Web Worker |
| Lizenz | GPL-3.0, passend zu Stockfish und Qt for WebAssembly |
| Schachlogik | `Disservin/chess-library` (MIT), auf einen Commit festgelegt |
| Signierung | Vorerst ohne Zertifikate |
| Figuren | Eigene Sätze plus Import eines Ordners mit zwölf SVG/PNG-Dateien. Die Figuren von Chess.com sind geschützt und werden nicht mitgeliefert |

## Lizenzen

Die App steht unter GPL-3.0 und kann damit Open Source werden. Geprüft am 22.12.2026:

| Baustein | Lizenz | Folge |
|---|---|---|
| Stockfish, `stockfish` von npm | GPL-3.0 | Lizenztext und passenden Quellcode verlinken |
| Qt für den Desktop | LGPL-3.0, einzelne Module GPL-3.0 | passt zu GPL-3.0 |
| Qt for WebAssembly | GPL-3.0 | verlangt eine GPL-kompatible App |
| `Disservin/chess-library` | MIT | Lizenztext beilegen |
| Schrift Figtree | OFL-1.1 | Lizenztext beilegen |
| `chess.js` (nur im Entwurf) | BSD-2-Clause | vom CDN geladen, nicht im Repo |
| Icons und Figuren | eigene Arbeit, GPL-3.0 | – |

- Jedes Paket, das einen Baustein einführt, legt dessen Lizenztext sofort bei, also Qt ab Paket 1 und Stockfish ab Paket 3. Releases entstehen schon ab dem ersten `feat:`. Paket 12 zeigt alle Texte unter „Über SchachAnalyse“.
- Grafiken, Figuren, Sounds und Marken von Chess.com sind ausgeschlossen. Der Name Chess.com erscheint nur beschreibend, etwa beim Import.
- CI durchsucht jeden PR samt Historie mit gitleaks nach Zugangsdaten.
- Vor dem Umstellen auf öffentlich: Historie erneut prüfen, Secret Scanning und Push Protection in GitHub einschalten.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `core/` | Stellung, Züge, PGN/FEN, Bewertung, Coach. Ohne GUI, auch vom Server genutzt |
| `engine/` | Schnittstelle `Engine` mit UCI-Prozess (Desktop) und Web Worker (Browser) |
| `sources/` | Schnittstelle `GameSource` mit Chess.com-PubAPI, Links, PGN/FEN |
| `room/` | Client für Räume, Partie und Präsentation |
| `server/` | Raumserver (Qt WebSockets) |
| `app/` | QML-Oberfläche, Themes, Einstellungen |

## Desktop

Die Desktop-App ist eine eigene native Qt-Anwendung, keine Webseite in einem Fenster. Der Browser bekommt dieselbe Oberfläche aus demselben Code.

- **Menü:** auf macOS in der Systemleiste, sonst im Fenster. Alle Funktionen sind dort mit Tastenkürzel zu finden.
- **Dateien:** PGN öffnen, speichern und ins Fenster ziehen. PGN-Dateien lassen sich per Doppelklick mit der App öffnen.
- **Fenster:** frei skalierbar ab 480 × 640, Vollbild. Größe, Position und zuletzt geöffnete Partien bleiben erhalten.
- **Leistung:** Stockfish läuft als nativer Prozess mit mehreren Threads. Threads und Speicher sind einstellbar.
- **Offline:** Analyse, Coach und PGN funktionieren ohne Internet. Nur Chess.com-Abruf, Räume und Updates brauchen es.
- **Im Browser anders:** Dateien über Auswahl und Download, kein Doppelklick auf PGN, Stockfish langsamer.

## Import

Ein Eingabefeld erkennt Benutzername, Partie-Link, PGN oder FEN.

- `https://api.chess.com/pub/player/{name}/games/{jahr}/{monat}` liefert PGN, Uhrzeiten, Elo und teils die Accuracy von Chess.com. CORS ist offen, der Abruf geht also auch im Browser (geprüft am 22.12.2026).
- Die PubAPI hat keinen Abruf per Partie-ID (404). `https://www.chess.com/callback/live/game/{id}` liefert Spieler und Datum, ist aber nicht offiziell. Damit wird das passende Monatsarchiv gefunden.
- Der Callback sendet keinen CORS-Header. Im Browser fragt die App bei Links deshalb nach dem Benutzernamen, ebenso auf dem Desktop, wenn der Callback ausfällt.
- Laufende Partien von Chess.com werden abgelehnt. Der Callback nennt das im Feld `isFinished`, die Archive enthalten nur beendete Partien.
- Links zu Daily-Partien sind noch ungeprüft.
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
- **Browser:** `stockfish` von npm (19.0.2, GPL-3.0). Neue Versionen kommen mit einem App-Release.
- Threads, Hash und MultiPV werden über UCI ausgelesen. Analysen werden je Engine-Version gespeichert.
- Jedem Paket liegen Lizenztext und Link zum passenden Stockfish-Quellcode bei.

## Raum, Partie und Präsentation

Zwei Instanzen finden sich über einen Raumcode nur mit einem Vermittlungsserver. `server/` ist ein kleiner WebSocket-Dienst mit derselben Schachlogik wie die App.

- **Code:** sechs Zeichen ohne verwechselbare wie 0/O und 1/I, zufällig, mit Begrenzung der Fehlversuche. Der Raum läuft nach Inaktivität ab.
- **Raum:** zwei Plätze, Spitzname, kein Konto. Nichts wird dauerhaft gespeichert.
- **Partie:** Der Server prüft Züge und führt die Uhr. Aufgeben, Remis, Revanche und Wiederverbinden gehören dazu.
- **Fairness:** Die Analyse gibt es erst nach dem Ende durch Matt, Remis, Zeit oder Aufgabe. Bis dahin sind Engine, Bewertungsbalken, Coach und das Laden anderer Partien in beiden Apps gesperrt. Der Server meldet das Ende, erst dann öffnet die App die Analyse. Eine Trennung hebt die Sperre nicht auf. Fremde Programme kann die App nicht verhindern.
- **Präsentation:** nur für beendete Partien. Eine Person führt. Stellung, Varianten, Pfeile und markierte Felder erscheinen bei der anderen. Die Steuerung lässt sich übergeben, wer zuschaut kann sich frei umsehen und wieder folgen.
- **Analyse:** Die führende App rechnet und teilt das Ergebnis, damit beide dieselben Werte sehen.
- **Verbindung:** im Internet nur verschlüsselt (WSS). Die Serveradresse ist einstellbar.

## Arbeitspakete

Je Paket ein Subagent und ein Feature-Branch.

| Nr. | Paket | Braucht | Prüfung | Stand |
|---|---|---|---|---|
| 1 | CMake-Gerüst, leeres Fenster, `APP_VERSION`, CPack, `cmake --install` für den Browser | – | CI grün auf drei Systemen und im Browser | offen |
| 2 | `core/`: Züge, PGN, FEN | 1 | Perft-Tests, echte Partien | offen |
| 3 | `engine/` Desktop und Browser | 1 | Bekannte Matts, Abbruch, Absturz | offen |
| 4 | `app/`: Brett mit Highlights, Zugliste, Themes, responsives Layout | 2 | UI-Regeln, Partie durchklickbar | offen |
| 5 | `sources/`: PubAPI, Links, PGN/FEN | 2 | Tests mit gespeicherten Antworten | offen |
| 6 | Bewertung, Genauigkeit, Graph | 2, 3, 4 | Abweichung zur Accuracy der PubAPI messen | offen |
| 7 | Coach | 6 | Je Motiv eine Teststellung | offen |
| 8 | Stockfish-Aktualisierung | 3 | Falscher Hash, offline, Rückfall | offen |
| 9 | `server/` und `room/`: Raum und Partie | 2, 4 | Zwei Instanzen, Trennung, ungültige Züge, Analyse bis zum Ende gesperrt | offen |
| 10 | Präsentationsmodus | 6, 9 | Desktop und Browser im selben Raum | offen |
| 11 | Desktop-Integration: Menüs, Tastenkürzel, Dateien, Fensterzustand | 4, 5 | UI-Regeln D1 bis D5 auf drei Systemen | offen |
| 12 | Pakete mit Icons und Lizenzen, Web-Ausgabe | 1–11 | Installation auf sauberem System | offen |

Nach Paket 1 können 2 und 3 parallel laufen, nach Paket 2 dann 4 und 5.

## Offen

- **Ort des Raumservers:** Für Partien über das Internet braucht er einen Host. Entscheidung vor Paket 9.
- **Ort der Browser-Version:** GitHub Pages braucht bei GitHub Free ein öffentliches Repo. Bis dahin liegt sie als ZIP am Release.

## CI und Release

- `ci.yml` baut und testet jeden PR. Solange es kein `CMakeLists.txt` gibt, wird der App-Build übersprungen.
- `release.yml` bestimmt nach jedem Merge die nächste Version, baut alle Pakete und veröffentlicht Tag, Release und Prüfsummen.
- Für die Pakete fehlen auf den GitHub-Rechnern laut Image-Listen NSIS (Windows, Inno Setup ist vorhanden) und `appimagetool` (Linux). Paket 1 legt das Werkzeug fest und installiert es in `build.yml`.
- Mit den App-Paketen erwartet `build.yml`: Testfälle in CTest, `CPACK_GENERATOR` für DMG, AppImage und EXE sowie eine Installationsregel für den Browser.
