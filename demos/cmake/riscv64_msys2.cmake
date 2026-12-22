# CMake toolchain file for MSYS2 UCRT64 riscv64-unknown-elf-gcc targeting RV64GC (hard-float, lp64d)
# Used for Eclipse ThreadX 6.5.2 64-bit RISC-V + hardware FPU demo (not supported in ThreadX 5.7).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR risc-v64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(TOOLCHAIN_BIN "C:/msys64/ucrt64/bin")

set(CMAKE_C_COMPILER   "${TOOLCHAIN_BIN}/riscv64-unknown-elf-gcc.exe")
set(CMAKE_ASM_COMPILER "${TOOLCHAIN_BIN}/riscv64-unknown-elf-gcc.exe")
set(CMAKE_AR           "${TOOLCHAIN_BIN}/riscv64-unknown-elf-ar.exe")
set(CMAKE_OBJCOPY      "${TOOLCHAIN_BIN}/riscv64-unknown-elf-objcopy.exe")
set(CMAKE_OBJDUMP      "${TOOLCHAIN_BIN}/riscv64-unknown-elf-objdump.exe")
set(CMAKE_SIZE         "${TOOLCHAIN_BIN}/riscv64-unknown-elf-size.exe")

# Eclipse ThreadX 6.5.2 port selection variables
set(THREADX_ARCH "risc-v64" CACHE STRING "" FORCE)
set(THREADX_TOOLCHAIN "gnu" CACHE STRING "" FORCE)

set(RISCV64_ARCH_FLAGS "-g -O2 -fno-tree-loop-distribute-patterns -march=rv64imafdc_zicsr -mabi=lp64d -mcmodel=medany -ffunction-sections -fdata-sections")

set(CMAKE_C_FLAGS_INIT   "${RISCV64_ARCH_FLAGS}")
set(CMAKE_ASM_FLAGS_INIT "${RISCV64_ARCH_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-march=rv64imafdc_zicsr -mabi=lp64d -mcmodel=medany -Wl,--gc-sections")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
