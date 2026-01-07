-- ============================================================================
-- examples/scripts/catmouse_example.lua — BGI Lua example (Cat & Mouse) (C11 host)
-- ----------------------------------------------------------------------------
-- Goal:
-- - Spawn two runtime objects (EGO + CAT)
-- - CAT chases EGO (1px per tick)
-- - EGO has 3 lives
-- - When lives reach 0, wait for ACCEPT to restart
--
-- IMPORTANT:
-- - Do NOT spawn objects with control=0. Objects must be UPDATE-enabled
--   to appear in the runtime blit/update list.
-- - The C RT.spawn() binding defaults control to BGI_OBJ_UPDATE when omitted.
-- ============================================================================

local Game = {}

-- Object ids (runtime slots)
local EGO = 0
local CAT = 1

-- Game state
local lives = 3
local game_over = false

-- If your host uses "ACTION signal" for inputs:
-- sig = 2 (ACTION), a = actionId, b = press(1)/release(0)
local LUA_SIG_ACTION = 2

-- This was observed in your logs for ACCEPT.
-- If you change control map later, just update this constant.
local ACT_ACCEPT = 9

local function sign(x)
  if x < 0 then return -1 end
  if x > 0 then return  1 end
  return 0
end

local function reset_positions()
  RT.set_pos(EGO, 160, 100)
  RT.set_pos(CAT,  60,  60)
end

function Game.boot()
  print("[Lua] catmouse boot")

  -- Spawn EGO and CAT.
  -- NOTE: We intentionally OMIT the 'control' argument so it defaults to UPDATE.
  -- Args: RT.spawn(id, x, y, w, h, pri [, control [, col]])
  RT.spawn(EGO, 160, 100, 6, 10, 4, nil, 14) -- yellow-ish (col=14)
  RT.spawn(CAT,  60,  60, 7,  7,  4, nil, 10) -- green-ish  (col=10)

  lives = 3
  game_over = false

  reset_positions()
end

function Game.tick(dtMs)
  if game_over then
    return
  end

  local ex, ey = RT.get_pos(EGO)
  local cx, cy = RT.get_pos(CAT)

  -- If something wasn't spawned (shouldn't happen), bail safely.
  if ex == nil or cx == nil then
    return
  end

  -- Simple chase: cat moves 1px toward ego per tick.
  local dx = sign(ex - cx)
  local dy = sign(ey - cy)

  local nx = cx + dx
  local ny = cy + dy
  RT.set_pos(CAT, nx, ny)

  -- Collision test:
  -- If cat reaches ego position (exact match), it's a hit.
  if nx == ex and ny == ey then
    lives = lives - 1
    print("[Lua] HIT! lives=" .. lives)

    if lives <= 0 then
      game_over = true
      print("[Lua] GAME OVER (press ACCEPT to restart)")
      return
    end

    reset_positions()
  end
end

function Game.signal(sig, a, b, data)
  -- Restart on ACCEPT press when game over.
  if sig == LUA_SIG_ACTION and b == 1 and a == ACT_ACCEPT and game_over then
    Game.boot()
  end
end

return Game
