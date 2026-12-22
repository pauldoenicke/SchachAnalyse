# SPDX-License-Identifier: GPL-3.0-or-later
# Installiert die nötigen Teile von Qt neben der App.
# QT_MITLIEFERN_OPTIONEN: zusätzliche Angaben der Plattform.

# Ein Qt aus der Linux-Distribution ist beim Nutzer schon installiert.
if(QT6_INSTALL_PREFIX STREQUAL "/usr")
  message(STATUS "Qt kommt vom System und wird bei der Installation nicht mitgeliefert.")
  return()
endif()

# Sonst landen Sonderzeichen in den Angaben unmaskiert im erzeugten Skript.
qt_policy(SET QTP0007 NEW)
qt_generate_deploy_qml_app_script(
  TARGET SchachAnalyse
  OUTPUT_SCRIPT deploy
  ${QT_MITLIEFERN_OPTIONEN}
)
install(SCRIPT ${deploy})
