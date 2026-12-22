# SPDX-License-Identifier: GPL-3.0-or-later
# Shared settings for CPack. Generator and specifics are in packaging/<platform>.
# PACKAGE_TARGET: system and architecture in the file name.

set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_PACKAGE_VENDOR "SchachAnalyse")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Schachpartien analysieren")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/pauldoenicke/SchachAnalyse")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${PACKAGE_TARGET}")
include(CPack)
