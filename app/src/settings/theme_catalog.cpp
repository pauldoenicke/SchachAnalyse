// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/theme_catalog.h"

#include <QCoreApplication>

// A new theme is one more entry here. tst_themes checks its contrast in both modes.
const QList<AppTheme> &themeCatalog()
{
    static const QList<AppTheme> themes{
        {.id = "classic", .name = QCoreApplication::translate("Theme", "Klassisch"),
         .lightSquares = "#ebecd3", .darkSquares = "#769455", .accent = "#7fae4b", .pieceSet = "soft", .motif = {},
         .light = {.window = "#eceae6", .windowEnd = "#eceae6", .side = "#ffffff", .panel = "#ffffff", .raised = "#eeece8", .ink = "#23211f"},
         .dark = {.window = "#2f2d2a", .windowEnd = "#2f2d2a", .side = "#242220", .panel = "#262421", .raised = "#3a3835", .ink = "#f3f1ee"}},
        {.id = "wood", .name = QCoreApplication::translate("Theme", "Holz"),
         .lightSquares = "#ecd3ab", .darkSquares = "#ad7a50", .accent = "#d09a4a", .pieceSet = "soft", .motif = "grain",
         .light = {.window = "#ecdcc6", .windowEnd = "#dfc8a8", .side = "#fbf4e9", .panel = "#fffaf2", .raised = "#f3e7d5", .ink = "#2c1d11"},
         .dark = {.window = "#3a291c", .windowEnd = "#2a1c12", .side = "#21160e", .panel = "#281b12", .raised = "#402d20", .ink = "#f8ede0"}},
        {.id = "ocean", .name = QCoreApplication::translate("Theme", "Ozean"),
         .lightSquares = "#dcebf1", .darkSquares = "#5790ae", .accent = "#38a9c9", .pieceSet = "soft", .motif = "waves",
         .light = {.window = "#d9ebf2", .windowEnd = "#bcdbe7", .side = "#f6fcfe", .panel = "#ffffff", .raised = "#e6f1f5", .ink = "#0e2530"},
         .dark = {.window = "#143243", .windowEnd = "#0b1f2c", .side = "#0a1c27", .panel = "#0f2633", .raised = "#1d3c4d", .ink = "#e8f5fa"}},
        {.id = "forest", .name = QCoreApplication::translate("Theme", "Wald"),
         .lightSquares = "#e3e8d2", .darkSquares = "#5f8d6b", .accent = "#e0b13c", .pieceSet = "angular", .motif = "forest",
         .light = {.window = "#dfe8da", .windowEnd = "#c6d8c2", .side = "#f8fbf5", .panel = "#ffffff", .raised = "#e8efe4", .ink = "#172418"},
         .dark = {.window = "#1a2c20", .windowEnd = "#2b4532", .side = "#101c14", .panel = "#16261b", .raised = "#273d2d", .ink = "#edf5ea", .silhouette = "#15241a"}},
        {.id = "night", .name = QCoreApplication::translate("Theme", "Nacht"),
         .lightSquares = "#cdd2e8", .darkSquares = "#7580b4", .accent = "#93a0ff", .pieceSet = "angular", .motif = "stars",
         .light = {.window = "#dfe2f3", .windowEnd = "#c5cbe8", .side = "#f8f9ff", .panel = "#ffffff", .raised = "#e9ebf8", .ink = "#171a33"},
         .dark = {.window = "#151830", .windowEnd = "#0a0b18", .side = "#0a0c18", .panel = "#101225", .raised = "#23274a", .ink = "#eceefc"}},
        {.id = "sand", .name = QCoreApplication::translate("Theme", "Sand"),
         .lightSquares = "#f6ecd6", .darkSquares = "#c3a27a", .accent = "#d8704a", .pieceSet = "soft", .motif = "dunes",
         .light = {.window = "#f3e9d6", .windowEnd = "#ecd5b4", .side = "#fffbf3", .panel = "#fffdf9", .raised = "#f5ecdd", .ink = "#30261a"},
         .dark = {.window = "#382e21", .windowEnd = "#574731", .side = "#282017", .panel = "#30271c", .raised = "#4a3e2f", .ink = "#faf3e7", .silhouette = "#2d2419"}},
        {.id = "berry", .name = QCoreApplication::translate("Theme", "Beere"),
         .lightSquares = "#f3e2ec", .darkSquares = "#b0709a", .accent = "#d9588f", .pieceSet = "soft", .motif = "berries",
         .light = {.window = "#f4e0ea", .windowEnd = "#e8c6d9", .side = "#fff8fb", .panel = "#ffffff", .raised = "#f7e9f0", .ink = "#33152a"},
         .dark = {.window = "#3b1c33", .windowEnd = "#261020", .side = "#1f0d1a", .panel = "#2a1424", .raised = "#4a2741", .ink = "#fcebf5"}},
        {.id = "slate", .name = QCoreApplication::translate("Theme", "Schiefer"),
         .lightSquares = "#c9ccd0", .darkSquares = "#7b828c", .accent = "#4db3a6", .pieceSet = "angular", .motif = "facets",
         .light = {.window = "#dde1e5", .windowEnd = "#c8ced4", .side = "#f7f9fa", .panel = "#ffffff", .raised = "#e8ebee", .ink = "#1b2026"},
         .dark = {.window = "#2b3138", .windowEnd = "#1c2126", .side = "#171b1f", .panel = "#1f242a", .raised = "#343b44", .ink = "#eef1f4"}},
    };
    return themes;
}
