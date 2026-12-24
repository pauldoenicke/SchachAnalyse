// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/engine_provider.h"

#include <QObject>
#include <QQmlEngine>

// A Stockfish the user can choose, with texts for the user interface.
class EngineChoice
{
    Q_GADGET
    QML_VALUE_TYPE(engineChoice)
    Q_PROPERTY(QString id MEMBER id FINAL)
    Q_PROPERTY(QString text MEMBER text FINAL)

public:
    QString id;
    QString text;
};

// What the user can change about the analysis, apart from the level. Every change is stored immediately.
class AnalysisSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool showsBar READ showsBar WRITE setShowsBar NOTIFY changed FINAL)
    // Variations for the position on the board
    Q_PROPERTY(int lineCount READ lineCount WRITE setLineCount NOTIFY changed FINAL)
    // "Next key move" only leads to the weak moves of the side at the bottom of the board.
    Q_PROPERTY(bool onlyOwnMistakes READ onlyOwnMistakes WRITE setOnlyOwnMistakes NOTIFY changed FINAL)
    Q_PROPERTY(int threads READ threads WRITE setThreads NOTIFY changed FINAL)
    // In megabytes
    Q_PROPERTY(int memory READ memory WRITE setMemory NOTIFY changed FINAL)
    // How many positions of a game are searched at the same time. Follows from threads and memory.
    Q_PROPERTY(int gameEngines READ gameEngines NOTIFY changed FINAL)
    Q_PROPERTY(QString engine READ engine WRITE setEngine NOTIFY engineChanged FINAL)
    Q_PROPERTY(QList<int> lineCounts READ lineCounts CONSTANT FINAL)
    Q_PROPERTY(QList<int> threadChoices READ threadChoices CONSTANT FINAL)
    Q_PROPERTY(QList<int> memoryChoices READ memoryChoices CONSTANT FINAL)
    // On the desktop, the user can add versions.
    Q_PROPERTY(QList<EngineChoice> engines READ engines NOTIFY enginesChanged FINAL)
    // Why another engine than the chosen one is used. Stays until dismissNotice().
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged FINAL)

public:
    explicit AnalysisSettings(QObject *parent = nullptr);

    // Has to be called before anything reads the settings.
    void setProvider(EngineProvider provider);
    std::unique_ptr<Engine> createEngine() const { return provider_.create(engine_); }

    bool showsBar() const { return values_.showsBar; }
    void setShowsBar(bool shows) { change(&Values::showsBar, shows); }
    int lineCount() const { return values_.lineCount; }
    void setLineCount(int count) { change(&Values::lineCount, count); }
    bool onlyOwnMistakes() const { return values_.onlyOwnMistakes; }
    void setOnlyOwnMistakes(bool only) { change(&Values::onlyOwnMistakes, only); }
    int threads() const { return values_.threads; }
    void setThreads(int threads) { change(&Values::threads, threads); }
    int memory() const { return values_.memory; }
    void setMemory(int megabytes) { change(&Values::memory, megabytes); }
    int gameEngines() const;
    QString engine() const { return engine_; }
    void setEngine(const QString &id);
    // Replaces the choices after a version was added or removed. A chosen one that is gone falls back to the default.
    void setVariants(const QList<EngineVariant> &variants);
    const QList<EngineVariant> &variants() const { return provider_.variants; }
    bool hasVariant(const QString &id) const;
    // Gives up the chosen version because it does not start, and explains that. Does nothing and returns false if
    // there is no other one: only versions that the user has added have the bundled one to fall back to.
    bool fallBack();
    QString notice() const { return notice_; }
    Q_INVOKABLE void dismissNotice() { setNotice({}); }
    // During a game against a friend, the choice stays as it is.
    void setLocked(bool locked) { locked_ = locked; }

    QList<int> lineCounts() const;
    QList<int> threadChoices() const;
    QList<int> memoryChoices() const;
    QList<EngineChoice> engines() const;

    Q_INVOKABLE void reset();

signals:
    void changed();
    void engineChanged();
    void enginesChanged();
    void noticeChanged();

private:
    struct Values
    {
        Values();

        bool showsBar = true;
        int lineCount = 2;
        bool onlyOwnMistakes = false;
        int threads;
        int memory;

        bool operator==(const Values &) const = default;
    };

    template<typename T>
    void change(T Values::*member, T value)
    {
        Values values = values_;
        values.*member = value;
        apply(values);
    }
    void apply(Values values);
    void setNotice(const QString &notice);
    void explainMissing(const QString &version);

    EngineProvider provider_;
    Values values_;
    QString engine_;
    QString notice_;
    bool locked_ = false;
};
