// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/embedded/stockfish_runner.h"

#include "engine/uci/uci_parser.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QThread>

#include <mutex>
#include <sstream>

// Prefixed with "src/" because Stockfish also has an engine.h with a class Engine.
#include <src/attacks.h>
#include <src/engine.h>
#include <src/position.h>

namespace {

constexpr int maximumDepth = Stockfish::MAX_PLY - 1;

// If allocating the hash or threads fails, Stockfish terminates the whole app with exit(). The
// limits therefore stay far below what an iPhone can provide.
constexpr int maximumHashMb = 256;

// Stockfish also terminates the app if the network is missing or damaged. Its name starts with
// "nn-" and the first twelve digits of its SHA-256 checksum.
std::optional<QString> networkProblem(const QString &networkFile)
{
    QFile file(networkFile);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return QStringLiteral("%1: %2").arg(networkFile, file.errorString());
    const QString expected = QFileInfo(file).completeBaseName();
    if (expected != QStringLiteral("nn-") + QString::fromLatin1(hash.result().toHex().first(12)))
        return networkFile + QStringLiteral(": wrong checksum");
    return std::nullopt;
}

EngineLimits readLimits(const Stockfish::OptionsMap &options)
{
    // Stockfish only exposes the limits as UCI text.
    std::ostringstream text;
    text << options;
    EngineLimits limits;
    const QStringList lines = QString::fromStdString(text.str()).split(u'\n');
    for (const QString &line : lines)
        UciParser::readOption(line, limits);
    limits.hashMb.maximum = qMin(limits.hashMb.maximum, maximumHashMb);
    limits.threads.maximum = qMin(limits.threads.maximum, QThread::idealThreadCount());
    return limits;
}

SearchLine toSearchLine(const Stockfish::Engine::InfoShort &info)
{
    SearchLine line;
    line.depth = info.depth;
    if (info.score.is<Stockfish::Score::Mate>()) {
        // Stockfish counts plies here, negative if the side to move gets mated.
        const int plies = info.score.get<Stockfish::Score::Mate>().plies;
        line.isMate = true;
        line.score = (plies > 0 ? plies + 1 : plies) / 2;
    } else if (info.score.is<Stockfish::Score::InternalUnits>()) {
        line.score = info.score.get<Stockfish::Score::InternalUnits>().value;
    }
    return line;
}

SearchLine toSearchLine(const Stockfish::Engine::InfoFull &info)
{
    SearchLine line = toSearchLine(static_cast<const Stockfish::Engine::InfoShort &>(info));
    line.selectiveDepth = info.selDepth;
    line.index = int(info.multiPV);
    line.isBound = !info.bound.empty();
    line.moves = QString::fromUtf8(info.pv).split(u' ', Qt::SkipEmptyParts);
    line.nodes = info.nodes;
    line.nodesPerSecond = info.nps;
    return line;
}

} // namespace

StockfishRunner::StockfishRunner() = default;

StockfishRunner::~StockfishRunner()
{
    // Waits for the search thread, which uses the other members until it ends.
    m_stockfish.reset();
}

void StockfishRunner::select(Engine::SearchId search)
{
    m_selected = search;
    if (Stockfish::Engine *stockfish = m_stoppable)
        stockfish->stop();
}

void StockfishRunner::load(const QString &networkFile)
{
    if (const std::optional<QString> problem = networkProblem(networkFile)) {
        emit loadFailed({EngineError::Code::ProgramMissing, *problem});
        return;
    }

    static std::once_flag initialized;
    std::call_once(initialized, [] {
        Stockfish::Attacks::init();
        Stockfish::Position::init();
    });
    // Stockfish looks for the network in the folder of the given file.
    m_stockfish = std::make_unique<Stockfish::Engine>(
        std::filesystem::path(QFile::encodeName(networkFile).toStdString()));
    connectCallbacks();
    m_stoppable = m_stockfish.get();

    // Only for the first instance: Stockfish numbers its options across all instances and no
    // longer prints them from the second one on.
    static const EngineLimits limits = readLimits(m_stockfish->get_options());
    m_limits = limits;
    const QString name = QString::fromStdString(Stockfish::engine_version_info());
    emit loaded(UciParser::identity(name), m_limits);
}

void StockfishRunner::connectCallbacks()
{
    m_stockfish->set_on_update_full([this](const auto &info) { collect(toSearchLine(info)); });
    m_stockfish->set_on_update_no_moves([this](const auto &info) { collect(toSearchLine(info)); });
    m_stockfish->set_on_bestmove([this](std::string_view bestMove, std::string_view) {
        const QString move = QString::fromUtf8(bestMove);
        emit finished(m_running, m_collector.finish(), move == u"(none)" ? QString() : move);
    });
    m_stockfish->set_on_iter([](const auto &) {});
    m_stockfish->set_on_start([] {});
    m_stockfish->set_on_verify_network([](std::string_view) {});
}

void StockfishRunner::collect(const SearchLine &line)
{
    if (const std::optional<Analysis> analysis = m_collector.add(line))
        emit updated(m_running, *analysis);
}

void StockfishRunner::search(Engine::SearchId search, const Position &position,
                             const SearchLimit &limit, const EngineOptions &wishes)
{
    if (!m_stockfish || m_selected != search) {
        emit finished(search, {}, {});
        return;
    }
    m_stockfish->wait_for_search_finished();
    const EngineOptions options = clampOptions(wishes, m_limits);
    setOptions(options);

    std::vector<std::string> moves;
    for (const QString &move : position.moves)
        moves.push_back(move.toStdString());
    if (const auto error = m_stockfish->set_position(position.fen.toStdString(), moves)) {
        emit searchFailed(search, {EngineError::Code::InvalidPosition,
                                   QString::fromUtf8(error->what())});
        return;
    }

    if (limit.nodes)
        m_stockfish->search_clear();
    m_running = search;
    m_collector = AnalysisCollector(position, options.multiPv);
    Stockfish::Search::LimitsType limits;
    limits.startTime = Stockfish::now();
    limits.depth = std::clamp(limit.depth.value_or(maximumDepth), 1, maximumDepth);
    if (limit.nodes)
        limits.nodes = qMax<quint64>(1, *limit.nodes);
    if (limit.time)
        limits.movetime = qMax<qint64>(1, limit.time->count());
    m_stockfish->go(limits);
    // A select() shortly before go() would have had no effect.
    if (m_selected != search)
        m_stockfish->stop();
}

void StockfishRunner::setOptions(const EngineOptions &options)
{
    const auto setOption = [this](const char *name, int value) {
        std::istringstream text(std::string("name ") + name + " value " + std::to_string(value));
        m_stockfish->get_options().setoption(text);
    };
    // Threads and Hash reallocate the memory, so set them only on changes.
    if (!m_options || m_options->threads != options.threads)
        setOption("Threads", options.threads);
    if (!m_options || m_options->hashMb != options.hashMb)
        setOption("Hash", options.hashMb);
    if (!m_options || m_options->multiPv != options.multiPv)
        setOption("MultiPV", options.multiPv);
    m_options = options;
}
