#include "gravion/physics.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace gravion {

void PhysicsWorld::reset() {
    bodies.clear();
    joints.clear();
    last_contacts.clear();
    draw_commands.clear();
    elapsed_time = 0.0;
    tick_count = 0;
    next_body_id_ = 1;
    next_joint_id_ = 1;
    config = WorldConfig{};
}

void PhysicsWorld::recompute_mass_properties(RigidBody& b) {
    if (b.is_static || b.mass <= 0.0) {
        b.inv_mass = 0.0;
        b.inertia = 0.0;
        b.inv_inertia = 0.0;
    } else {
        b.inv_mass = 1.0 / b.mass;
        if (b.shape == ShapeKind::Circle) {
            b.inertia = 0.5 * b.mass * b.radius * b.radius;
        } else {
            b.inertia = (1.0 / 12.0) * b.mass * (b.width * b.width + b.height * b.height);
        }
        b.inv_inertia = b.inertia > 1e-9 ? 1.0 / b.inertia : 0.0;
    }
}

RigidBody& PhysicsWorld::spawn_body(RigidBody spec) {
    spec.id = next_body_id_++;
    spec.alive = true;
    recompute_mass_properties(spec);
    bodies.push_back(std::move(spec));
    return bodies.back();
}

Joint& PhysicsWorld::add_joint(Joint spec) {
    spec.id = next_joint_id_++;
    joints.push_back(std::move(spec));
    return joints.back();
}

RigidBody* PhysicsWorld::find_body(uint32_t id) {
    for (auto& b : bodies) {
        if (b.id == id && b.alive) return &b;
    }
    return nullptr;
}

const RigidBody* PhysicsWorld::find_body(uint32_t id) const {
    for (const auto& b : bodies) {
        if (b.id == id && b.alive) return &b;
    }
    return nullptr;
}

Joint* PhysicsWorld::find_joint(uint32_t id) {
    for (auto& j : joints) {
        if (j.id == id && !j.broken) return &j;
    }
    return nullptr;
}

const Joint* PhysicsWorld::find_joint(uint32_t id) const {
    for (const auto& j : joints) {
        if (j.id == id && !j.broken) return &j;
    }
    return nullptr;
}

void PhysicsWorld::destroy_body(uint32_t id) {
    for (auto& b : bodies) {
        if (b.id == id) {
            b.alive = false;
            break;
        }
    }
    for (auto& j : joints) {
        if (j.body_a == id || j.body_b == id) j.broken = true;
    }
}

void PhysicsWorld::apply_force(uint32_t id, Vec2 f) {
    if (auto* b = find_body(id)) {
        if (!b->is_static) b->force = b->force + f;
    }
}

void PhysicsWorld::apply_impulse(uint32_t id, Vec2 impulse, std::optional<Vec2> world_point) {
    if (auto* b = find_body(id)) {
        if (b->is_static) return;
        b->vel = b->vel + impulse * b->inv_mass;
        if (world_point.has_value()) {
            Vec2 r = *world_point - b->pos;
            b->ang_vel += r.cross(impulse) * b->inv_inertia;
        }
    }
}

void PhysicsWorld::apply_torque(uint32_t id, double t) {
    if (auto* b = find_body(id)) {
        if (!b->is_static) b->torque += t;
    }
}

bool PhysicsWorld::collide_circle_circle(const RigidBody& a, const RigidBody& b, ContactEvent& out) {
    Vec2 diff = b.pos - a.pos;
    double dist_sq = diff.len_sq();
    double r_sum = a.radius + b.radius;
    if (dist_sq >= r_sum * r_sum) return false;

    double dist = std::sqrt(dist_sq);
    Vec2 normal = dist > 1e-7 ? diff / dist : Vec2{1.0, 0.0};
    out.body_a = a.id;
    out.body_b = b.id;
    out.normal = normal;
    out.penetration = r_sum - dist;
    out.point = a.pos + normal * (a.radius - out.penetration * 0.5);
    return true;
}

bool PhysicsWorld::collide_circle_box(const RigidBody& circle, const RigidBody& box, ContactEvent& out) {
    Vec2 rel = circle.pos - box.pos;
    Vec2 local = rel.rot(-box.angle);

    double hx = box.width * 0.5;
    double hy = box.height * 0.5;

    Vec2 clamped{
        std::clamp(local.x, -hx, hx),
        std::clamp(local.y, -hy, hy)
    };

    bool inside = (local.x >= -hx && local.x <= hx && local.y >= -hy && local.y <= hy);
    Vec2 local_normal{0.0, 0.0};

    if (!inside) {
        Vec2 delta = local - clamped;
        double d_sq = delta.len_sq();
        if (d_sq >= circle.radius * circle.radius) return false;
        double dist = std::sqrt(d_sq);
        local_normal = dist > 1e-7 ? delta / dist : Vec2{0.0, -1.0};
        out.penetration = circle.radius - dist;
    } else {
        double dx_pos = hx - local.x;
        double dx_neg = local.x + hx;
        double dy_pos = hy - local.y;
        double dy_neg = local.y + hy;
        double min_d = std::min({dx_pos, dx_neg, dy_pos, dy_neg});
        if (min_d == dx_pos) local_normal = {1.0, 0.0};
        else if (min_d == dx_neg) local_normal = {-1.0, 0.0};
        else if (min_d == dy_pos) local_normal = {0.0, 1.0};
        else local_normal = {0.0, -1.0};
        out.penetration = circle.radius + min_d;
    }

    out.body_a = circle.id;
    out.body_b = box.id;
    out.normal = (-local_normal).rot(box.angle);
    out.point = box.pos + clamped.rot(box.angle);
    return true;
}

namespace {
void get_box_axes_and_corners(const RigidBody& b, Vec2 axes[2], Vec2 corners[4]) {
    double c = std::cos(b.angle);
    double s = std::sin(b.angle);
    axes[0] = {c, s};
    axes[1] = {-s, c};
    double hx = b.width * 0.5;
    double hy = b.height * 0.5;
    Vec2 ex = axes[0] * hx;
    Vec2 ey = axes[1] * hy;
    corners[0] = b.pos - ex - ey;
    corners[1] = b.pos + ex - ey;
    corners[2] = b.pos + ex + ey;
    corners[3] = b.pos - ex + ey;
}

void project_corners(const Vec2 corners[4], Vec2 axis, double& min_p, double& max_p) {
    min_p = max_p = corners[0].dot(axis);
    for (int i = 1; i < 4; ++i) {
        double p = corners[i].dot(axis);
        if (p < min_p) min_p = p;
        if (p > max_p) max_p = p;
    }
}
} // namespace

bool PhysicsWorld::collide_box_box(const RigidBody& a, const RigidBody& b, ContactEvent& out) {
    Vec2 axes_a[2], corners_a[4];
    Vec2 axes_b[2], corners_b[4];
    get_box_axes_and_corners(a, axes_a, corners_a);
    get_box_axes_and_corners(b, axes_b, corners_b);

    Vec2 test_axes[4] = {axes_a[0], axes_a[1], axes_b[0], axes_b[1]};
    double min_overlap = std::numeric_limits<double>::infinity();
    Vec2 best_axis{1.0, 0.0};

    for (const auto& axis : test_axes) {
        double min_a, max_a, min_b, max_b;
        project_corners(corners_a, axis, min_a, max_a);
        project_corners(corners_b, axis, min_b, max_b);
        double overlap = std::min(max_a, max_b) - std::max(min_a, min_b);
        if (overlap <= 0.0) return false;
        if (overlap < min_overlap) {
            min_overlap = overlap;
            best_axis = axis;
        }
    }

    Vec2 d = b.pos - a.pos;
    if (d.dot(best_axis) < 0.0) best_axis = -best_axis;

    Vec2 contact_sum{0.0, 0.0};
    int contact_count = 0;
    double best_proj_b = std::numeric_limits<double>::infinity();
    for (int i = 0; i < 4; ++i) {
        double p = corners_b[i].dot(best_axis);
        if (p < best_proj_b - 0.5) {
            best_proj_b = p;
            contact_sum = corners_b[i];
            contact_count = 1;
        } else if (std::abs(p - best_proj_b) <= 0.5) {
            contact_sum = contact_sum + corners_b[i];
            contact_count++;
        }
    }

    out.body_a = a.id;
    out.body_b = b.id;
    out.normal = best_axis;
    out.penetration = min_overlap;
    out.point = contact_count > 0 ? contact_sum / static_cast<double>(contact_count) : (a.pos + b.pos) * 0.5;
    return true;
}

bool PhysicsWorld::detect_collision(const RigidBody& a, const RigidBody& b, ContactEvent& out) const {
    if (a.shape == ShapeKind::Circle && b.shape == ShapeKind::Circle) return collide_circle_circle(a, b, out);
    if (a.shape == ShapeKind::Circle && b.shape == ShapeKind::Box) return collide_circle_box(a, b, out);
    if (a.shape == ShapeKind::Box && b.shape == ShapeKind::Circle) {
        if (!collide_circle_box(b, a, out)) return false;
        out.body_a = a.id;
        out.body_b = b.id;
        out.normal = -out.normal;
        return true;
    }
    return collide_box_box(a, b, out);
}

void PhysicsWorld::solve_velocity_constraints(std::vector<ContactEvent>& contacts, double /*dt*/) {
    for (int iter = 0; iter < config.solver_iterations; ++iter) {
        for (auto& c : contacts) {
            RigidBody* a = find_body(c.body_a);
            RigidBody* b = find_body(c.body_b);
            if (!a || !b || a->is_sensor || b->is_sensor) continue;

            double inv_mass_sum = a->inv_mass + b->inv_mass;
            if (inv_mass_sum <= 0.0) continue;

            Vec2 ra = c.point - a->pos;
            Vec2 rb = c.point - b->pos;

            Vec2 va = a->vel + Vec2{-a->ang_vel * ra.y, a->ang_vel * ra.x};
            Vec2 vb = b->vel + Vec2{-b->ang_vel * rb.y, b->ang_vel * rb.x};
            Vec2 rv = vb - va;

            double vel_along_normal = rv.dot(c.normal);
            if (vel_along_normal > 0.0) continue;

            double e = std::min(a->restitution, b->restitution);
            if (std::abs(vel_along_normal) < 15.0) e = 0.0;

            double ra_cn = ra.cross(c.normal);
            double rb_cn = rb.cross(c.normal);
            double denom = inv_mass_sum + ra_cn * ra_cn * a->inv_inertia + rb_cn * rb_cn * b->inv_inertia;
            if (denom <= 1e-9) continue;

            double j = -(1.0 + e) * vel_along_normal / denom;
            Vec2 impulse = c.normal * j;
            c.impulse += j;

            a->vel = a->vel - impulse * a->inv_mass;
            a->ang_vel -= ra.cross(impulse) * a->inv_inertia;
            b->vel = b->vel + impulse * b->inv_mass;
            b->ang_vel += rb.cross(impulse) * b->inv_inertia;

            va = a->vel + Vec2{-a->ang_vel * ra.y, a->ang_vel * ra.x};
            vb = b->vel + Vec2{-b->ang_vel * rb.y, b->ang_vel * rb.x};
            rv = vb - va;
            Vec2 tangent = rv - c.normal * rv.dot(c.normal);
            double t_len = tangent.len();
            if (t_len > 1e-6) {
                tangent = tangent / t_len;
                double ra_ct = ra.cross(tangent);
                double rb_ct = rb.cross(tangent);
                double t_denom = inv_mass_sum + ra_ct * ra_ct * a->inv_inertia + rb_ct * rb_ct * b->inv_inertia;
                double jt = -rv.dot(tangent) / t_denom;
                double mu = std::sqrt(a->friction * b->friction);
                Vec2 friction_impulse = std::abs(jt) < j * mu ? tangent * jt : tangent * (-j * mu);

                a->vel = a->vel - friction_impulse * a->inv_mass;
                a->ang_vel -= ra.cross(friction_impulse) * a->inv_inertia;
                b->vel = b->vel + friction_impulse * b->inv_mass;
                b->ang_vel += rb.cross(friction_impulse) * b->inv_inertia;
            }
        }
    }

    constexpr double percent = 0.45;
    constexpr double slop = 0.02;
    for (const auto& c : contacts) {
        RigidBody* a = find_body(c.body_a);
        RigidBody* b = find_body(c.body_b);
        if (!a || !b || a->is_sensor || b->is_sensor) continue;
        double inv_mass_sum = a->inv_mass + b->inv_mass;
        if (inv_mass_sum <= 0.0) continue;
        double corr_mag = std::max(c.penetration - slop, 0.0) / inv_mass_sum * percent;
        Vec2 corr = c.normal * corr_mag;
        a->pos = a->pos - corr * a->inv_mass;
        b->pos = b->pos + corr * b->inv_mass;
    }
}

void PhysicsWorld::solve_joints(double dt) {
    for (auto& j : joints) {
        if (j.broken) continue;
        RigidBody* a = find_body(j.body_a);
        if (!a) { j.broken = true; continue; }

        if (j.kind == JointKind::Pin) {
            Vec2 world_a = a->pos + j.anchor_a.rot(a->angle);
            Vec2 diff = j.anchor_b - world_a;
            double dist = diff.len();
            if (dist > 1e-6) {
                Vec2 n = diff / dist;
                Vec2 corr = n * (dist * j.stiffness);
                if (!a->is_static) {
                    a->pos = a->pos + corr;
                    a->vel = a->vel + corr / std::max(dt, 1e-5) * 0.2;
                    a->vel = a->vel * (1.0 - std::min(j.damping * dt, 0.5));
                }
            }
            continue;
        }

        RigidBody* b = find_body(j.body_b);
        if (!b) { j.broken = true; continue; }
        double inv_sum = a->inv_mass + b->inv_mass;
        if (inv_sum <= 0.0) continue;

        Vec2 diff = b->pos - a->pos;
        double dist = diff.len();
        if (dist < 1e-7) continue;
        Vec2 n = diff / dist;
        double stretch = dist - j.length;

        if (j.kind == JointKind::Spring) {
            Vec2 rv = b->vel - a->vel;
            double force_mag = j.stiffness * stretch + j.damping * rv.dot(n);
            if (j.break_force > 0.0 && std::abs(force_mag) > j.break_force) {
                j.broken = true;
                continue;
            }
            Vec2 f = n * force_mag;
            if (!a->is_static) a->vel = a->vel + f * (a->inv_mass * dt);
            if (!b->is_static) b->vel = b->vel - f * (b->inv_mass * dt);
        } else {
            double error = stretch * j.stiffness;
            Vec2 corr = n * (error / inv_sum);
            if (!a->is_static) a->pos = a->pos + corr * a->inv_mass;
            if (!b->is_static) b->pos = b->pos - corr * b->inv_mass;

            Vec2 rv = b->vel - a->vel;
            double rel_n = rv.dot(n);
            Vec2 impulse = n * (-rel_n * (1.0 - j.damping * 0.1) / inv_sum);
            if (!a->is_static) a->vel = a->vel - impulse * a->inv_mass;
            if (!b->is_static) b->vel = b->vel + impulse * b->inv_mass;
        }
    }
}

void PhysicsWorld::apply_bounds(RigidBody& b) {
    if (b.is_static || config.bounds_mode == WorldBoundsMode::None) return;
    double rx = b.shape == ShapeKind::Circle ? b.radius : b.width * 0.5;
    double ry = b.shape == ShapeKind::Circle ? b.radius : b.height * 0.5;

    if (config.bounds_mode == WorldBoundsMode::Walls) {
        if (b.pos.x - rx < 0.0) { b.pos.x = rx; if (b.vel.x < 0.0) b.vel.x = -b.vel.x * b.restitution; }
        else if (b.pos.x + rx > config.width) { b.pos.x = config.width - rx; if (b.vel.x > 0.0) b.vel.x = -b.vel.x * b.restitution; }
        if (b.pos.y - ry < 0.0) { b.pos.y = ry; if (b.vel.y < 0.0) b.vel.y = -b.vel.y * b.restitution; }
        else if (b.pos.y + ry > config.height) {
            b.pos.y = config.height - ry;
            if (b.vel.y > 0.0) b.vel.y = -b.vel.y * b.restitution;
            b.vel.x *= (1.0 - b.friction * 0.05);
        }
    } else if (config.bounds_mode == WorldBoundsMode::Wrap) {
        if (b.pos.x < -rx) b.pos.x = config.width + rx;
        if (b.pos.x > config.width + rx) b.pos.x = -rx;
        if (b.pos.y < -ry) b.pos.y = config.height + ry;
        if (b.pos.y > config.height + ry) b.pos.y = -ry;
    }
}

void PhysicsWorld::step(const StepCallback& on_step, const CollisionCallback& on_collide) {
    const double dt = config.timestep;
    const int substeps = std::max(1, config.substeps);
    const double sub_dt = dt / static_cast<double>(substeps);

    if (on_step) on_step(dt);

    last_contacts.clear();
    std::vector<ContactEvent> tick_events;

    for (int sub = 0; sub < substeps; ++sub) {
        for (auto& b : bodies) {
            if (!b.alive) continue;
            recompute_mass_properties(b);
            b.age += sub_dt;
            if (b.is_static) {
                b.force = {0.0, 0.0};
                b.torque = 0.0;
                continue;
            }
            Vec2 accel = config.gravity + b.force * b.inv_mass;
            b.vel = b.vel + accel * sub_dt;
            b.vel = b.vel * std::max(0.0, 1.0 - b.linear_damping * sub_dt);
            b.ang_vel += (b.torque * b.inv_inertia) * sub_dt;
            b.ang_vel *= std::max(0.0, 1.0 - b.angular_damping * sub_dt);

            b.pos = b.pos + b.vel * sub_dt;
            b.angle += b.ang_vel * sub_dt;
            b.force = {0.0, 0.0};
            b.torque = 0.0;
            apply_bounds(b);
        }

        solve_joints(sub_dt);

        std::vector<ContactEvent> sub_contacts;
        const size_t n = bodies.size();
        for (size_t i = 0; i < n; ++i) {
            if (!bodies[i].alive) continue;
            for (size_t j = i + 1; j < n; ++j) {
                if (!bodies[j].alive) continue;
                if (bodies[i].is_static && bodies[j].is_static) continue;
                if (((bodies[i].mask & bodies[j].layer) == 0) &&
                    ((bodies[j].mask & bodies[i].layer) == 0)) continue;
                ContactEvent ce;
                if (detect_collision(bodies[i], bodies[j], ce)) {
                    sub_contacts.push_back(ce);
                }
            }
        }

        solve_velocity_constraints(sub_contacts, sub_dt);
        for (const auto& sc : sub_contacts) {
            auto it = std::find_if(tick_events.begin(), tick_events.end(), [&](const ContactEvent& existing) {
                return (existing.body_a == sc.body_a && existing.body_b == sc.body_b) ||
                       (existing.body_a == sc.body_b && existing.body_b == sc.body_a);
            });
            if (it == tick_events.end()) {
                tick_events.push_back(sc);
            } else if (sc.impulse > it->impulse) {
                *it = sc;
            }
        }
        if (sub == substeps - 1) last_contacts = sub_contacts;
    }

    for (auto& b : bodies) {
        if (b.alive && b.trail) {
            if (b.trail_points.empty() || (b.pos - b.trail_points.back()).len_sq() > 9.0) {
                b.trail_points.push_back(b.pos);
                if (b.trail_points.size() > 90) b.trail_points.erase(b.trail_points.begin());
            }
        }
    }

    if (on_collide) {
        for (const auto& ce : tick_events) on_collide(ce);
    }

    elapsed_time += dt;
    tick_count++;
}

std::optional<RayHit> PhysicsWorld::raycast(Vec2 origin, Vec2 dir, double max_dist) const {
    Vec2 d = dir.norm();
    if (d.len_sq() < 1e-9) return std::nullopt;
    std::optional<RayHit> best;
    double best_t = max_dist;

    for (const auto& b : bodies) {
        if (!b.alive) continue;
        if (b.shape == ShapeKind::Circle) {
            Vec2 oc = origin - b.pos;
            double b_coef = oc.dot(d);
            double c_coef = oc.dot(oc) - b.radius * b.radius;
            double disc = b_coef * b_coef - c_coef;
            if (disc < 0.0) continue;
            double t = -b_coef - std::sqrt(disc);
            if (t >= 0.0 && t <= best_t) {
                best_t = t;
                Vec2 hit_pt = origin + d * t;
                best = RayHit{b.id, hit_pt, (hit_pt - b.pos).norm(), t};
            }
        } else {
            Vec2 local_o = (origin - b.pos).rot(-b.angle);
            Vec2 local_d = d.rot(-b.angle);
            double hx = b.width * 0.5;
            double hy = b.height * 0.5;
            double tmin = 0.0;
            double tmax = best_t;
            Vec2 local_n{0.0, 0.0};

            auto check_slab = [&](double o, double dir_c, double min_b, double max_b, Vec2 n_neg, Vec2 n_pos) -> bool {
                if (std::abs(dir_c) < 1e-8) return o >= min_b && o <= max_b;
                double inv = 1.0 / dir_c;
                double t1 = (min_b - o) * inv;
                double t2 = (max_b - o) * inv;
                Vec2 n1 = n_neg;
                if (t1 > t2) { std::swap(t1, t2); n1 = n_pos; }
                if (t1 > tmin) { tmin = t1; local_n = n1; }
                if (t2 < tmax) tmax = t2;
                return tmin <= tmax;
            };

            if (check_slab(local_o.x, local_d.x, -hx, hx, {-1.0, 0.0}, {1.0, 0.0}) &&
                check_slab(local_o.y, local_d.y, -hy, hy, {0.0, -1.0}, {0.0, 1.0})) {
                if (tmin >= 0.0 && tmin <= best_t) {
                    best_t = tmin;
                    best = RayHit{b.id, origin + d * tmin, local_n.rot(b.angle), tmin};
                }
            }
        }
    }
    return best;
}

} // namespace gravion
