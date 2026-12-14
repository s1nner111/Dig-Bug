#ifndef DIGBUG_SDL_FRONTEND_H
#define DIGBUG_SDL_FRONTEND_H
#include <stdbool.h>
#include <lua.h>

int run_sdl(lua_State *lua, const char *title, bool browser, bool check);

#endif
