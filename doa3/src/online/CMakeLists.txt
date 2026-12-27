# Online VS play (delay-based lockstep)

# ── GekkoNet (BSD-2): the lockstep input exchange ─────────────────────
# Built static, without its ASIO adapter: the port supplies its own UDP
# adapter (netplay.c) so lobby traffic and lockstep traffic share one socket.
set(GEKKO_DIR ${CMAKE_SOURCE_DIR}/third_party/GekkoNet)
file(GLOB GEKKO_SOURCES ${GEKKO_DIR}/src/*.cpp)
add_library(gekkonet STATIC ${GEKKO_SOURCES})
target_include_directories(gekkonet
    PUBLIC  ${GEKKO_DIR}/include
    PRIVATE ${GEKKO_DIR}/include/private
            ${GEKKO_DIR}/thirdparty)
target_compile_definitions(gekkonet PUBLIC GEKKONET_STATIC GEKKONET_NO_ASIO)
set_target_properties(gekkonet PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
if(MSVC)
    target_compile_options(gekkonet PRIVATE /W0 /WX- /EHsc)
    set_property(TARGET gekkonet PROPERTY MSVC_RUNTIME_CHECKS "")
endif()

# ── miniupnpc (BSD-3): opens the host's UDP port on the router ────────
set(UPNP_DIR ${CMAKE_SOURCE_DIR}/third_party/miniupnpc)
add_library(miniupnpc STATIC
    ${UPNP_DIR}/src/igd_desc_parse.c
    ${UPNP_DIR}/src/miniupnpc.c
    ${UPNP_DIR}/src/minixml.c
    ${UPNP_DIR}/src/minisoap.c
    ${UPNP_DIR}/src/minissdpc.c
    ${UPNP_DIR}/src/miniwget.c
    ${UPNP_DIR}/src/upnpcommands.c
    ${UPNP_DIR}/src/upnpdev.c
    ${UPNP_DIR}/src/upnpreplyparse.c
    ${UPNP_DIR}/src/upnperrors.c
    ${UPNP_DIR}/src/connecthostport.c
    ${UPNP_DIR}/src/portlistingparse.c
    ${UPNP_DIR}/src/receivedata.c
    ${UPNP_DIR}/src/addr_is_reserved.c
)
target_include_directories(miniupnpc
    PUBLIC  ${UPNP_DIR}/include
    PRIVATE ${UPNP_DIR} ${UPNP_DIR}/src)
if(WIN32)
    target_compile_definitions(miniupnpc
        PUBLIC  MINIUPNP_STATICLIB
        PRIVATE _WIN32_WINNT=0x0601 _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(miniupnpc PUBLIC ws2_32 iphlpapi)
else()
    target_compile_definitions(miniupnpc
        PUBLIC  MINIUPNP_STATICLIB
        PRIVATE _GNU_SOURCE)
endif()
if(MSVC)
    target_compile_options(miniupnpc PRIVATE /W0 /WX-)
    set_property(TARGET miniupnpc PROPERTY MSVC_RUNTIME_CHECKS "")
endif()

# ── the port's online code ────────────────────────────────────────────
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(ROLLBACK_LOOP_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop.generated.c")
add_custom_command(OUTPUT "${ROLLBACK_LOOP_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop.py" "${ROLLBACK_LOOP_SOURCE}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop.py"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/gen/recomp_0002.c" VERBATIM)
set(ONLINE_COMMON_SOURCES
    rollback.c
    rollback_checkpoint.c
    ../game/rollback_trial.c
    ../game/rollback_fight_checkpoint.c
    ../nv2a/nv2a_frontend.c
    rollback_nested.c
    netplay_session.c
    xbox_det.c
    netplay.c
    netboot.c
    net_upnp.c
    join_code.c
    lobby.c
)

add_library(doa3_online STATIC
    ${ONLINE_COMMON_SOURCES}
    ${ROLLBACK_LOOP_SOURCE}
    "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_input.generated.c"
    "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_time.generated.c"
)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_input.generated.c"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop_input.py"
        "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_input.generated.c"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop_input.py"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/gen/recomp_0002.c"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/recomp_manual.c" VERBATIM)

add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_time.generated.c"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop_time.py"
        "${CMAKE_CURRENT_BINARY_DIR}/rollback_loop_time.generated.c"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop_time.py"
        "${CMAKE_SOURCE_DIR}/tools/recomp/rollback_loop_input.py"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/gen/recomp_0002.c"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/gen/recomp_0006.c"
        "${CMAKE_SOURCE_DIR}/src/game/recomp/recomp_manual.c" VERBATIM)

target_include_directories(doa3_online
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/src/kernel
            ${CMAKE_SOURCE_DIR}/src/game/recomp/gen
)
target_link_libraries(doa3_online PUBLIC gekkonet miniupnpc doa3_platform)
if(WIN32)
    target_link_libraries(doa3_online PUBLIC ws2_32)
endif()
if(MSVC)
    target_compile_options(doa3_online PRIVATE /W3 /WX-)
    set_property(TARGET doa3_online PROPERTY MSVC_RUNTIME_CHECKS "")
    target_compile_definitions(doa3_online PRIVATE
        _CRT_SECURE_NO_WARNINGS
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
endif()

# The build ID that online play and netplay replays compare (build_stamp in
# netplay_session.c). Builds made from one commit share it, so Windows and
# Linux players of a release can play each other: GitHub Actions gives every
# job of a run the same GITHUB_SHA. DOA3_NET_BUILD (a -D option, which stays in
# the cache until cleared with -DDOA3_NET_BUILD=, or an environment variable;
# any text) sets it for local test builds that should play each other. With
# neither, each build gets its own ID from the executable (Windows: the link
# time; Linux: the GNU build ID) and plays only copies of itself.
set(_doa3_net_build "")
set(_doa3_net_id "")
if(DEFINED DOA3_NET_BUILD AND NOT "${DOA3_NET_BUILD}" STREQUAL "")
    set(_doa3_net_build "${DOA3_NET_BUILD}")
elseif(NOT "$ENV{DOA3_NET_BUILD}" STREQUAL "")
    set(_doa3_net_build "$ENV{DOA3_NET_BUILD}")
elseif(NOT "$ENV{GITHUB_SHA}" STREQUAL "")
    set(_doa3_net_build "$ENV{GITHUB_SHA}")
endif()
if(_doa3_net_build STREQUAL "")
    message(STATUS "Online build ID: from the executable (plays only copies of this build)")
else()
    string(SHA1 _doa3_net_hash "${_doa3_net_build}")
    string(SUBSTRING "${_doa3_net_hash}" 0 8 _doa3_net_id)
    message(STATUS "Online build ID: 0x${_doa3_net_id} (from \"${_doa3_net_build}\")")
endif()

if(NOT _doa3_net_id STREQUAL "")
    target_compile_definitions(doa3_online PRIVATE DOA3_NET_BUILD_ID=0x${_doa3_net_id}u)
endif()
