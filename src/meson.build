mu3io_min = static_library(
    'mu3io-min',
    name_prefix : '',
    include_directories : inc,
    implicit_include_directories : false,
    sources : [
        'mu3io/config.c',
        'mu3io/ledoutput.c',
        'mu3io/pipeimpl.c',
        'mu3io/serialimpl.c',
        'util/dprintf.c',
        'util/env.c',
    ],
)

mu3io_proxy = shared_library(
    'mu3io-proxy',
    name_prefix : '',
    include_directories : inc,
    implicit_include_directories : false,
    sources : [ 'mu3io/mu3io-proxy.c' ],
    link_with : [ mu3io_min ],
    dependencies : [ ws2_32_lib ],
)
