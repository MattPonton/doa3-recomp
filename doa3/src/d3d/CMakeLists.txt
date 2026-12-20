# D3D8→D3D11 Compatibility Layer
# Implements Xbox D3D8 interface backed by Direct3D 11

add_library(d3d8_compat STATIC
    d3d8_device.c
    d3d8_replay_images.c
    d3d8_presentation.c
    d3d8_resources.c
    d3d8_shaders.c
    d3d8_shader_cache.c
    d3d8_states.c
    d3d8_debug_views.c
    d3d8_post_glow.c
    d3d8_screenshot.c
    d3d8_combiners.c
    d3d8_vsh.c
)

target_include_directories(d3d8_compat PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
)

# D3D11 and DXGI libraries (native Windows SDK or Linux DXVK-Native + vkd3d)
target_link_libraries(d3d8_compat PUBLIC doa3_platform)
if(WIN32)
    target_link_libraries(d3d8_compat PUBLIC
        d3d11
        dxgi
        dxguid
        d3dcompiler
        bcrypt
    )
endif()

if(MSVC)
    target_compile_options(d3d8_compat PRIVATE
        /W4
        $<$<NOT:$<CONFIG:Debug>>:/O2>
    )
else()
    target_compile_options(d3d8_compat PRIVATE -Wall -Wextra -O2)
endif()
