// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/game_analysis.h"
#include "board/board_model.h"
#include "game/move_path.h"

#include <QObject>
#include <QPointer>
#include <QPointingDevice>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTimer>

class QTouchEvent;

// The position after a move of a line, for the small board next to it. The board of the game stays as it is.
//
// The moves are items with a property "path" of the type MovePath. One of them at a time is the source.
class MovePreview : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(BoardModel *board READ board CONSTANT FINAL)
    // The move whose position is shown, null if there is nothing to show
    Q_PROPERTY(QQuickItem *source READ source NOTIFY sourceChanged FINAL)
    // Was it a finger that used the window last, and not the mouse?
    Q_PROPERTY(bool touched READ touched NOTIFY touchedChanged FINAL)

public:
    // Both must outlive this object.
    MovePreview(const GameSession *session, const GameAnalysis *analysis, QObject *parent = nullptr);
    static MovePreview *create(QQmlEngine *engine, QJSEngine *);

    BoardModel *board() { return &board_; }
    QQuickItem *source() const { return source_; }
    bool touched() const { return touched_; }

    // The mouse is on this move. Waits a moment, unless another move is already shown.
    Q_INVOKABLE void point(QQuickItem *move);
    Q_INVOKABLE void show(QQuickItem *move);
    // Waits a moment as well, because the next move is usually not far.
    Q_INVOKABLE void leave(QQuickItem *move);
    // The path of this move is another one now.
    Q_INVOKABLE void refresh(QQuickItem *move);
    // A finger rests on this move. From now on it no longer scrolls, but chooses moves until close(). A second finger
    // ends that, and nothing is played.
    Q_INVOKABLE void hold(QQuickItem *move);
    // The finger that holds this move is here, in its coordinates.
    Q_INVOKABLE void drag(QQuickItem *held, double x, double y);
    Q_INVOKABLE void close();

signals:
    void sourceChanged();
    void touchedChanged();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void setSource(QQuickItem *move);
    void setTouched(bool touched);
    // Is this touch of no concern to the window?
    bool withholds(QObject *window, const QTouchEvent &event);
    void cancelTouch(QObject *window);

    const GameSession *const session_;
    const GameAnalysis *const analysis_;
    BoardModel board_;
    QPointer<QQuickItem> source_;
    QPointer<QQuickItem> next_;
    bool touched_ = false;
    QPointer<const QPointingDevice> touchScreen_; // of the last touch
    int fingers_ = 0;
    bool holding_ = false; // A finger is choosing.
    bool cancelled_ = false; // Nothing counts until every finger is lifted.
    QTimer opening_;
    QTimer closing_;
};
