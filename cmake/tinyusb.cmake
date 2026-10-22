include(FetchContent)
set(EW_TINYUSB_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/tinyusb" CACHE PATH "Existing TinyUSB 0.18.0 checkout")
if(EXISTS "${EW_TINYUSB_PATH}/src/tusb.c")
    set(tinyusb_SOURCE_DIR "${EW_TINYUSB_PATH}")
else()
    FetchContent_Declare(tinyusb
        GIT_REPOSITORY https://github.com/hathach/tinyusb.git
        GIT_TAG 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
        GIT_SUBMODULES "")
    FetchContent_MakeAvailable(tinyusb)
endif()
add_library(ew_tinyusb OBJECT
    ${tinyusb_SOURCE_DIR}/src/tusb.c
    ${tinyusb_SOURCE_DIR}/src/common/tusb_fifo.c
    ${tinyusb_SOURCE_DIR}/src/device/usbd.c
    ${tinyusb_SOURCE_DIR}/src/device/usbd_control.c
    ${tinyusb_SOURCE_DIR}/src/class/cdc/cdc_device.c
    ${tinyusb_SOURCE_DIR}/src/class/hid/hid_device.c
    ${tinyusb_SOURCE_DIR}/src/portable/st/stm32_fsdev/dcd_stm32_fsdev.c)
target_include_directories(ew_tinyusb PUBLIC ${tinyusb_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/App/Inc)
target_link_libraries(ew_tinyusb PUBLIC stm32cubemx)
target_link_libraries(${CMAKE_PROJECT_NAME} ew_tinyusb)
