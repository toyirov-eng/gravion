#include "gravion/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>

#ifndef GRAVION_HEADLESS
#include "raylib.h"

namespace {
Color parse_color(const std::string& name) {
    if (name == "cyan") return Color{56, 189, 248, 255};
    if (name == "red") return Color{239, 68, 68, 255};
    if (name == "green") return Color{34, 197, 94, 255};
    if (name == "blue") return Color{59, 130, 246, 255};
    if (name == "amber" || name == "yellow") return Color{245, 158, 11, 255};
    if (name == "orange") return Color{249, 115, 22, 255};
    if (name == "slate" || name == "gray") return Color{148, 163, 184, 255};
    if (name == "white") return Color{248, 250, 252, 255};
    if (name == "purple" || name == "violet") return Color{168, 85, 247, 255};
    if (name.size() == 7 && name[0] == '#') {
        auto hex = [&](int idx) -> unsigned char {
            return static_cast<unsigned char>(std::strtoul(name.substr(idx, 2).c_str(), nullptr, 16));
        };
        return Color{hex(1), hex(3), hex(5), 255};
    }
    return Color{56, 189, 248, 255};
}
} // namespace
#endif

namespace gravion {

int Renderer::run_headless(PhysicsWorld& world, VirtualMachine& vm, int frames) {
    for (int i = 0; i < frames; ++i) {
        vm.step_simulation();
        vm.trigger_draw_hooks();
    }
    std::cout << "[gravion-headless] Simulated " << frames << " ticks ("
              << world.elapsed_time << "s), active bodies=" << world.bodies.size()
              << ", joints=" << world.joints.size() << "\n";
    return vm.errors().empty() ? 0 : 1;
}

int Renderer::run_window(PhysicsWorld& world, VirtualMachine& vm, const std::string& title) {
#ifdef GRAVION_HEADLESS
    (void)title;
    return run_headless(world, vm, 120);
#else
    const int win_w = static_cast<int>(world.config.width);
    const int win_h = static_cast<int>(world.config.height);
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(win_w, win_h, title.c_str());
    SetTargetFPS(60);

    RenderOptions opts;
    opts.show_grid = world.config.show_grid;
    double accumulator = 0.0;

    while (!WindowShouldClose()) {
        const double frame_dt = std::min(static_cast<double>(GetFrameTime()), 0.05);

        if (IsKeyPressed(KEY_SPACE)) opts.paused = !opts.paused;
        if (IsKeyPressed(KEY_V)) opts.show_velocities = !opts.show_velocities;
        if (IsKeyPressed(KEY_C)) opts.show_contacts = !opts.show_contacts;
        if (IsKeyPressed(KEY_G)) opts.show_grid = !opts.show_grid;

        Vector2 mp = GetMousePosition();
        std::vector<std::string> keys;
        if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) keys.push_back("left");
        if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) keys.push_back("right");
        if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) keys.push_back("up");
        if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) keys.push_back("down");
        if (IsKeyDown(KEY_SPACE)) keys.push_back("space");
        vm.set_input_state({mp.x, mp.y}, IsMouseButtonDown(MOUSE_BUTTON_LEFT), std::move(keys));

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            vm.trigger_click_hooks({mp.x, mp.y});
        }

        if (!opts.paused) {
            accumulator += frame_dt;
            while (accumulator >= world.config.timestep) {
                vm.step_simulation();
                accumulator -= world.config.timestep;
            }
        }
        vm.trigger_draw_hooks();

        BeginDrawing();
        ClearBackground(parse_color(world.config.bg_color));

        if (opts.show_grid) {
            for (int x = 0; x < win_w; x += 40) DrawLine(x, 0, x, win_h, Color{30, 41, 59, 120});
            for (int y = 0; y < win_h; y += 40) DrawLine(0, y, win_w, y, Color{30, 41, 59, 120});
        }

        // Trails
        for (const auto& b : world.bodies) {
            if (!b.alive || !b.trail || b.trail_points.size() < 2) continue;
            Color c = parse_color(b.color);
            c.a = 110;
            for (size_t i = 1; i < b.trail_points.size(); ++i) {
                DrawLineV({static_cast<float>(b.trail_points[i - 1].x), static_cast<float>(b.trail_points[i - 1].y)},
                          {static_cast<float>(b.trail_points[i].x), static_cast<float>(b.trail_points[i].y)}, c);
            }
        }

        // Joints
        if (opts.show_joints) {
            for (const auto& j : world.joints) {
                if (j.broken) continue;
                const auto* a = world.find_body(j.body_a);
                if (!a) continue;
                Vec2 p1 = a->pos + j.anchor_a.rot(a->angle);
                Vec2 p2 = j.kind == JointKind::Pin ? j.anchor_b : (world.find_body(j.body_b) ? world.find_body(j.body_b)->pos : p1);
                DrawLineEx({static_cast<float>(p1.x), static_cast<float>(p1.y)},
                           {static_cast<float>(p2.x), static_cast<float>(p2.y)}, 2.0f, parse_color(j.color));
            }
        }

        // Bodies
        for (const auto& b : world.bodies) {
            if (!b.alive) continue;
            Color fill = parse_color(b.color);
            if (b.shape == ShapeKind::Circle) {
                DrawCircleV({static_cast<float>(b.pos.x), static_cast<float>(b.pos.y)}, static_cast<float>(b.radius), fill);
                Vec2 spoke = b.pos + Vec2{std::cos(b.angle), std::sin(b.angle)} * (b.radius * 0.85);
                DrawLineEx({static_cast<float>(b.pos.x), static_cast<float>(b.pos.y)},
                           {static_cast<float>(spoke.x), static_cast<float>(spoke.y)}, 2.0f, Color{15, 23, 42, 200});
            } else {
                Rectangle rec{static_cast<float>(b.pos.x), static_cast<float>(b.pos.y),
                              static_cast<float>(b.width), static_cast<float>(b.height)};
                Vector2 origin{static_cast<float>(b.width * 0.5), static_cast<float>(b.height * 0.5)};
                DrawRectanglePro(rec, origin, static_cast<float>(b.angle * 180.0 / 3.14159265358979323846), fill);
            }
            if (opts.show_velocities && !b.is_static) {
                Vec2 tip = b.pos + b.vel * 0.12;
                DrawLineEx({static_cast<float>(b.pos.x), static_cast<float>(b.pos.y)},
                           {static_cast<float>(tip.x), static_cast<float>(tip.y)}, 1.5f, Color{52, 211, 153, 220});
            }
        }

        // Custom on_draw commands
        for (const auto& cmd : world.draw_commands) {
            Color c = parse_color(cmd.color);
            if (cmd.kind == DrawCommand::Kind::Line) {
                DrawLineEx({static_cast<float>(cmd.a.x), static_cast<float>(cmd.a.y)},
                           {static_cast<float>(cmd.b.x), static_cast<float>(cmd.b.y)},
                           static_cast<float>(cmd.width), c);
            } else if (cmd.kind == DrawCommand::Kind::Circle) {
                DrawCircleLines(static_cast<int>(cmd.a.x), static_cast<int>(cmd.a.y),
                                static_cast<float>(cmd.radius), c);
            } else if (cmd.kind == DrawCommand::Kind::Text) {
                DrawText(cmd.text.c_str(), static_cast<int>(cmd.a.x), static_cast<int>(cmd.a.y), 16, c);
            }
        }

        if (opts.show_contacts) {
            for (const auto& c : world.last_contacts) {
                DrawCircleV({static_cast<float>(c.point.x), static_cast<float>(c.point.y)}, 3.5f, Color{244, 63, 94, 230});
            }
        }

        DrawText(TextFormat("Gravion VM | t=%.2fs | bodies=%d | [Space] Pause [V] Vel [C] Contacts",
                            world.elapsed_time, static_cast<int>(world.bodies.size())),
                 14, 12, 16, Color{203, 213, 225, 220});
        EndDrawing();
    }

    CloseWindow();
    return 0;
#endif
}

} // namespace gravion
