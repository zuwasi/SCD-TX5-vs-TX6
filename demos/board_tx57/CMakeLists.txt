cmake_minimum_required(VERSION 3.21)
project(scd_demo_tx57 LANGUAGES C ASM)

set(TX57_ROOT "C:/Projects/SCD-TX/sources/tx57/x-ware_platform" CACHE PATH "Path to extracted ThreadX 5.7 x-ware_platform")
set(TX57_TX_DIR   "${TX57_ROOT}/tx")
set(TX57_DEMO_DIR "${TX57_ROOT}/RISCV_Demo_Threadx")

file(GLOB TX57_C_SOURCES "${TX57_TX_DIR}/*.c")
file(GLOB TX57_S_SOURCES "${TX57_TX_DIR}/*.S")

# The 2017 Microsemi Mi-V port assumed an M-mode-only core and only set MPIE (0x80)
# before mret; on M+S+U cores like QEMU virt, mret clears MPP to U-mode (00) unless
# MPP=Machine (0x1800) is set alongside MPIE (0x1880). Stage patched copies in the
# build dir while keeping C:/Projects/SCD-TX/sources/tx57 completely untouched.
list(REMOVE_ITEM TX57_S_SOURCES
    "${TX57_TX_DIR}/tx_thread_schedule.S"
    "${TX57_TX_DIR}/tx_thread_context_restore.S"
)
foreach(SF tx_thread_schedule.S tx_thread_context_restore.S)
    file(READ "${TX57_TX_DIR}/${SF}" SF_CONTENT)
    string(REPLACE "li      t0, 0x80" "li      t0, 0x1880" SF_CONTENT "${SF_CONTENT}")
    set(SF_OUT "${CMAKE_CURRENT_BINARY_DIR}/${SF}")
    file(WRITE "${SF_OUT}" "${SF_CONTENT}")
    list(APPEND TX57_S_SOURCES "${SF_OUT}")
endforeach()

add_library(threadx57 STATIC
    ${TX57_C_SOURCES}
    ${TX57_S_SOURCES}
)

target_include_directories(threadx57 PUBLIC
    "${TX57_TX_DIR}"
)

# Keep TX 5.7 sources untouched; suppress noisy warnings on 2015-era C under GCC 16
target_compile_options(threadx57 PRIVATE
    -w
)

# Generate a QEMU virt version of tx_initialize_low_level.S in the build dir
# by redirecting Microsemi Mi-V CLINT (0x44000000) & PLIC (0x40000000)
# to QEMU virt CLINT (0x02000000) & PLIC (0x0C000000). Original TX 5.7 stays untouched.
file(READ "${TX57_DEMO_DIR}/tx_initialize_low_level.S" TX57_LL_CONTENT)
string(REPLACE "PRCI_BASE            =  0x44000000" "PRCI_BASE            =  0x02000000" TX57_LL_CONTENT "${TX57_LL_CONTENT}")
string(REPLACE "PLIC_BASE            =  0x40000000" "PLIC_BASE            =  0x0C000000" TX57_LL_CONTENT "${TX57_LL_CONTENT}")
set(TX57_QEMU_LL "${CMAKE_CURRENT_BINARY_DIR}/tx_initialize_low_level_qemu.S")
file(WRITE "${TX57_QEMU_LL}" "${TX57_LL_CONTENT}")

add_executable(demo_tx57.elf
    "${CMAKE_CURRENT_LIST_DIR}/entry.S"
    "${TX57_QEMU_LL}"
    "${CMAKE_CURRENT_LIST_DIR}/platform_tx57.c"
    "${CMAKE_CURRENT_LIST_DIR}/../common/demo_app.c"
)

target_include_directories(demo_tx57.elf PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../common"
    "${TX57_DEMO_DIR}"
)

target_compile_options(demo_tx57.elf PRIVATE
    -Wall -Wextra
)

target_link_libraries(demo_tx57.elf PRIVATE threadx57 gcc)

target_link_options(demo_tx57.elf PRIVATE
    -T${CMAKE_CURRENT_LIST_DIR}/link.lds
    -nostartfiles
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/demo_tx57.map
)

add_executable(bench_tx57.elf
    "${CMAKE_CURRENT_LIST_DIR}/entry.S"
    "${TX57_QEMU_LL}"
    "${CMAKE_CURRENT_LIST_DIR}/platform_tx57.c"
    "${CMAKE_CURRENT_LIST_DIR}/../common/bench_app.c"
)

target_include_directories(bench_tx57.elf PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../common"
    "${TX57_DEMO_DIR}"
)

target_compile_options(bench_tx57.elf PRIVATE
    -Wall -Wextra
)

target_link_libraries(bench_tx57.elf PRIVATE threadx57 gcc)

target_link_options(bench_tx57.elf PRIVATE
    -T${CMAKE_CURRENT_LIST_DIR}/link.lds
    -nostartfiles
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/bench_tx57.map
)
