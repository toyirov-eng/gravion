#include "gravion/compiler.hpp"
#include "gravion/lexer.hpp"
#include "gravion/parser.hpp"
#include "gravion/physics.hpp"
#include "gravion/vm.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

namespace {

gravion::BytecodeModule compile_source(const std::string& src) {
    gravion::Lexer lexer(src);
    auto lr = lexer.tokenize();
    assert(lr.ok());
    gravion::Parser parser(std::move(lr.tokens));
    auto pr = parser.parse();
    assert(pr.ok());
    gravion::Compiler compiler;
    auto cr = compiler.compile(pr.program);
    assert(cr.ok());
    return std::move(cr.module);
}

void test_lexer_and_parser() {
    const std::string src = R"(
        gravity vec2(0.0, 9.81)
        timestep 0.016
        ball = spawn(circle, pos: vec2(400, 100), radius: 20, mass: 2.5, restitution: 0.85, color: "cyan")
        on_collide(ball, ground) {
            ball.vel.x *= 0.95
        }
    )";
    gravion::Lexer lexer(src);
    auto lr = lexer.tokenize();
    assert(lr.ok());
    assert(lr.tokens.front().type == gravion::TokenType::Gravity);

    gravion::Parser parser(std::move(lr.tokens));
    auto pr = parser.parse();
    assert(pr.ok());
    assert(pr.program.statements.size() == 4);
    std::cout << "[PASS] test_lexer_and_parser\n";
}

void test_vm_functions_loops_and_vec2() {
    const std::string src = R"(
        fn fib(n) {
            if n <= 1 { return n }
            return fib(n - 1) + fib(n - 2)
        }
        let sum = 0
        let i = 1
        loop 5 {
            sum += i
            i += 1
        }
        let v = vec2(3, 4)
        v.x *= 2
        let ans = fib(7)
        let mag = v.len()
        print("sum=" + sum, "fib7=" + ans)
    )";
    auto mod = compile_source(src);
    gravion::PhysicsWorld world;
    gravion::VirtualMachine vm(world);
    vm.load(std::move(mod));
    assert(vm.run_main());
    assert(vm.errors().empty());
    assert(std::get<double>(vm.globals().at("sum").data) == 15.0);
    assert(std::get<double>(vm.globals().at("ans").data) == 13.0);
    assert(std::abs(std::get<double>(vm.globals().at("mag").data) - std::sqrt(36.0 + 16.0)) < 1e-6);
    std::cout << "[PASS] test_vm_functions_loops_and_vec2\n";
}

void test_physics_collision_and_hooks() {
    const std::string src = R"(
        gravity vec2(0, 500)
        timestep 0.016667
        substeps 4

        let hits = 0
        ball = spawn(circle, pos: vec2(400, 100), vel: vec2(60, 0), radius: 20, mass: 2.0, restitution: 0.9)
        ground = spawn(box, pos: vec2(400, 300), width: 600, height: 30, static: true, restitution: 0.9)

        on_step(dt) {
            if ball.pos.y < 0 {
                ball.pos.y = 0
            }
        }

        on_collide(ball, ground) {
            hits += 1
            ball.vel.x *= 0.95
        }
    )";
    auto mod = compile_source(src);
    gravion::PhysicsWorld world;
    gravion::VirtualMachine vm(world);
    vm.load(std::move(mod));
    assert(vm.run_main());

    for (int i = 0; i < 90; ++i) {
        vm.step_simulation();
    }

    assert(vm.errors().empty());
    double hits = std::get<double>(vm.globals().at("hits").data);
    assert(hits >= 1.0);
    const auto* ball = world.find_body(1);
    assert(ball != nullptr);
    assert(ball->pos.y < 290.0);
    assert(ball->vel.x < 60.0);
    std::cout << "[PASS] test_physics_collision_and_hooks (hits=" << hits << ", vx=" << ball->vel.x << ")\n";
}

void test_obb_and_joints() {
    const std::string src = R"(
        gravity vec2(0, 400)
        timestep 0.016
        anchor = spawn(circle, pos: vec2(200, 100), radius: 8, static: true)
        bob = spawn(box, pos: vec2(300, 100), width: 30, height: 30, angle: 0.4, mass: 2.0)
        rod = joint(distance, anchor, bob, length: 100)
        ramp = spawn(box, pos: vec2(250, 260), width: 220, height: 20, angle: -0.25, static: true)
    )";
    auto mod = compile_source(src);
    gravion::PhysicsWorld world;
    gravion::VirtualMachine vm(world);
    vm.load(std::move(mod));
    assert(vm.run_main());
    for (int i = 0; i < 60; ++i) vm.step_simulation();
    assert(vm.errors().empty());
    const auto* bob = world.find_body(2);
    assert(bob != nullptr);
    assert(bob->pos.y > 100.0);
    assert(world.raycast({250, 100}, {0, 1}, 300).has_value());
    std::cout << "[PASS] test_obb_and_joints\n";
}

} // namespace

int main() {
    test_lexer_and_parser();
    test_vm_functions_loops_and_vec2();
    test_physics_collision_and_hooks();
    test_obb_and_joints();
    std::cout << "All Gravion C++20 compiler, VM, and physics tests passed.\n";
    return 0;
}
