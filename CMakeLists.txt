cmake_minimum_required(VERSION 3.20)
project(sims2_mac LANGUAGES CXX OBJCXX)

# Un arbol sin CMAKE_BUILD_TYPE compila sin optimizar (varias veces mas lento): por defecto, Release.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link against macky-core (sibling repo in MackyGames/)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../macky-core" "${CMAKE_CURRENT_BINARY_DIR}/macky_core")

add_library(sims2_data STATIC
    src/dbpf.cpp
    src/delete_key.cpp
    src/language.cpp
    src/shader_prep.cpp
    src/sources.cpp
    src/steam_guest.cpp
)

target_include_directories(sims2_data
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(sims2_data
    PUBLIC
        macky_core
)

add_executable(TheSims2 MACOSX_BUNDLE
    src/main.cpp
    src/prepare_screen.cpp
    src/ui_overlay.mm
)

set_source_files_properties(src/ui_overlay.mm PROPERTIES
    COMPILE_FLAGS "-fobjc-arc"
)

set_target_properties(TheSims2 PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/Info.plist"
    OUTPUT_NAME "TheSims2"
)

target_link_libraries(TheSims2
    PRIVATE
        sims2_data
        "-framework AppKit"
        "-framework CoreGraphics"
        "-framework CoreText"
        "-framework Foundation"
        "-framework ImageIO"
)

add_custom_command(TARGET TheSims2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/macky_core/macky_basic.metallib"
        "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/macky_basic.metallib"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns"
        "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/AppIcon.icns"
    COMMAND ${CMAKE_COMMAND} -E touch "$<TARGET_BUNDLE_DIR:TheSims2>"
    COMMENT "Copying Metal library and AppIcon.icns into TheSims2.app/Contents/Resources"
)

# Text tables of the app (locale/<code>.strings) and macky-core's, into Resources/locale.
macky_bundle_locale(TheSims2 GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/locale")

# "Preparing the game": macky_recomp into Contents/Helpers (signed) and the coverage maps (addresses and
# edges per exe SHA-256, no game bytes) into Resources/coverage. The .dylib is never packaged.
macky_bundle_recomp(TheSims2 COVERAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/data/coverage")

# Seed pipeline list (keys only: shader hashes and state, no game bytes): the first start of a new
# user already arrives compiled. Imported from friends' zips with macky-core/tools/importar_datos_amigos.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/data/pso_manifest.tsv")
    add_custom_command(TARGET TheSims2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data/pso_manifest.tsv"
            "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/pso_manifest.tsv"
        COMMENT "Copying data/pso_manifest.tsv into TheSims2.app/Contents/Resources"
    )
endif()

enable_testing()

add_executable(test_dbpf
    tests/test_dbpf.cpp
)

target_link_libraries(test_dbpf
    PRIVATE
        sims2_data
)

add_test(NAME sims2_dbpf COMMAND test_dbpf)

add_executable(inspect_materials
    tools/inspect_materials.cpp
)

target_link_libraries(inspect_materials
    PRIVATE
        sims2_data
)

add_executable(prepare_shaders
    tools/prepare_shaders.cpp
)

target_link_libraries(prepare_shaders
    PRIVATE
        sims2_data
)

add_executable(test_shader_prep
    tests/test_shader_prep.cpp
)

target_link_libraries(test_shader_prep
    PRIVATE
        sims2_data
)

add_test(NAME sims2_shader_prep COMMAND test_shader_prep)

add_executable(test_language
    tests/test_language.cpp
)
target_link_libraries(test_language
    PRIVATE
        sims2_data
)
target_compile_definitions(test_language PRIVATE SIMS2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME sims2_language COMMAND test_language)

add_executable(test_delete_key
    tests/test_delete_key.cpp
)
target_link_libraries(test_delete_key
    PRIVATE
        sims2_data
)
add_test(NAME sims2_delete_key COMMAND test_delete_key)

# Sources of the user's copy (Steam / EA App / disc): detection + bounded SteamStub boot without a window.
add_executable(test_steam_boot
    tests/test_steam_boot.cpp
)
target_link_libraries(test_steam_boot
    PRIVATE
        sims2_data
)
add_test(NAME sims2_steam_boot COMMAND test_steam_boot)
set_tests_properties(sims2_steam_boot PROPERTIES SKIP_RETURN_CODE 77)
# The whole SteamStub run with the app's Steam wiring (sims2::PrepareSteamGuest), never with the real client:
#  - _full: Steam closed (ActiveProcess pid 0): the DRM asks steam://run/3314070// and quits (~35 s).
#  - _sim: simulated client, logged on but NOT owning the game: the DRM asks for the ownership ticket and
#    refuses ("Application load error 6:0000065432"), ~70 s with Valve's steamclient.dll on the Mac.
add_test(NAME sims2_steam_boot_full COMMAND test_steam_boot)
set_tests_properties(sims2_steam_boot_full PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "SIMS2_STEAM_BOOT_FULL=1" LABELS slow)
add_test(NAME sims2_steam_boot_sim COMMAND test_steam_boot)
set_tests_properties(sims2_steam_boot_sim PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "SIMS2_STEAM_CLIENT_SIM=1" LABELS slow)

# Tests rely on assert(); keep it active even in Release (see macky-core/CMakeLists.txt).
foreach(sims2_test test_dbpf test_shader_prep test_language test_delete_key test_steam_boot)
    target_compile_options(${sims2_test} PRIVATE -UNDEBUG)
endforeach()
