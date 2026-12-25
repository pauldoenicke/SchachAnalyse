// SPDX-License-Identifier: GPL-3.0-or-later
// Small UCI engine for the tests. The first argument selects what goes wrong, the second one replaces the name.
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

using std::string;

namespace {

// Ends at once, without cleaning up. The MinGW of Qt cannot link std::_Exit().
[[noreturn]] void crash()
{
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), 42);
    std::abort(); // never reached
#else
    std::_Exit(42);
#endif
}

int searches = 0;
bool twoVariations = false;

// What the mode "scripted" answers. Its second argument is a file with one line for each position, separated by
// tabs: the position as in the command, score, moves, and the score of the second variation if there is one.
struct Answer
{
    string score;
    string moves;
    string second;
};
std::map<string, Answer> script;
string scriptId;

void reply(const string &line)
{
    std::cout << line << std::endl;
}

// The depth is the number of the search, so the test can tell which one a line belongs to.
void replyInfo(const string &score = "cp 30")
{
    reply("info depth " + std::to_string(searches) + " seldepth 5 multipv 1 score " + score
          + " nodes 1000 nps 50000 time 20 pv e2e4 e7e5");
    if (twoVariations)
        reply("info depth " + std::to_string(searches) + " multipv 2 score cp -10 nodes 1000 nps 50000 pv d2d4 d7d5");
}

void readScript(const char *path)
{
    std::ifstream file(path);
    string line;
    string all;
    while (std::getline(file, line)) {
        all += line;
        std::istringstream fields(line);
        string position;
        Answer answer;
        std::getline(fields, position, '\t');
        std::getline(fields, answer.score, '\t');
        std::getline(fields, answer.moves, '\t');
        std::getline(fields, answer.second, '\t');
        script[position] = answer;
    }
    scriptId = std::to_string(std::hash<string>()(all));
}

// Nothing if the script does not know the position
bool replyScripted(const string &position)
{
    const auto found = script.find(position);
    if (found == script.end())
        return false;
    const Answer &answer = found->second;
    reply("info depth 12 multipv 1 score " + answer.score + " pv " + answer.moves);
    if (twoVariations && !answer.second.empty())
        reply("info depth 12 multipv 2 score " + answer.second + " pv " + answer.moves);
    return true;
}

[[noreturn]] void hang()
{
    std::this_thread::sleep_for(std::chrono::hours(1));
    std::exit(1);
}

void replyRubbish()
{
    reply("");
    reply("info");
    reply("info depth");
    reply("info depth 99");
    reply("info depth 99 score");
    reply("info depth 99 score cp");
    reply("info depth 99 score cp abc pv e2e4");
    reply("info depth 99 score cp 99999999999999999999 pv e2e4");
    reply("info depth 99 score mate -2147483648 pv e2e4");
    reply("info depth -5 score cp 10 pv e2e4");
    reply("info depth 99 multipv 0 score cp 10 pv e2e4");
    reply("info depth 99 multipv 7 score cp 10 pv e2e4");
    reply("info depth 99 score cp 10 pv e2");
    reply("info depth 99 score cp 10 pv");
    reply("info string depth 99 score cp 10 pv e2e4");
    reply("bestmove");
    reply("bestmove xyz");
    reply("option name Hash type spin default 1 min 5 max 2");
    reply("\xff\xfe\x01 not text");
    std::cout << "info depth 99 score cp 10 pv" << string(10'000'000, ' ') << "e2e4" << std::endl;
}

} // namespace

int main(int argc, char *argv[])
{
    const string mode = argc > 1 ? argv[1] : "";
    bool searching = false;
    string position;
    if (mode == "scripted" && argc > 2)
        readScript(argv[2]);

    string line;
    while (std::getline(std::cin, line)) {
        if (mode == "logs")
            std::cerr << line << std::endl;

        if (line == "uci") {
            if (mode == "silent")
                hang();
            if (mode == "exits-at-start")
                return 3;
            reply("Test engine 1.0 says hello");
            // Another version, so that the cache of the app tells the results apart.
            const string version = mode == "scripted" ? scriptId : mode == "mates" ? "mates" : "beta";
            reply("id name " + (mode != "scripted" && argc > 2 ? argv[2] : "Testengine 1.0 " + version));
            reply("option name Threads type spin default 1 min 1 max 8");
            reply("option name Hash type spin default 16 min 1 max 1024");
            reply("option name Clear Hash type button");
            reply("option name MultiPV type spin default 1 min 1 max 4");
            reply("uciok");
        } else if (line.starts_with("setoption name MultiPV ")) {
            twoVariations = line.ends_with(" 2");
        } else if (line == "isready") {
            reply("readyok");
        } else if (line.starts_with("position ") && line.ends_with("a1a1")) {
            reply("info string CRITICAL ERROR: Command `" + line + "` failed. Reason: Illegal move: a1a1");
            return 1;
        } else if (line.starts_with("position fen ")) {
            position = line.substr(string("position fen ").size());
        } else if (line.starts_with("go ")) {
            ++searches;
            searching = true;
            if (mode == "rubbish")
                replyRubbish();
            // Whoever is to move wins, so every move misses that.
            if (!replyScripted(position))
                replyInfo(mode == "mates" ? "mate 3" : "cp 30");
            if (mode == "crashes" || (mode == "crashes-later" && searches == 2))
                crash();
            if (mode == "hangs")
                hang();
            if (mode == "half-line") {
                std::cout << "info depth 99 score cp 1 pv e2e4" << std::flush;
                crash();
            }
            // With a limit for time or nodes the search ends on its own, otherwise only with "stop".
            const bool limited = line.find("movetime") != string::npos || line.find("nodes") != string::npos;
            if (limited && mode != "ignores-time") {
                reply(mode == "no-move" ? "bestmove (none)" : "bestmove e2e4 ponder e7e5");
                searching = false;
            }
        } else if (line == "stop" && searching && mode != "ignores-stop") {
            // Arrives late and still belongs to the old search.
            replyInfo("cp 31");
            reply("bestmove e2e4");
            searching = false;
        } else if (line == "quit") {
            if (mode == "ignores-quit")
                hang();
            return 0;
        }
    }
    return 0;
}
