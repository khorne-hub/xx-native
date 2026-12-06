# mh4n_services_ldr: ldr:ro, the loader of the game's .cro modules (MHXX, MH Generations), with Azahar's CRO helper.
mh4n_module(
    SOURCES
        cro_helper.cpp
        ldr_ro.cpp
    DEPENDS
        mh4n_ipc
        mh4n_kernel
        mh4n_cpu
)
