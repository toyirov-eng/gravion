# Gravion Kit (`.grv`)

Language support, snippets, and one-click simulation runner for **Gravion** (`.grv`) — a 2D rigid-body physics scripting language powered by a C++20 bytecode VM and Raylib renderer.

---

## 1. Install the Gravion Runtime (`gravion` CLI)

This extension provides syntax highlighting, snippets, and editor commands. To **execute** `.grv` simulations on your computer, install the `gravion` CLI from the repository:

### macOS / Linux (One-Command Install)
```bash
git clone https://github.com/toyirov-eng/gravion.git
cd gravion
chmod +x install.sh && ./install.sh
```
> First GUI build downloads `raylib 5.5` (~40 MB). On Ubuntu/Debian, install GUI headers first: `sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev` (or run `./install.sh --headless` for an instant CLI-only install).

### Windows (PowerShell)
```powershell
git clone https://github.com/toyirov-eng/gravion.git
cd gravion
powershell -File install.ps1
```

### Manual CMake Build
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

> **Path Auto-Detection:** Gravion Kit automatically searches your workspace `build/` folder, `~/.local/bin/gravion`, `/usr/local/bin/gravion`, `%LOCALAPPDATA%\Gravion\bin\gravion.exe`, and system `PATH`. You can also set a custom binary path in VS Code Settings (`gravion.executablePath`).

---

## 2. Quick Start

1. Create a file named `bounce.grv`:
   ```text
   world { width: 960, height: 600, bg: "#0B0F17", grid: true, bounds: "walls" }
   gravity vec2(0, 620)
   timestep 0.016667
   substeps 6
   iterations 10

   let ground = spawn(box, pos: vec2(480, 560), width: 860, height: 24, static: true, color: "#334155")
   let ball   = spawn(circle, pos: vec2(480, 140), vel: vec2(140, 0), radius: 24, mass: 2.0, restitution: 0.9, color: "#38BDF8")

   on_click(pos) {
     apply_impulse(ball, vec2(0, -450))
   }

   on_draw() {
     draw_text(vec2(24, 576), "Click anywhere to bounce the ball", "#94A3B8")
   }
   ```
2. Run it using any of these options:
   - Press **`Ctrl+Alt+R`** (`Cmd+Alt+R` on macOS)
   - Click the **Run (`▶`)** button in the top-right editor toolbar
   - Click **`▶ Run Gravion`** in the bottom VS Code status bar
   - Right-click inside a `.grv` file → **`Gravion: Run Headless (180 ticks)`** to run without opening a graphics window

---

## 3. Gravion Language Guide (`.grv`)

### World Directives
```text
world {
  width: 960,
  height: 600,
  bg: "#0B0F17",
  grid: true,
  bounds: "walls"   // "walls" | "wrap" | "none"
}

gravity vec2(0, 620)
timestep 0.016667
substeps 6
iterations 10
```

### Variables, Vectors & Control Flow
- **Comments:** `// single-line` and nestable `/* block /* comment */ */`
- **Vectors:** `vec2(x, y)` supports `+`, `-`, `* scalar`, `/ scalar`, mutable `.x` / `.y`, and methods:
  `.len()`, `.len_sq()`, `.norm()`, `.dot(v)`, `.cross(v)`, `.perp()`, `.angle()`, `.rot(rad)`
- **Lists:** `[1, 2, 3]` with `.len`, `.push(val)`, `.pop()`, and `items[i]`
- **Functions & Loops:** `fn name(arg) { ... }`, `if / else`, `while cond { ... }`, `loop N { ... }`

### Spawning Rigid Bodies & Joints
```text
let ball = spawn(circle,
  pos: vec2(480, 140),
  vel: vec2(120, 0),
  radius: 22,
  mass: 2.5,
  restitution: 0.88,
  friction: 0.25,
  trail: true,
  color: "#38BDF8",
  tag: "ball"
)

let ramp = spawn(box,
  pos: vec2(480, 440),
  width: 420,
  height: 24,
  angle: -0.18,
  static: true,
  color: "#334155"
)

let rod = joint(distance, anchor, ball, length: 180, stiffness: 1.0, damping: 0.0)
let spring = joint(spring, body_a, body_b, length: 90, stiffness: 160, damping: 4)
```

### Event & Drawing Hooks
- `on_step(dt) { ... }` — Runs once per fixed physics tick
- `on_collide(a, b) { ... }` — Fires on collisions (bind global variables like `on_collide(ball, ground)` or tags like `on_collide(a: "bob", b: "bob")`)
- `on_click(pos) { ... }` / `on_key(key) { ... }` — Interactive mouse/keyboard callbacks
- `on_draw() { ... }` — Custom frame overlays using `draw_line(p1, p2, color)`, `draw_circle(pos, r, color)`, `draw_text(pos, text, color)`
- **Physics Helpers:** `apply_force(body, vec2)`, `apply_impulse(body, vec2)`, `print(...)`

---

## 4. Included Code Snippets

| Prefix | Expands To |
| --- | --- |
| `world` | `world { ... }`, `gravity`, `timestep`, `substeps`, `iterations` |
| `spawncircle` | `spawn(circle, ...)` |
| `spawnbox` | `spawn(box, ...)` |
| `joint` | `joint(distance\|spring\|pin, ...)` |
| `on_step` | `on_step(dt) { ... }` |
| `on_collide` | `on_collide(a, b) { ... }` |
| `on_draw` | `on_draw() { ... }` |
| `fn` | Function definition |
| `loop` | `loop N { ... }` |

---

## 5. Extension Settings & Commands

- **`gravion.executablePath`** — Path to the `gravion` CLI binary (default: `"gravion"`).
- **`Gravion: Run Simulation`** (`Ctrl+Alt+R` / `Cmd+Alt+R`) — Saves and launches the active `.grv` file.
- **`Gravion: Run Headless (180 ticks)`** — Runs the physics simulation headless in the integrated terminal.

---

## Resources

- **Full Language Spec:** [`docs/LANGUAGE_SPEC.md`](https://github.com/toyirov-eng/gravion/blob/main/docs/LANGUAGE_SPEC.md)
- **Example Scripts:** [`examples/`](https://github.com/toyirov-eng/gravion/tree/main/examples)
- **Source & Issues:** [github.com/toyirov-eng/gravion](https://github.com/toyirov-eng/gravion)
