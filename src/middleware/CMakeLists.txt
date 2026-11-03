add_library(middleware STATIC)

target_sources(middleware PRIVATE xcore/xcore.c
  xcore/xcore_sys.c
  isotp/isotp_link.c)

target_include_directories(middleware PUBLIC include)
target_include_directories(middleware PRIVATE xcore)

# xcore may use rpmsg only; the driver headers are not re-exported to the layer above
target_link_libraries(middleware
  PRIVATE zephyr_interface zephyr_generated_headers
  PRIVATE drivers
)

target_link_libraries(middleware INTERFACE kernel)
target_link_libraries(middleware PRIVATE simon_cahill::isotp_c)
