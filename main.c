#include <stdio.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "sdl_frontend.h"
#if !defined(__EMSCRIPTEN__)
#include "web_launcher_config.h"

static int launch_web(void)
{
    const char *base = SDL_GetBasePath();
    char *local_python = NULL;
    char *local_cmake = NULL;
    char *local_script = NULL;
    if (base) {
#if defined(_WIN32)
        SDL_asprintf(&local_python, "%stools/python/python.exe", base);
        SDL_asprintf(&local_cmake, "%stools/cmake/bin/cmake.exe", base);
#else
        SDL_asprintf(&local_python, "%stools/python/bin/python3", base);
        SDL_asprintf(&local_cmake, "%stools/cmake/bin/cmake", base);
#endif
        SDL_asprintf(&local_script, "%slaunch_web.py", base);
    }
    SDL_PathInfo info;
    bool portable = local_python && local_cmake && local_script
        && SDL_GetPathInfo(local_python, &info) && info.type == SDL_PATHTYPE_FILE
        && SDL_GetPathInfo(local_cmake, &info) && info.type == SDL_PATHTYPE_FILE
        && SDL_GetPathInfo(local_script, &info) && info.type == SDL_PATHTYPE_FILE;
#if defined(_WIN32)
    const char *fallback[] = {"py", "-3", DIGBUG_WEB_SCRIPT, DIGBUG_CMAKE,
        "--sdk=" DIGBUG_EMSDK, "--ninja=" DIGBUG_NINJA, NULL};
#else
    const char *fallback[] = {"python3", DIGBUG_WEB_SCRIPT, DIGBUG_CMAKE,
        "--sdk=" DIGBUG_EMSDK, "--ninja=" DIGBUG_NINJA, NULL};
#endif
    const char *configured[] = {DIGBUG_PYTHON, DIGBUG_WEB_SCRIPT, DIGBUG_CMAKE,
        "--sdk=" DIGBUG_EMSDK, "--ninja=" DIGBUG_NINJA, NULL};
    const char *bundled[] = {local_python, local_script, local_cmake, NULL};
    SDL_Process *process = SDL_CreateProcess(portable ? bundled :
        (DIGBUG_PYTHON[0] ? configured : fallback), false);
    SDL_free(local_python);
    SDL_free(local_cmake);
    SDL_free(local_script);
    if (!process) {
        fprintf(stderr, "Cannot start the Web launcher: %s\n", SDL_GetError());
        return 1;
    }
    int status = 1;
    if (!SDL_WaitProcess(process, true, &status)) {
        fprintf(stderr, "Cannot wait for the Web launcher: %s\n", SDL_GetError());
        status = 1;
    }
    SDL_DestroyProcess(process);
    return status;
}

static int choose_version(void)
{
    char input[32];
    for (;;) {
        fputs("Dig-Bug\n1. Windows\n2. Linux\n3. Web\n0. Exit\nChoose a version: ", stdout);
        fflush(stdout);
        if (!fgets(input, sizeof input, stdin)) return 0;
        if (input[0] == '0' || input[0] == '3') return input[0] - '0';
#if defined(_WIN32)
        if (input[0] == '1') return 1;
#elif defined(__linux__)
        if (input[0] == '2') return 2;
#endif
        puts("Choose Web or the native version for this operating system.");
    }
}
#endif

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
#if !defined(__EMSCRIPTEN__)
    if (argc == 1) {
        int version = choose_version();
        if (version == 0) return 0;
        if (version == 3) return launch_web();
    }
    if (argc == 2 && strcmp(argv[1], "--web") == 0) return launch_web();
    if (argc == 2 && strcmp(argv[1], "--native") == 0) argc = 1;
#endif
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
        fputs("Usage: digbug [--native | --web | --check | --check-sdl | --test file.lua]\n", stderr);
        lua_close(lua);
        return 1;
    }
    const char *game_path = "game.lua";
#if !defined(__EMSCRIPTEN__)
    char *local_game = NULL;
    const char *base = SDL_GetBasePath();
    SDL_PathInfo info;
    if (base && SDL_asprintf(&local_game, "%sgame.lua", base) >= 0
        && SDL_GetPathInfo(local_game, &info) && info.type == SDL_PATHTYPE_FILE)
        game_path = local_game;
#endif
    int load_result = luaL_dofile(lua, game_path);
#if !defined(__EMSCRIPTEN__)
    SDL_free(local_game);
#endif
    if (load_result != LUA_OK)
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
