# zstd 1.5.7 for GLideN64's texture cache (src/GLideNHQ/zstd), built from
# ndkLibs/zstd/lib. BSD-3-Clause (see LICENSE). Included by
# mupen64plus-video-gliden64/upstream/src/GLideNHQ/CMakeLists.txt.

set( ZSTD_DIR "${ANDROID_LIB_PATH}/zstd" )

file( GLOB ZSTD_SOURCES
    "${ZSTD_DIR}/lib/common/*.c"
    "${ZSTD_DIR}/lib/compress/*.c"
    "${ZSTD_DIR}/lib/decompress/*.c"
    "${ZSTD_DIR}/lib/dictBuilder/*.c" )

add_library( zstd_static STATIC ${ZSTD_SOURCES} )
set_target_properties( zstd_static PROPERTIES POSITION_INDEPENDENT_CODE ON )
target_include_directories( zstd_static PUBLIC "${ZSTD_DIR}/lib" )
target_include_directories( zstd_static PRIVATE "${ZSTD_DIR}/lib/common" )
target_compile_definitions( zstd_static PRIVATE ZSTD_DISABLE_ASM )
target_compile_options( zstd_static PRIVATE -O3 -fno-fast-math )
