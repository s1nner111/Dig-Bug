#include <stdio.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

/* The host owns only I/O and Lua lifecycle. All game rules live in Lua. */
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
    char input[128];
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
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--check") != 0)) {
        fputs("Usage: digbug [--check | --test file.lua]\n", stderr);
        lua_close(lua);
        return 1;
    }
    if (luaL_dofile(lua, "game.lua") != LUA_OK)
        return report_error(lua);
    if (!render(lua))
        return report_error(lua);
    if (argc == 2) {
        lua_close(lua);
        return 0;
    }
    for (;;) {
        fputs("Move (W/A/S/D + Enter, R restart, Q quit): ", stdout);
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin))
            break;
        /* Discard the remainder of an overlong line, preserving one action per line. */
        if (!strchr(input, '\n')) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) { }
        }
        if (input[0] == 'q' || input[0] == 'Q')
            break;
        lua_getglobal(lua, "handle");
        lua_pushlstring(lua, input, 1);
        if (lua_pcall(lua, 1, 0, 0) != LUA_OK)
            return report_error(lua);
        if (!render(lua))
            return report_error(lua);
    }
    lua_close(lua);
    return 0;
}
