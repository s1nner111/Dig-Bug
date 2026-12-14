#include <stdio.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <SDL3/SDL_main.h>
#include "sdl_frontend.h"

static int report_error(lua_State *lua)
{
    const char *message = lua_tostring(lua, -1);
    fprintf(stderr, "Lua error: %s\n", message ? message : "unknown error");
    lua_close(lua);
    return 1;
}

static int render(lua_State *lua)
{
    lua_getglobal(lua, "frame");
    if (lua_pcall(lua, 0, 1, 0) != LUA_OK)
        return 0;
    if (!lua_isstring(lua, -1)) {
        lua_pushliteral(lua, "frame() must return a string");
        return 0;
    }
    puts(lua_tostring(lua, -1));
    lua_pop(lua, 1);
    return 1;
}

int main(int argc, char **argv)
{
    lua_State *lua = luaL_newstate();
    bool check = argc == 2 && strcmp(argv[1], "--check") == 0;
    bool check_sdl = argc == 2 && strcmp(argv[1], "--check-sdl") == 0;
    if (!lua) {
        fputs("Cannot allocate Lua state\n", stderr);
        return 1;
    }
    luaL_openlibs(lua);
    if (argc > 1 && strcmp(argv[1], "--test") == 0) {
        if (argc != 3) {
            fputs("Usage: digbug --test test_game.lua\n", stderr);
            lua_close(lua);
            return 1;
        }
        if (luaL_dofile(lua, argv[2]) != LUA_OK)
            return report_error(lua);
        lua_close(lua);
        return 0;
    }
    if (argc != 1 && !check && !check_sdl) {
        fputs("Usage: digbug [--check | --check-sdl | --test file.lua]\n", stderr);
        lua_close(lua);
        return 1;
    }
    if (luaL_dofile(lua, "game.lua") != LUA_OK)
        return report_error(lua);
    if (check) {
        if (!render(lua))
            return report_error(lua);
        lua_close(lua);
        return 0;
    }
#if defined(__EMSCRIPTEN__)
    return run_sdl(lua, "Dig-Bug / Web", true, check_sdl);
#elif defined(_WIN32)
    return run_sdl(lua, "Dig-Bug / Windows", false, check_sdl);
#elif defined(__linux__)
    return run_sdl(lua, "Dig-Bug / Linux", false, check_sdl);
#else
    fputs("Unsupported platform\n", stderr);
    lua_close(lua);
    return 1;
#endif
}
