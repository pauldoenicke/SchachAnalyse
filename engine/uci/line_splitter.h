// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QStringList>

// Assembles lines from chunks of data. Drops overlong lines so that a broken engine cannot fill
// the memory.
class LineSplitter
{
public:
    static constexpr qsizetype maximumLength = 64 * 1024;

    QStringList add(const QByteArray &data);

private:
    QByteArray m_rest;
    bool m_tooLong = false;
};
