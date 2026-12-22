# Übergabe

Für eine neue Sitzung, die den bisherigen Chat nicht kennt. Regeln stehen in [CLAUDE.md](CLAUDE.md), Architektur und Arbeitspakete im [Plan](plan.md), die Prüfliste in den [UI-Regeln](ui-rules.md). Hier steht, was dort nicht hingehört. Stand: 22.12.2026.

## Wo wir stehen

- Planung und Entwurf sind fertig. Der Nutzer hat die Umsetzung am 22.12.2026 freigegeben. **Paket 1 ist umgesetzt und geprüft** (PR #1). Offen ist der Test der `.ipa` auf dem iPhone, sobald die App steht.
- Das Repo ist am 22.12.2026 mit sauberer Historie neu angelegt worden. Die Verweise (#1) bis (#3) in den ersten Commits meinen Pull Requests aus dem Vorgänger, neue Nummern beginnen wieder bei 1.
- Das Repo ist noch privat. Der Nutzer macht es später selbst öffentlich. Bis dahin arbeiten wir so, als wäre es das schon.
- „Keep my email addresses private“ ist laut Nutzer an. Die Prüfung bei jedem Merge steht in CLAUDE.md.

## Offene Themen, in dieser Reihenfolge

1. **Einrichten (je Klon):** `git config core.hooksPath .githooks` und die noreply-Adresse als `git config user.email` setzen.
2. **App:** Pakete aus dem Plan, je Paket ein Agent zum Umsetzen und ein zweiter ohne Vorwissen zum Prüfen. Vor jedem Merge den Nutzer fragen.
3. **Paketbau:** startet nur auf Auftrag des Nutzers und nur von `main`.
4. **Beim Umstellen auf öffentlich:** Checkliste unter „Lizenzen“ im Plan, Secret Scanning und Push Protection einschalten, `.github/rulesets/main.json` importieren. Vorher verweigert GitHub das Ruleset ohne Pro mit 403.

Erledigt: CI für Pull Requests, Repo-Einstellungen (nur Squash-Merge, Commit-Text aus dem PR-Titel, Branches nach dem Merge löschen).

## Was der Nutzer will

- Antworten auf Deutsch. Commits, PR-Titel und Kommentare im Code auf Englisch, ebenso README und `docs/`. Dort steht nur Build, Architektur und Code, nichts Persönliches und nichts über Claude. Das liegt in `.claude/`.
- Aufbau und Bedienung orientieren sich an gängigen Schachportalen, vor allem Chess.com. Figuren, Icons und Name sind eigene Arbeit, dazu kommt der Import eigener Figurenordner.
- Alles anpassbar: Brett, Figuren, Farben, Hell und Dunkel.
- Native Desktop-App für macOS, Linux und Windows, dazu dieselbe Oberfläche im Browser. Responsiv.
- Auch fürs Handy optimiert, mit eigenem Handy-Build (Wunsch vom 22.12.2026). Der Nutzer will beides: eine `.apk` für Android und eine `.ipa` fürs iPhone. Einzelheiten im Plan unter „Handy“.
- Am Ende eine vollständige Dokumentation: README und Anleitungen, wie das Repo funktioniert und wie man es nutzt (Paket 14).
- Die Pakete liegen nur auf GitHub und werden privat installiert. Kein App Store, kein Play Store.
- Coach-Erklärungen, Highlights wie bei Chess.com, saubere und zentrierte Icons mit Abstand zwischen doppelten Zeichen.
- Spielen per Raumcode, danach gemeinsame Analyse im Präsentationsmodus.
- Analyse bei Partien gegen Freunde erst nach dem Ende. „Teach-Modus“ meint nach unserer Auslegung Coach und Präsentation und gilt nur für beendete Partien.
- Zertifikate für die Signierung sind vorerst egal.
- Das Repo soll später Open Source werden.
- Die Hauptsitzung leitet als Orchestrator, Subagents setzen um.

## Entwurf

Es gibt genau ein Artifact, und seine vollständige Quelle ist `.claude/design/index.html`. Beide sind identisch, zum Weiterarbeiten reicht also die Datei.

- **Artifact:** <https://claude.ai/artifact/1jDFqjEvUx3qacof11qV3p>, Titel „SchachAnalyse Entwurf“. Es ist privat und nur mit dem Claude-Konto des Nutzers zu öffnen.
- **Ändern:** zuerst die Datei im Repo, dann dasselbe Artifact aus dieser Datei aktualisieren, kein zweites anlegen. Geht das mit dem dortigen Konto nicht, aus der Datei ein neues Artifact erstellen und den Link hier ersetzen.

`.claude/design/index.html` im Browser öffnen, ein Build ist nicht nötig. `chess.js` und die Schrift kommen vom CDN.

- **Echt:** Zugregeln, PGN und FEN laden, Klassen und Genauigkeit der Beispielpartie, Highlights, Themes, Menü, Tastenkürzel, Sperre während der Partie.
- **Simuliert:** Raum und Freund „Alex“ (Zufallszüge), Uhren. Die Präsentation zeigt immer die Beispielpartie.
- **Fehlt:** Engine, Abruf von Chess.com, Netzwerk. Eigene Partien haben deshalb keine Bewertung.
- Beispiel ist Morphys Opernpartie von 1858. Die Werte in `EV` und `BEST` stammen aus `https://lichess.org/api/cloud-eval`, Sicht von Weiß, je Stellung vor dem Zug.
- Brillant, Großartig und Theorie sind dort von Hand gesetzt (`SPECIAL`), die übrigen Klassen werden aus den Werten berechnet.
- Die Genauigkeit nutzt die Lichess-Formel: Gewinnchance `50 + 50 * (2 / (1 + exp(-0.00368208 * cp)) - 1)`, je Zug `103.1668 * exp(-0.04354 * Verlust) - 3.1669`. Der Mittelwert ist einfach, Lichess gewichtet zusätzlich. Die Konstanten stammen aus dem Gedächtnis und sind vor Paket 6 mit dem Lichess-Quellcode zu vergleichen.
- Die Icons im Entwurf und in `assets/icons` haben dieselben Pfade. Änderungen immer an beiden Stellen machen.

## Geprüfte Fakten

| Thema | Ergebnis am 22.12.2026 |
|---|---|
| Stockfish | 19, Tag `sf_19` vom 05.09.2026. Die GitHub-API liefert je Datei `digest` mit SHA-256 |
| Stockfish-Dateien | `stockfish-macos-universal.tar.gz`, `stockfish-linux-x86-64-universal.tar.gz`, `stockfish-linux-arm64-universal.tar.gz`, `stockfish-windows-x86-64-universal.zip`, `stockfish-windows-arm64-universal.zip`, je rund 80 MB |
| Stockfish für Handys | Android: `stockfish-android-arm64-universal.tar.gz` und `stockfish-android-armv7-neon.tar.gz`. Für iOS gibt es keine Datei |
| Qt für Handys | 6.12.1 im Qt-Archiv für Android (`arm64_v8a`, `armv7`, `x86`, `x86_64`) und iOS (Gerät und Simulator) vorhanden. iOS braucht Xcode 16 und iOS 18 oder neuer |
| PubAPI-Archiv | Felder je Partie: `url`, `uuid`, `pgn`, `time_control`, `rated`, `time_class`, `rules`, `accuracies` (nicht immer), `white` und `black` mit `rating`, `result`, `username`. Antwort mit ETag |
| Partie finden | `url` endet auf die numerische ID, das `Link`-Feld im PGN enthält dagegen die `uuid`. Beim Suchen beides vergleichen |
| Callback | `game.id`, `game.uuid`, `game.isFinished`, `game.pgnHeaders` (mit `Date`, `White`, `Black`) |
| Qt | 6.12.1 mit `wasm_singlethread` und `qtwebsockets` verfügbar, passendes Emscripten ist 5.0.5 |
| Zugklassen | Schwellen aus dem Hilfeartikel 8572705 von Chess.com |

## Getestet und nicht getestet

- **Getestet:** `next-version.sh` mit zehn Fällen (nur Doku, erstes `feat`, `fix`, Vorabversionen, inkompatible Änderung vor und nach 1.0.0 und weitere), der Push-Hook mit acht Fällen, der Entwurf in Chromium bei 1360, 900 und 375 px Breite.
- **Erster Paketbau am 22.12.2026:** Windows (samt Installation und Start), Android und Browser bauen, nur das Hochladen scheiterte am vollen Artefakt-Speicher des Kontos. Linux baut, die Prüfung des AppImage ist seitdem korrigiert, aber nicht erneut gelaufen. macOS und iPhone sind nie gestartet, GitHub hatte keinen Mac-Rechner frei.
- **Nächster Paketbau erst, wenn die App steht** (Wunsch des Nutzers, kostenloses Kontingent). Fehler der Systeme werden dann gesammelt behoben.
- **Nicht geprüft:** Entwurf in Safari und Firefox, 200 % Schriftgröße, Screenreader.

## Entscheidungen des Nutzers

**Getroffen am 22.12.2026**

- Lizenz GPL-3.0-or-later, App-Kennung `io.github.pauldoenicke.schachanalyse`
- Pull Requests nur mit günstigem Linux-Test, Pakete nur auf Auftrag und von `main`
- Einzelne Stellungen (FEN) dürfen bewertet werden, auch wenn ihre Herkunft nicht erkennbar ist. Laufende Chess.com-Partien lehnen Link und Suche ab
- Zum Testen gibt es ein iPhone, aber kein Android-Gerät. Die `.apk` wird im Emulator geprüft

**Offen**

- Weg für die Android-Entwicklerprüfung und Signaturschlüssel (vor dem ersten Android-Release)
- Ort des Raumservers (vor Paket 9) und der Browser-Version, beides auf später verschoben

## Review der Branches

Ein unabhängiger Agent ohne Vorwissen hat beide Branches am 22.12.2026 geprüft. `chore/ci-release` war ohne Blocker, `docs/plan-entwurf` hatte vier.

**Behoben und nachgetestet**

- Entwurf: neue Partie nach einer Präsentation spielbar, Präsentation endet bei offenen Partien, Namen und Tooltips für Icon-Knöpfe, Tastaturfokus auf dem Brett, Ergebnis am Ende einer PGN, Dezimalkomma, Farbwahl, PGN mit eigener Startstellung, kein Zug aus einer alten Partie, Graph nur für die Beispielpartie, SRI-Hash für `chess.js`
- Release: Fehler im Versionsskript brechen den Lauf ab, Vorabversionen zählen nicht, inkompatible Änderungen nur über `!`
- Workflows: Version über Umgebungsvariable, `shellcheck` prüft auch den Hook
- Plan: Lizenztexte liegen ab dem Paket bei, das den Baustein einführt

**Bewusst so gelassen**

- Brettkoordinaten erreichen den Kontrast aus B1 nicht und Brettfelder auf dem Handy nicht die 44 px aus B3. Beides steht als Ausnahme in den UI-Regeln, der Nutzer kann das ändern.
- Figuren bewegt man im Entwurf nur per Klick. Ziehen mit der Maus (B5) kommt in Paket 4.
- Die Werkzeuge zum Paketieren legt Paket 1 fest, siehe Plan.

## Start-Prompt für eine neue Sitzung

```text
Du übernimmst SchachAnalyse. Lies zuerst .claude/CLAUDE.md, .claude/handover.md, .claude/plan.md und .claude/ui-rules.md. Liegen die drei letzten noch nicht auf main, findest du sie auf dem Branch docs/plan-entwurf.

Arbeite die Liste „Offene Themen“ in .claude/handover.md der Reihe nach ab. Prüfe vorher, was davon schon erledigt ist. Mach selbstständig weiter, bis du etwas von mir brauchst.

Frag mich ausdrücklich, bevor du etwas nach main mergst, das Ruleset importierst, Repo-Einstellungen änderst oder mit App-Code beginnst. Bei der App bist du Orchestrator: Je Paket setzt ein Subagent um, du prüfst Diff und Tests.

Antworte auf Deutsch und beginne mit einem kurzen Überblick: was erledigt ist, was als Nächstes kommt und was du von mir brauchst.
```
