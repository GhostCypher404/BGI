-- ============================================================================
-- game/basement/scripts/game_basement_actions.lua — ACTION-based contract test
-- ----------------------------------------------------------------------------
-- Exposes:
--   Game.boot()
--   Game.tick(dtMs)
--   Game.signal(sig, a, b, data)
--
-- Signals (host):
--   1 = CLICK  : a=x, b=y, data=button (0 LMB, 2 RMB)
--   2 = ACTION : a=actionId, b=1 press / 0 release, data=mods
--   4 = TEXT   : (not wired yet)
--
-- IMPORTANT:
--   Keep ACT_* ids in sync with core/control.h (append-only).
-- ============================================================================

local Game = {}

local acc_ms = 0
local heartbeats = 0

local SIG = { CLICK = 1, ACTION = 2, TEXT = 4 }

-- Mirror of enum BgiAction in core/control.h
local ACT = {
  [0]  = "NONE",
  [1]  = "LEFT",
  [2]  = "RIGHT",
  [3]  = "UP",
  [4]  = "DOWN",
  [5]  = "LOOK",
  [6]  = "USE",
  [7]  = "OPEN",
  [8]  = "CANCEL",
  [9]  = "ACCEPT",
  [10] = "PAUSE",
  [11] = "CLICK_LEFT",
  [12] = "CLICK_RIGHT",
}

function Game.boot()
  print("[Lua] Game.boot() (action-based)")
  print("[Lua] Try: arrows, L (look), E (use), TAB (open), ESC (cancel), ENTER/SPACE (accept)")
  print("[Lua] Mouse click also emits CLICK signal.")
end

function Game.tick(dtMs)
  acc_ms = acc_ms + (dtMs or 0)
  if acc_ms >= 1000 then
    acc_ms = acc_ms - 1000
    heartbeats = heartbeats + 1
    print(string.format("[Lua] tick heartbeat #%d", heartbeats))
  end
end

function Game.signal(sig, a, b, data)
  if sig == SIG.CLICK then
    local btn = (data == 0) and "LMB" or (data == 2) and "RMB" or tostring(data)
    print(string.format("[Lua] CLICK %s x=%d y=%d", btn, a or -1, b or -1))
    return
  end

  if sig == SIG.ACTION then
    local actionId = a or -1
    local name = ACT[actionId] or ("ACT_" .. tostring(actionId))
    local edge = (b == 1) and "press" or "release"
    local mods = data or 0
    print(string.format("[Lua] ACTION %-10s (%d) %s mods=%d", name, actionId, edge, mods))
    return
  end

  if sig == SIG.TEXT then
    print("[Lua] TEXT (not wired yet)")
    return
  end

  print(string.format("[Lua] signal sig=%s a=%s b=%s data=%s",
    tostring(sig), tostring(a), tostring(b), tostring(data)))
end

return Game
