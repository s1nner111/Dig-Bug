cmake_minimum_required(VERSION 3.20)
project(DigBug VERSION 0.1.0 LANGUAGES C)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(lua_source
    URL https://www.lua.org/ftp/lua-5.4.8.tar.gz
    URL_HASH SHA256=4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae)
FetchContent_MakeAvailable(lua_source)
file(GLOB LUA_SOURCES CONFIGURE_DEPENDS "${lua_source_SOURCE_DIR}/src/*.c")
list(REMOVE_ITEM LUA_SOURCES "${lua_source_SOURCE_DIR}/src/lua.c"
    "${lua_source_SOURCE_DIR}/src/luac.c")
add_library(lua_runtime STATIC ${LUA_SOURCES})
target_include_directories(lua_runtime PUBLIC "${lua_source_SOURCE_DIR}/src")
if(UNIX)
    target_link_libraries(lua_runtime PUBLIC m)
endif()

find_package(SDL3 3.2 CONFIG REQUIRED)
add_executable(digbug main.c sdl_frontend.c)
target_link_libraries(digbug PRIVATE lua_runtime SDL3::SDL3)
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET digbug POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:digbug>")
endif()
if(EMSCRIPTEN)
    set_target_properties(digbug PROPERTIES SUFFIX ".html")
    target_link_options(digbug PRIVATE
        "SHELL:--embed-file \"${CMAKE_CURRENT_SOURCE_DIR}/game.lua@/game.lua\"")
    set_property(TARGET digbug APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game.lua")
endif()
if(MSVC)
    target_compile_options(digbug PRIVATE /W4)
else()
    target_compile_options(digbug PRIVATE -Wall -Wextra -Wpedantic)
endif()
configure_file(game.lua game.lua COPYONLY)
configure_file(test_game.lua test_game.lua COPYONLY)

include(CTest)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME game_rules COMMAND digbug --test test_game.lua)
    set_tests_properties(game_rules PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME startup COMMAND digbug --check)
    set_tests_properties(startup PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME sdl_startup COMMAND digbug --check-sdl)
    set_tests_properties(sdl_startup PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
endif()
