🫡 Aye, capitão. BGI 0.2 oficialmente nasceu.
Isso aqui já é engine, não protótipo.

Vou te entregar um README.md completo, padrão BangDev, em inglês, focado em:
	•	Clareza conceitual (o que é a BGI)
	•	Arquitetura (C core + SDL3 host + Lua gameplay)
	•	Filosofia AGI / Sierra-like
	•	Como buildar e rodar
	•	Exemplos (ego, catmouse)
	•	Status atual (0.2) + próximos passos

Você pode colar direto na raiz do repo.

⸻


# BGI — BangDev Graphics Interface  
**Version 0.2 — Retro 2D Pixel Engine (AGI-inspired)**

BGI is a minimal, deterministic, retro-style 2D game engine written in **C (C11)**,  
inspired by **Sierra AGI / early LucasArts pipelines**, designed for:

- Pixel-art games
- Deterministic logic
- Script-driven gameplay
- Clear separation between **engine** and **game**

BGI is part of the **BangDev** ecosystem.

---

## ✨ Philosophy

BGI follows a few strict principles:

- **Engine logic in C**
- **Game logic in scripts (Lua)**
- **No game rules in the renderer**
- **No rendering logic in scripts**
- **AGI-style object model**
- **Deterministic frame pipeline**
- **Bring-up friendly** (debug rectangles before real art)

If you grew up with *King’s Quest*, *Space Quest*, *Leisure Suit Larry* —  
this engine speaks your language.

---

## 🧠 Architecture Overview

+———————+
|  Lua Game Script    |  ← gameplay, rules, behaviors
|  (Game.boot/tick)   |
+–––––▲–––––+
|
| RT.* API
|
+–––––+–––––+
|  BGI Runtime (C)    |  ← object system, world, collisions
|  bgi_runtime.c     |
+–––––▲–––––+
|
| packed pixels (BgiPix)
|
+–––––+–––––+
|  SDL3 Host (C)      |  ← window, input, timing
|  host_sdl3_lua.c   |
+———————+

---

## 🧩 Core Components

### `core/`
Engine-level, platform-agnostic code.

- `bgi_runtime.c/h`  
  AGI-style runtime loop, object lists, SaveAreas, dirty rects.

- `aniobj.c/h`  
  Animated object semantics (baseline, cel size, prev state).

- `objlist.c/h`  
  Updating lists, SaveArea restore, insert, blit.

- `control.c/h`  
  Semantic input layer (actions, pressed/released).

---

### `dependencies/`

- `dependencies/sdl3/`  
  SDL3 backend (window, input, framebuffer blit).

- `dependencies/lua/`  
  Minimal Lua host + runtime binding (`RT.*` API).

---

### `examples/`

#### Host
- `examples/host_sdl3_lua.c`  
  Reference SDL3 + Lua host.  
  This is **not engine code** — it’s an example executable.

#### Scripts
- `examples/scripts/ego_example.lua`  
  Basic ego movement + input signals.

- `examples/scripts/catmouse_example.lua`  
  Minimal game logic: cat chases ego, lives, restart.

---

## 🎮 Lua Game Contract

A Lua game **must define or return** a `Game` table:

```lua
Game.boot()
Game.tick(dtMs)
Game.signal(sig, a, b, data)

There is no implicit self.

⸻

🔌 Runtime API (Lua → C)

Lua scripts interact with the engine via the global RT table:

RT.spawn(id, x, y, w, h, pri [, control [, col]])
RT.kill(id)

RT.get_pos(id)        -> x, y
RT.set_pos(id, x, y)

RT.set_var(idx, val)
RT.get_var(idx)

RT.set_flag(idx, on)
RT.get_flag(idx)

⚠️ Important:
Objects must be UPDATE-enabled to appear.
If control is omitted, it defaults correctly.

⸻

🛠 Build Instructions

Requirements
	•	C compiler (clang or gcc)
	•	SDL3
	•	pkg-config (optional but recommended)

Build system

BGI uses Nob (header-only C build system).

cc build.c -o nob

Build (release)

./nob

Build + run example

./nob run examples/scripts/ego_example.lua
./nob run examples/scripts/catmouse_example.lua

Clean

./nob clean


⸻

🧪 Current Status — v0.2

✅ Engine runtime loop
✅ Object system (AGI-style)
✅ Dirty-rect rendering
✅ SDL3 backend
✅ Lua gameplay scripting
✅ Multiple example games
✅ Deterministic behavior

Still intentionally missing:
	•	Real cel / sprite rendering
	•	View/Loop/Cel assets
	•	Logic scripts (AGI .LOGIC equivalent)
	•	Sound / music
	•	Priority bands rendering
	•	Editors (planned separately)

⸻

🚀 Roadmap (High-Level)
	•	Real cel rendering (replace debug rectangles)
	•	Priority + control layers
	•	Scripted logic scanning (AGI-style)
	•	Asset pipeline (views, pics)
	•	Tooling (editors, converters)
	•	More examples (room transitions, NPC logic)

⸻

🏴‍☠️ BangDev

BGI is developed as part of BangDev, a retro-focused game & tooling ecosystem.

“Simple systems. Sharp edges. Pixels and magic.”

Welcome to BGI 0.2.
