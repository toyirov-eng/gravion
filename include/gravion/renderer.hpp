#pragma once

#include "gravion/physics.hpp"
#include "gravion/vm.hpp"
#include <string>

namespace gravion {

struct RenderOptions {
    bool show_grid = true;
    bool show_velocities = false;
    bool show_aabbs = false;
    bool show_contacts = true;
    bool show_joints = true;
    bool paused = false;
};

class Renderer {
public:
    static int run_window(PhysicsWorld& world, VirtualMachine& vm, const std::string& title);
    static int run_headless(PhysicsWorld& world, VirtualMachine& vm, int frames);
};

} // namespace gravion
