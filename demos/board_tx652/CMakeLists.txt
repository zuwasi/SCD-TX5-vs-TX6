cmake_minimum_required(VERSION 3.21)
project(scd_demo_tx652 LANGUAGES C ASM)

set(TX652_ROOT "C:/Projects/SCD-TX/sources/tx652" CACHE PATH "Path to Eclipse ThreadX 6.5.2 checkout")

# Build upstream Eclipse ThreadX 6.5.2 static library directly via its native CMakeLists.txt
add_subdirectory("${TX652_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/tx652_lib")

set(QEMU_VIRT_DIR   "${TX652_ROOT}/ports/risc-v32/gnu/example_build/qemu_virt")
set(RV_COMMON_DIR   "${TX652_ROOT}/ports/risc-v_common")

# On Windows checkouts without git symlinks, stage the 5 small qemu_virt board files
# alongside forwarding headers in the build dir so #include "csr.h"/"plic.h"/"uart.h"
# resolves to the real files under ports/risc-v_common without modifying tx652.
set(STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/qemu_virt_stage")
file(MAKE_DIRECTORY "${STAGE_DIR}")
foreach(F entry.S tx_initialize_low_level.S board.c hwtimer.c hwtimer.h)
    configure_file("${QEMU_VIRT_DIR}/${F}" "${STAGE_DIR}/${F}" COPYONLY)
endforeach()
file(WRITE "${STAGE_DIR}/csr.h"  "#include \"${RV_COMMON_DIR}/inc/csr.h\"\n")
file(WRITE "${STAGE_DIR}/plic.h" "#include \"${RV_COMMON_DIR}/example_build/plic/plic.h\"\n")
file(WRITE "${STAGE_DIR}/uart.h" "#include \"${RV_COMMON_DIR}/example_build/uart/uart_qemu_ns16550.h\"\n")

add_executable(demo_tx652.elf
    "${STAGE_DIR}/entry.S"
    "${STAGE_DIR}/tx_initialize_low_level.S"
    "${STAGE_DIR}/board.c"
    "${STAGE_DIR}/hwtimer.c"
    "${RV_COMMON_DIR}/example_build/plic/plic.c"
    "${RV_COMMON_DIR}/example_build/uart/uart_qemu_ns16550.c"
    "${RV_COMMON_DIR}/example_build/trap/trap_qemu.c"
    "${CMAKE_CURRENT_LIST_DIR}/platform_tx652.c"
    "${CMAKE_CURRENT_LIST_DIR}/../common/demo_app.c"
)

target_include_directories(demo_tx652.elf PRIVATE
    "${STAGE_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../common"
)

target_compile_options(demo_tx652.elf PRIVATE
    -Wall -Wextra
)

target_link_libraries(demo_tx652.elf PRIVATE threadx gcc)

target_link_options(demo_tx652.elf PRIVATE
    -T${QEMU_VIRT_DIR}/link.lds
    -nostartfiles
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/demo_tx652.map
)

add_executable(bench_tx652.elf
    "${STAGE_DIR}/entry.S"
    "${STAGE_DIR}/tx_initialize_low_level.S"
    "${STAGE_DIR}/board.c"
    "${STAGE_DIR}/hwtimer.c"
    "${RV_COMMON_DIR}/example_build/plic/plic.c"
    "${RV_COMMON_DIR}/example_build/uart/uart_qemu_ns16550.c"
    "${RV_COMMON_DIR}/example_build/trap/trap_qemu.c"
    "${CMAKE_CURRENT_LIST_DIR}/platform_tx652.c"
    "${CMAKE_CURRENT_LIST_DIR}/../common/bench_app.c"
)

target_include_directories(bench_tx652.elf PRIVATE
    "${STAGE_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../common"
)

target_compile_options(bench_tx652.elf PRIVATE
    -Wall -Wextra
)

target_link_libraries(bench_tx652.elf PRIVATE threadx gcc)

target_link_options(bench_tx652.elf PRIVATE
    -T${QEMU_VIRT_DIR}/link.lds
    -nostartfiles
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/bench_tx652.map
)
