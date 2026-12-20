cmake_minimum_required(VERSION 3.16)
project(personal_ai VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PERSONAL_AI_ENABLE_UI "Build the FLTK desktop interface" OFF)
option(PERSONAL_AI_ENABLE_LLAMACPP "Build the llama.cpp inference backend" OFF)

find_package(Threads REQUIRED)

add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite)
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=1 SQLITE_OMIT_LOAD_EXTENSION)
target_link_libraries(sqlite3 PUBLIC Threads::Threads)

add_library(personal_ai_core STATIC
    src/settings.cpp
    src/memory.cpp
    src/conversation.cpp
    src/model_catalog.cpp
    src/actions.cpp
    src/development.cpp
    src/model_factory.cpp
    src/application.cpp
    src/process.cpp
    src/voice.cpp
    src/language.cpp
    src/resource.cpp
    src/windows_audio.cpp
    src/platform_file.cpp
)
target_include_directories(personal_ai_core PUBLIC include)
target_link_libraries(personal_ai_core PUBLIC sqlite3)
if(WIN32)
    target_link_libraries(personal_ai_core PRIVATE winmm psapi)
endif()

if(PERSONAL_AI_ENABLE_LLAMACPP)
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_IS_DEV OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_COMMON OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_APP OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_UI OFF CACHE BOOL "" FORCE)
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        llamacpp
        GIT_REPOSITORY https://github.com/ggml-org/llama.cpp.git
        GIT_TAG 1579b02545274244eb159d204218d8dfab37baf0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(llamacpp)
    target_sources(personal_ai_core PRIVATE src/llama_cpp_model.cpp)
    target_compile_definitions(personal_ai_core PUBLIC PERSONAL_AI_HAS_LLAMACPP=1)
    target_link_libraries(personal_ai_core PUBLIC llama)
endif()

if(PERSONAL_AI_ENABLE_UI)
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(FLTK_BUILD_TEST OFF CACHE BOOL "" FORCE)
    set(FLTK_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(FLTK_BUILD_FLUID OFF CACHE BOOL "" FORCE)
    set(FLTK_BUILD_HTML_DOCS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        fltk
        GIT_REPOSITORY https://github.com/fltk/fltk.git
        GIT_TAG 702172a951a2bb4f25afe31008ef3fcbb5bfb92f
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(fltk)
    add_executable(personal_ai_desktop src/desktop_main.cpp)
    target_include_directories(personal_ai_desktop PRIVATE ${fltk_SOURCE_DIR} ${fltk_BINARY_DIR})
    target_link_libraries(personal_ai_desktop PRIVATE personal_ai_core fltk)
    if(WIN32)
        target_link_libraries(personal_ai_desktop PRIVATE ole32 uuid comctl32 ws2_32)
    else()
        target_link_libraries(personal_ai_desktop PRIVATE ${CMAKE_DL_LIBS} Threads::Threads m)
    endif()
endif()

if(MSVC)
    target_compile_options(personal_ai_core PRIVATE /W4)
else()
    target_compile_options(personal_ai_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(personal_ai src/main.cpp)
target_link_libraries(personal_ai PRIVATE personal_ai_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(personal_ai_process_helper tests/process_helper.cpp)
    add_executable(personal_ai_tests tests/test_main.cpp)
    add_dependencies(personal_ai_tests personal_ai_process_helper)
    target_compile_definitions(personal_ai_tests PRIVATE PERSONAL_AI_PROCESS_HELPER="$<TARGET_FILE:personal_ai_process_helper>")
    target_link_libraries(personal_ai_tests PRIVATE personal_ai_core)
    if(MSVC)
        target_compile_options(personal_ai_tests PRIVATE /W4)
    else()
        target_compile_options(personal_ai_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME personal_ai_tests COMMAND personal_ai_tests)
    add_test(
        NAME cli_integration
        COMMAND ${CMAKE_COMMAND}
            -DPERSONAL_AI_EXECUTABLE=$<TARGET_FILE:personal_ai>
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_integration_work
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_integration.cmake
    )
    if(PERSONAL_AI_ENABLE_LLAMACPP)
        add_executable(personal_ai_model_smoke tests/model_smoke.cpp)
        target_link_libraries(personal_ai_model_smoke PRIVATE personal_ai_core)
        add_executable(personal_ai_model_cancel tests/model_cancel.cpp)
        target_link_libraries(personal_ai_model_cancel PRIVATE personal_ai_core)
    endif()
endif()
