// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QTranslator>

// The names in the menu that macOS gives every app. Qt moves our entries for the settings and for quitting there if it
// recognizes their names, and only knows the English ones by itself.
class MacMenuNames : public QTranslator
{
    Q_OBJECT

public:
    MacMenuNames();

    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *source, const char *disambiguation, int n) const override;

private:
    QHash<QByteArray, QString> recognized_; // beginnings of our entries
    QHash<QByteArray, QString> shown_;
};
