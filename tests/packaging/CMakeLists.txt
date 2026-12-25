# SPDX-License-Identifier: GPL-3.0-or-later
# The templates of the phones, which only their systems really use. Filled in as Qt and CMake do it for iOS.
set(qt_ios_launch_screen_plist_entry LaunchScreen)
configure_file("${PROJECT_SOURCE_DIR}/packaging/ios/Info.plist.in" Info.plist.step @ONLY)
set(QT_INTERNAL_DOLLAR_VAR "$")
set(MACOSX_BUNDLE_BUNDLE_NAME OwlMate)
set(MACOSX_BUNDLE_GUI_IDENTIFIER ${APP_ID})
set(MACOSX_BUNDLE_EXECUTABLE_NAME OwlMate)
set(MACOSX_BUNDLE_BUNDLE_VERSION 1.2.3)
set(MACOSX_BUNDLE_SHORT_VERSION_STRING 1.2.3)
set(MACOSX_BUNDLE_ICON_FILE "")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/Info.plist.step" Info.plist)

qt_add_executable(tst_phone_manifests tst_phone_manifests.cpp)
target_link_libraries(tst_phone_manifests PRIVATE Qt6::Core Qt6::Test)
target_compile_definitions(tst_phone_manifests PRIVATE APP_ID="${APP_ID}"
  INFO_PLIST="${CMAKE_CURRENT_BINARY_DIR}/Info.plist" ANDROID_FOLDER="${PROJECT_SOURCE_DIR}/packaging/android")
add_test(NAME packaging.phone_manifests COMMAND tst_phone_manifests)
