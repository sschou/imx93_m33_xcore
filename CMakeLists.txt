cmake_minimum_required(VERSION 3.20.0)

set(BOARD imx93_evk/mimx9352/m33)

if(NOT DEFINED DTC_OVERLAY_FILE)
  set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_SOURCE_DIR}/boards/imx93_evk_mimx9352_m33.overlay)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(imx93_m33_xcore
        VERSION 1.0
        LANGUAGES C
)

# For external third-party isotp-c library
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(isotpc_STATIC_LIBRARY ON CACHE BOOL "" FORCE)
set(isotpc_ENABLE_CAN_SEND_ARG ON CACHE BOOL "" FORCE)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/libs/isotp-c)
target_link_libraries(isotp PRIVATE zephyr_interface)

# force overwrite ISO_TP_USER_SEND_CAN_ARG as isotpc_ENABLE_CAN_SEND_ARG
# is marked with "private" in isotp-c's own CMakeList.txt.  It is needed
# for isotp_user_send_can() with should be an external interface.
# target_compile_definitions(app PRIVATE ISO_TP_USER_SEND_CAN_ARG)
# isotp-c end

# Layers, bottom to top
add_subdirectory(src/drivers)
add_subdirectory(src/middleware)
add_subdirectory(src/appl)

target_sources(app PRIVATE src/main.c)
target_link_libraries(app PRIVATE zephyr_interface appl middleware drivers)

add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/zephyr/zephyr_fixed.elf
    COMMAND ${CMAKE_OBJCOPY}
            --rename-section rom_start=.interrupts
            ${CMAKE_BINARY_DIR}/zephyr/zephyr.elf
            ${CMAKE_BINARY_DIR}/zephyr/zephyr_fixed.elf
    DEPENDS ${CMAKE_BINARY_DIR}/zephyr/zephyr.elf
    COMMENT "Renaming rom_start -> .interrupts for imx_rproc"
    VERBATIM
)

add_custom_target(zephyr_fixed_elf ALL
    DEPENDS ${CMAKE_BINARY_DIR}/zephyr/zephyr_fixed.elf
)
