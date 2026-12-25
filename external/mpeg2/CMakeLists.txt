# Builds the video decoder in external/libmpeg2, from the files of it that are plain C. The
# library's own build needs POSIX threads, and assembly or intrinsics for each processor.
#
# What's here takes the place of two parts of the library, which itself isn't changed:
#
#   threads.c   its thread functions. The decoder is only ever told to use one thread
#   include/    its headers with macros for one processor or compiler
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../libmpeg2/decoder/impeg2d.h")
    message(FATAL_ERROR "libmpeg2 is missing. Run: git submodule update --init")
endif()

set(SOURCES
    common/icv_sad.c
    common/icv_variance.c
    common/ideint.c
    common/ideint_cac.c
    common/ideint_debug.c
    common/ideint_function_selector_generic.c
    common/ideint_utils.c
    common/impeg2_buf_mgr.c
    common/impeg2_disp_mgr.c
    common/impeg2_format_conv.c
    common/impeg2_globals.c
    common/impeg2_idct.c
    common/impeg2_inter_pred.c
    common/impeg2_job_queue.c
    decoder/impeg2d_api_main.c
    decoder/impeg2d_bitstream.c
    decoder/impeg2d_d_pic.c
    decoder/impeg2d_debug.c
    decoder/impeg2d_dec_hdr.c
    decoder/impeg2d_decoder.c
    decoder/impeg2d_deinterlace.c
    decoder/impeg2d_function_selector_generic.c
    decoder/impeg2d_globals.c
    decoder/impeg2d_i_pic.c
    decoder/impeg2d_mc.c
    decoder/impeg2d_mv_dec.c
    decoder/impeg2d_pic_proc.c
    decoder/impeg2d_pnb_pic.c
    decoder/impeg2d_vld.c
    decoder/impeg2d_vld_tables.c
    # These two choose which functions to use. DISABLE_NEON makes that the ones in plain C,
    # whatever the processor is.
    common/arm/ideint_function_selector.c
    decoder/arm/impeg2d_function_selector.c)
list(TRANSFORM SOURCES PREPEND ../libmpeg2/)

add_library(mpeg2 STATIC ${SOURCES} threads.c
    include/icv_platform_macros.h
    include/impeg2_platform_macros.h)
set_target_properties(mpeg2 PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_compile_definitions(mpeg2 PRIVATE DISABLE_NEON)
target_include_directories(mpeg2 PRIVATE include)
target_include_directories(mpeg2 SYSTEM PUBLIC ../libmpeg2/common ../libmpeg2/decoder)
if(MSVC)
    target_compile_options(mpeg2 PRIVATE /W0)
else()
    target_compile_options(mpeg2 PRIVATE -w)
    if(CHAIN_YANKER_SANITIZE STREQUAL "address")
        # The library shifts negative numbers to the left, which C doesn't define. Every
        # compiler does the same with them. Its use of memory is still checked.
        target_compile_options(mpeg2 PRIVATE -fno-sanitize=undefined)
    endif()
endif()
