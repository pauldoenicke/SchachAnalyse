# SPDX-License-Identifier: GPL-3.0-or-later
# Connections for rooms. Nothing outside of webrtc/ knows WebRTC.

qt_add_library(SchachAnalyseConnections STATIC
  data/connection_data.cpp
  data/connection_data.h
  data/peer_description.cpp
  data/peer_description.h
  exchange/exchange.h
  exchange/text/base62.cpp
  exchange/text/base62.h
  exchange/text/text_envelope.cpp
  exchange/text/text_envelope.h
  exchange/text/text_exchange.cpp
  exchange/text/text_exchange.h
  exchange/text/text_problem.h
  local/local_connection.cpp
  local/local_connection.h
  pairing/guest_pairing.cpp
  pairing/guest_pairing.h
  pairing/host_pairing.cpp
  pairing/host_pairing.h
  pairing/link.h
  pairing/link_connection.cpp
  pairing/link_connection.h
  pairing/message_chunks.cpp
  pairing/message_chunks.h
  pairing/pairing_limits.h
  pairing/pairing_problem.h
  webrtc/candidate_choice.cpp
  webrtc/candidate_choice.h
  webrtc/create_link.h
  webrtc/session_description.cpp
  webrtc/session_description.h
  webrtc/web_rtc_settings.h
)
target_include_directories(SchachAnalyseConnections PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(SchachAnalyseConnections PUBLIC SchachAnalyseRoom Qt6::Network)

if(EMSCRIPTEN)
  target_sources(SchachAnalyseConnections PRIVATE
    webrtc/web/browser_link.cpp
    webrtc/web/browser_link.h
    webrtc/web/browser_link.js
    webrtc/web/create_link.cpp
  )
  # Becomes a part of the script that starts the app.
  target_link_options(SchachAnalyseConnections INTERFACE
    "SHELL:--pre-js \"${CMAKE_CURRENT_SOURCE_DIR}/webrtc/web/browser_link.js\"")
else()
  include(WebRtc)
  target_sources(SchachAnalyseConnections PRIVATE
    webrtc/native/certificate.cpp
    webrtc/native/certificate.h
    webrtc/native/create_link.cpp
    webrtc/native/inbox.cpp
    webrtc/native/inbox.h
    webrtc/native/native_link.cpp
    webrtc/native/native_link.h
  )
  target_link_libraries(SchachAnalyseConnections PRIVATE LibDataChannel::LibDataChannelStatic MbedTLS::MbedTLS)
endif()
