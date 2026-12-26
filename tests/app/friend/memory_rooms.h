// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "friend/room_way.h"
#include "room/access/secret.h"
#include "room/host/room_host.h"
#include "tests/room/memory_connection.h"

#include <QHash>
#include <QRegularExpression>

#include <map>

// Rooms within the process, with simulated time and failures. A second way into a room, which is quite different from
// the one of the app: the friend enters a short code, nothing has to come back, and there is nothing to set.
class MemoryRooms
{
public:
    ~MemoryRooms() { hosts_.clear(); }

    // The same for all apps
    RoomWays ways()
    {
        return {
            .create = [this](const room::RoomTerms &terms, room::TimeSource &) { return std::make_unique<Host>(*this, terms); },
            .join = [this](const QByteArray &secret, room::TimeSource &) { return std::make_unique<Guest>(*this, secret); },
            .invitationLabel = [] { return QStringLiteral("Code deines Freundes"); },
            .settings = {},
            .recognizes = [](const QString &text) { return !codeIn(text).isEmpty(); },
            .time = std::shared_ptr<room::TimeSource>(&time, [](room::TimeSource *) { }),
        };
    }

    // The connection to the friend breaks. It can be made again unless reachable is false.
    void cut()
    {
        if (guestLine)
            guestLine->cut();
    }

    QString newestSecret() const { return QString::fromLatin1(newest_); }
    QString newestCode() const { return codes_.key(newest_); }
    // Leads nowhere
    static QString unknownCode() { return QStringLiteral("XXX-XXX"); }

    SimulatedTime time;
    bool reachable = true;
    int wakeUps = 0; // of all ways
    std::shared_ptr<MemoryLine> guestLine; // the newest one

private:
    static QString codeIn(const QString &text)
    {
        static const QRegularExpression code(QStringLiteral(R"(\b[A-Z0-9]{3}-[A-Z0-9]{3}\b)"));
        return code.match(text).captured();
    }

    class Host : public RoomWay
    {
    public:
        Host(MemoryRooms &rooms, const room::RoomTerms &terms)
            : rooms_(rooms), secret_(room::createSecret()), host_(terms, secret_, rooms.time)
        {
            rooms.hosts_[secret_] = this;
            rooms.newest_ = secret_;
            code_ = QStringLiteral("K7P-%1").arg(++rooms.created_, 3, 10, QChar(u'0'));
            rooms.codes_.insert(code_, secret_);
        }
        ~Host() override
        {
            rooms_.hosts_.erase(secret_);
            if (friend_)
                friend_->disconnect(this);
        }

        void start() override
        {
            QMetaObject::invokeMethod(this, [this] { emit found(secret_); }, Qt::QueuedConnection);
        }
        QList<RoomStep> steps(bool) const override
        {
            if (isConnected())
                return {};
            return {{RoomStep::PassOn, QStringLiteral("Nenne deinem Freund diesen Code."), QStringLiteral("Code"), QStringLiteral("Code kopieren")}};
        }
        QString outgoing() const override { return isConnected() ? QString() : code_; }
        QDateTime expires() const override { return {}; }
        bool expectsText() const override { return false; }
        QString enter(const QString &) override { return QStringLiteral("Hier wird nichts gebraucht."); }
        void wakeUp() override { ++rooms_.wakeUps; }
        bool isConnected() const override { return !friend_.isNull(); }
        std::unique_ptr<room::Connection> dial() override { return rooms_.connectTo(this, false); }

        void welcome(std::unique_ptr<room::Connection> connection, bool isFriend)
        {
            if (isFriend) {
                friend_ = connection.get();
                connect(friend_, &room::Connection::lost, this, [this, lost = connection.get()] {
                    if (friend_ != lost)
                        return;
                    friend_.clear();
                    emit changed();
                });
            }
            host_.add(std::move(connection));
            emit changed();
        }

    private:
        MemoryRooms &rooms_;
        QString code_;
        const QByteArray secret_;
        room::RoomHost host_;
        QPointer<room::Connection> friend_;
    };

    class Guest : public RoomWay
    {
    public:
        Guest(MemoryRooms &rooms, const QByteArray &secret) : rooms_(rooms), secret_(secret) { }
        ~Guest() override
        {
            if (connection_)
                connection_->disconnect(this);
        }

        void start() override { }
        QList<RoomStep> steps(bool returns) const override
        {
            if (isConnected_ || !returns)
                return {};
            return {{RoomStep::Enter, QStringLiteral("Gib den Code noch einmal ein."), QStringLiteral("Code deines Freundes")}};
        }
        QString outgoing() const override { return {}; }
        QDateTime expires() const override { return {}; }
        bool expectsText() const override { return !isConnected_; }
        QString enter(const QString &text) override
        {
            if (codeIn(text).isEmpty())
                return QStringLiteral("Das ist kein Code.");
            // As if somebody had looked it up
            const QByteArray secret = rooms_.codes_.value(codeIn(text), QByteArray(32, 'x'));
            if (!secret_.isEmpty() && secret != secret_)
                return QStringLiteral("Das ist ein anderer Raum.");
            secret_ = secret;
            isInvited_ = true;
            QMetaObject::invokeMethod(this, [this] { emit found(secret_); }, Qt::QueuedConnection);
            return {};
        }
        void wakeUp() override { ++rooms_.wakeUps; }
        bool isConnected() const override { return isConnected_; }
        std::unique_ptr<room::Connection> dial() override
        {
            const auto host = rooms_.hosts_.find(secret_);
            Host *target = rooms_.reachable && isInvited_ && host != rooms_.hosts_.end() ? host->second : nullptr;
            std::unique_ptr<room::Connection> connection = rooms_.connectTo(target, true);
            connection_ = connection.get();
            setConnected(false);
            connect(connection_, &room::Connection::opened, this, [this] { setConnected(true); });
            connect(connection_, &room::Connection::lost, this, [this, lost = connection.get()] {
                if (connection_ == lost)
                    setConnected(false);
            });
            return connection;
        }

    private:
        void setConnected(bool connected)
        {
            isConnected_ = connected;
            emit changed();
        }

        MemoryRooms &rooms_;
        QByteArray secret_;
        bool isInvited_ = false;
        bool isConnected_ = false;
        QPointer<room::Connection> connection_;
    };

    std::unique_ptr<room::Connection> connectTo(Host *host, bool isFriend)
    {
        const auto line = std::make_shared<MemoryLine>(time);
        if (isFriend)
            guestLine = line;
        std::unique_ptr<room::Connection> connection = line->createEnd(0);
        if (host) {
            line->open(0, [host = QPointer(host), line = std::weak_ptr(line), isFriend] {
                if (host)
                    host->welcome(line.lock()->createEnd(1), isFriend);
            });
        } else {
            line->cut();
        }
        return connection;
    }

    std::map<QByteArray, Host *> hosts_;
    QByteArray newest_;
    QHash<QString, QByteArray> codes_;
    int created_ = 0;
};
