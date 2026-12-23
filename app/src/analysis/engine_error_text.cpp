// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/engine_error_text.h"

#include <QCoreApplication>

QString engineErrorText(EngineError::Code code)
{
    switch (code) {
    case EngineError::Code::ProgramMissing:
        return QCoreApplication::translate("EngineError", "Stockfish fehlt in dieser Installation. Installiere SchachAnalyse neu.");
    case EngineError::Code::ProgramNotStartable:
        return QCoreApplication::translate("EngineError", "Stockfish lässt sich nicht starten. Installiere SchachAnalyse neu, falls das so bleibt.");
    case EngineError::Code::InvalidPosition:
        return QCoreApplication::translate("EngineError", "Stockfish kann diese Stellung nicht bewerten. Wähle einen anderen Zug.");
    case EngineError::Code::NotResponding:
    case EngineError::Code::Crashed:
    case EngineError::Code::NotRunning: break;
    }
    return QCoreApplication::translate("EngineError", "Stockfish wurde mehrmals unerwartet beendet. Wähle in den Einstellungen weniger Speicher, falls das so bleibt.");
}
