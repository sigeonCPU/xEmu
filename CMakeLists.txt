cmake_minimum_required(VERSION 3.24)
project(xEmu VERSION 0.0.2 LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "xEmu requires MSVC targeting Windows x64")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Ship Release with the static MSVC runtime. Keep Debug and other
# configurations on their usual DLL runtimes.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>$<$<NOT:$<CONFIG:Release>>:DLL>")

# A localized /showIncludes prefix can be misdecoded during CMake's MSVC
# detection. Ninja then silently records zero header dependencies. Preserve
# the compiler's actual bytes when the detected prefix is non-ASCII.
if(CMAKE_GENERATOR STREQUAL "Ninja" AND CMAKE_CL_SHOWINCLUDES_PREFIX MATCHES "[^ -~]")
    set(probe_dir "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles")
    file(WRITE "${probe_dir}/xemu_probe.hpp" "#pragma once\n")
    file(WRITE "${probe_dir}/xemu_probe.cpp" "#include \"xemu_probe.hpp\"\n")
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" /nologo /showIncludes /Zs xemu_probe.cpp
        WORKING_DIRECTORY "${probe_dir}" OUTPUT_VARIABLE includes ENCODING NONE
        COMMAND_ERROR_IS_FATAL ANY)
    if(includes MATCHES "([^\r\n]+: +)[^\r\n]*xemu_probe[.]hpp")
        set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_1}")
    endif()
endif()

set(XEMU_VERSION_LABEL "Pre-Alpha (WIP)")
configure_file(include/xemu/version.hpp.in generated/xemu/version.hpp @ONLY)
add_library(xemu_core STATIC
    src/core.cpp
    src/demo.cpp
    src/loader/binary_loader.cpp
    src/cpu/cpu8086.cpp
    src/cpu/decoder.cpp
    src/cpu/effective_address.cpp
    src/cpu/execution.cpp
    src/cpu/flags.cpp
    src/cpu/modrm.cpp
    src/cpu/registers.cpp
    src/memory/ram.cpp
    src/memory/memory_bus.cpp)
target_include_directories(xemu_core PUBLIC include "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_options(xemu_core PRIVATE /W4)
add_executable(xEmu src/main.cpp)
target_link_libraries(xEmu PRIVATE xemu_core)
target_compile_options(xEmu PRIVATE /W4)

include(CTest)
if(BUILD_TESTING)
    add_executable(memory_tests tests/memory_tests.cpp)
    target_link_libraries(memory_tests PRIVATE xemu_core)
    target_compile_options(memory_tests PRIVATE /W4)
    add_test(NAME memory COMMAND memory_tests)
    foreach(component IN ITEMS cpu_register cpu_flags cpu_core cpu_execution modrm effective_address mov_memory mov_immediate mov_segment)
        add_executable(${component}_tests tests/${component}_tests.cpp)
        target_link_libraries(${component}_tests PRIVATE xemu_core)
        target_compile_options(${component}_tests PRIVATE /W4)
        add_test(NAME ${component} COMMAND ${component}_tests)
    endforeach()
    add_executable(binary_loader_tests tests/binary_loader_tests.cpp)
    target_link_libraries(binary_loader_tests PRIVATE xemu_core)
    target_compile_options(binary_loader_tests PRIVATE /W4)
    add_test(NAME binary_loader COMMAND binary_loader_tests)
    add_test(NAME task5_integration COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/task5_tests.ps1" -Executable "$<TARGET_FILE:xEmu>" -TempDir "${CMAKE_CURRENT_BINARY_DIR}/task5-tests")
    add_test(NAME debugger_validation COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/debugger_validation.ps1" -Executable "$<TARGET_FILE:xEmu>")
    add_test(NAME task13_integration COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/task13_tests.ps1" -Executable "$<TARGET_FILE:xEmu>" -TempDir "${CMAKE_CURRENT_BINARY_DIR}/task13-tests")
    foreach(case IN ITEMS banner help version unknown extra demo)
        add_test(NAME cli_${case} COMMAND "${CMAKE_COMMAND}"
            "-DEXECUTABLE=$<TARGET_FILE:xEmu>" "-DCASE=${case}"
            "-DVERSION=${PROJECT_VERSION}" "-DLABEL=${XEMU_VERSION_LABEL}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.cmake")
    endforeach()
    get_property(xemu_tests DIRECTORY PROPERTY TESTS)
    set_tests_properties(${xemu_tests} PROPERTIES TIMEOUT 60)
endif()
