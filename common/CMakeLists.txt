set(TARGET_NAME common)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
        *.cpp *.h *.qrc
        )

add_library(${TARGET_NAME} ${SOURCES})

target_include_directories(${TARGET_NAME} PUBLIC
        src
        )

target_precompile_headers(${TARGET_NAME} PRIVATE
        src/stdafx.h
        )

target_link_libraries(${TARGET_NAME} PUBLIC
        QtSuperMacros
        HungarianAlgorithm
        QtJsonSchema
        Qt5::Core
        Qt5::Gui
        Qt5::Widgets
        Qt5::Network
        Qt5::Qml
        Qt5::QuickWidgets
        Qt5::QuickControls2
        )

# logwatcher.cpp calls GetModuleFileNameExA (psapi.h) to locate the running client.
# Upstream never linked psapi and still built, so their toolchain pulled it in implicitly;
# MinGW 8.1 does not, and the link fails with an undefined reference. Windows-only, since
# that whole code path is already behind #ifdef Q_OS_WIN.
if(WIN32)
    target_link_libraries(${TARGET_NAME} PUBLIC psapi)
endif()
