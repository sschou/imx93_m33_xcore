add_library(drivers STATIC)

target_sources(drivers PRIVATE
    rpmsg/rpmsg.c
    storage/storage.c
    reset/reset.c
    can/can_drv.c
)

# public: headers other layers may use
target_include_directories(drivers PUBLIC include)
# private: rpmsg_priv.h, resource_table.h, addr_translation.h
target_include_directories(drivers PRIVATE rpmsg)

target_link_libraries(drivers
    PRIVATE zephyr_interface zephyr_generated_headers
)
