# SchachAnalyse

Schachpartien mit Stockfish analysieren, mit Coach-Erklärungen und gemeinsam mit Freunden. Für macOS, Linux, Windows, Android, iPhone und den Browser.

**Status:** in Entwicklung, noch ohne Schachfunktionen und ohne Release. Siehe [Plan](docs/plan.md), [UI-Regeln](docs/ui-regeln.md) und [Entwurf](docs/entwurf/index.html).

## Mitarbeiten

Änderungen kommen über Feature-Branches und Pull Requests nach `main`. Die Regeln stehen in [CLAUDE.md](CLAUDE.md).

Nach dem Klonen einmal die Prüfung vor dem Push einschalten und für dieses Repo die eigene noreply-Adresse von GitHub als `user.email` setzen:

```bash
git config core.hooksPath .githooks
```

## Bauen und Testen

Nötig sind Qt 6.12, CMake ab 3.25, Ninja und ein C++20-Compiler, unter Windows MinGW-w64 15.1.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Pakete für alle Systeme baut GitHub über den Workflow „Release“, nur von Hand und nur von `main`.

## Mit Claude Code weiterarbeiten

Den geklonten Ordner in Claude Code öffnen und schreiben: „Lies CLAUDE.md und docs/plan.md und mach beim nächsten offenen Arbeitspaket weiter.“

## Einmalige GitHub-Einstellungen

1. **Eigenes Konto, vor dem ersten Merge:** unter [Settings → Emails](https://github.com/settings/emails) „Keep my email addresses private“ einschalten. Sonst kann GitHub beim Squash-Merge die echte Adresse eintragen, und der Push-Hook sieht diesen Commit nicht.
2. **Settings → Rules → Rulesets → Import a ruleset:** `.github/rulesets/main.json` wählen. Bei privaten Repos setzt GitHub Rulesets erst ab GitHub Pro durch.
3. **Settings → General → Pull Requests:** nur Squash-Merge erlauben, als Commit-Text „Pull request title“ wählen und Branches nach dem Merge löschen lassen.

## Lizenz

[GPL-3.0-or-later](LICENSE): Version 3 der GNU General Public License oder nach Wahl jede spätere Version. SchachAnalyse ist nicht mit Chess.com verbunden.
