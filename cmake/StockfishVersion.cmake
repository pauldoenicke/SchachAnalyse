# SPDX-License-Identifier: GPL-3.0-or-later
# Single place for the version and checksums of Stockfish, also read by scripts/third_party_licenses.py.
# Checksums of the release files: field "digest" in
# https://api.github.com/repos/official-stockfish/Stockfish/releases/tags/sf_19

set(STOCKFISH_VERSION 19)
set(STOCKFISH_SHA256_linux-x86-64 9defc0d4e55d49c65a6d042f3e571a39fcea499ade6dbe741b53b8c65e03611f)
set(STOCKFISH_SHA256_windows-x86-64 3c8bf1f9ea66a09350a40df4f632288285ac206d99f33ab5842c408fc30b48a7)
set(STOCKFISH_SHA256_macos a1f0e3bcc5a6927a11fe6fc8e54a779754645f3c2bae2cf13420fd1957adaa77)
set(STOCKFISH_SHA256_android-arm64 ebb24051aa4a222b4daaf049b882ecf1163d370c128fe02316602643f4d5e426)

# Evaluation network for the embedded variant, its name is defined in src/evaluate.h.
set(STOCKFISH_NET nn-1a298aa575a0.nnue)
set(STOCKFISH_NET_SHA256 1a298aa575a085434d29027978dc36867fe9c5bcea9376654b7a8eba1e52dfc2)

# npm package for the browser, contains both variants.
set(STOCKFISH_WEB_VERSION 19.0.2)
set(STOCKFISH_WEB_SHA256 0b56a53aac1f99c7581b04de1b0f9a0a34de4a85193691b1dce613aa43938cbe)
