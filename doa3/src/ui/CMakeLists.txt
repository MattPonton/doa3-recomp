# In-game overlay: Dear ImGui + the pad remapping panel, and the first-run
# setup screen that installs the game files from a disc image.

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)

set(UI_IMGUI_PLATFORM_BACKEND
    $<$<PLATFORM_ID:Windows>:${IMGUI_DIR}/backends/imgui_impl_win32.cpp>
    $<$<NOT:$<PLATFORM_ID:Windows>>:${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp>
)

add_library(doa3_ui STATIC
    doa3_ui.cpp
    pause_menu.cpp
    combat_overlay.cpp
    combat_world.cpp
    performance_overlay.cpp
    doa3_setup.cpp
    ui_sprites.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${UI_IMGUI_PLATFORM_BACKEND}
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)
if(WIN32)
    target_compile_definitions(doa3_ui PRIVATE IMGUI_IMPL_WIN32_DISABLE_GAMEPAD)
endif()

target_include_directories(doa3_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${IMGUI_DIR}
)

target_link_libraries(doa3_ui PRIVATE
    input_compat
    doa3_platform
)
if(WIN32)
    target_link_libraries(doa3_ui PRIVATE
        d3d11
        d3dcompiler
        dxgi
        xinput
        user32
        dwmapi
        comdlg32
        shell32
    )
endif()

# ImGui is third-party: build it clean but do not hold it to our warning level.
if(MSVC)
    target_compile_options(doa3_ui PRIVATE /W3 /WX-)
    set_property(TARGET doa3_ui PROPERTY MSVC_RUNTIME_CHECKS "")
endif()
