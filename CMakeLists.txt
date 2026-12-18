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
set(CMAKE_PROJECT_NAME EWControllerOne)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)
# SystemInit belongs to the generated driver object target.
target_compile_definitions(STM32_Drivers PRIVATE USER_VECT_TAB_ADDRESS)
# Replace the generated P2P demo with the application-owned HID profile.
# This selection survives CubeMX regeneration without editing vendor services.
get_target_property(EW_GENERATED_SOURCES ${CMAKE_PROJECT_NAME} SOURCES)
list(FILTER EW_GENERATED_SOURCES EXCLUDE REGEX "/STM32_WPAN/App/(app_ble|p2p_server_app)\\.c$")
set_property(TARGET ${CMAKE_PROJECT_NAME} PROPERTY SOURCES ${EW_GENERATED_SOURCES})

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

include(cmake/tinyusb.cmake)
set(EW_APP_SOURCES
    App/Src/ew_display.c App/Src/ew_features.c App/Src/ew_oled.c App/Src/ew_ir.c App/Src/ew_power.c
    App/Src/ew_paw.c App/Src/ew_sensors.c App/Src/ew_app.c App/Src/ew_boot.c
    App/Src/ew_settings_protocol.c App/Src/ew_profiles.c App/Src/ew_settings_flash.c App/Src/ew_profile_hid.c
    App/Src/ew_core.c App/Src/ew_hw.c App/Src/ew_usb.c
    App/Src/ew_hid.c App/Src/ew_usb_hid.c App/Src/ew_ble.c App/Src/ew_ble_wait.c App/Src/ew_mode.c)
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${EW_APP_SOURCES})
set_source_files_properties(${EW_APP_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE App/Inc)
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin)
