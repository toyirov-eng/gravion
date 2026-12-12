# Gravion (`.grv`)

**Gravion** is a custom domain-specific programming language (DSL), hand-written bytecode compiler, stack-based Virtual Machine, deterministic 2D rigid-body physics engine, and real-time `raylib` 2D renderer written from scratch in **C++20**.

Zero parser generators (`Flex`, `Bison`, `ANTLR`) or regex tokenizers are used. Every compiler phase—Lexer, Recursive Descent Parser, Bytecode Compiler, Stack VM, and Rigid-Body Impulse Solver—is implemented cleanly by hand.

---

## Architecture

```text
Source (.grv)
   │
   ▼
[ Hand-Written Lexer ]          src/lexer.cpp      (line/col tracking, nested /* */ comments)
   │  Token Stream
   ▼
[ Recursive Descent Parser ]    src/parser.cpp     (precedence climbing, named args, hooks)
   │  Abstract Syntax Tree (AST)
   ▼
[ Bytecode Compiler ]           src/compiler.cpp   (lexical scopes, loop patching, closures/hooks)
   │  BytecodeModule (Chunks + Hooks)
   ▼
[ Stack-Based Bytecode VM ]     src/vm.cpp         (44 opcodes, native physics & math stdlib)
   │  Mutates & Queries
   ▼
[ 2D Physics Engine ]           src/physics.cpp    (Semi-implicit Euler, substeps, SAT OBB, joints)
   │  Renders @ 60 FPS
   ▼
[ Raylib 2D Renderer ]          src/renderer.cpp   (MSAA primitives, trails, debug overlays)
```

---

## Key Features

- **Types:** `number` (IEEE-754 64-bit float), `bool`, `string`, `vec2(x, y)`, `body`, `joint`, `list`, `nil`.
- **World Directives:** `world { width, height, bg, grid, bounds }`, `gravity vec2(x, y)`, `timestep dt`, `substeps n`, `iterations n`.
- **Rigid Bodies & Shapes:** `spawn(circle, ...)` and `spawn(box, ...)` supporting full rotation (OBB via Separating Axis Theorem), restitution, Coulomb friction, linear/angular damping, sensors, collision layers/masks, and motion trails.
- **Constraints / Joints:** `joint(distance, a, b, ...)`, `joint(spring, a, b, ...)`, and `joint(pin, a, anchor: vec2(...))` with configurable stiffness, damping, and break forces.
- **Control Flow & Scoping:** `let`, `fn` with recursion & lexical scoping, `if / else`, `while`, `loop N { ... }`, `for item in list { ... }`, `break`, `continue`.
- **First-Class Physics & Input Hooks:**
  - `on_step(dt) { ... }`
  - `on_collide(a, b) { ... }` (supports specific body references, `"tag"` filters, or wildcards, plus `collision_normal()`, `collision_point()`, `collision_impulse()`)
  - `on_draw() { ... }` (`draw_line`, `draw_circle`, `draw_text`)
  - `on_key(key) { ... }` / `on_click(pos) { ... }`

---

## Quick Install (CLI + VS Code Extension)

### Linux / macOS (One Command)
```bash
chmod +x install.sh && ./install.sh            # Full GUI (raylib 5.5) + CLI
chmod +x install.sh && ./install.sh --headless # Instant CLI build (no download)
```

### Windows (PowerShell)
```powershell
powershell -ExecutionPolicy Bypass -File install.ps1
```

Both scripts compile `gravion`, add it to your `PATH` so you can run `gravion my_sim.grv` from anywhere, and install the **Gravion VS Code / Cursor Extension** (`vscode-gravion/`) with `.grv` syntax highlighting, snippets, and a one-click `▶` Run button in the editor toolbar.

---

## Building Manually

### Option 1: Full GUI Build with Raylib (CMake)

On Ubuntu/Debian, make sure X11/OpenGL dev headers are installed first (`sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/gravion examples/newtons_cradle.grv
```

### Option 2: Headless / CI Build & Unit Tests

```bash
make test
./build/gravion examples/newtons_cradle.grv --disasm --headless 180
```

### Runtime Controls (Raylib Window)
- `Space` — Pause / Resume simulation
- `V` — Toggle velocity vectors
- `C` — Toggle contact points
- `G` — Toggle background grid
