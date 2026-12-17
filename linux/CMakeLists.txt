cmake_minimum_required(VERSION 3.20)

file(READ ${CMAKE_CURRENT_SOURCE_DIR}/VERSION UNIGTW_VERSION)
string(STRIP "${UNIGTW_VERSION}" UNIGTW_VERSION)
project(unigtw VERSION ${UNIGTW_VERSION} LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
add_compile_definitions(_GNU_SOURCE) # accept4, getrandom, mkdtemp
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(UNIGTW_BUILD_TESTS "Build unit tests" ON)
option(UNIGTW_BUILD_APP "Build the unigtw binary (needs libgpiod, libmosquitto)" ON)
option(UNIGTW_SANITIZE "Build with ASan/UBSan" OFF)

set(WARN -Wall -Wextra -Wshadow -Wformat=2 -Wno-missing-field-initializers)
set(HARDEN -D_FORTIFY_SOURCE=2 -fstack-protector-strong -fPIE)
if(UNIGTW_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(CJSON REQUIRED IMPORTED_TARGET libcjson)

set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Upstream COSMO codec, compiled unmodified against the ESP compat headers.
add_library(cosmo STATIC ${UPSTREAM}/components/cosmo/cosmo.c)
target_include_directories(cosmo PUBLIC ${UPSTREAM}/components/cosmo/include
                                 PRIVATE compat src)
target_compile_options(cosmo PRIVATE -Wall)

add_library(tomlc17 STATIC third_party/tomlc17/tomlc17.c)
target_include_directories(tomlc17 PUBLIC third_party/tomlc17)

# Pure logic: everything testable without hardware or a broker.
add_library(unigtw_core STATIC
  src/log.c src/config.c src/cc1101.c src/bresser.c src/channel.c
  src/txq.c src/state.c src/mqtt_msgs.c src/ctl_cmd.c src/ctl.c)
target_include_directories(unigtw_core PUBLIC src compat)
target_link_libraries(unigtw_core PUBLIC cosmo tomlc17 PkgConfig::CJSON m)
target_compile_options(unigtw_core PRIVATE ${WARN} -Werror)

if(UNIGTW_BUILD_APP)
  pkg_check_modules(GPIOD REQUIRED IMPORTED_TARGET libgpiod>=2.0)
  pkg_check_modules(MOSQ REQUIRED IMPORTED_TARGET libmosquitto)
  add_executable(unigtw src/main.c src/gateway.c src/radio.c src/hw_linux.c
                        src/mqtt_client.c)
  target_link_libraries(unigtw PRIVATE unigtw_core PkgConfig::GPIOD
                                       PkgConfig::MOSQ)
  target_compile_definitions(unigtw PRIVATE
                             UNIGTW_VERSION="${UNIGTW_VERSION}")
  target_compile_options(unigtw PRIVATE ${WARN} -Werror ${HARDEN})
  target_link_options(unigtw PRIVATE -pie -Wl,-z,relro,-z,now)
  install(TARGETS unigtw RUNTIME DESTINATION bin)
endif()

if(UNIGTW_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.0)
  FetchContent_MakeAvailable(unity)
  target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE)
  foreach(t config bresser cc1101 channel txq state mqtt_msgs ctl_cmd)
    add_executable(test_${t} test/test_${t}.c)
    target_link_libraries(test_${t} PRIVATE unigtw_core unity)
    target_compile_definitions(test_${t} PRIVATE
      FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/test/fixtures")
    add_test(NAME ${t} COMMAND test_${t})
  endforeach()
endif()
