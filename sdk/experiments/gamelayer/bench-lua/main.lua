-- Benchmark game: bouncing sprites. Same work as the QML scene for a fair comparison.
local N = 300
local sprites = {}
local W, H = 720, 1280

function init()
  math.randomseed(42)
  for i = 1, N do
    sprites[i] = { x = math.random(0, W - 40), y = math.random(0, H - 40),
                   vx = math.random(-200, 200), vy = math.random(-200, 200),
                   r = math.random(40, 255), g = math.random(40, 255), b = math.random(40, 255) }
  end
end

function update(dt)
  for i = 1, N do
    local s = sprites[i]
    s.x = s.x + s.vx * dt
    s.y = s.y + s.vy * dt
    if s.x < 0 or s.x > W - 40 then s.vx = -s.vx end
    if s.y < 0 or s.y > H - 40 then s.vy = -s.vy end
  end
end

function draw(w, h)
  caspian_clear(20, 20, 20)
  for i = 1, N do
    local s = sprites[i]
    caspian_rect(math.floor(s.x), math.floor(s.y), 40, 40, s.r, s.g, s.b)
  end
end
