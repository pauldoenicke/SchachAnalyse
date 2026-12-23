// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app_window.h"

#include <QDir>

// Saves pictures of the window to a folder.
class Album
{
public:
    explicit Album(const QString &folder, const GameSourceSettings &sources = AppWindow::withoutInternet(),
                   const EngineProvider &engines = AppWindow::withoutEngine()) : folder_(folder), app_(sources, engines)
    {
        folder_.mkpath(QStringLiteral("."));
        app_.open();
        QTest::mouseMove(app_.window(), {600, 850});
    }

    AppWindow &app() { return app_; }

    void setLook(Appearance::ColorMode mode, int textSize = 100)
    {
        app_.appearance()->setColorMode(mode);
        app_.appearance()->setTextSize(textSize);
    }

    QImage save(const QString &name, const QSize &size, const QString &view = QStringLiteral("analysis"))
    {
        app_.window()->setProperty("view", view);
        app_.resize(size);
        // Longer than any animation
        QTest::qWait(250);
        const QImage picture = app_.window()->grabWindow();
        picture.save(folder_.filePath(name + QStringLiteral(".png")));
        return picture;
    }

    QString path(const QString &file) const { return folder_.filePath(file); }

private:
    QDir folder_;
    AppWindow app_;
};
