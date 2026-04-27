# -----------------------------------------------------------------------------
# Generator-specific sources/flags for STM32G071RB
# -----------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.20)

# Core MCU flags, CPU, instruction set and FPU setup
set(cpu_PARAMS ${CPU_FLAGS} ${cpu_PARAMS})

# Linker script
set(linker_script_SRC ${linker_script_SRC}
	${CMAKE_CURRENT_SOURCE_DIR}/stm32g0b1xx_flash.ld
)

# Sources
set(sources_SRCS ${sources_SRCS}
	${CMAKE_CURRENT_SOURCE_DIR}/Src/syscall.c
	${CMAKE_CURRENT_SOURCE_DIR}/Src/sysmem.c
	${CMAKE_CURRENT_SOURCE_DIR}/Src/startup_stm32g071xx.S
)

# Include directories
set(include_c_DIRS ${include_c_DIRS}
)
set(include_cxx_DIRS ${include_cxx_DIRS}
)
set(include_asm_DIRS ${include_asm_DIRS}
)

# Symbols definition
set(symbols_c_SYMB ${symbols_c_SYMB}
	STM32G071xx
	RTE_DEVICE_STARTUP_STM32G0XX
)
set(symbols_cxx_SYMB ${symbols_cxx_SYMB}
)
set(symbols_asm_SYMB ${symbols_asm_SYMB}
)

# Link directories
set(link_DIRS ${link_DIRS}
)

# Link libraries
set(link_LIBS ${link_LIBS}
)

# Compiler options
set(compiler_OPTS ${compiler_OPTS} ${SECURE_FLAGS})

# Linker options
set(linker_OPTS ${linker_OPTS})
