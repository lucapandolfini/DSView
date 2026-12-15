cmake_minimum_required(VERSION 3.16)
project(DSViewDriverTests LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(DRIVER_TEST_ASAN "Build with AddressSanitizer (needs a compiler with its runtime installed)" OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLIB REQUIRED glib-2.0)
# Headers only: fake_libusb.c stands in for the library
pkg_check_modules(LIBUSB REQUIRED libusb-1.0)

set(REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(LIB_DIR ${REPO_DIR}/libsigrok4DSL)

# The driver files are compiled from the source tree, against the fake libusb
# and stubs for the rest of the library.
add_executable(driver-test drivertest.c fake_libusb.c stubs.c
    ${LIB_DIR}/hardware/DSL/dsl.c
    ${LIB_DIR}/hardware/DSL/command.c
    ${LIB_DIR}/hardware/common/ezusb.c)
target_include_directories(driver-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${LIB_DIR} ${LIB_DIR}/hardware/DSL ${REPO_DIR}/common
    ${GLIB_INCLUDE_DIRS} ${LIBUSB_INCLUDE_DIRS})
target_link_libraries(driver-test PRIVATE ${GLIB_LIBRARIES} m)
target_compile_definitions(driver-test PRIVATE _DEFAULT_SOURCE)
# The driver's static tables in dsl.h are unused here; keep the test's checks
target_compile_options(driver-test PRIVATE -UNDEBUG -Wall -Wno-unused-variable -Wno-unused-function)
if(DRIVER_TEST_ASAN)
    target_compile_options(driver-test PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(driver-test PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME driver COMMAND driver-test)
