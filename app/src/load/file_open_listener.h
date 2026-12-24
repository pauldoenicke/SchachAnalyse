// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>

class GameLoader;

// Opens files that the system hands to the running app. Only macOS does that, for example after a double click.
// Linux and Windows start the app once more with the file as argument.
class FileOpenListener : public QObject
{
public:
    explicit FileOpenListener(GameLoader *loader);

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    GameLoader *loader_;
};
