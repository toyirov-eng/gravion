#pragma once

#include "gravion/value.hpp"
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace gravion {

enum class ShapeKind : uint8_t { Circle, Box };
enum class WorldBoundsMode : uint8_t { None, Walls, Wrap };

struct RigidBody {
    uint32_t id = 0;
    ShapeKind shape = ShapeKind::Circle;
    Vec2 pos{0.0, 0.0};
    Vec2 vel{0.0, 0.0};
    Vec2 force{0.0, 0.0};

    double angle = 0.0;
    double ang_vel = 0.0;
    double torque = 0.0;

    double radius = 20.0;
    double width = 40.0;
    double height = 40.0;

    double mass = 1.0;
    double inv_mass = 1.0;
    double inertia = 200.0;
    double inv_inertia = 0.005;

    double restitution = 0.6;
    double friction = 0.35;
    double linear_damping = 0.005;
    double angular_damping = 0.01;

    bool is_static = false;
    bool is_sensor = false;
    bool alive = true;
    bool trail = false;

    uint32_t layer = 1;
    uint32_t mask = 0xFFFFFFFFu;
    double age = 0.0;

    std::string color = "#38BDF8";
    std::string tag;
    std::vector<Vec2> trail_points;
};

enum class JointKind : uint8_t { Distance, Spring, Pin };

struct Joint {
    uint32_t id = 0;
    JointKind kind = JointKind::Distance;
    uint32_t body_a = 0;
    uint32_t body_b = 0;
    Vec2 anchor_a{0.0, 0.0};
    Vec2 anchor_b{0.0, 0.0};
    double length = 100.0;
    double stiffness = 1.0;
    double damping = 0.1;
    double break_force = 0.0;
    bool collide_connected = false;
    bool broken = false;
    std::string color = "#94A3B8";
};

struct ContactEvent {
    uint32_t body_a = 0;
    uint32_t body_b = 0;
    Vec2 normal{0.0, 0.0};
    Vec2 point{0.0, 0.0};
    double penetration = 0.0;
    double impulse = 0.0;
};

struct RayHit {
    uint32_t body_id = 0;
    Vec2 point{0.0, 0.0};
    Vec2 normal{0.0, 0.0};
    double distance = 0.0;
};

struct WorldConfig {
    double width = 960.0;
    double height = 640.0;
    Vec2 gravity{0.0, 500.0};
    double timestep = 1.0 / 60.0;
    int substeps = 4;
    int solver_iterations = 8;
    std::string bg_color = "#0B0F17";
    bool show_grid = true;
    WorldBoundsMode bounds_mode = WorldBoundsMode::None;
};

struct DrawCommand {
    enum class Kind { Line, Circle, Rect, Text };
    Kind kind = Kind::Line;
    Vec2 a{0.0, 0.0};
    Vec2 b{0.0, 0.0};
    double radius = 1.0;
    double width = 1.0;
    std::string color = "#F8FAFC";
    std::string text;
};

class PhysicsWorld {
public:
    using CollisionCallback = std::function<void(const ContactEvent&)>;
    using StepCallback = std::function<void(double dt)>;

    WorldConfig config;
    std::vector<RigidBody> bodies;
    std::vector<Joint> joints;
    std::vector<ContactEvent> last_contacts;
    std::vector<DrawCommand> draw_commands;
    double elapsed_time = 0.0;
    uint64_t tick_count = 0;

    void reset();
    RigidBody& spawn_body(RigidBody spec);
    Joint& add_joint(Joint spec);

    RigidBody* find_body(uint32_t id);
    const RigidBody* find_body(uint32_t id) const;
    Joint* find_joint(uint32_t id);
    const Joint* find_joint(uint32_t id) const;

    void destroy_body(uint32_t id);
    void apply_force(uint32_t id, Vec2 f);
    void apply_impulse(uint32_t id, Vec2 impulse, std::optional<Vec2> world_point = std::nullopt);
    void apply_torque(uint32_t id, double torque);
    [[nodiscard]] std::optional<RayHit> raycast(Vec2 origin, Vec2 dir, double max_dist) const;

    void step(const StepCallback& on_step, const CollisionCallback& on_collide);

private:
    uint32_t next_body_id_ = 1;
    uint32_t next_joint_id_ = 1;

    static void recompute_mass_properties(RigidBody& b);
    bool detect_collision(const RigidBody& a, const RigidBody& b, ContactEvent& out) const;
    static bool collide_circle_circle(const RigidBody& a, const RigidBody& b, ContactEvent& out);
    static bool collide_circle_box(const RigidBody& circle, const RigidBody& box, ContactEvent& out);
    static bool collide_box_box(const RigidBody& a, const RigidBody& b, ContactEvent& out);
    void solve_velocity_constraints(std::vector<ContactEvent>& contacts, double dt);
    void solve_joints(double dt);
    void apply_bounds(RigidBody& b);
};

} // namespace gravion
