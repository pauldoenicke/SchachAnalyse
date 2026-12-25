// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "tests/connections/example_data.h"

#include <QList>
#include <QPointer>

#include <utility>

// Links within the process that find each other as soon as both know the description of the other one, like those of
// WebRTC. The network between them can fail.
class LinkNetwork
{
public:
    std::unique_ptr<connections::Link> createLink() { return std::make_unique<NetworkLink>(*this); }

    bool hasAddresses = true;
    bool hasWay = true;

    // Both sides notice at once that the connection is gone.
    void cut()
    {
        for (NetworkLink *link : QList(links_))
            link->lose();
    }
    // After any change of the network
    void connectAll()
    {
        for (NetworkLink *link : QList(links_)) {
            for (NetworkLink *other : QList(links_))
                link->connectTo(other);
        }
    }

private:
    class NetworkLink : public connections::Link
    {
    public:
        explicit NetworkLink(LinkNetwork &network) : network_(network), own_(examplePeer())
        {
            own_.iceUser = "user" + QByteArray::number(++network.created_);
            network_.links_ << this;
        }
        ~NetworkLink() override
        {
            close();
            network_.links_.removeOne(this);
        }

        void start() override
        {
            close();
            running_ = true;
            // As if the router had given it another port, so that every offer is a new one
            own_.candidates.front().port = static_cast<quint16>(own_.candidates.front().port % 60000 + 1);
            QMetaObject::invokeMethod(this, [this] {
                if (!running_)
                    return;
                if (network_.hasAddresses)
                    emit described(own_);
                else
                    emit failed(connections::PairingProblem::NoNetwork);
                network_.connectAll();
            }, Qt::QueuedConnection);
        }
        void setRemote(const connections::PeerDescription &remote) override
        {
            remote_ = remote.iceUser;
            QMetaObject::invokeMethod(this, [this] { network_.connectAll(); }, Qt::QueuedConnection);
        }
        void send(const QByteArray &message) override
        {
            QMetaObject::invokeMethod(this, [this, message, to = QPointer(other_)] {
                if (to && to->other_ == this)
                    emit to->received(message);
            }, Qt::QueuedConnection);
        }
        void close() override
        {
            running_ = false;
            if (!std::exchange(open_, false) || !other_)
                return;
            // What was sent just before still arrives.
            QMetaObject::invokeMethod(other_, [end = QPointer(other_)] {
                if (end)
                    end->lose();
            }, Qt::QueuedConnection);
            other_.clear();
        }

        void connectTo(NetworkLink *other)
        {
            const bool fits = running_ && other->running_ && remote_ == other->own_.iceUser && other->remote_ == own_.iceUser;
            if (!network_.hasWay || !fits || open_ || other->open_)
                return;
            other_ = other;
            other->other_ = this;
            open_ = other->open_ = true;
            const QPointer second(other);
            emit opened();
            if (second)
                emit second->opened();
        }
        void lose()
        {
            if (!std::exchange(open_, false))
                return;
            other_.clear();
            running_ = false;
            emit closed();
        }

    private:
        LinkNetwork &network_;
        connections::PeerDescription own_;
        QByteArray remote_;
        bool running_ = false;
        bool open_ = false;
        QPointer<NetworkLink> other_;
    };

    QList<NetworkLink *> links_;
    int created_ = 0;
};
