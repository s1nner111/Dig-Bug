#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "sdl_frontend.h"
#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

typedef struct {
    lua_State *lua;
    SDL_Window *window;
    SDL_Renderer *renderer;
    bool running;
    bool dirty;
    int status;
} App;

static SDL_Color tile_color(char tile)
{
    switch (tile) {
    case '#': return (SDL_Color){73, 91, 107, 255};
    case '.': return (SDL_Color){108, 72, 48, 255};
    case '@': return (SDL_Color){29, 119, 106, 255};
    case '*': return (SDL_Color){42, 102, 153, 255};
    case 'B': return (SDL_Color){157, 57, 57, 255};
    case 'b': return (SDL_Color){111, 87, 136, 255};
    case 'E': return (SDL_Color){130, 102, 36, 255};
    default:  return (SDL_Color){31, 39, 49, 255};
    }
}

static bool draw_frame(SDL_Renderer *renderer, const char *frame)
{
    float y = 16.0f;
    if (!SDL_SetRenderDrawColor(renderer, 18, 24, 32, 255) || !SDL_RenderClear(renderer))
        return false;
    while (*frame) {
        size_t length = strcspn(frame, "\n");
        if (*frame == '#') {
            for (size_t column = 0; column < length; ++column) {
                char glyph[] = {frame[column], '\0'};
                SDL_Color color = tile_color(glyph[0]);
                SDL_FRect cell = {16.0f + 24.0f * (float)column, y, 23.0f, 23.0f};
                if (!SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a)
                    || !SDL_RenderFillRect(renderer, &cell)
                    || !SDL_SetRenderDrawColor(renderer, 240, 244, 248, 255)
                    || !SDL_RenderDebugText(renderer, cell.x + 8.0f, y + 8.0f, glyph))
                    return false;
            }
            y += 24.0f;
        } else {
            char line[128];
            if (length >= sizeof line)
                return SDL_SetError("Game text exceeds the display line length");
            memcpy(line, frame, length);
            line[length] = '\0';
            if (!SDL_SetRenderDrawColor(renderer, 240, 244, 248, 255)
                || !SDL_RenderDebugText(renderer, 16.0f, y + 4.0f, line))
                return false;
            y += 20.0f;
        }
        frame += length;
        if (*frame == '\n') ++frame;
    }
    return SDL_RenderDebugText(renderer, 16.0f, y + 12.0f,
        "W/A/S/D or arrows: move   E: stun   R: restart   Esc: quit")
        && SDL_RenderPresent(renderer);
}

static char game_key(SDL_Keycode key)
{
    switch (key) {
    case SDLK_UP: case SDLK_W: return 'w';
    case SDLK_LEFT: case SDLK_A: return 'a';
    case SDLK_DOWN: case SDLK_S: return 's';
    case SDLK_RIGHT: case SDLK_D: return 'd';
    case SDLK_E: return 'e';
    case SDLK_R: return 'r';
    default: return '\0';
    }
}

static void fail_lua(App *app)
{
    const char *message = lua_tostring(app->lua, -1);
    fprintf(stderr, "Lua error: %s\n", message ? message : "unknown error");
    app->status = 1;
    app->running = false;
}

static void tick(App *app)
{
    SDL_Event event;
    while (app->running && SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT ||
            (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) {
            app->running = false;
        } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            char key = game_key(event.key.key);
            if (!key) continue;
            lua_getglobal(app->lua, "handle");
            lua_pushlstring(app->lua, &key, 1);
            if (lua_pcall(app->lua, 1, 0, 0) != LUA_OK) fail_lua(app);
            app->dirty = true;
        } else if (event.type == SDL_EVENT_WINDOW_EXPOSED ||
                   event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                   event.type == SDL_EVENT_RENDER_DEVICE_RESET) {
            app->dirty = true;
        }
    }
    if (!app->running || !app->dirty) return;
    app->dirty = false;
    lua_getglobal(app->lua, "frame");
    if (lua_pcall(app->lua, 0, 1, 0) != LUA_OK) {
        fail_lua(app);
        return;
    }
    if (lua_type(app->lua, -1) != LUA_TSTRING) {
        lua_pushliteral(app->lua, "frame() must return a string");
        fail_lua(app);
        return;
    }
    if (!draw_frame(app->renderer, lua_tostring(app->lua, -1))) {
        fprintf(stderr, "SDL render error: %s\n", SDL_GetError());
        app->status = 1;
        app->running = false;
    }
    lua_pop(app->lua, 1);
}

static void close_app(App *app)
{
    if (app->renderer) SDL_DestroyRenderer(app->renderer);
    if (app->window) SDL_DestroyWindow(app->window);
    SDL_Quit();
    lua_close(app->lua);
}

#if defined(__EMSCRIPTEN__)
static void browser_tick(void *context)
{
    App *app = context;
    tick(app);
    if (!app->running) {
        emscripten_cancel_main_loop();
        close_app(app);
    }
}
#endif

int run_sdl(lua_State *lua, const char *title, bool browser, bool check)
{
    static App app;
    app = (App){.lua = lua, .running = true, .dirty = true};
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer(title, 640, 320, SDL_WINDOW_RESIZABLE,
                                     &app.window, &app.renderer) ||
        !SDL_SetRenderLogicalPresentation(app.renderer, 640, 320,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        fprintf(stderr, "SDL startup error: %s\n", SDL_GetError());
        close_app(&app);
        return 1;
    }
    if (check) {
        tick(&app);
    } else {
#if defined(__EMSCRIPTEN__)
        if (browser) emscripten_set_main_loop_arg(browser_tick, &app, 0, true);
#else
        (void)browser;
#endif
        while (app.running) {
            tick(&app);
            if (app.running) SDL_Delay(16);
        }
    }
    close_app(&app);
    return app.status;
}
