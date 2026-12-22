# CMake toolchain file for MSYS2 UCRT64 riscv64-unknown-elf-gcc targeting RV32IMA (soft-float, ilp32)
# Both ThreadX 5.7 (Mi-V RV32IMA) and Eclipse ThreadX 6.5.2 (SOFT_FLOAT=1) use this exact ISA/ABI.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR risc-v32)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(TOOLCHAIN_BIN "C:/msys64/ucrt64/bin")

set(CMAKE_C_COMPILER   "${TOOLCHAIN_BIN}/riscv64-unknown-elf-gcc.exe")
set(CMAKE_ASM_COMPILER "${TOOLCHAIN_BIN}/riscv64-unknown-elf-gcc.exe")
set(CMAKE_AR           "${TOOLCHAIN_BIN}/riscv64-unknown-elf-ar.exe")
set(CMAKE_OBJCOPY      "${TOOLCHAIN_BIN}/riscv64-unknown-elf-objcopy.exe")
set(CMAKE_OBJDUMP      "${TOOLCHAIN_BIN}/riscv64-unknown-elf-objdump.exe")
set(CMAKE_SIZE         "${TOOLCHAIN_BIN}/riscv64-unknown-elf-size.exe")

# Eclipse ThreadX 6.5.2 port selection variables
set(THREADX_ARCH "risc-v32" CACHE STRING "" FORCE)
set(THREADX_TOOLCHAIN "gnu" CACHE STRING "" FORCE)
set(SOFT_FLOAT 1 CACHE BOOL "Build soft-float rv32ima_zicsr/ilp32" FORCE)

set(RISCV32_ARCH_FLAGS "-g -O2 -fno-tree-loop-distribute-patterns -march=rv32imac_zicsr -mabi=ilp32 -mcmodel=medany -ffunction-sections -fdata-sections")

set(CMAKE_C_FLAGS_INIT   "${RISCV32_ARCH_FLAGS}")
set(CMAKE_ASM_FLAGS_INIT "${RISCV32_ARCH_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-march=rv32imac_zicsr -mabi=ilp32 -mcmodel=medany -Wl,--gc-sections")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
