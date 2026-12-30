cmake_minimum_required(VERSION 3.20)
project(sims2_mac LANGUAGES CXX OBJCXX)

# A tree without CMAKE_BUILD_TYPE builds unoptimized (several times slower): default to Release.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link against macky-core (sibling repo in MackyGames/, overridable for worktrees)
set(MACKY_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../macky-core" CACHE PATH "Path to macky-core")
add_subdirectory("${MACKY_CORE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/macky_core")

add_library(sims2_data STATIC
    src/delete_key.cpp
    src/language.cpp
    src/launcher_data.cpp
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
    src/boot_style.mm
    src/boot_screen_sims2.mm
    src/boot_art.mm
    src/boot_screen_original.mm
)

set_source_files_properties(src/boot_style.mm src/boot_screen_sims2.mm src/boot_art.mm src/boot_screen_original.mm PROPERTIES
    COMPILE_FLAGS "-fobjc-arc"
)

set_target_properties(TheSims2 PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/Info.plist"
    OUTPUT_NAME "TheSims2"
)
# LSMinimumSystemVersion (macky-core's MACKY_MACOS_MIN), the category and LSSupportsGameMode (macOS Game Mode in
# native full screen) come from macky-core, not from resources/Info.plist. So do the version (version.txt) and where
# the app looks for a newer one (resources/update.cfg).
macky_game_info_plist(TheSims2 CATEGORY public.app-category.simulation-games)

target_link_libraries(TheSims2
    PRIVATE
        sims2_data
        "-framework AppKit"
        "-framework CoreGraphics"
        "-framework CoreText"
        "-framework Foundation"
        "-framework ImageIO"
)

# App icon (Icon Composer, resources/AppIcon.icon): actool compiles it into Assets.car, which macOS 26+
# shows as a native icon (a plain .icns gets boxed in a gray square there), plus AppIcon.icns for
# older systems. Info.plist names both (CFBundleIconName / CFBundleIconFile). The artwork is in
# git by Esteban's decision (2026-12-27), so every clone builds with the icon; author in CREDITS.md.
set(SIMS2_ICON_SRC "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icon")
set(SIMS2_ICON_OUT "${CMAKE_CURRENT_BINARY_DIR}/appicon")
if(EXISTS "${SIMS2_ICON_SRC}/Assets/plumbob.png")
    file(GLOB SIMS2_ICON_ASSETS CONFIGURE_DEPENDS "${SIMS2_ICON_SRC}/Assets/*")
    add_custom_command(
        OUTPUT "${SIMS2_ICON_OUT}/Assets.car" "${SIMS2_ICON_OUT}/AppIcon.icns"
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${SIMS2_ICON_OUT}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${SIMS2_ICON_OUT}"
        COMMAND xcrun actool "${SIMS2_ICON_SRC}" --compile "${SIMS2_ICON_OUT}" --platform macosx
            --minimum-deployment-target 14.0 --app-icon AppIcon --include-all-app-icons
            --output-partial-info-plist "${SIMS2_ICON_OUT}/partial.plist" > "${SIMS2_ICON_OUT}/actool.log"
        COMMAND ${CMAKE_COMMAND} -E cat "${SIMS2_ICON_OUT}/AppIcon.icns" > /dev/null
        DEPENDS "${SIMS2_ICON_SRC}/icon.json" ${SIMS2_ICON_ASSETS}
        COMMENT "Compiling the app icon (actool)"
        VERBATIM)
    add_custom_target(sims2_appicon DEPENDS "${SIMS2_ICON_OUT}/Assets.car" "${SIMS2_ICON_OUT}/AppIcon.icns")
    add_dependencies(TheSims2 sims2_appicon)
    add_custom_command(TARGET TheSims2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SIMS2_ICON_OUT}/AppIcon.icns" "${SIMS2_ICON_OUT}/Assets.car"
            "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/"
        COMMENT "Copying the app icon into TheSims2.app/Contents/Resources")
    # POST_BUILD only runs on relink: relink when the icon changes, or a new icon never reaches the bundle.
    set_property(TARGET TheSims2 APPEND PROPERTY LINK_DEPENDS "${SIMS2_ICON_OUT}/Assets.car")
else()
    message(STATUS "No icon art in resources/AppIcon.icon/Assets/: the app uses the generic icon")
endif()

add_custom_command(TARGET TheSims2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/macky_core/macky_basic.metallib"
        "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/macky_basic.metallib"
    COMMAND ${CMAKE_COMMAND} -E touch "$<TARGET_BUNDLE_DIR:TheSims2>"
    COMMENT "Copying Metal library into TheSims2.app/Contents/Resources"
)

# Text tables of the app (locale/<code>.strings) and macky-core's, into Resources/locale.
macky_bundle_locale(TheSims2 GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/locale")
# It copies them after a link: relink when a text changes, or the app keeps the old one.
file(GLOB SIMS2_LOCALE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/locale/*.strings")
set_property(TARGET TheSims2 APPEND PROPERTY LINK_DEPENDS ${SIMS2_LOCALE_FILES})

# "Preparing the game": macky_recomp into Contents/Helpers (signed) and the coverage maps (addresses and
# edges per exe SHA-256, no game bytes) into Resources/coverage. The .dylib is never packaged.
macky_bundle_recomp(TheSims2 COVERAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/data/coverage")

# The launcher's helper (tools/launcher_helper.mm), next to macky_recomp in Contents/Helpers.
add_executable(sims2_launcher_helper tools/launcher_helper.mm)
set_source_files_properties(tools/launcher_helper.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_link_libraries(sims2_launcher_helper PRIVATE sims2_data "-framework CoreGraphics" "-framework Foundation" "-framework ImageIO")
add_dependencies(TheSims2 sims2_launcher_helper)

# Pack icons bundled into the app (cmake/bundle_pack_art.cmake). In git by Esteban's decision (2026-12-27);
# authors in CREDITS.md.
set(SIMS2_PACK_ART_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources/pack-icons"
    CACHE PATH "Folder with the pack icons (<pack id>.png) to put into TheSims2.app")

# The launcher (SwiftUI): what opens with the app. It starts the game, TheSims2, which stays next to it.
find_program(MACKY_SWIFTC swiftc REQUIRED)
# Screens, steps and texts are macky-core's; here are only the look, the packs and what this game supports.
file(GLOB SIMS2_LAUNCHER_SOURCES CONFIGURE_DEPENDS "${MACKY_CORE_DIR}/launcher/*.swift" "${CMAKE_CURRENT_SOURCE_DIR}/launcher/*.swift")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/TheSims2Launcher"
    COMMAND ${MACKY_SWIFTC} -swift-version 6 -parse-as-library -O -target arm64-apple-macosx26.0
            ${SIMS2_LAUNCHER_SOURCES} -o "${CMAKE_BINARY_DIR}/TheSims2Launcher"
    DEPENDS ${SIMS2_LAUNCHER_SOURCES}
    COMMENT "Compiling the launcher (Swift)"
    VERBATIM
)
add_custom_target(sims2_launcher ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/TheSims2Launcher" "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/MacOS/"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Helpers"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:sims2_launcher_helper>" "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Helpers/"
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Helpers/sims2_launcher_helper"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/resources/logo.png" "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/"
    COMMAND ${CMAKE_COMMAND} "-DSRC=${SIMS2_PACK_ART_DIR}" "-DDST=$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/packs"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/bundle_pack_art.cmake"
    DEPENDS "${CMAKE_BINARY_DIR}/TheSims2Launcher"
)
add_dependencies(sims2_launcher TheSims2 sims2_launcher_helper)

# Seed pipeline list (keys only: shader hashes and state, no game bytes): the first start of a new
# user already arrives compiled. Imported from friends' zips with macky-core/tools/import_friend_data.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/data/pso_manifest.tsv")
    add_custom_command(TARGET TheSims2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data/pso_manifest.tsv"
            "$<TARGET_BUNDLE_CONTENT_DIR:TheSims2>/Resources/pso_manifest.tsv"
        COMMENT "Copying data/pso_manifest.tsv into TheSims2.app/Contents/Resources"
    )
endif()

enable_testing()

# The DBPF reader and its test now live in macky-core (macky::formats, ctest "dbpf").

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

# The launcher's data (packs, which folder is a copy, sound setting) over synthetic folders.
add_executable(test_launcher_data tests/test_launcher_data.cpp)
target_link_libraries(test_launcher_data PRIVATE sims2_data)
add_test(NAME sims2_launcher_data COMMAND test_launcher_data)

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

# The Sims 2 boot screen must stay pixel-identical to the pre-core renderer (tests/reference).
add_executable(test_boot_screen_sims2
    tests/test_boot_screen_sims2.mm
    tests/reference/ui_overlay_ref.mm
    src/boot_style.mm
    src/boot_screen_sims2.mm
    src/boot_art.mm
    src/boot_screen_original.mm
)
set_source_files_properties(tests/test_boot_screen_sims2.mm tests/reference/ui_overlay_ref.mm
    src/boot_style.mm src/boot_screen_sims2.mm src/boot_art.mm src/boot_screen_original.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_include_directories(test_boot_screen_sims2 PRIVATE tests/reference)
target_link_libraries(test_boot_screen_sims2
    PRIVATE
        sims2_data
        "-framework AppKit"
        "-framework CoreGraphics"
        "-framework CoreText"
        "-framework Foundation"
        "-framework ImageIO"
        "-framework UniformTypeIdentifiers"
)
target_compile_definitions(test_boot_screen_sims2 PRIVATE SIMS2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME sims2_boot_screen COMMAND test_boot_screen_sims2)

# The loading screen in a window with controls, without starting the game; also writes captures (docs/capturas).
add_executable(sims2_loading_preview tools/loading_preview.cpp src/boot_style.mm src/boot_screen_sims2.mm
    src/boot_art.mm src/boot_screen_original.mm)
target_link_libraries(sims2_loading_preview PRIVATE sims2_data "-framework AppKit" "-framework CoreGraphics"
    "-framework CoreText" "-framework Foundation" "-framework ImageIO")

# Tests rely on assert(); keep it active even in Release (see macky-core/CMakeLists.txt).
foreach(sims2_test test_shader_prep test_language test_delete_key test_launcher_data test_steam_boot test_boot_screen_sims2)
    target_compile_options(${sims2_test} PRIVATE -UNDEBUG)
endforeach()
