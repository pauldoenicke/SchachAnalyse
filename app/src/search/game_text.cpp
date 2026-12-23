// SPDX-License-Identifier: GPL-3.0-or-later
#include "search/game_text.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>

namespace {

class GameText
{
    Q_DECLARE_TR_FUNCTIONS(GameText)

public:
    static QString of(GameSummary::Outcome outcome)
    {
        switch (outcome) {
        case GameSummary::Win: return tr("Sieg");
        case GameSummary::Draw: return tr("Remis");
        case GameSummary::Loss: return tr("Niederlage");
        case GameSummary::Aborted: return tr("Abgebrochen");
        }
        return {};
    }

    static QString of(GameSummary::Reason reason)
    {
        switch (reason) {
        case GameSummary::UnknownReason: return {};
        case GameSummary::Checkmate: return tr("Matt");
        case GameSummary::Resignation: return tr("Aufgabe");
        case GameSummary::Timeout: return tr("Zeit abgelaufen");
        case GameSummary::Abandonment: return tr("Partie verlassen");
        case GameSummary::Agreement: return tr("Einigung");
        case GameSummary::Repetition: return tr("Stellungs\u00adwiederholung");
        case GameSummary::Stalemate: return tr("Patt");
        case GameSummary::InsufficientMaterial: return tr("zu wenig Material");
        case GameSummary::FiftyMoves: return tr("50-Züge-Regel");
        case GameSummary::TimeoutVsInsufficientMaterial: return tr("Zeit abgelaufen, zu wenig Material");
        case GameSummary::VariantRule: return tr("Regel der Variante");
        }
        return {};
    }

    static QString of(GameSummary::Color color)
    {
        return color == GameSummary::White ? tr("Weiß") : tr("Schwarz");
    }

    static QString of(GameSummary::TimeClass timeClass)
    {
        switch (timeClass) {
        case GameSummary::UnknownTimeClass: return {};
        case GameSummary::Bullet: return tr("Bullet");
        case GameSummary::Blitz: return tr("Blitz");
        case GameSummary::Rapid: return tr("Schnellschach");
        case GameSummary::Daily: return tr("Täglich");
        }
        return {};
    }

    static QString of(GameSummary::Rating rating)
    {
        return rating == GameSummary::Rated ? tr("Gewertet") : tr("Ungewertet");
    }

    static QString length(const GameSummary::TimeControl &time)
    {
        if (time.secondsPerMove > 0) {
            const int days = time.secondsPerMove / (24 * 60 * 60);
            return days == 1 ? tr("1 Tag pro Zug") : days > 1 ? tr("%n Tage pro Zug", nullptr, days) : QString();
        }
        if (time.baseSeconds == 0 && time.incrementSeconds == 0)
            return {};
        if (time.baseSeconds < 60) {
            const QString seconds = tr("%1 s").arg(time.baseSeconds);
            return time.incrementSeconds > 0 ? tr("%1 + %2 s").arg(seconds).arg(time.incrementSeconds) : seconds;
        }
        const QString minutes = german().toString(time.baseSeconds / 60.0, 'g', 3);
        if (time.incrementSeconds > 0)
            return QStringLiteral("%1+%2").arg(minutes).arg(time.incrementSeconds);
        return tr("%1 min").arg(minutes);
    }

    static QString accuracy(const GameSummary &game)
    {
        const auto percent = [](double value) { return german().toString(value, 'f', 1); };
        const auto &own = game.player().accuracy;
        const auto &other = game.opponent().accuracy;
        if (own && other)
            return tr("Genauigkeit %1\u00a0% gegen %2\u00a0%").arg(percent(*own), percent(*other));
        return own ? tr("Genauigkeit %1\u00a0%").arg(percent(*own)) : QString();
    }

    static QString variant(const QString &variant)
    {
        static const QHash<QString, QString> names{
            {"chess960", "Chess960"}, {"bughouse", "Bughouse"}, {"kingofthehill", "King of the Hill"},
            {"threecheck", "Three-Check"}, {"crazyhouse", "Crazyhouse"}, {"oddschess", "Odds Chess"},
        };
        return tr("Variante %1, nicht ladbar").arg(names.value(variant, variant));
    }

    static QString dateFormat() { return tr("dd.MM.yyyy"); }

private:
    static QLocale german() { return QLocale(QLocale::German); }
};

} // namespace

QString outcomeText(GameSummary::Outcome outcome)
{
    return GameText::of(outcome);
}

QString reasonText(GameSummary::Reason reason)
{
    return GameText::of(reason);
}

QString colorText(GameSummary::Color color)
{
    return GameText::of(color);
}

QString timeClassText(GameSummary::TimeClass timeClass)
{
    return GameText::of(timeClass);
}

QString ratingText(GameSummary::Rating rating)
{
    return GameText::of(rating);
}

QString timeControlText(const GameSummary &game)
{
    return (timeClassText(game.timeClass) + u' ' + GameText::length(game.timeControl)).trimmed();
}

QString accuracyText(const GameSummary &game)
{
    return GameText::accuracy(game);
}

QString variantText(const QString &variant)
{
    return GameText::variant(variant);
}

QString dateText(const QDate &date)
{
    return date.toString(GameText::dateFormat());
}

QDate readDate(const QString &text)
{
    for (const QString &format : {QStringLiteral("d.M.yyyy"), QStringLiteral("yyyy-M-d")}) {
        if (const QDate date = QDate::fromString(text.simplified().remove(u' '), format); date.isValid())
            return date;
    }
    return {};
}
