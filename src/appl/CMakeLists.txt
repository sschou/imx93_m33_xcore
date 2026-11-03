add_library(appl STATIC)

target_sources(appl PRIVATE
    heartbeat.c
    service.c
    telemetry.c
)

target_include_directories(appl PUBLIC include)

target_link_libraries(appl PRIVATE middleware zephyr_interface zephyr_generated_headers)
