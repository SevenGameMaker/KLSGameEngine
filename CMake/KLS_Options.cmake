# Common compiler settings shared by the engine and example applications.

add_library(KLS_BuildOptions INTERFACE)

if(MSVC)
    target_compile_options(KLS_BuildOptions INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:/W3>
        $<$<COMPILE_LANGUAGE:CXX>:/sdl>
        $<$<COMPILE_LANGUAGE:CXX>:/permissive->
        $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>
    )

    target_compile_definitions(KLS_BuildOptions INTERFACE
        UNICODE
        _UNICODE
    )
endif()