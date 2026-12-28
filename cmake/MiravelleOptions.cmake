option(MIRAVELLE_ASAN "Instrument Miravelle C++ targets with MSVC AddressSanitizer" OFF)
if(MIRAVELLE_ASAN)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64"
       OR NOT CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        message(FATAL_ERROR "Use the asan preset with x64 MSVC and RelWithDebInfo")
    endif()
    get_filename_component(asan_tools "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(NOT EXISTS "${asan_tools}/clang_rt.asan_dynamic-x86_64.dll" OR NOT EXISTS "${asan_tools}/llvm-symbolizer.exe")
        message(FATAL_ERROR "Install C++ AddressSanitizer in Visual Studio Installer and configure again")
    endif()
    # Tests also run from fresh shells and temporary working directories.
    configure_file("${asan_tools}/clang_rt.asan_dynamic-x86_64.dll"
                   "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/clang_rt.asan_dynamic-x86_64.dll" COPYONLY)
    configure_file("${asan_tools}/llvm-symbolizer.exe" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/llvm-symbolizer.exe" COPYONLY)
endif()

# Common compiler settings applied to every Miravelle target.
function(miravelle_configure_target target)
    if(MIRAVELLE_ASAN)
        target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/fsanitize=address>)
        target_link_options(${target} PRIVATE /DEBUG:FULL /INCREMENTAL:NO)
    endif()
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
