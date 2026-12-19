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

add_library(personal_ai_core
    src/settings.cpp
    src/memory.cpp
    src/conversation.cpp
    src/model_catalog.cpp
    src/actions.cpp
    src/development.cpp
)
target_include_directories(personal_ai_core PUBLIC include)
target_link_libraries(personal_ai_core PUBLIC sqlite3)
if(MSVC)
    target_compile_options(personal_ai_core PRIVATE /W4)
else()
    target_compile_options(personal_ai_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(personal_ai src/main.cpp)
target_link_libraries(personal_ai PRIVATE personal_ai_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(personal_ai_tests tests/test_main.cpp)
    target_link_libraries(personal_ai_tests PRIVATE personal_ai_core)
    if(MSVC)
        target_compile_options(personal_ai_tests PRIVATE /W4)
    else()
        target_compile_options(personal_ai_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME personal_ai_tests COMMAND personal_ai_tests)
endif()
