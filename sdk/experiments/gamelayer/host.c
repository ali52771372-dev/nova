/* Caspian game layer prototype: SDL2 renderer (GLES2 on Pi) + Lua game logic.
 * Usage: host <game-dir> [seconds]   prints a perf summary on exit. */
#include <SDL.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Renderer *ren;
static lua_State *L;

static int l_rect(lua_State *s) {
    SDL_Rect r = { (int)luaL_checkinteger(s, 1), (int)luaL_checkinteger(s, 2),
                   (int)luaL_checkinteger(s, 3), (int)luaL_checkinteger(s, 4) };
    SDL_SetRenderDrawColor(ren, (Uint8)luaL_checkinteger(s, 5),
                           (Uint8)luaL_checkinteger(s, 6), (Uint8)luaL_checkinteger(s, 7), 255);
    SDL_RenderFillRect(ren, &r);
    return 0;
}

static int l_clear(lua_State *s) {
    SDL_SetRenderDrawColor(ren, (Uint8)luaL_checkinteger(s, 1),
                           (Uint8)luaL_checkinteger(s, 2), (Uint8)luaL_checkinteger(s, 3), 255);
    SDL_RenderClear(ren);
    return 0;
}

static double rss_mb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    char line[256]; double kb = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "VmRSS: %lf kB", &kb) == 1) break;
    fclose(f);
    return kb / 1024.0;
}

static int cmp_d(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: host <game-dir> [seconds]\n"); return 2; }
    double limit = argc > 2 ? atof(argv[2]) : 0;
    char path[1024];
    snprintf(path, sizeof path, "%s/main.lua", argv[1]);

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("caspian", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       720, 1280, SDL_WINDOW_SHOWN);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);

    L = luaL_newstate();
    luaL_openlibs(L);
    lua_pushcfunction(L, l_rect); lua_setglobal(L, "caspian_rect");
    lua_pushcfunction(L, l_clear); lua_setglobal(L, "caspian_clear");
    if (luaL_dofile(L, path) != LUA_OK) { fprintf(stderr, "lua: %s\n", lua_tostring(L, -1)); return 1; }

    lua_getglobal(L, "init");
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) { fprintf(stderr, "init: %s\n", lua_tostring(L, -1)); return 1; }

    int w, h; SDL_GetWindowSize(win, &w, &h);
    double *frames = malloc(sizeof(double) * 100000); int n = 0;
    Uint64 t0 = SDL_GetPerformanceCounter(), last = t0, freq = SDL_GetPerformanceFrequency();
    int running = 1;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) running = 0;
        Uint64 now = SDL_GetPerformanceCounter();
        double dt = (double)(now - last) / freq; last = now;
        lua_getglobal(L, "update");
        lua_pushnumber(L, dt);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) { fprintf(stderr, "update: %s\n", lua_tostring(L, -1)); break; }
        lua_getglobal(L, "draw");
        lua_pushinteger(L, w); lua_pushinteger(L, h);
        if (lua_pcall(L, 2, 0, 0) != LUA_OK) { fprintf(stderr, "draw: %s\n", lua_tostring(L, -1)); break; }
        SDL_RenderPresent(ren);
        if (n < 100000) frames[n++] = dt * 1000.0;
        double elapsed = (double)(now - t0) / freq;
        if (limit > 0 && elapsed >= limit) running = 0;
    }

    SDL_RendererInfo info; SDL_GetRendererInfo(ren, &info);
    if (n > 1) {
        double sum = 0; for (int i = 1; i < n; i++) sum += frames[i];
        qsort(frames + 1, n - 1, sizeof(double), cmp_d);
        double p95 = frames[1 + (int)((n - 2) * 0.95)];
        printf("frames=%d avg_fps=%.1f frame_ms_avg=%.2f frame_ms_p95=%.2f rss_mb=%.1f renderer=%s\n",
               n - 1, (n - 1) / ((double)(SDL_GetPerformanceCounter() - t0) / freq),
               sum / (n - 1), p95, rss_mb(), info.name);
    }
    free(frames);
    lua_close(L);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
