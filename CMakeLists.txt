cmake_minimum_required(VERSION 3.21)
project(CupIsland LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Link the MSVC C++ runtime into the exe, so it runs on PCs without the
# Visual C++ Redistributable and the installer doesn't need to ship it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
    add_compile_options(/W3 /EHsc /utf-8 /permissive-)
    add_compile_definitions(UNICODE _UNICODE)
    # Release builds keep debug info too (in each .obj: no shared .pdb for
    # parallel compiles to fight over), so the linker writes CupIsland.pdb:
    # what reads a crash or hang dump from an installed copy (decisions 013, 036).
    add_compile_options($<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<CONFIG:Debug>>>:/Z7>) # C++ only, not the .rc
else()
    add_compile_options(-Wall -Wextra -Wno-missing-field-initializers)
endif()

# --- core: pure C++, builds and tests on any OS --------------------------
add_library(cup_core STATIC
    src/core/alert_queue.cpp
    src/core/badges.cpp
    src/core/card_overlays.cpp
    src/core/commands.cpp
    src/core/content.cpp
    src/core/cover_palette.cpp
    src/core/dialog.cpp
    src/core/display_settle.cpp
    src/core/double_tap.cpp
    src/core/toast.cpp
    src/core/toast_stack.cpp
    src/core/easing.cpp
    src/core/file_dialog.cpp
    src/core/open_windows.cpp
    src/core/fullscreen.cpp
    src/core/hit_test.cpp
    src/core/island.cpp
    src/core/island_tint.cpp
    src/core/island_queries.cpp
    src/core/item_metrics.cpp
    src/core/keyboard.cpp
    src/core/json_reader.cpp
    src/core/layout.cpp
    src/core/menu.cpp
    src/core/groups.cpp
    src/core/keycaps.cpp
    src/core/segments.cpp
    src/core/lift.cpp
    src/core/lists.cpp
    src/core/motion.cpp
    src/core/liquid_glass.cpp
    src/core/placement.cpp
    src/core/shortcuts.cpp
    src/core/slot_layout.cpp
    src/core/split.cpp
    src/core/tabs.cpp
    src/core/text_edit.cpp
    src/core/text_wrap.cpp
    src/core/tokens.cpp
    src/core/tokens_json.cpp
    src/core/window_keys.cpp
    src/core/window_float.cpp
    src/core/window_stage.cpp
    src/core/window_sidebar.cpp
    src/core/window_layout.cpp
    src/core/window_page.cpp
    src/core/window_dialog.cpp
    src/core/window_menu.cpp
    src/core/window_wheel.cpp
    src/core/chip.cpp
    src/core/window_drag.cpp
    src/core/window_fields.cpp
    src/core/window_placement.cpp
)
target_include_directories(cup_core PUBLIC src)

# --- providers: data sources; the pure parts build on any OS -------------------
add_library(cup_providers STATIC
    src/providers/demo/demo_media_provider.cpp
    src/providers/lyrics/lrc.cpp
    src/providers/lyrics/lrclib.cpp
    src/providers/lyrics/lyrics_lookup.cpp
    src/providers/media/art_state.cpp
    src/providers/media/media_presenter.cpp
    src/providers/media/now_playing.cpp
    src/providers/media/playback_status.cpp
    src/providers/media/session_choice.cpp
    src/providers/media/tab_match.cpp
    src/providers/pomodoro/pomodoro_card.cpp
    src/providers/pomodoro/pomodoro_window.cpp
    src/providers/pomodoro/task_board.cpp
    src/providers/pomodoro/task_export.cpp
    src/providers/pomodoro/pomodoro_export.cpp
    src/providers/pomodoro/pomodoro_tasks.cpp
    src/providers/pomodoro/pomodoro_provider.cpp
    src/providers/pomodoro/pomodoro_session.cpp
    src/providers/pomodoro/pomodoro_stats.cpp
    src/providers/pomodoro/todo_list.cpp
    src/providers/system/settings_window.cpp
    src/providers/system/settings_page.cpp
    src/providers/system/settings_provider.cpp
    src/providers/system/system_panels.cpp
    src/providers/system/window_theme.cpp
    src/providers/file_store.cpp
    src/providers/own_apps.cpp
    src/providers/search/launchables.cpp
    src/providers/search/result_menu.cpp
    src/providers/search/result_rows.cpp
    src/providers/search/recent_files.cpp
    src/providers/search/search_provider.cpp
    src/providers/service_host.cpp
    src/providers/update/check_failure.cpp
    src/providers/update/release.cpp
    src/providers/update/release_json.cpp
    src/providers/update/update_provider.cpp
    src/providers/provider_registry.cpp
)
target_link_libraries(cup_providers PUBLIC cup_core cup_indexer) # the island talks to the file index (decisions 075, 076)

# --- indexer: the file index's logic (decision 075); pure, builds on any OS --
# The Windows service that reads volumes will link it; the island never does.
add_library(cup_indexer STATIC
    src/indexer/file_index.cpp
    src/indexer/folder_memo.cpp
    src/indexer/folder_access.cpp
    src/indexer/journal.cpp
    src/indexer/json.cpp
    src/indexer/protocol.cpp
    src/indexer/query.cpp
    src/indexer/snapshot.cpp
    src/indexer/usn_record.cpp
)
target_include_directories(cup_indexer PUBLIC src)

option(CUP_BUILD_TESTS "Build core tests" ON)
if(CUP_BUILD_TESTS)
    enable_testing()
    add_executable(cup_tests
        tests/badge_tests.cpp
        tests/command_tests.cpp
        tests/content_tests.cpp
        tests/cover_tests.cpp
        tests/display_settle_tests.cpp
        tests/double_tap_tests.cpp
        tests/file_dialog_tests.cpp
        tests/fullscreen_tests.cpp
            tests/indexer_protocol_tests.cpp
        tests/indexer_query_tests.cpp
        tests/indexer_tests.cpp
        tests/item_tests.cpp
        tests/page_row_tests.cpp
        tests/keyboard_tests.cpp
        tests/list_card_tests.cpp
        tests/group_tests.cpp
        tests/main.cpp
        tests/lyrics_tests.cpp
        tests/media_tests.cpp
        tests/menu_tests.cpp
        tests/motion_tests.cpp
        tests/placement_tests.cpp
        tests/pomodoro_stats_tests.cpp
        tests/pomodoro_tests.cpp
        tests/productivity_window_tests.cpp
        tests/provider_tests.cpp
        tests/unit_tests.cpp
        tests/update_tests.cpp
        tests/update_install_tests.cpp
        tests/scenario_runner.cpp
        tests/search_picking_tests.cpp
        tests/search_tests.cpp
        tests/search_command_tests.cpp
        tests/service_host_tests.cpp
        tests/service_update_tests.cpp
        tests/settings_tests.cpp
        tests/settings_new_tests.cpp
        tests/shortcut_settings_tests.cpp
        tests/store_tests.cpp
        tests/system_tests.cpp
        tests/task_export_tests.cpp
        tests/todo_tests.cpp
        tests/tokens_tests.cpp
        tests/window_tests.cpp
        tests/window_theme_tests.cpp
        tests/whats_new_tests.cpp
        tests/window_card_tests.cpp
        tests/window_menu_tests.cpp
        tests/window_wheel_tests.cpp
        tests/window_drag_tests.cpp
        tests/task_board_tests.cpp
        tests/window_field_tests.cpp
        tests/own_app_tests.cpp
    )
    target_link_libraries(cup_tests PRIVATE cup_providers cup_indexer)
    target_compile_definitions(cup_tests PRIVATE
        CUP_SCENARIO_DIR="${CMAKE_SOURCE_DIR}/tests/scenarios"
        CUP_TOKENS_FILE="${CMAKE_SOURCE_DIR}/assets/tokens.json")
    add_test(NAME core COMMAND cup_tests)
    if(WIN32)
        add_executable(liquid_shader_test tests/liquid_shader_test.cpp)
        target_link_libraries(liquid_shader_test PRIVATE d3dcompiler)
        add_test(NAME liquid_shader COMMAND liquid_shader_test)
    endif()
endif()

# --- app: Windows only ----------------------------------------------------
if(WIN32)
    # The app is x64-only (installer, TR §3). A 32-bit compiler here usually
    # means a default "Developer PowerShell for VS"; build.ps1 picks x64 itself.
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "32-bit compiler detected. Use .\\build.ps1, or an x64 developer environment, then delete ${CMAKE_BINARY_DIR} and configure again.")
    endif()
    enable_language(RC)

    # The version (decision 036). The Release workflow passes its own through
    # build.ps1 (-DCUP_VERSION=0.4.0); build.ps1 passes git's for a local build.
    # Configured without one (an IDE), it asks git here: "0.3.0" on a release
    # tag, "0.3.0-5-gabc1234" five commits on, "-dirty" with local changes.
    # Anything but X.Y.Z is a dev build, which never offers updates.
    set(CUP_VERSION "" CACHE STRING "The app's version, X.Y.Z (empty: ask git)")
    set(CUP_APP_VERSION "${CUP_VERSION}")
    if(NOT CUP_APP_VERSION)
        execute_process(COMMAND git describe --tags --match "v[0-9]*" --dirty
                        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE CUP_APP_VERSION
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE describeFailed)
        if(describeFailed OR NOT CUP_APP_VERSION)
            set(CUP_APP_VERSION "0.0.0-dev") # no git, or no release tag yet
        endif()
    endif()
    string(REGEX REPLACE "^v" "" CUP_APP_VERSION "${CUP_APP_VERSION}")
    set(CUP_VERSION_MAJOR 0)
    set(CUP_VERSION_MINOR 0)
    set(CUP_VERSION_PATCH 0)
    if(CUP_APP_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
        set(CUP_VERSION_MAJOR ${CMAKE_MATCH_1})
        set(CUP_VERSION_MINOR ${CMAKE_MATCH_2})
        set(CUP_VERSION_PATCH ${CMAKE_MATCH_3})
    endif()
    configure_file(src/app/cup_version.h.in "${CMAKE_BINARY_DIR}/generated/cup_version.h" @ONLY)
    message(STATUS "Cup Island version: ${CUP_APP_VERSION}")

    # SDK only. The WebView2 runtime is optional and only opened by Settings.
    set(wv_root "${CMAKE_BINARY_DIR}/webview2")
    if(NOT EXISTS "${wv_root}/build/native/include/WebView2.h")
        file(DOWNLOAD
            "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.2903.40/microsoft.web.webview2.1.0.2903.40.nupkg"
            "${wv_root}.zip" TLS_VERIFY ON
            EXPECTED_HASH SHA256=ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74)
        file(ARCHIVE_EXTRACT INPUT "${wv_root}.zip" DESTINATION "${wv_root}")
    endif()
    file(GLOB settings_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/settings/*")
    set_source_files_properties(assets/settings.rc PROPERTIES OBJECT_DEPENDS "${settings_files}")

    add_executable(CupIsland
        assets/settings.rc
        src/platform/settings_surface.cpp
        assets/cup_island.rc
        src/app/file_picker.cpp
        src/app/keyboard_input.cpp
        src/app/menu_input.cpp
        src/app/live_tokens.cpp
        src/app/main.cpp
        src/app/provider_windows.cpp
        src/app/window_typing.cpp
        src/app/surface.cpp
        src/platform/autostart.cpp
        src/platform/badge_dots.cpp
        src/platform/toast_layer.cpp
        src/platform/toast_stack.cpp
        src/platform/menu_layer.cpp
        src/platform/wheel_layer.cpp
        src/platform/nav_pick.cpp
        src/platform/blob.cpp
        src/platform/blob_motion.cpp
        src/platform/blob_backdrop.cpp
        src/platform/blob_liquid.cpp
        src/platform/blob_shape.cpp
        src/platform/crash_report.cpp
        src/platform/displays.cpp
        src/platform/element_art.cpp
        src/platform/element_painting.cpp
        src/platform/field_painting.cpp
        src/platform/figures.cpp
        src/platform/icon_outline.cpp
        src/platform/effects.cpp
        src/platform/element_parts.cpp
        src/platform/progress_wave.cpp
        src/platform/element_visuals.cpp
        src/platform/dropping_text.cpp
        src/platform/rolling_text.cpp
        src/platform/top_glow.cpp
        src/platform/switch_parts.cpp
        src/platform/segments_parts.cpp
        src/platform/shine.cpp
        src/platform/list_viewports.cpp
        src/platform/file_dialog_select.cpp
        src/platform/file_dialog_watcher.cpp
        src/platform/file_watcher.cpp
        src/platform/foreground.cpp
        src/platform/fullscreen_watcher.cpp
        src/platform/glass.cpp
        src/platform/graphics_device.cpp
        src/platform/hotkeys.cpp
        src/platform/interaction_layer.cpp
        src/platform/log.cpp
        src/platform/liquid_bridge.cpp
        src/platform/liquid_capture.cpp
        src/platform/liquid_glass.cpp
        src/platform/liquid_glass_build.cpp
        src/platform/liquid_glass_draw.cpp
        src/platform/pill_renderer.cpp
        src/platform/render_layer.cpp
        src/platform/single_instance.cpp
        src/platform/app_identity.cpp
        src/platform/spring_motion.cpp
        src/platform/text_input.cpp
        src/platform/save_dialog.cpp
        src/platform/snap_bar.cpp
        src/platform/stay_on_top.cpp
        src/platform/tap_hook.cpp
        src/platform/tray_icon.cpp
        src/platform/watchdog.cpp
        src/platform/provider_window.cpp
        src/platform/provider_window_messages.cpp
        src/platform/window_name.cpp
        src/platform/wall_clock.cpp
        src/providers/lyrics/lrclib_fetch.cpp
        src/providers/media/app_activation.cpp
        src/providers/media/app_volume.cpp
        src/providers/media/browser_tabs.cpp
        src/providers/media/smtc_media_provider.cpp
        src/providers/media/smtc_reader.cpp
        src/providers/media/smtc_reader_reads.cpp
        src/providers/media/smtc_reading.cpp
        src/providers/search/windows_apps.cpp
        src/providers/service_link.cpp
        src/service/index_client.cpp
        src/providers/system/theme_provider.cpp
        src/providers/update/github.cpp
    )
    # The icon isn't an #include, so the build doesn't see it change on its own.
    set_source_files_properties(assets/cup_island.rc PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/assets/cup_island.ico;${CMAKE_SOURCE_DIR}/assets/productivity.ico;${CMAKE_SOURCE_DIR}/assets/grab.cur;${CMAKE_SOURCE_DIR}/assets/grabbing.cur")
    target_include_directories(CupIsland PRIVATE "${CMAKE_BINARY_DIR}/generated") # cup_version.h, for the code and the .rc
    target_include_directories(CupIsland PRIVATE "${wv_root}/build/native/include" "${CMAKE_SOURCE_DIR}/assets")
    target_link_libraries(CupIsland PRIVATE "${wv_root}/build/native/x64/WebView2LoaderStatic.lib" Shlwapi Version
        cup_providers WindowsApp CoreMessaging User32 Advapi32 Ole32 OleAut32 Dbghelp d3d11 d3dcompiler d2d1 dxguid dwrite dxgi dwmapi shell32 Shcore wevtapi)
    # Release: a GUI app, no console window (quit from the tray icon). Debug keeps
    # the console for the log. mainCRTStartup lets main() stay the entry point.
    # /DEBUG writes the pdb; it would turn off /OPT:REF and /OPT:ICF, so they're asked back.
    target_link_options(CupIsland PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:/SUBSYSTEM:WINDOWS>
        $<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>
        $<$<NOT:$<CONFIG:Debug>>:/DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:/OPT:REF>
        $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>)
    # Dev builds read and live-reload the source tree's tokens.json directly.
    target_compile_definitions(CupIsland PRIVATE CUP_TOKENS_SOURCE_PATH=L"${CMAKE_SOURCE_DIR}/assets/tokens.json")

    # The file index service and its terminal client (decision 075). Console
    # subsystem: the Service Control Manager starts it without a window, and
    # --console runs it in a terminal. Neither links the island's code.
    add_executable(CupIslandIndex
        src/service/answers.cpp
        src/service/main.cpp
        src/service/pipe_server.cpp
        src/service/self_update.cpp
        src/service/service_control.cpp
        src/service/service_log.cpp
        src/service/volume_io.cpp
        src/service/volume_watcher.cpp
    )
    target_include_directories(CupIslandIndex PRIVATE "${CMAKE_BINARY_DIR}/generated") # cup_version.h: the same version as the app (decision 076)
    # cup_providers for the release rules it shares with the app's updater (providers/update/release*).
    target_link_libraries(CupIslandIndex PRIVATE cup_indexer cup_providers Advapi32 Shell32 Ole32 Uuid Winhttp Bcrypt)
    target_link_options(CupIslandIndex PRIVATE $<$<NOT:$<CONFIG:Debug>>:/DEBUG> $<$<NOT:$<CONFIG:Debug>>:/OPT:REF> $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>)
    add_executable(cupindex src/service/cupindex.cpp src/service/index_client.cpp)
    target_link_libraries(cupindex PRIVATE cup_indexer Advapi32)

    # C++/WinRT headers ship in the Windows SDK; most setups already have
    # them on the include path, this covers the ones that don't.
    if(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
        set(CUP_CPPWINRT_DIR "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/Include/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/cppwinrt")
        if(EXISTS "${CUP_CPPWINRT_DIR}")
            target_include_directories(CupIsland PRIVATE "${CUP_CPPWINRT_DIR}")
        endif()
    endif()
endif()
