# SPDX-License-Identifier: GPL-3.0-or-later
# Gemeinsame Angaben für CPack. Generator und Eigenheiten stehen in packaging/<plattform>.
# PAKET_ZIEL: System und Architektur im Dateinamen.

set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_PACKAGE_VENDOR "SchachAnalyse")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Schachpartien analysieren")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/pauldoenicke/SchachAnalyse")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${PAKET_ZIEL}")
include(CPack)
