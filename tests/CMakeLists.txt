set(TARGET_NAME tests)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
        *.cpp *.h
        )

# Upstream built this WIN32 (GUI subsystem), which detaches the console, so QTest's PASS/FAIL
# report goes nowhere and the binary just exits 0 whatever happened. A test runner has to be a
# console app to be readable. (`main()` also never forwards argc/argv into qExec, so QTest's own
# `-o file,txt` is ignored — console output is the only way to see results.)
add_executable(${TARGET_NAME} ${SOURCES})

target_include_directories(${TARGET_NAME} PRIVATE
        src
        )

target_link_libraries(${TARGET_NAME} PUBLIC
        common
        Qt5::Core
        Qt5::Gui
        Qt5::Widgets
        Qt5::Test
        )

add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/data/ $<TARGET_FILE_DIR:${TARGET_NAME}>/data/)
