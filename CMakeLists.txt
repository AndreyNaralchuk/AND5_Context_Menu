cmake_minimum_required(VERSION 3.21)
project(AND5_Context_Menu C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The exe goes to bin\ for every configuration.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_SOURCE_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_SOURCE_DIR}/bin)

add_executable(AND5_Context_Menu WIN32
    src/AND5_main.c
    src/AND5_config.c
    src/AND5_xml.c
    src/AND5_reg.c
    src/AND5_exec.c
    src/AND5_test.c
    src/AND5_console.c
    src/AND5_task.c
    src/AND5_sec.c
    src/AND5_app.h
    src/AND5_resource.h
    src/AND5_app.rc
    src/AND5_app.manifest
)

target_compile_definitions(AND5_Context_Menu PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_compile_options(AND5_Context_Menu PRIVATE /W4)
target_link_libraries(AND5_Context_Menu PRIVATE shell32 shlwapi pathcch xmllite ole32 oleaut32 advapi32 secur32 taskschd)

# The DLLs that the exe imports are loaded only from System32 (no DLL next to the exe).
target_link_options(AND5_Context_Menu PRIVATE /DEPENDENTLOADFLAG:0x800)
