cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME LittleFS)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME} LANGUAGES C ASM)
message("Build type: " ${CMAKE_BUILD_TYPE})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    BSP/Src/delay.c
    BSP/Src/i2c_interface.c
    BSP/Src/oled_port.c
    BSP/Src/multi_button.c
    BSP/Src/key_port.c
    BSP/Src/oled.c
    BSP/Src/oled_data.c
    BSP/Src/spi_stm32_ll.c
    BSP/Src/bsp_spi.c
    BSP/Src/w25qxx.c
    BSP/Src/w25qxx_port.c
    BSP/Src/ec11_port.c
    BSP/Src/menu_hal.c
    BSP/Src/free_menu.c
    BSP/Src/app_test.c
    LittleFS/lfs.c
    LittleFS/lfs_util.c
    LittleFS/lfs_port.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    BSP/Inc
    LittleFS
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
    LFS_NO_MALLOC
    LFS_NO_DEBUG
    LFS_NO_WARN
    LFS_NO_ERROR
)

# LittleFS 源码体积较大，在 Debug(-O0) 下以 -Os 编译以适应 STM32F103C8T6 64KB Flash
set_source_files_properties(
    LittleFS/lfs.c
    LittleFS/lfs_util.c
    PROPERTIES COMPILE_OPTIONS "-Os"
)

# OLED IIC 后端选择：SOFT（默认，GPIO 模拟） / HARD（I2C2）
set(OLED_I2C_BACKEND "SOFT" CACHE STRING "OLED IIC backend: SOFT or HARD")
set_property(CACHE OLED_I2C_BACKEND PROPERTY STRINGS SOFT HARD)
if(OLED_I2C_BACKEND STREQUAL "HARD")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE OLED_I2C_BACKEND_SOFT=0)
    message(STATUS "OLED IIC backend: HARD (I2C2, PB10/PB11)")
else()
    message(STATUS "OLED IIC backend: SOFT (GPIO bit-bang, PB10/PB11)")
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
