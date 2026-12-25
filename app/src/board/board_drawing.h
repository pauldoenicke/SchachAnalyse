// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QPointF>
#include <QQmlEngine>

// Square or arrow drawn by the user. The color is an index into the palette of the theme.
class DrawnShape
{
    Q_GADGET
    QML_VALUE_TYPE(drawnShape)
    Q_PROPERTY(int from MEMBER from FINAL)
    Q_PROPERTY(int to MEMBER to FINAL)
    Q_PROPERTY(int color MEMBER color FINAL)
    Q_PROPERTY(QList<QPointF> outline READ outline CONSTANT FINAL)
    Q_PROPERTY(QList<QPointF> slimOutline READ slimOutline CONSTANT FINAL)

public:
    int from = 0;
    int to = 0; // same as from for a marked square
    int color = 0;

    // Outline of the arrow in units of one square, seen from White with a8 at the top left.
    // The arrow of a knight move is bent.
    QList<QPointF> outline() const { return outlineOf(1); }
    // For arrows that only accompany a text
    QList<QPointF> slimOutline() const { return outlineOf(0.6); }

private:
    QList<QPointF> outlineOf(double thickness) const;
};

class BoardDrawing : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameSession provides the drawing.")
    Q_PROPERTY(QList<DrawnShape> squares READ squares NOTIFY changed FINAL)
    Q_PROPERTY(QList<DrawnShape> arrows READ arrows NOTIFY changed FINAL)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY changed FINAL)
    // The drawing belongs to someone else right now, as in a presentation. The user cannot change it.
    Q_PROPERTY(bool frozen READ isFrozen NOTIFY frozenChanged FINAL)

public:
    using QObject::QObject;

    const QList<DrawnShape> &squares() const { return squares_; }
    const QList<DrawnShape> &arrows() const { return arrows_; }
    bool isEmpty() const { return squares_.isEmpty() && arrows_.isEmpty(); }
    bool isFrozen() const { return frozen_; }
    void setFrozen(bool frozen);
    // Also while frozen
    void replace(const QList<DrawnShape> &squares, const QList<DrawnShape> &arrows);

    // Marks a square or draws an arrow. The same shape in the same color removes it again.
    Q_INVOKABLE void toggle(int from, int to, int color);
    // The same shape without adding it, to show it while drawing.
    Q_INVOKABLE DrawnShape shape(int from, int to, int color) const { return {from, to, color}; }
    Q_INVOKABLE void clear();

signals:
    void changed();
    void frozenChanged();

private:
    QList<DrawnShape> squares_;
    QList<DrawnShape> arrows_;
    bool frozen_ = false;
};
