#[[
Shared compiler configuration for first-party targets.

All macros, language levels and warning flags are attached with target_*
commands so they never leak into unrelated targets (such as QuickJS or tests).
]]

function(visualsort_configure_target target)
    target_compile_features(${target} PUBLIC cxx_std_17)
    target_include_directories(${target} PRIVATE "${CMAKE_BINARY_DIR}/generated")

    target_compile_definitions(${target} PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0A00
        UNICODE
        _UNICODE
    )

    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /W4 /permissive- /MP)
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -finput-charset=UTF-8
        )
    endif()
endfunction()
