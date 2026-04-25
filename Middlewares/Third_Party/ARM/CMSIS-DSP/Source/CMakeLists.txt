cmake_minimum_required(VERSION 3.14)
cmake_policy(SET CMP0077 NEW)
project(CMSISDSP)

SET(DSP ${CMAKE_CURRENT_SOURCE_DIR}/..)

option(LOOPUNROLL "Loop unrolling" ON)
option(ROUNDING "Rounding" OFF)
option(MATRIXCHECK "Matrix Checks" OFF)
option(DISABLEFLOAT16 "Disable building float16 kernels" ON)
option(AUTOVECTORIZE "Prefer autovectorizable code" ON)

if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    add_library(CMSISDSP OBJECT)
else()
    add_library(CMSISDSP STATIC)
endif()

set(CMSISDSP_SOURCES
    FastMathFunctions/arm_sin_f32.c
    FastMathFunctions/arm_cos_f32.c
    FastMathFunctions/arm_atan2_f32.c
    
    MatrixFunctions/arm_mat_add_f32.c
    MatrixFunctions/arm_mat_sub_f32.c
    MatrixFunctions/arm_mat_mult_f32.c
    MatrixFunctions/arm_mat_trans_f32.c
    MatrixFunctions/arm_mat_inverse_f32.c
    MatrixFunctions/arm_mat_init_f32.c
    
    CommonTables/arm_common_tables.c
    CommonTables/arm_const_structs.c
)

target_sources(CMSISDSP PRIVATE ${CMSISDSP_SOURCES})

target_include_directories(CMSISDSP PUBLIC "${DSP}/Include")
if (DEFINED CMSISCORE)
    target_include_directories(CMSISDSP PUBLIC "${CMSISCORE}/Include")
endif()

if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    target_compile_options(CMSISDSP PRIVATE -O0 -g1 -fno-exceptions -fno-rtti)
endif()

message(STATUS "CMSIS-DSP: Optimized build (only required functions)")
