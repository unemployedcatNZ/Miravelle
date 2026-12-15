# Common compiler settings applied to every Miravelle target.
function(miravelle_configure_target target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4             # high warning level
            /permissive-    # strict standard conformance
            /utf-8          # source and execution charset are UTF-8
            /Zc:__cplusplus # report the real C++ version
        )
        target_compile_definitions(${target} PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
        )
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
