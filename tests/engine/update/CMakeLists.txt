# SPDX-License-Identifier: GPL-3.0-or-later

function(update_test name)
  add_engine_test(${name} ${ARGN})
  target_link_libraries(tst_${name} PRIVATE SchachAnalyseEngineUpdate)
endfunction()

update_test(release tst_release.cpp)
update_test(archive tst_archive.cpp archive_builder.h ends_in_time.h)
update_test(http_transfer tst_http_transfer.cpp)
update_test(engine_updater tst_engine_updater.cpp archive_builder.h fake_github.h)
target_compile_definitions(tst_engine_updater PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
add_dependencies(tst_engine_updater test_engine)
needs_own_data_folder(engine.engine_updater)
