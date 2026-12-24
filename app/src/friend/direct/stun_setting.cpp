// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/stun_setting.h"

#include <QRegularExpression>
#include <QSettings>

#include <optional>

namespace {

const auto kServerKey = QStringLiteral("friend/stunServer");

struct Address
{
    QString host;
    quint16 port;
};

std::optional<Address> read(const QString &server)
{
    static const QRegularExpression form(QStringLiteral(R"(^([a-z0-9](?:[a-z0-9.-]{0,251}[a-z0-9])?)(?::(\d{1,5}))?$)"),
                                         QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = form.match(server.trimmed());
    const uint port = match.hasCaptured(2) ? match.captured(2).toUInt() : connections::WebRtcSettings().stunPort;
    if (!match.hasMatch() || port == 0 || port > 65535)
        return std::nullopt;
    return Address{match.captured(1), static_cast<quint16>(port)};
}

} // namespace

connections::WebRtcSettings StunSetting::stored()
{
    connections::WebRtcSettings settings;
    const QVariant stored = QSettings().value(kServerKey);
    if (!stored.isValid())
        return settings;
    const std::optional<Address> address = read(stored.toString());
    settings.stunHost = address ? address->host : QString();
    settings.stunPort = address ? address->port : settings.stunPort;
    return settings;
}

QString StunSetting::server() const
{
    return QSettings().value(kServerKey, standard()).toString();
}

QString StunSetting::standard() const
{
    const connections::WebRtcSettings settings;
    return QStringLiteral("%1:%2").arg(settings.stunHost).arg(settings.stunPort);
}

QString StunSetting::problem(const QString &server) const
{
    if (server.trimmed().isEmpty() || read(server))
        return {};
    return tr("So kann kein Server heißen. Gib nur seinen Namen ein, bei Bedarf mit Doppelpunkt und Port, zum Beispiel %1.").arg(standard());
}

void StunSetting::setServer(const QString &server)
{
    if (!problem(server).isEmpty())
        return;
    QSettings().setValue(kServerKey, server.trimmed());
    emit changed();
}

void StunSetting::reset()
{
    QSettings().remove(kServerKey);
    emit changed();
}
