# SchachAnalyse

Schachanalyse mit Qt 6 und C++20 für macOS, Linux, Windows und den Browser. Lizenz: GPL-3.0.

- Plan, Architektur und Arbeitspakete: [docs/plan.md](docs/plan.md)
- Neue Sitzung? Zuerst die Übergabe lesen: [docs/uebergabe.md](docs/uebergabe.md)
- UI-Regeln, gegen die geprüft wird: [docs/ui-regeln.md](docs/ui-regeln.md)
- Klickbarer Entwurf: [docs/entwurf/index.html](docs/entwurf/index.html)

## Arbeitsweise

- **Startfreigabe:** App-Code erst schreiben, wenn der Nutzer den Start ausdrücklich freigibt.
- **Orchestrator:** Die Hauptsitzung plant, verteilt und prüft. App-Code schreiben Subagents, je Arbeitspaket aus `docs/plan.md` einer. Der Auftrag nennt Dateien, Schnittstellen, Grenzen und die Prüfung des Pakets.
- Subagents laufen nur parallel, wenn ihre Pakete keine gemeinsamen Dateien ändern und nicht voneinander abhängen.
- Die Hauptsitzung liest jeden Diff und lässt die Tests selbst laufen, bevor ein Paket als fertig gilt.
- Nach jedem Paket den Stand in `docs/plan.md` und `docs/uebergabe.md` nachtragen, damit eine neue Sitzung dort weitermachen kann.

## Feature-Branches

- Nie direkt auf `main` arbeiten oder pushen. Einzige Ausnahme ist der allererste Commit des Repos.
- Vor jedem Push prüft `.githooks/pre-push` Absenderadressen und Zugangsdaten. In jedem neuen Klon zuerst `git config core.hooksPath .githooks` setzen. Die Prüfung nie mit `--no-verify` umgehen, sondern den Fund beheben.
- Pro Arbeitspaket ein Branch von aktuellem `main`: `feature/…`, `fix/…`, `chore/…` oder `docs/…`, in Kleinbuchstaben.
- Nach `main` geht es nur per Pull Request mit Squash-Merge, wenn `ci-ok` und `pr-regeln` grün sind.
- Der PR-Titel ist ein Conventional Commit und bestimmt das Release: `feat:` erhöht Minor, `fix:` und `perf:` erhöhen Patch, `!` steht für eine inkompatible Änderung. Andere Typen lösen kein Release aus.
- Commit und Push nur auf ausdrückliches OK des Nutzers.
- **Absenderadresse bei jedem Merge prüfen:** Vorher fragen, ob im GitHub-Konto „Keep my email addresses private“ an ist, falls das nicht bestätigt ist. Beim Merge die noreply-Adresse vorgeben: `gh pr merge <Nr> --squash --author-email <noreply-Adresse>`. Direkt danach `git fetch` und `git log origin/main -1 --format='%ae %ce'`: Autor muss die noreply-Adresse des Nutzers sein, Committer `noreply@github.com`. Steht dort eine andere Adresse, nichts weiter mergen und den Nutzer sofort informieren.

## Open Source

Das Repo wird später öffentlich, samt vollständiger Historie. Jeder Commit wird so geschrieben, als wäre es das schon.

- Keine Zugangsdaten ins Repo: keine Passwörter, Tokens, API-Schlüssel, Zertifikate, privaten Schlüssel oder `.env`-Dateien, auch nicht in Tests, Beispielen oder Logs. Sie liegen in GitHub Secrets oder lokal außerhalb des Repos.
- Commits nur mit der noreply-Adresse von GitHub. Vor dem ersten Commit in einem neuen Klon `git config user.email` prüfen und für dieses Repo setzen.
- Keine persönlichen Daten: keine privaten Adressen, lokalen Pfade oder Namen von Mitspielern. Testpartien sind historisch oder erfunden.
- Die App selbst braucht keine geheimen Schlüssel. Alles, was in der App steckt, gilt als öffentlich, auch die Adresse des Raumservers.
- Ein versehentlich eingecheckter Schlüssel gilt als bekannt: zuerst sperren und ersetzen, dann entfernen.
- Neue Abhängigkeiten nur mit GPL-3.0-kompatibler Lizenz. Lizenz und Quelle kommen in die Tabelle in `docs/plan.md`.

## Produktregeln

- Jede Funktion läuft auf dem Desktop und im Browser. Unterschiede liegen nur hinter den Schnittstellen `Engine` und `GameSource`.
- Jede UI-Änderung wird gegen `docs/ui-regeln.md` geprüft. Das Ergebnis mit Screenshots steht im PR.
- Keine Grafiken, Figuren, Sounds, Texte oder Marken von Chess.com ins Repo. Eigene Dateien oder solche mit GPL-kompatibler Lizenz samt Quellenangabe verwenden.
- Bei einer Partie gegen einen Freund ist die Analyse erst nach dem Ende verfügbar. Bis dahin sind Engine, Bewertungsbalken, Coach und das Laden anderer Partien in beiden Apps gesperrt.
- Den Teach-Modus (Coach und Präsentation) gibt es nur für beendete Partien. Offene Partien und reine FEN-Stellungen bekommen nur die Engine-Bewertung.
- Anfragen an Chess.com laufen nacheinander und mit Cache.
