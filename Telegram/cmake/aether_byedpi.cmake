# This file is part of Aether, a Telegram Desktop fork.

add_library(aether_byedpi STATIC)
init_target(aether_byedpi "(external)")

add_library(aether::byedpi ALIAS aether_byedpi)

set(byedpi_loc ${src_loc}/senta/byedpi)

nice_target_sources(aether_byedpi ${byedpi_loc}
PRIVATE
    byedpi_compat.h
    conev.c
    conev.h
    desync.c
    desync.h
    error.h
    main.c
    mpool.c
    mpool.h
    packets.c
    packets.h
    params.h
    proxy.c
    proxy.h
)

target_include_directories(aether_byedpi
PRIVATE
    ${byedpi_loc}
)

if (WIN32)
    target_compile_definitions(aether_byedpi
    PRIVATE
        _CRT_SECURE_NO_WARNINGS
    )
    target_link_libraries(aether_byedpi
    PUBLIC
        ws2_32
        mswsock
    )
endif()

if (MSVC)
    add_library(aether_byedpi_warnings_off INTERFACE)
    target_compile_options(aether_byedpi_warnings_off
    INTERFACE
        /W0
        /WX-
    )
    target_link_libraries(aether_byedpi PRIVATE aether_byedpi_warnings_off)
else()
    target_compile_options(aether_byedpi PRIVATE -w)
endif()
