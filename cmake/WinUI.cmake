# Unpackaged, self-contained WinUI 3. Keep cppwinrt and the Windows metadata
# together so no generated header depends on the SDK projection's base.h.
set(deps "${CMAKE_BINARY_DIR}/winui")
set(runtime "${deps}/runtime")
set(projection "${deps}/generated")
function(cup_nuget id version hash dir)
    set(package "${deps}/${id}.${version}.nupkg")
    if(NOT EXISTS "${package}")
        file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/${id}/${version}/${id}.${version}.nupkg"
            "${package}.tmp" TLS_VERIFY ON EXPECTED_HASH "SHA256=${hash}")
        file(RENAME "${package}.tmp" "${package}")
    endif()
    file(SHA256 "${package}" actual)
    if(NOT actual STREQUAL hash)
        message(FATAL_ERROR "Invalid package: ${package}")
    endif()
    if(NOT EXISTS "${deps}/${dir}/${version}.stamp")
        file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${deps}/${dir}")
        file(TOUCH "${deps}/${dir}/${version}.stamp")
    endif()
endfunction()
file(MAKE_DIRECTORY "${deps}")
cup_nuget(microsoft.windowsappsdk 1.7.260224002 1f28e5cac92c59bbfcf2767240bcfa302cc38e069f6ea9cd579cd8c1f0ed6380 sdk)
cup_nuget(microsoft.windows.cppwinrt 2.0.250303.1 955e3051b35db1c00177ed14ab6b7b995c3b32a53fdb6c184ea53b1dba66e439 cpp)
# Only a metadata reference of Microsoft.UI.Xaml. No webview is instantiated.
cup_nuget(microsoft.web.webview2 1.0.2903.40 ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74 web)
set(msix "${deps}/sdk/tools/MSIX/win10-x64/Microsoft.WindowsAppRuntime.1.7.msix")
set(manifest "${deps}/winui.manifest")
set(generator "${CMAKE_CURRENT_LIST_DIR}/winui-runtime.ps1")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${generator}")
if(NOT EXISTS "${manifest}" OR "${generator}" IS_NEWER_THAN "${manifest}" OR "${CMAKE_CURRENT_LIST_FILE}" IS_NEWER_THAN "${manifest}")
    file(ARCHIVE_EXTRACT INPUT "${msix}" DESTINATION "${deps}/framework")
    execute_process(COMMAND powershell.exe -NoProfile -File "${generator}" "${deps}"
                    COMMAND_ERROR_IS_FATAL ANY)
endif()
add_custom_command(OUTPUT "${projection}/winrt/Microsoft.UI.Xaml.h"
    COMMAND "${deps}/cpp/bin/cppwinrt.exe" -in sdk -in "${deps}/sdk/lib/uap10.0.17763"
        -in "${deps}/sdk/lib/uap10.0" -in "${deps}/web/lib/Microsoft.Web.WebView2.Core.winmd"
        -out "${projection}"
    DEPENDS "${CMAKE_CURRENT_LIST_FILE}" VERBATIM)
add_custom_target(cup_winui_headers DEPENDS "${projection}/winrt/Microsoft.UI.Xaml.h")
add_dependencies(CupIsland cup_winui_headers)
target_include_directories(CupIsland BEFORE PRIVATE "${projection}" "${deps}/sdk/include")
target_compile_options(CupIsland PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/bigobj>)
target_sources(CupIsland PRIVATE "${manifest}"
    src/platform/winui/host.cpp src/platform/winui/shell.cpp src/platform/winui/controls.cpp
    src/platform/winui/pages.cpp src/platform/winui/preview.cpp src/platform/winui/motion.cpp)
add_custom_command(TARGET CupIsland POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${runtime}" "$<TARGET_FILE_DIR:CupIsland>" VERBATIM)
set_property(SOURCE src/platform/settings_surface.cpp APPEND PROPERTY COMPILE_DEFINITIONS CUP_WINUI_SETTINGS)
if(CUP_BUILD_TESTS)
    target_sources(CupIsland PRIVATE tests/winui_settings_test.cpp)
    set_property(SOURCE src/app/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS CUP_TEST_WINUI)
    add_test(NAME winui_settings COMMAND CupIsland --test-settings)
    set_tests_properties(winui_settings PROPERTIES TIMEOUT 45)
endif()
