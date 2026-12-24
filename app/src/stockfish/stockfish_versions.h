// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/engine_updater.h"

#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QUrl>

#include <memory>

class AnalysisSettings;
class GameAnalysis;

// A Stockfish on this device
class StockfishVersion
{
    Q_GADGET
    QML_VALUE_TYPE(stockfishVersion)
    Q_PROPERTY(QString id MEMBER id FINAL)
    Q_PROPERTY(QString version MEMBER version FINAL)
    Q_PROPERTY(bool bundled MEMBER bundled FINAL)
    Q_PROPERTY(QUrl source MEMBER source FINAL)
    Q_PROPERTY(QUrl license MEMBER license FINAL)

public:
    QString id;
    QString version;
    bool bundled;
    QUrl source; // code that belongs to it
    QUrl license; // its text, on this device if possible
};

// Finds newer versions of Stockfish, installs and removes them, and tells about all of it in German. Which version
// is used stays in AnalysisSettings. Only part of the desktop app.
class StockfishVersions : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY changed FINAL)
    // Something is going on that the user has asked for. A quiet search does not count.
    Q_PROPERTY(bool busy READ isWaitedFor NOTIFY changed FINAL)
    // Newer version that can be installed. Empty if there is none or nobody has looked yet
    Q_PROPERTY(QString offered READ offered NOTIFY changed FINAL)
    Q_PROPERTY(QString offeredSize READ offeredSize NOTIFY changed FINAL)
    Q_PROPERTY(QUrl offeredNews READ offeredNews NOTIFY changed FINAL)
    // What an interrupted download has left behind, empty if nothing
    Q_PROPERTY(QString downloadedSize READ downloadedSize NOTIFY changed FINAL)
    // What is going on, or what went wrong if the state is Failed
    Q_PROPERTY(QString text READ text NOTIFY textChanged FINAL)
    // Of the download, from 0 to 1
    Q_PROPERTY(double progress READ progress NOTIFY textChanged FINAL)
    Q_PROPERTY(QString lastCheckText READ lastCheckText NOTIFY changed FINAL)
    Q_PROPERTY(bool checksDaily READ checksDaily WRITE setChecksDaily NOTIFY checksDailyChanged FINAL)
    // The user has not decided yet whether to look automatically.
    Q_PROPERTY(bool asksForChecks READ asksForChecks NOTIFY checksDailyChanged FINAL)
    Q_PROPERTY(QList<StockfishVersion> versions READ versions NOTIFY versionsChanged FINAL)

public:
    enum State { Idle, Checking, Downloading, Verifying, Testing, Removing, Installed, Failed };
    Q_ENUM(State)

    // Both must outlive this object.
    StockfishVersions(AnalysisSettings *settings, GameAnalysis *analysis, QObject *parent = nullptr);
    static StockfishVersions *create(QQmlEngine *engine, QJSEngine *);
    // For the tests: another server, and what else they need
    void setSource(const UpdateSettings &source);

    State state() const { return state_; }
    bool isWaitedFor() const { return isBusy() && !quiet_; }
    bool isBusy() const { return updater_->state() != EngineUpdater::State::Idle; }
    QString offered() const { return offer_.version; }
    QString offeredSize() const;
    QUrl offeredNews() const { return releaseNotes(offer_.version); }
    QString downloadedSize() const;
    QString text() const;
    double progress() const;
    QString lastCheckText() const;
    bool checksDaily() const { return checksDaily_; }
    bool asksForChecks() const { return asksForChecks_; }
    void setChecksDaily(bool checks);
    QList<StockfishVersion> versions() const;

    Q_INVOKABLE void check();
    // Downloads and installs the offered version and then uses it.
    Q_INVOKABLE void install();
    Q_INVOKABLE void cancel();
    // Not possible for the bundled version and the chosen one
    Q_INVOKABLE void remove(const QString &id);
    // Another window may have changed something.
    Q_INVOKABLE void refresh();
    // Looks for new versions if the user wants that and the last time was more than a day ago.
    void checkIfDue();

signals:
    void changed();
    void textChanged();
    void checksDailyChanged();
    void versionsChanged();

private:
    void startCheck(bool quietly);
    // What the user wants goes first.
    void endQuietCheck();
    void setState(State state, const QString &problem = {});
    void setOffer(const Release &release);
    // Newer than everything on this device
    bool isNewest(const QString &version) const;
    void offerIfNewer(const Release &newest);
    bool isCheckDue() const;
    void handleFailure(const UpdateError &error);
    void rememberCheck();
    bool isLocked() const;

    AnalysisSettings *const settings_;
    GameAnalysis *const analysis_;
    std::unique_ptr<EngineUpdater> updater_;
    QTimer timer_;
    State state_ = Idle;
    QString problem_;
    bool searchFailed_ = false; // The problem concerns the search and not an installation.
    Release offer_;
    qint64 downloaded_ = 0;
    int percent_ = 0;
    QString installed_; // since the last action
    bool quiet_ = false; // Nobody has asked for this search.
    bool checksDaily_ = false;
    bool asksForChecks_ = true;
    QDateTime lastCheck_;
};
