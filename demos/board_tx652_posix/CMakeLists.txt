cmake_minimum_required(VERSION 3.21)
project(scd_demo_tx652_posix LANGUAGES C ASM)

set(TX652_ROOT "C:/Projects/SCD-TX/sources/tx652" CACHE PATH "Path to Eclipse ThreadX 6.5.2 checkout")

# POSIX message queues require TX_QUEUE_MESSAGE_MAX_SIZE >= 32 (matches upstream test/posix/cmake)
add_compile_definitions(TX_QUEUE_MESSAGE_MAX_SIZE=32)

add_subdirectory("${TX652_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/tx652_lib")

set(QEMU_VIRT_DIR "${TX652_ROOT}/ports/risc-v32/gnu/example_build/qemu_virt")
set(RV_COMMON_DIR "${TX652_ROOT}/ports/risc-v_common")

set(STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/qemu_virt_stage")
file(MAKE_DIRECTORY "${STAGE_DIR}")
foreach(F entry.S tx_initialize_low_level.S board.c hwtimer.c hwtimer.h)
    configure_file("${QEMU_VIRT_DIR}/${F}" "${STAGE_DIR}/${F}" COPYONLY)
endforeach()
file(WRITE "${STAGE_DIR}/csr.h"  "#include \"${RV_COMMON_DIR}/inc/csr.h\"\n")
file(WRITE "${STAGE_DIR}/plic.h" "#include \"${RV_COMMON_DIR}/example_build/plic/plic.h\"\n")
file(WRITE "${STAGE_DIR}/uart.h" "#include \"${RV_COMMON_DIR}/example_build/uart/uart_qemu_ns16550.h\"\n")

add_executable(demo_tx652_posix.elf
    "${STAGE_DIR}/entry.S"
    "${STAGE_DIR}/tx_initialize_low_level.S"
    "${STAGE_DIR}/board.c"
    "${STAGE_DIR}/hwtimer.c"
    "${RV_COMMON_DIR}/example_build/plic/plic.c"
    "${RV_COMMON_DIR}/example_build/uart/uart_qemu_ns16550.c"
    "${RV_COMMON_DIR}/example_build/trap/trap_qemu.c"
    "${CMAKE_CURRENT_LIST_DIR}/../board_tx652/platform_tx652.c"
    "${CMAKE_CURRENT_LIST_DIR}/demo_posix.c"
)

target_include_directories(demo_tx652_posix.elf PRIVATE
    "${STAGE_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../common"
)

# Suppress unused-parameter noise in upstream POSIX wrapper while checking our app
target_compile_options(posix-threadx PRIVATE -w)
target_compile_options(demo_tx652_posix.elf PRIVATE -Wall -Wextra)

target_link_libraries(demo_tx652_posix.elf PRIVATE posix-threadx threadx gcc)

target_link_options(demo_tx652_posix.elf PRIVATE
    -T${QEMU_VIRT_DIR}/link.lds
    -nostartfiles
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/demo_tx652_posix.map
)
