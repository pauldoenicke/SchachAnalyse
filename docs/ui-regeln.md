# UI-Regeln

Jede UI-Änderung wird gegen diese Liste geprüft. Eine Regel ist erfüllt, verletzt oder nicht betroffen. Verletzte Regeln blockieren den PR. Maßstab für Aufbau und Verhalten ist der [Entwurf](entwurf/index.html).

## Layout

| Nr. | Regel | Prüfung |
|---|---|---|
| L1 | Ab 1120 px: Seitenleiste mit Text, Brett und Panel nebeneinander | Screenshot bei 1360 × 860 |
| L2 | 981 bis 1120 px: Seitenleiste nur mit Icons, Brett und Panel nebeneinander | Screenshot bei 1024 × 768 |
| L3 | Bis 980 px, außer auf dem Handy im Querformat (H2): Brett oben, Panel darunter, Navigation unten | Screenshot bei 768 × 1024 und 375 × 812 |
| L4 | Kein seitliches Scrollen ab 360 px Breite | Inhalt ist nicht breiter als das Fenster |
| L5 | Das Brett ist immer quadratisch und mit beiden Spielerzeilen vollständig sichtbar | Screenshots aus L1 bis L3 |
| L6 | Kein Text ist abgeschnitten oder überlappt, auch bei 200 % Schriftgröße | Screenshot mit 200 % |

## Icons

| Nr. | Regel | Prüfung |
|---|---|---|
| I1 | Icons sind SVG aus `assets/icons`, nie Schriftzeichen oder Emojis | Suche im Diff |
| I2 | Das Motiv sitzt optisch mittig, das Icon mittig zur Textzeile | Screenshot in 400 % |
| I3 | Bei 20 px noch eindeutig erkennbar, die Striche berühren sich nicht | Screenshot in Originalgröße |
| I4 | Jede Zugklasse hat überall dieselbe Farbe und dasselbe Symbol | Vergleich Brett, Coach, Zugliste, Übersicht, Graph |
| I5 | Knöpfe nur mit Icon haben einen zugänglichen Namen und einen Tooltip | Accessibility-Baum |

## Lesbarkeit und Bedienung

| Nr. | Regel | Prüfung |
|---|---|---|
| B1 | Kontrast mindestens 4,5:1 für Text und 3:1 für Icons und große Schrift, in Hell und Dunkel. Ausnahme: Brettkoordinaten, denn sie folgen den Brettfarben, sind abschaltbar und jedes Feld hat einen zugänglichen Namen | Kontrast messen |
| B2 | Bedeutung hängt nie nur an der Farbe, sondern auch an Symbol oder Text | Graustufen-Screenshot |
| B3 | Bedienflächen sind mindestens 44 × 44 px groß, in Zugliste und Menüs auf dem Desktop mindestens 32 px hoch. Ausnahme: Brettfelder, sie nutzen die ganze Breite | Größe messen |
| B4 | Alles ist per Tastatur erreichbar, der Fokus ist sichtbar, Pfeiltasten blättern durch die Züge | Bedienung ohne Maus |
| B5 | Züge gehen per Klick und per Ziehen, legale Felder werden markiert | Bedientest |
| B6 | Animationen dauern höchstens 250 ms und entfallen bei reduzierter Bewegung | Systemeinstellung umschalten |
| B7 | Die Oberfläche bleibt während der Analyse bedienbar | Während der Analyse blättern |
| B8 | Letzter Zug, Auswahl, mögliche Felder, Schach sowie eigene Markierungen und Pfeile sind auf jedem Brett unterscheidbar | Screenshot je Highlight auf hellstem und dunkelstem Brett |

## Desktop

| Nr. | Regel | Prüfung |
|---|---|---|
| D1 | Jede Funktion steht im Menü, auf macOS in der Systemleiste, mit dem dort üblichen Tastenkürzel | Menüs auf allen drei Systemen |
| D2 | Das Fenster lässt sich ab 480 × 640 stufenlos skalieren, das Layout folgt L1 bis L6 | Fenster langsam ziehen |
| D3 | PGN lässt sich öffnen, speichern, ins Fenster ziehen und per Doppelklick starten | Bedientest |
| D4 | Fenstergröße, Position und letzte Partien bleiben nach einem Neustart erhalten | Neustart |
| D5 | Scharfe Darstellung bei 100, 150 und 200 % Skalierung, Dialoge sind die des Systems | Screenshots je Skalierung |

## Handy

Gilt für die Apps auf Android und iPhone und den Browser auf dem Handy. Geprüft wird bei 360 × 800 (Android), 393 × 852 (iPhone) und 412 × 915 (Android), vor einem Release auch auf einem echten Gerät.

| Nr. | Regel | Prüfung |
|---|---|---|
| H1 | Hochformat: Brett über die ganze Breite, darunter Zugliste und Coach, die wichtigsten Knöpfe unten in Daumennähe | Screenshots in allen drei Größen |
| H2 | Querformat (breiter als hoch und unter 500 px hoch): Brett und Panel nebeneinander, das Brett ist vollständig sichtbar. Beim Drehen bleiben Stellung, Zug und Eingaben erhalten | Screenshots in allen drei Größen quer, Gerät drehen |
| H3 | Jede Funktion ist per Touch erreichbar, nichts hängt an Rechtsklick, Hover oder Tastatur. Felder und Pfeile gehen über den Zeichenmodus | Bedienung nur mit dem Finger |
| H4 | Züge gehen per Tippen und per Ziehen. Beim Ziehen bleiben Figur und Zielfeld neben dem Finger erkennbar, das Brett scrollt die Seite nicht mit | Bedientest auf dem Gerät |
| H5 | Nichts liegt unter Statusleiste, Kameraausschnitt, Dynamic Island, Gestenleiste oder Bildschirmtastatur | Screenshot mit offener Tastatur |
| H6 | Die Zurück-Geste von Android und das Wischen vom linken Rand auf dem iPhone schließen zuerst Dialog oder Menü. Auf dem iPhone gibt es zusätzlich einen sichtbaren Zurück-Knopf. Aus einer laufenden Partie führt sie nur nach Rückfrage | Bedientest |
| H7 | Im Hintergrund pausiert die Analyse. Nach der Rückkehr sind Partie, Zug und Raumverbindung wieder da | App wechseln, zwei Minuten warten, zurückkehren |

## Anpassung

| Nr. | Regel | Prüfung |
|---|---|---|
| A1 | Farben, Brett und Figuren kommen aus dem Theme, nie fest aus einer Komponente | Suche nach Farbwerten im Diff |
| A2 | Jede Kombination aus Brett, Figuren und Hell/Dunkel bleibt lesbar | Screenshots mit dem hellsten und dunkelsten Brett |
| A3 | Eigene Figuren: Fehlende oder defekte Dateien werden benannt, der bisherige Satz bleibt aktiv | Test mit unvollständigem Ordner |
| A4 | Einstellungen bleiben nach einem Neustart erhalten und lassen sich zurücksetzen | Neustart |

## Texte und Zustände

| Nr. | Regel | Prüfung |
|---|---|---|
| T1 | Zahlen, Zugnamen und Begriffe sind in der gewählten Sprache einheitlich, auf Deutsch S, L, T, D, K | Sichtprüfung |
| T2 | Coach-Texte haben höchstens drei Sätze und nennen den Grund, nicht nur die Klasse | Sichtprüfung |
| T3 | Leer, lädt, offline und Fehler sind gestaltet. Fehlertexte sagen, was man tun kann | Jeden Zustand auslösen |
| T4 | Im Präsentationsmodus ist jederzeit sichtbar, wer führt und ob das eigene Brett folgt | Test mit zwei Instanzen |
| T5 | Während einer Partie gegen einen Freund ist nichts sichtbar oder erreichbar, das die Stellung bewertet, auch nicht per Menü, Tastenkürzel, Datei, „Teilen“ oder „Öffnen mit“ | Partie mit zwei Instanzen, alle Wege probieren |
| T6 | Coach und Präsentation erscheinen nur bei beendeten Partien. Sonst steht dort, warum sie fehlen | Beendete Partie, offene PGN und FEN laden |
