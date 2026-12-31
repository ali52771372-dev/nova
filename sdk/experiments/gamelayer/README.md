# Game layer prototype (not part of the shell build)

A small SDL2 + Lua host for games, to compare with the QML path.

- `host.c`: opens an SDL2 window (SDL renderer: GLES 2 on Pi, GL on desktop),
  runs `main.lua` with `init(), update(dt), draw(w, h)`, and prints
  average/p95 frame time and RSS on exit.
- Lua API so far: `caspian_clear(r,g,b)`, `caspian_rect(x,y,w,h,r,g,b)`.

Build (Debian/Ubuntu or Alpine with SDL2 and Lua 5.4 dev packages):

    gcc -O2 -o host host.c $(pkg-config --cflags --libs sdl2 lua5.4) -lm
    ./host bench-lua 5

Measured on this build machine (Xvfb, software GL, 300 moving squares, 5 s):
Lua + SDL host about 62 fps and 124 MB RSS; the same scene in QML about 65 fps
and 164 MB RSS. These numbers are not from the Pi. Measure on the device before
deciding anything.
