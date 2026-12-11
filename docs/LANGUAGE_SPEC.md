# Gravion Language Specification (`.grv`)

## 1. Lexical Structure
- **Comments:** Line comments `// ...` and nestable block comments `/* ... */`.
- **Numbers:** 64-bit floating-point literals (`42`, `3.14159`, `1.5e-3`).
- **Strings:** Double-quoted strings with escapes (`\n`, `\t`, `\"`, `\\`).
- **Identifiers:** `[A-Za-z_][A-Za-z0-9_]*`.

## 2. World Directives
```text
world {
    width: 960,
    height: 600,
    bg: "#0B0F17",
    grid: true,
    bounds: "walls"   // "walls" | "wrap" | "none"
}

gravity vec2(0, 500)
timestep 0.016667
substeps 4
iterations 8
```

## 3. Types & Vector Math
- `vec2(x, y)` supports `+`, `-`, `* scalar`, `/ scalar`, unary `-`, `.x`, `.y` (mutable on variables and body properties like `ball.vel.x *= 0.95`), plus methods:
  - `.len()`, `.len_sq()`, `.norm()`, `.dot(other)`, `.cross(other)`, `.perp()`, `.angle()`, `.rot(rad)`
- `list`: `[a, b, c]` with `.len`, `.push(val)`, `.pop()`, and `list[idx]` indexing.

## 4. Entity & Joint Constructors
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

let rod = joint(distance, anchor, ball, length: 180, stiffness: 1.0)
let spring = joint(spring, a, b, length: 90, stiffness: 160, damping: 4)
```

## 5. Physics & Input Event Hooks
- `on_step(dt) { ... }` — Invoked once per fixed timestep before substeps.
- `on_collide(a, b) { ... }` — Invoked on contact resolution. Parameters may bind directly to global body variables (e.g. `on_collide(ball, ground)`), match tags (`on_collide(a: "bullet", b: "wall")`), or act as wildcards (`on_collide(a, b)`).
- `on_draw() { ... }` — Invoked each render frame for vector overlays (`draw_line`, `draw_circle`, `draw_text`).
- `on_click(pos) { ... }` / `on_key(key) { ... }` — Interactive input callbacks.
