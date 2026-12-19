#[[
QuickJS integration for VisualSort.

Everything QuickJS-specific (sources, headers, language level, macros and
compiler options) is configured on the `quickjs` target through target_*
interfaces. The main CMakeLists.txt only includes this module and links the
resulting static library.
]]

function(visualsort_add_quickjs)
    set(qjs_dir "${PROJECT_SOURCE_DIR}/third_party/quickjs")

    add_library(quickjs STATIC
        "${qjs_dir}/quickjs.c"
        "${qjs_dir}/cutils.c"
        "${qjs_dir}/libregexp.c"
        "${qjs_dir}/libunicode.c"
        "${qjs_dir}/xsum.c"
    )

    target_include_directories(quickjs PUBLIC "${qjs_dir}")
    target_compile_features(quickjs PRIVATE c_std_11)
    target_compile_definitions(quickjs PRIVATE
        _GNU_SOURCE
        WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0601
    )

    if(MSVC)
        target_compile_options(quickjs PRIVATE
            /utf-8
            /wd4018 /wd4100 /wd4200 /wd4244 /wd4267 /wd4996
        )
    else()
        # QuickJS is vendored C code; silence its warnings while keeping strict
        # warnings enabled for every first-party target.
        target_compile_options(quickjs PRIVATE -w)
    endif()

    set_target_properties(quickjs PROPERTIES C_EXTENSIONS ON)
endfunction()
