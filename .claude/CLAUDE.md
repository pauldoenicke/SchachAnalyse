# SchachAnalyse

Schachanalyse mit Qt 6 und C++20 für macOS, Linux, Windows, Android, iPhone und den Browser. Lizenz: GPL-3.0-or-later.

- Plan, Architektur und Arbeitspakete: [plan.md](plan.md)
- Neue Sitzung? Zuerst die Übergabe lesen: [handover.md](handover.md)
- UI-Regeln, gegen die geprüft wird: [ui-rules.md](ui-rules.md)
- Klickbarer Entwurf: [design/index.html](design/index.html)

## Arbeitsweise

- **Startfreigabe:** Der Nutzer hat die Umsetzung am 22.12.2026 freigegeben. Bei fachlichen Unklarheiten fragen und an der Stelle nicht weitermachen.
- **Orchestrator:** Die Hauptsitzung plant, verteilt und prüft. App-Code schreiben Subagents, je Arbeitspaket aus `.claude/plan.md` einer. Der Auftrag nennt Dateien, Schnittstellen, Grenzen und die Prüfung des Pakets.
- Auch umfangreiches Lesen, Recherche und die unabhängige Prüfung eines Diffs gehen an Subagents. Sie melden nur Ergebnis, Belege und offene Punkte, damit die Hauptsitzung den Überblick behält. Kleine Änderungen und einzelne Befehle macht sie selbst.
- Wer ein Paket umgesetzt hat, prüft es nicht selbst: Vor jedem PR mit App-Code liest ein zweiter Subagent ohne Vorwissen den Diff.
- Merges, Einstellungen, Freigaben und Rückfragen an den Nutzer bleiben immer bei der Hauptsitzung.
- Subagents laufen nur parallel, wenn ihre Pakete keine gemeinsamen Dateien ändern und nicht voneinander abhängen.
- Die Hauptsitzung liest jeden Diff und lässt die Tests selbst laufen, bevor ein Paket als fertig gilt.
- **Tests für das Wichtige:** Jedes Paket bringt automatische Tests für seine Kernfunktionen mit, samt Fehlerfällen. Was getestet sein muss, steht im Plan unter „Tests“. Jeder behobene Fehler bekommt einen Test, der ihn vorher zeigt. Tests für Nebensächliches sind nicht nötig.
- **Doku:** README und `docs/` enthalten nur Build, Architektur und Beschreibung des Codes, auf Englisch. Persönliches, Planung und alles zur Arbeit mit Claude gehört nach `.claude/`. Jedes Paket ergänzt `docs/architecture.md` und `docs/code.md` um seine Teile.
- Nach jedem Paket den Stand in `.claude/plan.md` und `.claude/handover.md` nachtragen, damit eine neue Sitzung dort weitermachen kann.

## Feature-Branches

- Nie direkt auf `main` arbeiten oder pushen. Einzige Ausnahme ist der allererste Commit des Repos.
- Vor jedem Push prüft `.githooks/pre-push` Absenderadressen und Zugangsdaten. In jedem neuen Klon zuerst `git config core.hooksPath .githooks` setzen. Die Prüfung nie mit `--no-verify` umgehen, sondern den Fund beheben.
- Pro Arbeitspaket ein Branch von aktuellem `main`: `feature/…`, `fix/…`, `chore/…` oder `docs/…`, in Kleinbuchstaben.
- Nach `main` geht es nur per Pull Request mit Squash-Merge, wenn `ci-ok` grün ist.
- Der PR-Titel ist ein Conventional Commit und bestimmt das Release: `feat:` erhöht Minor, `fix:` und `perf:` erhöhen Patch, `!` steht für eine inkompatible Änderung. Andere Typen lösen kein Release aus.
- **Commits, Titel und Beschreibungen von Pull Requests, Kommentare und alle Namen sind auf Englisch**, also auch Dateien, Funktionen, Variablen, Workflow-Schritte und Meldungen von Skripten. Das gilt auch für PR-Titel, denn sie werden beim Squash-Merge zur Commit-Nachricht. README und `docs/` sind ebenfalls auf Englisch, sichtbare Texte der App auf Deutsch.
- Auf Feature-Branches der App-Pakete darf die Hauptsitzung committen, pushen und Pull Requests anlegen. Jeder Merge braucht ein ausdrückliches OK des Nutzers.
- **Absenderadresse bei jedem Merge prüfen:** Vorher fragen, ob im GitHub-Konto „Keep my email addresses private“ an ist, falls das nicht bestätigt ist. Beim Merge die noreply-Adresse vorgeben: `gh pr merge <Nr> --squash --author-email <noreply-Adresse>`. Direkt danach `git fetch` und `git log origin/main -1 --format='%ae %ce'`: Autor muss die noreply-Adresse des Nutzers sein, Committer `noreply@github.com`. Steht dort eine andere Adresse, nichts weiter mergen und den Nutzer sofort informieren.

## Open Source

Das Repo wird später öffentlich, samt vollständiger Historie. Jeder Commit wird so geschrieben, als wäre es das schon.

- Keine Zugangsdaten ins Repo: keine Passwörter, Tokens, API-Schlüssel, Zertifikate, privaten Schlüssel oder `.env`-Dateien, auch nicht in Tests, Beispielen oder Logs. Sie liegen in GitHub Secrets oder lokal außerhalb des Repos.
- Commits nur mit der noreply-Adresse von GitHub. Vor dem ersten Commit in einem neuen Klon `git config user.email` prüfen und für dieses Repo setzen.
- Keine persönlichen Daten: keine privaten Adressen, lokalen Pfade oder Namen von Mitspielern. Testpartien sind historisch oder erfunden.
- Die App selbst braucht keine geheimen Schlüssel. Alles, was in der App steckt, gilt als öffentlich, auch die Adresse des Raumservers.
- Ein versehentlich eingecheckter Schlüssel gilt als bekannt: zuerst sperren und ersetzen, dann entfernen.
- Neue Abhängigkeiten nur mit GPL-3.0-kompatibler Lizenz. Lizenz und Quelle kommen in die Tabelle in `docs/architecture.md`.

## Ordner und Dateien

- Die Ordnerstruktur steht im Plan unter „Aufbau“. Neue Ordner auf oberster Ebene nur, wenn der Plan sie nennt.
- Hat ein Modul mehrere Themen, bekommt jedes einen Unterordner, zum Beispiel `core/notation/` für PGN und FEN. Einzelne Dateien brauchen keinen eigenen Unterordner.
- Eine Aufgabe je Datei, benannt nach dem, was drinsteht. Keine Sammeldateien wie `utils` oder `helpers`.
- Schachlogik, Engine, Netzwerk und Oberfläche bleiben getrennt. QML zeigt an und nimmt Eingaben entgegen, gerechnet wird in C++.
- Wird eine Datei unübersichtlich, nach Aufgaben teilen, nicht nach Zeilenzahl.

## Produktregeln

- Jede Funktion läuft auf dem Desktop, auf dem Handy und im Browser. Unterschiede liegen nur hinter den Schnittstellen `Engine` und `GameSource`.
- **Handy von Anfang an:** Jede Oberfläche wird auch für das Handy entworfen und geprüft, nicht nachträglich angepasst. Es gelten die Regeln H1 bis H7 in `.claude/ui-rules.md`. Alles, was Rechtsklick, Hover oder Tastatur braucht, hat einen gleichwertigen Weg per Touch.
- **Verteilung:** Installierbare Pakete gibt es nur über GitHub Releases, zur privaten Installation. Nichts wird in einem App-Store veröffentlicht.
- **CI-Minuten sparen:** Der Nutzer hat nur das kostenlose Kontingent. Alles, was lokal geht, läuft lokal. Vor dem Push muss `scripts/check.sh` grün sein, dann wird einmal gepusht statt in vielen Schritten. Pakete baut die Pipeline erst, wenn die App steht. Vorher lokal bauen, was unter Linux geht: AppImage, Android und Browser. Plattformfehler werden gesammelt behoben.
- **Kompilieren:** Im Pull Request übersetzt und testet die CI nur unter Linux, ohne Paket. Alle App-Pakete (`.exe`, `.dmg`, `.AppImage`, `.apk`, `.ipa`, Browser) entstehen nur, wenn der Nutzer den Workflow „Build packages“ (je System einzeln wählbar) oder „Release“ (veröffentlicht) auslöst oder ausdrücklich beauftragt, und nur von `main`.
- Jede UI-Änderung wird gegen `.claude/ui-rules.md` geprüft. Das Ergebnis mit Screenshots steht im PR.
- Keine Grafiken, Figuren, Sounds, Texte oder Marken von Chess.com ins Repo. Eigene Dateien oder solche mit GPL-kompatibler Lizenz samt Quellenangabe verwenden.
- Bei einer Partie gegen einen Freund ist die Analyse erst nach dem Ende verfügbar. Bis dahin sind Engine, Bewertungsbalken, Coach und das Laden anderer Partien in beiden Apps gesperrt.
- Den Teach-Modus (Coach und Präsentation) gibt es nur für beendete Partien. Offene Partien und reine FEN-Stellungen bekommen nur die Engine-Bewertung.
- Anfragen an Chess.com laufen nacheinander und mit Cache.
