// SPDX-License-Identifier: GPL-3.0-or-later
#include "stockfish/stockfish_versions.h"

#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "engine/uci/installed_engines.h"
#include "stockfish/update_error_text.h"

#include <QLocale>
#include <QSettings>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace {

const auto kDailyKey = QStringLiteral("stockfish/checksDaily");
const auto kLastCheckKey = QStringLiteral("stockfish/lastCheck");
const auto kOfferKey = QStringLiteral("stockfish/offer");
constexpr auto kFirstCheck = 10s; // The start of the app comes first.
constexpr auto kPause = 1h;

QString megabytes(qint64 bytes)
{
    return QLocale(QLocale::German).toString((bytes + 500'000) / 1'000'000);
}

} // namespace

StockfishVersions *StockfishVersions::create(QQmlEngine *engine, QJSEngine *)
{
    return new StockfishVersions(engine->singletonInstance<AnalysisSettings *>("SchachAnalyse", "AnalysisSettings"),
                                 engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis"));
}

StockfishVersions::StockfishVersions(AnalysisSettings *settings, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), settings_(settings), analysis_(analysis)
{
    const QSettings stored;
    asksForChecks_ = !stored.contains(kDailyKey);
    checksDaily_ = stored.value(kDailyKey, false).toBool();
    lastCheck_ = stored.value(kLastCheckKey).toDateTime();
    setSource({});
    // What the last search has found stays, because the next one may be a day away.
    const QStringList offer = stored.value(kOfferKey).toStringList();
    if (offer.size() == 3 && isEngineVersion(offer[0])) {
        const Release release{offer[0], offer[1].toLongLong(), QByteArray::fromHex(offer[2].toLatin1())};
        if (release.isComplete())
            offerIfNewer(release);
    }

    connect(settings_, &AnalysisSettings::enginesChanged, this, &StockfishVersions::versionsChanged);
    connect(settings_, &AnalysisSettings::engineChanged, this, [this] {
        if (state_ == Installed)
            setState(Idle); // It says that the new version is used.
    });
    connect(analysis_, &GameAnalysis::lockedChanged, this, [this] {
        // No engine during a game against a friend, not even for a trial. What has been downloaded stays.
        if (isLocked())
            cancel();
    });
    connect(&timer_, &QTimer::timeout, this, [this] {
        timer_.start(kPause);
        checkIfDue();
    });
    timer_.start(kFirstCheck);
}

void StockfishVersions::setSource(const UpdateSettings &source)
{
    updater_ = std::make_unique<EngineUpdater>(source);
    connect(updater_.get(), &EngineUpdater::stateChanged, this, [this] {
        switch (updater_->state()) {
        case EngineUpdater::State::Idle: break; // How it ended follows.
        case EngineUpdater::State::Checking:
            if (!quiet_)
                setState(Checking);
            break;
        case EngineUpdater::State::Downloading: setState(Downloading); break;
        case EngineUpdater::State::Verifying: setState(Verifying); break;
        case EngineUpdater::State::Testing: setState(Testing); break;
        case EngineUpdater::State::Removing: setState(Removing); break;
        }
    });
    connect(updater_.get(), &EngineUpdater::progressed, this, [this](qint64 bytes) {
        downloaded_ = bytes;
        const int percent = static_cast<int>(progress() * 100);
        if (percent != std::exchange(percent_, percent))
            emit textChanged();
    });
    connect(updater_.get(), &EngineUpdater::checked, this, [this](const Release &newest) {
        rememberCheck();
        const Release before = offer_;
        setOffer({});
        const bool installable = newest.isComplete();
        if (installable)
            offerIfNewer(newest);
        const bool quiet = std::exchange(quiet_, false);
        using enum UpdateError::Code;
        if (!installable && isNewest(newest.version) && !quiet)
            setState(Failed, updateErrorText({newest.size > 0 ? NoChecksum : NoFile}, newest.version));
        else if (quiet && offer_ == before && !searchFailed_)
            setState(state_, problem_); // What it says is still true.
        else
            setState(Idle);
    });
    connect(updater_.get(), &EngineUpdater::installed, this, [this](const QString &version) {
        setOffer({});
        installed_ = version;
        refresh();
        settings_->setEngine(version);
        setState(Installed);
    });
    connect(updater_.get(), &EngineUpdater::removed, this, [this] {
        refresh();
        setState(Idle);
    });
    connect(updater_.get(), &EngineUpdater::removalFailed, this, [this](const QString &version) {
        refresh();
        setState(Failed, tr("Stockfish %1 lässt sich nicht entfernen. Schließe andere Fenster von SchachAnalyse und versuche es noch "
                            "einmal.").arg(version));
    });
    connect(updater_.get(), &EngineUpdater::failed, this, &StockfishVersions::handleFailure);
}

QString StockfishVersions::offeredSize() const
{
    return tr("%1 MB").arg(megabytes(offer_.size));
}

QString StockfishVersions::downloadedSize() const
{
    const qint64 bytes = offer_.version.isEmpty() ? 0 : updater_->downloadedBytes(offer_);
    return bytes > 0 ? tr("%1 MB").arg(megabytes(bytes)) : QString();
}

QString StockfishVersions::text() const
{
    switch (state_) {
    case Checking: return tr("SchachAnalyse sucht auf GitHub nach neuen Versionen.");
    case Downloading:
        return tr("Stockfish %1 wird geladen, %2 von %3 MB.").arg(offer_.version, megabytes(downloaded_), megabytes(offer_.size));
    case Verifying: return tr("Stockfish %1 wird geprüft und entpackt.").arg(offer_.version);
    case Testing: return tr("Stockfish %1 rechnet zur Probe.").arg(offer_.version);
    case Removing: return tr("Die Version wird entfernt.");
    case Installed: return tr("Stockfish %1 ist installiert und wird jetzt verwendet.").arg(installed_);
    case Failed: return problem_;
    case Idle: break;
    }
    if (!offer_.version.isEmpty()) {
        const QString started = downloadedSize();
        return started.isEmpty() ? tr("Stockfish %1 ist verfügbar.").arg(offer_.version)
                                 : tr("Stockfish %1 ist verfügbar. %2 von %3 sind schon geladen.").arg(offer_.version, started, offeredSize());
    }
    return lastCheck_.isValid() ? tr("Du hast die neueste Version.") : tr("SchachAnalyse hat noch nicht nach neuen Versionen gesucht.");
}

double StockfishVersions::progress() const
{
    return offer_.size > 0 ? static_cast<double>(downloaded_) / static_cast<double>(offer_.size) : 0;
}

QString StockfishVersions::lastCheckText() const
{
    return lastCheck_.isValid()
        ? tr("Zuletzt gesucht am %1 Uhr.").arg(QLocale(QLocale::German).toString(lastCheck_.toLocalTime(), QStringLiteral("d. MMMM yyyy 'um' HH:mm")))
        : QString();
}

void StockfishVersions::setChecksDaily(bool checks)
{
    if (!asksForChecks_ && checks == checksDaily_)
        return;
    asksForChecks_ = false;
    checksDaily_ = checks;
    QSettings().setValue(kDailyKey, checks);
    emit checksDailyChanged();
    if (isCheckDue())
        check();
}

QList<StockfishVersion> StockfishVersions::versions() const
{
    QList<StockfishVersion> versions;
    for (const EngineVariant &variant : settings_->variants()) {
        const bool bundled = versions.isEmpty();
        versions.append({variant.id, variant.version, bundled, releaseSource(variant.version),
                         bundled ? releaseLicense(variant.version) : QUrl::fromLocalFile(installedEngineLicense(variant.version))});
    }
    return versions;
}

void StockfishVersions::check()
{
    if (updater_->state() == EngineUpdater::State::Checking && std::exchange(quiet_, false))
        setState(Checking); // From now on somebody waits for it.
    else
        startCheck(false);
}

void StockfishVersions::checkIfDue()
{
    if (isCheckDue())
        startCheck(true);
}

bool StockfishVersions::isCheckDue() const
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    // A time in the future comes from a wrong clock.
    return checksDaily_ && !(lastCheck_.isValid() && lastCheck_ <= now && lastCheck_ > now.addDays(-1));
}

void StockfishVersions::startCheck(bool quietly)
{
    if (isLocked() || isBusy())
        return;
    quiet_ = quietly;
    updater_->check();
}

void StockfishVersions::endQuietCheck()
{
    if (!std::exchange(quiet_, false))
        return;
    updater_->cancel();
    rememberCheck(); // GitHub was asked, even if nobody waits for the answer.
}

void StockfishVersions::install()
{
    if (isLocked())
        return;
    endQuietCheck();
    if (isBusy() || offer_.version.isEmpty())
        return;
    downloaded_ = updater_->downloadedBytes(offer_);
    percent_ = 0;
    updater_->install(offer_);
}

void StockfishVersions::cancel()
{
    if (!isBusy() || state_ == Removing)
        return;
    updater_->cancel();
    if (!std::exchange(quiet_, false))
        setState(Idle);
}

void StockfishVersions::remove(const QString &id)
{
    if (isLocked())
        return;
    endQuietCheck();
    // The chosen one would be missing right away. The first one is part of the app.
    if (isBusy() || id == settings_->engine() || id == settings_->variants().constFirst().id)
        return;
    QList<EngineVariant> others = settings_->variants();
    others.removeIf([&id](const EngineVariant &variant) { return variant.id == id; });
    // First the analysis lets go of it.
    settings_->setVariants(others);
    updater_->remove(id);
}

void StockfishVersions::refresh()
{
    if (isLocked() || isBusy())
        return;
    QList<EngineVariant> variants{settings_->variants().constFirst()};
    for (const QString &version : installedEngineVersions())
        variants.append({.id = version, .version = version});
    if (!std::ranges::equal(variants, settings_->variants(), {}, &EngineVariant::id, &EngineVariant::id))
        settings_->setVariants(variants);
    if (!offer_.version.isEmpty()) {
        const Release offer = offer_;
        setOffer({});
        offerIfNewer(offer);
        emit changed();
        emit textChanged();
    }
}

void StockfishVersions::setState(State state, const QString &problem)
{
    state_ = state;
    problem_ = problem;
    searchFailed_ = searchFailed_ && state == Failed;
    emit changed();
    emit textChanged();
}

void StockfishVersions::setOffer(const Release &release)
{
    offer_ = release;
    QSettings settings;
    if (release.version.isEmpty())
        settings.remove(kOfferKey);
    else
        settings.setValue(kOfferKey, QStringList{release.version, QString::number(release.size), QString::fromLatin1(release.sha256.toHex())});
}

bool StockfishVersions::isNewest(const QString &version) const
{
    return std::ranges::all_of(settings_->variants(), [&](const EngineVariant &known) { return isNewer(version, known.version); });
}

void StockfishVersions::offerIfNewer(const Release &newest)
{
    if (isNewest(newest.version))
        setOffer(newest);
}

void StockfishVersions::handleFailure(const UpdateError &error)
{
    qWarning("Stockfish update failed with code %d: %s", static_cast<int>(error.code), qPrintable(error.details));
    const bool checking = quiet_ || state_ == Checking;
    if (checking && error.code != UpdateError::Code::NoConnection)
        rememberCheck();
    // Nobody waits for the result, and nothing is lost.
    if (std::exchange(quiet_, false)) {
        setState(state_, problem_);
        return;
    }
    refresh();
    setState(Failed, updateErrorText(error, offer_.version));
    searchFailed_ = checking;
}

// Every search that has reached GitHub counts, so that there is at most one a day without being asked.
void StockfishVersions::rememberCheck()
{
    lastCheck_ = QDateTime::currentDateTimeUtc();
    QSettings().setValue(kLastCheckKey, lastCheck_);
}

bool StockfishVersions::isLocked() const
{
    return analysis_->isLocked();
}
