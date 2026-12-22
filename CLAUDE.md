# SchachAnalyse

Schachanalyse mit Qt 6 und C++20 für macOS, Linux, Windows und den Browser. Lizenz: GPL-3.0.

- Plan, Architektur und Arbeitspakete: [docs/plan.md](docs/plan.md)
- UI-Regeln, gegen die geprüft wird: [docs/ui-regeln.md](docs/ui-regeln.md)
- Klickbarer Entwurf: [docs/entwurf/index.html](docs/entwurf/index.html)

## Arbeitsweise

- **Startfreigabe:** App-Code erst schreiben, wenn der Nutzer den Start ausdrücklich freigibt.
- **Orchestrator:** Die Hauptsitzung plant, verteilt und prüft. App-Code schreiben Subagents, je Arbeitspaket aus `docs/plan.md` einer. Der Auftrag nennt Dateien, Schnittstellen, Grenzen und die Prüfung des Pakets.
- Subagents laufen nur parallel, wenn ihre Pakete keine gemeinsamen Dateien ändern und nicht voneinander abhängen.
- Die Hauptsitzung liest jeden Diff und lässt die Tests selbst laufen, bevor ein Paket als fertig gilt.
- Nach jedem Paket den Stand in `docs/plan.md` nachtragen, damit eine neue Sitzung dort weitermachen kann.

## Feature-Branches

- Nie direkt auf `main` arbeiten oder pushen. Einzige Ausnahme ist der allererste Commit des Repos.
- Vor jedem Push prüft `.githooks/pre-push` Absenderadressen und Zugangsdaten. In jedem neuen Klon zuerst `git config core.hooksPath .githooks` setzen. Die Prüfung nie mit `--no-verify` umgehen, sondern den Fund beheben.
- Pro Arbeitspaket ein Branch von aktuellem `main`: `feature/…`, `fix/…`, `chore/…` oder `docs/…`, in Kleinbuchstaben.
- Nach `main` geht es nur per Pull Request mit Squash-Merge, wenn `ci-ok` und `pr-regeln` grün sind.
- Der PR-Titel ist ein Conventional Commit und bestimmt das Release: `feat:` erhöht Minor, `fix:` und `perf:` erhöhen Patch, `!` steht für eine inkompatible Änderung. Andere Typen lösen kein Release aus.
- Commit und Push nur auf ausdrückliches OK des Nutzers.

## Produktregeln

- Jede Funktion läuft auf dem Desktop und im Browser. Unterschiede liegen nur hinter den Schnittstellen `Engine` und `GameSource`.
- Jede UI-Änderung wird gegen `docs/ui-regeln.md` geprüft. Das Ergebnis mit Screenshots steht im PR.
- Keine Grafiken, Figuren, Sounds, Texte oder Marken von Chess.com ins Repo. Eigene Dateien oder solche mit GPL-kompatibler Lizenz samt Quellenangabe verwenden.
- Während einer Partie gegen einen Freund ist die Engine für beide gesperrt.
- Anfragen an Chess.com laufen nacheinander und mit Cache.
