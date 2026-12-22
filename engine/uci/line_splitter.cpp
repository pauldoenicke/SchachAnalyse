// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/line_splitter.h"

QStringList LineSplitter::add(const QByteArray &data)
{
    QStringList lines;
    qsizetype begin = 0;
    while (begin < data.size()) {
        const qsizetype end = data.indexOf('\n', begin);
        const qsizetype length = (end < 0 ? data.size() : end) - begin;
        if (m_tooLong || m_rest.size() + length > maximumLength) {
            m_tooLong = true;
            m_rest.clear();
        } else {
            m_rest.append(QByteArrayView(data).sliced(begin, length));
        }
        if (end < 0)
            break;
        if (!m_tooLong)
            lines.append(QString::fromUtf8(m_rest).trimmed()); // Windows ends lines with \r\n.
        m_rest.clear();
        m_tooLong = false;
        begin = end + 1;
    }
    return lines;
}
