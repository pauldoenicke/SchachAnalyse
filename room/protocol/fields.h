// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringView>

namespace room {

// Reads an object from a stranger. Missing, wrong and unknown fields are all noticed by isComplete().
class Fields
{
public:
    explicit Fields(const QJsonValue &value);

    bool has(QStringView name) const { return m_object.contains(name); }
    qint64 number(QStringView name, qint64 smallest, qint64 largest);
    bool flag(QStringView name);
    QString text(QStringView name);
    QByteArray secret(QStringView name);
    QJsonArray list(QStringView name);
    QJsonValue value(QStringView name);

    void fail() { m_valid = false; }
    // Were all fields as expected, and has every one been read?
    bool isComplete() const { return m_valid && m_read == m_object.size(); }

private:
    QJsonObject m_object;
    qsizetype m_read = 0;
    bool m_valid;
};

} // namespace room
