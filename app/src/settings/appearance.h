// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/app_theme.h"

#include <QColor>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QString>

// Everything the user can change about the look. Every change is stored immediately.
class Appearance : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(ColorMode colorMode READ colorMode WRITE setColorMode NOTIFY changed FINAL)
    Q_PROPERTY(bool dark READ isDark NOTIFY changed FINAL)
    // Theme chosen last. Board, pieces and accent can differ from it, then it counts as customized.
    Q_PROPERTY(AppTheme theme READ theme NOTIFY changed FINAL)
    Q_PROPERTY(bool customized READ isCustomized NOTIFY changed FINAL)
    Q_PROPERTY(ThemeSurfaces surfaces READ surfaces NOTIFY changed FINAL)
    Q_PROPERTY(QList<AppTheme> themes READ themes CONSTANT FINAL)
    Q_PROPERTY(QColor lightSquares READ lightSquares WRITE setLightSquares NOTIFY changed FINAL)
    Q_PROPERTY(QColor darkSquares READ darkSquares WRITE setDarkSquares NOTIFY changed FINAL)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY changed FINAL)
    Q_PROPERTY(QString pieceSet READ pieceSet WRITE setPieceSet NOTIFY changed FINAL)
    Q_PROPERTY(bool coordinates READ coordinates WRITE setCoordinates NOTIFY changed FINAL)
    // In percent
    Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY changed FINAL)

public:
    enum ColorMode { System, Light, Dark };
    Q_ENUM(ColorMode)

    explicit Appearance(QObject *parent = nullptr);

    ColorMode colorMode() const { return values_.colorMode; }
    void setColorMode(ColorMode mode) { change(&Values::colorMode, mode); }
    bool isDark() const;
    const AppTheme &theme() const;
    bool isCustomized() const;
    const ThemeSurfaces &surfaces() const { return isDark() ? theme().dark : theme().light; }
    const QList<AppTheme> &themes() const;
    QColor lightSquares() const { return values_.lightSquares; }
    void setLightSquares(const QColor &color) { change(&Values::lightSquares, color); }
    QColor darkSquares() const { return values_.darkSquares; }
    void setDarkSquares(const QColor &color) { change(&Values::darkSquares, color); }
    QColor accent() const { return values_.accent; }
    void setAccent(const QColor &color) { change(&Values::accent, color); }
    QString pieceSet() const { return values_.pieceSet; }
    void setPieceSet(const QString &id) { change(&Values::pieceSet, id); }
    bool coordinates() const { return values_.coordinates; }
    void setCoordinates(bool visible) { change(&Values::coordinates, visible); }
    int textSize() const { return values_.textSize; }
    void setTextSize(int percent) { change(&Values::textSize, percent); }

    // Sets board, pieces and accent as well. Mode, text size and coordinates stay.
    Q_INVOKABLE void applyTheme(const QString &id);
    Q_INVOKABLE void reset();

    Q_INVOKABLE QColor inkOn(const QColor &background) const;
    Q_INVOKABLE QColor withContrast(const QColor &color, const QColor &background, double minimum) const;

signals:
    void changed();

private:
    struct Values
    {
        ColorMode colorMode = System;
        QString theme;
        QColor lightSquares;
        QColor darkSquares;
        QColor accent;
        QString pieceSet;
        bool coordinates = true;
        int textSize = 100;

        bool operator==(const Values &) const = default;
    };

    static void setTheme(Values &values, const AppTheme &theme);

    template<typename T>
    void change(T Values::*member, const T &value)
    {
        Values values = values_;
        values.*member = value;
        apply(values);
    }
    void apply(const Values &values);
    void load();
    void store() const;

    Values values_;
};
