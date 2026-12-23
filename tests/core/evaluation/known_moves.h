// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"

struct KnownMove
{
    const char *name;
    const char *fen; // before the move
    const char *move;
    const char *best; // choice of the engine
    core::Score before;
    core::Score alternative;
    core::Score after;
    const char *line; // of the engine after the move
    bool brilliant;
};

// Moves from historical games, evaluated once by Stockfish 19 at depth 16 with two variations.
inline const KnownMove kKnownMoves[] = {
    // Sacrifices. In some lines the opponent declines or takes a smaller piece.
    {"Byrne - Fischer 1956, 11... Na4", "r2q1rk1/pp2ppbp/1np2np1/2Q3B1/3PP1b1/2N2N2/PP3PPP/3RKB1R b K - 6 11", "b6a4", "b6a4",
     core::Centipawns{-268}, core::Centipawns{-17}, core::Centipawns{-300},
     "c5a3 a4c3 b2c3 f6e4 g5e3 b7b5 f1e2 a7a5 e1g1", true},
    {"Byrne - Fischer 1956, 17... Be6", "r3r1k1/pp3pbp/1qp3p1/2B5/2BP2b1/Q1n2N2/P4PPP/3R1K1R b - - 3 17", "g4e6", "g4e6",
     core::Centipawns{-289}, core::Centipawns{135}, core::Centipawns{-350},
     "a3c3 b6c5 d4c5 g7c3 c4e6 e8e6 g2g3 a8e8 d1b1", true},
    {"Legal - Saint Brie, 5. Nxe5", "rn1qkbnr/ppp2p1p/3p2p1/4p3/2B1P1b1/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 0 5", "f3e5", "f3e5",
     core::Centipawns{237}, core::Centipawns{102}, core::Centipawns{250},
     "d6e5 d1g4 b8c6 g4f3 d8d7 c3e2 f8g7 a2a4 g8f6", true},
    {"Anderssen - Kieseritzky 1851, 11. Rg1", "rnb1kb1r/p2p1ppp/2p2n2/1B3Nq1/4PpP1/3P4/PPP4P/RNBQ1K1R w kq - 1 11", "h1g1", "h1g1",
     core::Centipawns{-64}, core::Centipawns{-100}, core::Centipawns{-53},
     "h7h5 h2h4 g5g6 b5a4 d7d5 c1f4 h5g4 d1e1 d5e4", true},
    {"Anderssen - Dufresne 1852, 21. Qxd7+", "1r2k1r1/pbppnp1p/1b3P2/8/Q7/B1PB1q2/P4PPP/3R2K1 w - - 0 21", "a4d7", "a4d7",
     core::Mate{4, core::Color::White}, core::Mate{3, core::Color::Black}, core::Mate{3, core::Color::White},
     "e8d7 d3f5 d7e8 f5d7 e8f8 a3e7", true},
    {"Reti - Tartakower 1910, 9. Qd8+", "rnb1kb1r/pp3ppp/2p5/4q3/4n3/3Q4/PPPB1PPP/2KR1BNR w kq - 0 9", "d3d8", "d3d8",
     core::Mate{3, core::Color::White}, core::Centipawns{106}, core::Mate{2, core::Color::White},
     "e8d8 d2g5 d8c7 g5d8", true},
    {"Ed. Lasker - Thomas 1912, 11. Qxh7+", "rn3rk1/pbppq1pp/1p2pb2/4N2Q/3PN3/3B4/PPP2PPP/R3K2R w KQ - 6 11", "h5h7", "h5h7",
     core::Mate{8, core::Color::White}, core::Centipawns{47}, core::Mate{7, core::Color::White},
     "g8h7 e4f6 h7h6 e5g4 h6g5 h2h4 g5f4 g2g3 f4f3", true},
    {"Rotlewi - Rubinstein 1907, 22... Rxc3", "2rr2k1/1b3ppp/pb2p3/1p2P3/1P2BPnq/P1N3P1/1B2Q2P/R4R1K b - - 0 22", "c8c3", "c8c3",
     core::Centipawns{-845}, core::Centipawns{-554}, core::Centipawns{-916},
     "e4b7 c3g3 b2c1 g3h3 a1a2 g4h2 e2h2 h4g4 b7c6", true},
    {"Paulsen - Morphy 1857, 17... Qxf3", "4r1k1/p1pb1ppp/Qbp1r3/8/1P6/2Pq1B2/R2P1PPP/2B2RK1 b - - 4 17", "d3f3", "d3f3",
     core::Centipawns{-596}, core::Centipawns{-84}, core::Centipawns{-616},
     "g2f3 e6g6 g1h1 d7h3 a6d3 f7f5 f1d1 h3g2 h1g1", true},
    {"Kasparov - Topalov 1999, 24. Rxd4", "b2r3r/k4p1p/p2q1np1/NppP4/3p1Q2/P4PPB/1PP4P/1K1RR3 w - - 1 24", "d1d4", "d1d4",
     core::Centipawns{-51}, core::Centipawns{-104}, core::Centipawns{-36},
     "a7b6 b2b4 d6f4 d4f4 f6d5 f4f7 h8e8 e1e8 d8e8", true},
    {"Morphy - Duke and Count 1858, 10. Nxb5", "rn2kb1r/p3qppp/2p2n2/1p2p1B1/2B1P3/1QN5/PPP2PPP/R3K2R w KQkq - 0 10", "c3b5", "c3b5",
     core::Centipawns{499}, core::Centipawns{119}, core::Centipawns{529},
     "e7b4 b3b4 f8b4 c2c3 c6b5 c4b5 e8e7 c3b4 a7a6", true},
    {"Morphy - Duke and Count 1858, 16. Qb8+", "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 0 16", "b3b8", "b3b8",
     core::Mate{2, core::Color::White}, core::Centipawns{473}, core::Mate{1, core::Color::White},
     "d7b8 d1d8", true},
    // Also famous, but another move wins as well.
    {"Anderssen - Kieseritzky 1851, 22. Qf6+", "r1bk2nr/p2p1pNp/n2B4/1p1NP2P/6P1/3P1Q2/P1P1K3/q5b1 w - - 1 22", "f3f6", "f3f6",
     core::Mate{2, core::Color::White}, core::Mate{4, core::Color::White}, core::Mate{1, core::Color::White},
     "g8f6 d6e7", false},
    {"Levitsky - Marshall 1912, 23... Qg3", "5rk1/pp4pp/4p3/2R3Q1/3n4/2q4r/P1P2PPP/5RK1 b - - 1 23", "c3g3", "c3g3",
     core::Centipawns{-731}, core::Centipawns{-708}, core::Centipawns{-772},
     "g5g3 d4e2 g1h1 e2g3 h1g1 g3e2 g1h1 h3c3 c5c3", false},
    // Exchanges, shams that win the piece back, and an offered pawn
    {"Morphy - Duke and Count 1858, 13. Rxd7", "3rkb1r/p2nqppp/5n2/1B2p1B1/4P3/1Q6/PPP2PPP/2KR3R w k - 3 13", "d1d7", "d1d7",
     core::Centipawns{894}, core::Centipawns{628}, core::Centipawns{856},
     "f6d7 g5e7 f8e7 h1d1 e8g8 b5d7 d8b8 b3d5 b8b6", false},
    {"Morphy - Duke and Count 1858, 15. Bxd7+", "4kb1r/p2r1ppp/4qn2/1B2p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 2 15", "b5d7", "b5d7",
     core::Centipawns{1262}, core::Centipawns{866}, core::Centipawns{1031},
     "e6d7 b3b8 e8e7 b8e5 e7d8 d1d7 d8d7 e5b5 d7c7", false},
    {"Paulsen - Morphy 1857, 6. Nxe5", "r1bq1rk1/pppp1ppp/2n2n2/1Bb1p3/4P3/2N2N2/PPPP1PPP/R1BQ1RK1 w - - 8 6", "f3e5", "f3e5",
     core::Centipawns{26}, core::Centipawns{7}, core::Centipawns{31},
     "c6e5 d2d4 c5d6 f2f4 e5g4 h2h3 c7c6 b5d3 d6c7", false},
    {"Paulsen - Morphy 1857, 9... Nxe4", "r1bqr1k1/p1p2ppp/2p2n2/1pb5/4P3/2N5/PPPPBPPP/R1BQ1RK1 b - - 1 9", "f6e4", "f6e4",
     core::Centipawns{17}, core::Centipawns{70}, core::Centipawns{23},
     "c3e4 e8e4 e2f3 e4e6 d2d4 d8d4 c1e3 d4d1 f1d1", false},
    {"Lasker - Capablanca 1914, 7. Qxd4", "r1bqkbnr/1pp2ppp/p1p5/8/3QP3/5N2/PPP2PPP/RNB1K2R b KQkq - 0 6", "d8d4", "d8d4",
     core::Centipawns{-29}, core::Centipawns{-6}, core::Centipawns{-21},
     "f3d4 c8d7 b1c3 e8c8 f2f3 d8e8 e1f2 c6c5 d4e2", false},
    {"Ed. Lasker - Thomas 1912, 5. Bxf6", "rnbqk2r/ppppb1pp/4pn2/5pB1/3P4/2N2N2/PPP1PPPP/R2QKB1R w KQkq - 4 5", "g5f6", "g5f6",
     core::Centipawns{58}, core::Centipawns{14}, core::Centipawns{56},
     "e7f6 e2e4 c7c5 e4f5 c5d4 f3d4 e8g8 f5e6 d7e6", false},
    {"Levitsky - Marshall 1912, 11. Nxe6", "r2q1rk1/pp3ppp/2n1bn2/2bp2B1/3N4/2N5/PPP1BPPP/R2Q1RK1 w - - 0 11", "d4e6", "d4e6",
     core::Centipawns{-16}, core::Centipawns{-19}, core::Centipawns{-15},
     "f7e6 c3a4 c5d6 c2c4 d8c7 c4d5 f6d5 g2g3 h7h6", false},
    {"Levitsky - Marshall 1912, 17... Bxc3", "4r1k1/pp4pp/2n1pr2/2qp4/1b6/2N4B/PPP1QPPP/3R1RK1 b - - 3 17", "b4c3", "b4c3",
     core::Centipawns{-49}, core::Centipawns{-37}, core::Centipawns{-44},
     "b2c3 c6a5 d1d3 a5c4 f1d1 c4b6 d3f3 f6f3 e2f3", false},
    {"Rotlewi - Rubinstein 1907, 15... Ne5", "r2r2k1/1b2qppp/p1nbpn2/1p6/1P6/P1NBPN2/1B2QPPP/R4RK1 b - - 5 15", "c6e5", "c6e5",
     core::Centipawns{-59}, core::Centipawns{-55}, core::Centipawns{-54},
     "f3e5 d6e5 f1d1 a8c8 c3a4 e5b2 a4b2 c8c3 a3a4", false},
    {"Kasparov - Topalov 1999, 22. Nd5", "b2r3r/k3qp1p/pn3np1/Npp5/3pPQ2/P1N2PPB/1PP4P/1K1RR3 w - - 0 22", "c3d5", "c3d5",
     core::Centipawns{-36}, core::Centipawns{-44}, core::Centipawns{-27},
     "b6d5 e4d5 e7d6 d1d4 a7b6 b2b4 d6f4 d4f4 f6d5", false},
    {"Anderssen - Dufresne 1852, 4. b4", "r1bqk1nr/pppp1ppp/2n5/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4", "b2b4", "c2c3",
     core::Centipawns{24}, core::Centipawns{24}, core::Centipawns{-9},
     "c5b4 c2c3 b4e7 d2d4 c6a5 c4d3 d7d6 d4e5 d6e5", false},
    {"Four Knights Game, 4... Nxe4", "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R b KQkq - 5 4", "f6e4", "f6e4",
     core::Centipawns{-10}, core::Centipawns{8}, core::Centipawns{-19},
     "c3e4 d7d5 c4d3 d5e4 d3e4 f8d6 e1g1 e8g8 f1e1", false},
};
