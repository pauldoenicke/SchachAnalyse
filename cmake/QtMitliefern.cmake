# SPDX-License-Identifier: GPL-3.0-or-later
# Installs the required parts of Qt next to the app.
# QT_MITLIEFERN_OPTIONEN: additional arguments of the platform.

# Users already have Qt installed when it comes from the Linux distribution.
if(QT6_INSTALL_PREFIX STREQUAL "/usr")
  message(STATUS "Qt kommt vom System und wird bei der Installation nicht mitgeliefert.")
  return()
endif()

# Otherwise special characters in the arguments end up unescaped in the generated script.
qt_policy(SET QTP0007 NEW)
qt_generate_deploy_qml_app_script(
  TARGET SchachAnalyse
  OUTPUT_SCRIPT deploy
  ${QT_MITLIEFERN_OPTIONEN}
)
install(SCRIPT ${deploy})
