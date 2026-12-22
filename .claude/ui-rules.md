# UI rules

Every UI change is checked against this list. A rule is met, violated or not affected. Violated rules block the PR. The benchmark for structure and behavior is the [mockup](design/index.html).

## Layout

| No. | Rule | Check |
|---|---|---|
| L1 | From 1120 px: sidebar with text, board and panel side by side | Screenshot at 1360 × 860 |
| L2 | 981 to 1120 px: sidebar with icons only, board and panel side by side | Screenshot at 1024 × 768 |
| L3 | Up to 980 px, except on the phone in landscape (H2): board on top, panel below, navigation at the bottom | Screenshot at 768 × 1024 and 375 × 812 |
| L4 | No sideways scrolling from 360 px width | Content is not wider than the window |
| L5 | The board is always square and fully visible with both player rows | Screenshots from L1 to L3 |
| L6 | No text is cut off or overlaps, even at 200 % font size | Screenshot at 200 % |

## Icons

| No. | Rule | Check |
|---|---|---|
| I1 | Icons are SVG from `assets/icons`, never font characters or emojis | Search in the diff |
| I2 | The motif sits visually in the center, the icon in the center of the text line | Screenshot at 400 % |
| I3 | Still clearly recognizable at 20 px, the strokes do not touch | Screenshot at original size |
| I4 | Every move classification has the same color and the same symbol everywhere | Compare board, coach, move list, overview, graph |
| I5 | Buttons with only an icon have an accessible name and a tooltip | Accessibility tree |

## Readability and operation

| No. | Rule | Check |
|---|---|---|
| B1 | Contrast of at least 4.5:1 for text and 3:1 for icons and large text, in light and dark. Exception: board coordinates, because they follow the board colors, can be switched off, and every square has an accessible name | Measure contrast |
| B2 | Meaning never depends on color alone, but also on a symbol or text | Grayscale screenshot |
| B3 | Controls are at least 44 × 44 px, in the move list and menus on the desktop at least 32 px high. Exception: board squares, they use the whole width | Measure size |
| B4 | Everything can be reached by keyboard, the focus is visible, arrow keys page through the moves | Operation without a mouse |
| B5 | Moves work by click and by dragging, legal squares are marked | Operation test |
| B6 | Animations last at most 250 ms and are omitted with reduced motion | Switch the system setting |
| B7 | The user interface stays usable during the analysis | Page through the moves during the analysis |
| B8 | Last move, selection, possible squares, check, and own markings and arrows can be told apart on every board | Screenshot per highlight on the lightest and darkest board |

## Desktop

| No. | Rule | Check |
|---|---|---|
| D1 | Every function is in the menu, on macOS in the system bar, with the shortcut that is usual there | Menus on all three systems |
| D2 | The window can be scaled continuously from 480 × 640, the layout follows L1 to L6 | Drag the window slowly |
| D3 | PGN can be opened, saved, dragged into the window and started by double click | Operation test |
| D4 | Window size, position and last games are kept after a restart | Restart |
| D5 | Sharp display at 100, 150 and 200 % scaling, dialogs are the ones of the system | Screenshots per scaling |

## Phone

Applies to the apps on Android and iPhone and to the browser on the phone. Checked at 360 × 800 (Android), 393 × 852 (iPhone) and 412 × 915 (Android), before a release also on a real device.

| No. | Rule | Check |
|---|---|---|
| H1 | Portrait: board across the whole width, below it move list and coach, the most important buttons at the bottom within thumb reach | Screenshots in all three sizes |
| H2 | Landscape (wider than high and under 500 px high): board and panel side by side, the board is fully visible. When rotating, position, move and inputs are kept | Screenshots in all three sizes in landscape, rotate the device |
| H3 | Every function can be reached by touch, nothing depends on right click, hover or keyboard. Squares and arrows work through the drawing mode | Operation with the finger only |
| H4 | Moves work by tapping and by dragging. While dragging, the piece and the target square stay visible next to the finger, the board does not scroll the page | Operation test on the device |
| H5 | Nothing lies under the status bar, camera cutout, Dynamic Island, gesture bar or on-screen keyboard | Screenshot with the keyboard open |
| H6 | The back gesture of Android and the swipe from the left edge on the iPhone first close a dialog or menu. On the iPhone there is also a visible back button. From a running game, it leads away only after a confirmation | Operation test |
| H7 | In the background, the analysis pauses. After returning, game, move and room connection are back | Switch apps, wait two minutes, return |

## Customization

| No. | Rule | Check |
|---|---|---|
| A1 | Colors, board and pieces come from the theme, never hard-coded in a component | Search for color values in the diff |
| A2 | Every combination of board, pieces and light/dark stays readable | Screenshots with the lightest and darkest board |
| A3 | Own pieces: missing or broken files are named, the previous set stays active | Test with an incomplete folder |
| A4 | Settings are kept after a restart and can be reset | Restart |

## Texts and states

| No. | Rule | Check |
|---|---|---|
| T1 | Numbers, move names and terms are consistent in the chosen language, in German S, L, T, D, K | Visual check |
| T2 | Coach texts have at most three sentences and give the reason, not only the classification | Visual check |
| T3 | Empty, loading, offline and error are designed. Error texts say what one can do | Trigger every state |
| T4 | In presentation mode, it is visible at all times who leads and whether the own board follows | Test with two instances |
| T5 | During a game against a friend, nothing that evaluates the position is visible or reachable, not even through a menu, shortcut, file, "Share" or "Open with" | Game with two instances, try all ways |
| T6 | Coach and presentation appear only for finished games. Otherwise, it says there why they are missing | Load a finished game, an open PGN and a FEN |
