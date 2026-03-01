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
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif ()

# Set the project name
set(CMAKE_PROJECT_NAME smart_env)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME}
        BSP/LED/led.c
        BSP/LED/led.h
        App/Task_app.c
        App/Task_app.h
        App/mydefine.h
        BSP/sys/sys.c
        BSP/sys/sys.h
        BSP/delay/delay.c
        BSP/delay/delay.h
        BSP/uart/uart_idle_dma.c
        BSP/uart/uart_idle_dma.h
        App/uart_app.c
        App/uart_app.h
        BSP/ebtn/ebtn_APP.c
        BSP/ebtn/ebtn_APP.h
        BSP/ebtn/ebtn_APP_Event.c
        BSP/ebtn/ebtn_APP_Event.h
        BSP/ebtn/ebtn_APP_HAL.c
        BSP/ebtn/ebtn_APP_HAL.h
        BSP/ebtn/ebtn_APP_Keys.c
        BSP/ebtn/ebtn_APP_Keys.h
        BSP/ebtn/ebtn.c
        BSP/ebtn/ebtn.h
        BSP/AP3216C/AP3216C.c
        BSP/AP3216C/AP3216C.h
        BSP/IIC/myiic.c
        BSP/IIC/myiic.h
        BSP/LCD/lcd.c
        BSP/LCD/lcd.h
        BSP/LCD/font.h
)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined include paths
        App
        BSP/LED
        BSP/sys
        BSP/delay
        BSP/uart
        BSP/ebtn
        BSP/AP3216C
        BSP/IIC
        BSP/LCD
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
        stm32cubemx

        # Add user defined libraries
)
