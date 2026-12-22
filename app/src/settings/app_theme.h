// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QQmlEngine>
#include <QString>

// Colors of the areas and texts of the app, once for the light and once for the dark mode.
class ThemeSurfaces
{
    Q_GADGET
    QML_VALUE_TYPE(themeSurfaces)
    Q_PROPERTY(QColor window MEMBER window FINAL)
    Q_PROPERTY(QColor windowEnd MEMBER windowEnd FINAL)
    Q_PROPERTY(QColor side MEMBER side FINAL)
    Q_PROPERTY(QColor panel MEMBER panel FINAL)
    Q_PROPERTY(QColor raised MEMBER raised FINAL)
    Q_PROPERTY(QColor ink MEMBER ink FINAL)
    Q_PROPERTY(QColor hovered READ hovered FINAL)
    Q_PROPERTY(QColor line READ line FINAL)
    Q_PROPERTY(QColor dim READ dim FINAL)
    Q_PROPERTY(QColor motif READ motif FINAL)

public:
    QColor window; // behind the board
    QColor windowEnd; // the background changes to this color towards the bottom
    QColor side; // navigation and menu
    QColor panel;
    QColor raised; // buttons on the panel
    QColor ink;
    QColor silhouette = {}; // only for landscapes, which are darker than the sky behind them

    // Shades between the colors above, so that a theme only has to define the important ones.
    QColor hovered() const;
    QColor line() const;
    QColor dim() const;
    QColor motif() const;

    bool operator==(const ThemeSurfaces &) const = default;
};

// Complete look that the user selects with one tap.
class AppTheme
{
    Q_GADGET
    QML_VALUE_TYPE(appTheme)
    Q_PROPERTY(QString id MEMBER id FINAL)
    Q_PROPERTY(QString name MEMBER name FINAL)
    Q_PROPERTY(QColor lightSquares MEMBER lightSquares FINAL)
    Q_PROPERTY(QColor darkSquares MEMBER darkSquares FINAL)
    Q_PROPERTY(QColor accent MEMBER accent FINAL)
    Q_PROPERTY(QString pieceSet MEMBER pieceSet FINAL)
    Q_PROPERTY(QString motif MEMBER motif FINAL)
    Q_PROPERTY(ThemeSurfaces light MEMBER light FINAL)
    Q_PROPERTY(ThemeSurfaces dark MEMBER dark FINAL)

public:
    QString id;
    QString name;
    QColor lightSquares;
    QColor darkSquares;
    QColor accent;
    QString pieceSet;
    QString motif; // file in assets/backdrops, empty for none
    ThemeSurfaces light;
    ThemeSurfaces dark;

    bool operator==(const AppTheme &) const = default;
};
