function(split_version_string version_string)
    string(REGEX MATCH "([0-9]+)\\.([0-9]+)\\.([0-9]+)" version_components ${version_string})
    set(CMAKE_PROJECT_VERSION_MAJOR ${CMAKE_MATCH_1} PARENT_SCOPE)
    set(CMAKE_PROJECT_VERSION_MINOR ${CMAKE_MATCH_2} PARENT_SCOPE)
    set(CMAKE_PROJECT_VERSION_PATCH ${CMAKE_MATCH_3} PARENT_SCOPE)
endfunction()

# Library code reports errors through Mgtt::Common::Result; exceptions are
# disabled so the compiler rejects any throw/try/catch in it. PRIVATE: only
# the library's own sources are affected, consumers and test executables
# (e.g. GoogleTest) keep their settings.
function(mgtt_disable_exceptions target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /EHs-c-)
        target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0)
    else()
        target_compile_options(${target} PRIVATE -fno-exceptions)
    endif()
endfunction()
