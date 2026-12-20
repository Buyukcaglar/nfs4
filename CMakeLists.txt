cmake_minimum_required(VERSION 3.20)
project(nfs4port C)
# The PC build is the arithmetic reference: a multiply and an add are never fused into one operation
# (the guest's x87 code has no such operation), whatever the host processor offers.
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffp-contract=off")
endif()

set(CMAKE_C_STANDARD 11)

# Lifted game code. Generated locally by tools/lifter from the user's own nfs4.exe.
set(NFS4_GEN_DIR "${CMAKE_SOURCE_DIR}/_work/gen" CACHE PATH "Directory with lifted C sources")
file(GLOB NFS4_GEN_SOURCES CONFIGURE_DEPENDS "${NFS4_GEN_DIR}/nfs4_*.c")
if(NOT NFS4_GEN_SOURCES)
    message(FATAL_ERROR "No lifted sources in ${NFS4_GEN_DIR}. Run tools/lifter/lift.py first.")
endif()

add_library(x86core STATIC src/x86/x86.c)
target_include_directories(x86core PUBLIC src/x86)

add_library(nfs4_lifted STATIC ${NFS4_GEN_SOURCES})
target_link_libraries(nfs4_lifted PUBLIC x86core)

# function entry hook: crash trace and guest thread scheduling point (required)
target_compile_options(nfs4_lifted PRIVATE -include ${CMAKE_SOURCE_DIR}/src/x86/x86_trace.h)
# deterministic mode (NFS4_DET=1): call sites tick a virtual clock (x86.h); PC only
target_compile_definitions(nfs4_lifted PRIVATE X86_DET_TICKS)
# check build (-DNFS4_CHECK_PRESERVE=ON): traps when a lifted function returns with a register changed
# that tools/lifter/preserve.py proved it gives back unchanged
option(NFS4_CHECK_PRESERVE "check the lifter's preserved-register proofs at run time" OFF)
if(NFS4_CHECK_PRESERVE)
    target_compile_definitions(nfs4_lifted PRIVATE X86_CHECK_PRESERVE)
endif()

# mbedTLS for the online lobby: tools/fetch_deps.py puts it in _work/ext (configured by src/online/tls_config.h)
set(MBEDTLS_DIR "${CMAKE_SOURCE_DIR}/_work/ext/mbedtls-3.6.8" CACHE PATH "mbedTLS source tree")
file(GLOB MBEDTLS_SOURCES CONFIGURE_DEPENDS "${MBEDTLS_DIR}/library/*.c")
if(NOT MBEDTLS_SOURCES)
    message(FATAL_ERROR "No mbedTLS in ${MBEDTLS_DIR}. Run tools/fetch_deps.py first.")
endif()
add_library(tls_lib STATIC ${MBEDTLS_SOURCES})
target_include_directories(tls_lib PUBLIC ${MBEDTLS_DIR}/include src/online)
target_compile_definitions(tls_lib PUBLIC MBEDTLS_USER_CONFIG_FILE="tls_config.h")
if(WIN32)
    target_link_libraries(tls_lib PUBLIC ws2_32 bcrypt)
endif()

add_library(nfs4_runtime STATIC
    src/runtime/core.c src/runtime/galloc.c src/runtime/sched.c src/runtime/win_kernel.c src/runtime/win_misc.c src/runtime/win_nfs4.c src/runtime/win_sock.c src/platform/net_bsd.c
    src/online/online.c src/online/tls.c
    src/runtime/win_user.c src/runtime/win_module.c
    src/runtime/dinput.c src/runtime/native.c src/runtime/wide.c src/thrash/thrash.c src/thrash/gfxcap.c src/sound/eacsnd.c)
# PC only: the ordered driver-command capture (gfx.h, gfxcap.c) and the natives' differential log
# (native.c, NFS4_NATLOG=1) for tools/det_check.py
target_compile_definitions(nfs4_runtime PRIVATE GFX_CAPTURE NFS4_PC_CHECKS)
target_include_directories(nfs4_runtime PUBLIC src/runtime src/thrash src/platform src/online)
target_link_libraries(nfs4_runtime PUBLIC x86core tls_lib)

# Build id (tools/buildid.py): commit, dirty state, compiler/flag and generated-code hashes, compiled in
# and logged at start; build_manifest.json beside the program has the full record. Regenerated on every
# build, rewritten only when something changed.
find_program(NFS4_PYTHON NAMES python python3 REQUIRED)
set(NFS4_BUILD_ID_C "${CMAKE_BINARY_DIR}/build_id.c")
string(TOUPPER "${CMAKE_BUILD_TYPE}" NFS4_BT)
add_custom_target(nfs4_build_id ALL
    COMMAND ${NFS4_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/buildid.py --c-file ${NFS4_BUILD_ID_C} --platform pc
            --compiler ${CMAKE_C_COMPILER} --flags "${CMAKE_C_FLAGS} ${CMAKE_C_FLAGS_${NFS4_BT}}"
            --manifest ${CMAKE_BINARY_DIR}/build_manifest.json
    BYPRODUCTS ${NFS4_BUILD_ID_C}
    COMMENT "build id"
    VERBATIM)
set_source_files_properties(${NFS4_BUILD_ID_C} PROPERTIES GENERATED TRUE)

# PC reference build
add_executable(nfs4 ${NFS4_BUILD_ID_C} src/platform/pc/main_pc.c src/platform/pc/plat_pc.c src/platform/pc/gfx_gl.c src/platform/pc/winui.c src/platform/pc/input_sdl.c src/platform/pc/audio_sdl.c
    src/platform/keyq.c
    src/runtime/autopilot.c)
target_link_libraries(nfs4 PRIVATE nfs4_runtime nfs4_lifted nfs4_runtime SDL2 epoxy m pthread ws2_32 bcrypt)
add_dependencies(nfs4 nfs4_build_id)
target_include_directories(nfs4 PRIVATE src)
# exe and window icon: the owner's artwork from tools/make_art.py, when made (resource 1, see main_pc.c)
set(NFS4_ICON "${CMAKE_SOURCE_DIR}/_work/art/nfs4.ico")
# release builds (tools/release.py): a windowed program without a console; the log goes to USER/nfs4.log
option(NFS4_GUI "Windows: build without a console window" OFF)
if(WIN32 AND NFS4_GUI)
    target_link_options(nfs4 PRIVATE -mwindows)
endif()
if(WIN32)
    enable_language(RC)
    if(EXISTS "${NFS4_ICON}")
        set(NFS4_ICON_LINE "1 ICON \"${NFS4_ICON}\"")
    endif()
    configure_file(src/platform/pc/nfs4.rc.in "${CMAKE_BINARY_DIR}/nfs4.rc" @ONLY)
    set_source_files_properties("${CMAKE_BINARY_DIR}/nfs4.rc" PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/src"
        OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md;${CMAKE_SOURCE_DIR}/src/version.h")
    target_sources(nfs4 PRIVATE "${CMAKE_BINARY_DIR}/nfs4.rc")
    target_link_libraries(nfs4 PRIVATE dwmapi uxtheme shell32 gdi32)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    # the lifted code is machine-made: silence style warnings, keep real ones
    target_compile_options(nfs4_lifted PRIVATE -fno-strict-aliasing -fwrapv
        -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses-equality)
    target_compile_options(x86core PRIVATE -Wall -Wextra -fno-strict-aliasing)
    target_compile_options(nfs4_runtime PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-strict-aliasing)
endif()

# host tests (ctest in the build folder): the x87 rounding helpers, fast paths against the reference
# paths and the C library (tools/tests/x87_round_test.c)
enable_testing()
add_executable(x87_round_test tools/tests/x87_round_test.c)
target_link_libraries(x87_round_test PRIVATE x86core m)
add_test(NAME x87_round COMMAND x87_round_test)
