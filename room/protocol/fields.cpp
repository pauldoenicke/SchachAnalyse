// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/protocol/fields.h"

#include "room/access/secret.h"

namespace room {

Fields::Fields(const QJsonValue &value) : m_object(value.toObject()), m_valid(value.isObject()) { }

QJsonValue Fields::value(QStringView name)
{
    const QJsonValue value = m_object.value(name);
    if (value.isUndefined())
        fail();
    else
        ++m_read;
    return value;
}

qint64 Fields::number(QStringView name, qint64 smallest, qint64 largest)
{
    // toInteger() returns the default for everything that is not a whole number.
    const qint64 number = value(name).toInteger(smallest - 1);
    if (number >= smallest && number <= largest)
        return number;
    fail();
    return smallest;
}

bool Fields::flag(QStringView name)
{
    const QJsonValue flag = value(name);
    if (!flag.isBool())
        fail();
    return flag.toBool();
}

QString Fields::text(QStringView name)
{
    const QJsonValue text = value(name);
    if (!text.isString())
        fail();
    return text.toString();
}

QByteArray Fields::secret(QStringView name)
{
    const QByteArray secret = text(name).toUtf8();
    if (!isSecret(secret))
        fail();
    return secret;
}

QJsonArray Fields::list(QStringView name)
{
    const QJsonValue list = value(name);
    if (!list.isArray())
        fail();
    return list.toArray();
}

} // namespace room
