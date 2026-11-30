cmake_minimum_required(VERSION 3.16)
project(SC4RadioStation LANGUAGES CXX)

if (NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "SimCity 4 is a 32-bit game: configure with -A Win32 (MSVC) or a 32-bit toolchain.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(GZCOM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vendor/gzcom-dll/gzcom-dll)

add_library(SC4RadioStation SHARED
    src/SC4RadioStationDllDirector.cpp
    src/RadioHook.cpp
    src/RadioController.cpp
    src/RadioDialog.cpp
    src/RadioIcon.cpp
    src/StationLogo.cpp
    src/StationPack.cpp
    src/Mp3Bridge.cpp
    src/SongInfo.cpp
    src/Localization.cpp
    src/AudioSettings.cpp
    src/StationCatalog.cpp
    src/Settings.cpp
    src/Logger.cpp
    ${GZCOM_DIR}/src/cRZCOMDllDirector.cpp
    ${GZCOM_DIR}/src/cRZBaseString.cpp
    ${GZCOM_DIR}/src/cRZBaseWinProc.cpp
    ${GZCOM_DIR}/src/ScriptedDialogWinProcBase.cpp
    ${GZCOM_DIR}/src/SC4UI.cpp
    ${GZCOM_DIR}/src/SC4AutoGamePause.cpp
    ${GZCOM_DIR}/src/StringResourceManager.cpp
)

# Logos of the game's stations (src/Resources.rc).
if (WIN32)
    enable_language(RC)
    target_sources(SC4RadioStation PRIVATE src/Resources.rc)
    # the .rc file names the PNG files relative to the repository root
    target_include_directories(SC4RadioStation PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
endif()

target_include_directories(SC4RadioStation PRIVATE ${GZCOM_DIR}/include)
target_link_libraries(SC4RadioStation PRIVATE shell32 ole32 windowscodecs uuid gdi32)
target_compile_definitions(SC4RadioStation PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)

if (MSVC)
    target_compile_options(SC4RadioStation PRIVATE /W3 /permissive-)
else()
    # MinGW is only useful for compile checks: the game's interfaces follow the
    # MSVC ABI, so release builds must be made with MSVC (see README).
    target_link_options(SC4RadioStation PRIVATE -static -static-libgcc -static-libstdc++)
endif()

set_target_properties(SC4RadioStation PROPERTIES PREFIX "" OUTPUT_NAME "SC4RadioStation")
