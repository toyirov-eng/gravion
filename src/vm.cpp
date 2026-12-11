#include "gravion/vm.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>

namespace gravion {

namespace {
std::mt19937_64& rng() {
    static std::mt19937_64 gen(133742);
    return gen;
}
} // namespace

VirtualMachine::VirtualMachine(PhysicsWorld& world) : world_(world) {
    register_natives();
}

void VirtualMachine::register_natives() {
    globals_.clear();
    const char* native_names[] = {
        "vec2", "spawn", "joint", "destroy", "apply_force", "apply_impulse",
        "apply_torque", "raycast", "query_bodies", "print",
        "sin", "cos", "tan", "atan2", "sqrt", "abs", "min", "max",
        "clamp", "floor", "ceil", "round", "pow", "rand", "rand_range",
        "lerp", "dist", "time", "tick", "mouse_pos", "mouse_down", "key_down",
        "collision_normal", "collision_point", "collision_impulse",
        "draw_line", "draw_circle", "draw_rect", "draw_text", "rgb", "hsl"
    };
    for (const char* name : native_names) {
        globals_[name] = Value(NativeFnObj{name});
    }
    globals_["circle"] = Value(std::string("circle"));
    globals_["box"] = Value(std::string("box"));
    globals_["distance"] = Value(std::string("distance"));
    globals_["spring"] = Value(std::string("spring"));
    globals_["pin"] = Value(std::string("pin"));
    globals_["PI"] = Value(3.14159265358979323846);
    globals_["TAU"] = Value(6.28318530717958647692);
}

void VirtualMachine::load(BytecodeModule module) {
    module_ = std::move(module);
    stack_.clear();
    frames_.clear();
    hooks_.clear();
    output_.clear();
    errors_.clear();
    world_.reset();
    register_natives();
}

void VirtualMachine::runtime_error(const std::string& msg) {
    uint32_t line = 0;
    if (!frames_.empty()) {
        const auto& frame = frames_.back();
        const auto& chunk = module_.chunks[frame.chunk_index];
        size_t idx = frame.ip > 0 ? frame.ip - 1 : 0;
        if (idx < chunk.lines.size()) line = chunk.lines[idx];
    }
    errors_.push_back({line, msg});
}

void VirtualMachine::set_input_state(Vec2 mouse_pos, bool mouse_down, std::vector<std::string> keys_down) {
    mouse_pos_ = mouse_pos;
    mouse_down_ = mouse_down;
    keys_down_ = std::move(keys_down);
}

bool VirtualMachine::is_key_down(const std::string& key) const {
    return std::find(keys_down_.begin(), keys_down_.end(), key) != keys_down_.end();
}

bool VirtualMachine::run_main() {
    if (module_.chunks.empty()) return false;
    return execute_chunk(0, {});
}

bool VirtualMachine::execute_chunk(size_t chunk_index, const std::vector<Value>& args) {
    if (chunk_index >= module_.chunks.size()) return false;
    size_t base_frames = frames_.size();
    size_t stack_base = stack_.size();
    for (const auto& a : args) stack_.push_back(a);
    frames_.push_back(CallFrame{chunk_index, 0, stack_base});
    return run_until_frame_base(base_frames);
}

bool VirtualMachine::run_until_frame_base(size_t base_frame_count) {
    auto pop = [&]() -> Value {
        if (stack_.empty()) return Value();
        Value v = std::move(stack_.back());
        stack_.pop_back();
        return v;
    };
    auto peek = [&](size_t dist = 0) -> const Value& {
        return stack_[stack_.size() - 1 - dist];
    };
    auto read_u8 = [&](CallFrame& f, const Chunk& c) -> uint8_t {
        return c.code[f.ip++];
    };
    auto read_u16 = [&](CallFrame& f, const Chunk& c) -> uint16_t {
        uint16_t hi = c.code[f.ip++];
        uint16_t lo = c.code[f.ip++];
        return static_cast<uint16_t>((hi << 8) | lo);
    };

    while (frames_.size() > base_frame_count && errors_.empty()) {
        CallFrame& frame = frames_.back();
        const Chunk& chunk = module_.chunks[frame.chunk_index];
        if (frame.ip >= chunk.code.size()) {
            frames_.pop_back();
            stack_.resize(frame.stack_base);
            continue;
        }

        OpCode op = static_cast<OpCode>(read_u8(frame, chunk));
        switch (op) {
            case OpCode::Halt:
                frames_.pop_back();
                return true;

            case OpCode::Constant: {
                uint16_t idx = read_u16(frame, chunk);
                stack_.push_back(chunk.constants[idx]);
                break;
            }
            case OpCode::Nil: stack_.push_back(Value()); break;
            case OpCode::True: stack_.push_back(Value(true)); break;
            case OpCode::False: stack_.push_back(Value(false)); break;
            case OpCode::Pop: pop(); break;
            case OpCode::Dup: stack_.push_back(peek(0)); break;
            case OpCode::Dup2: {
                Value a = peek(1);
                Value b = peek(0);
                stack_.push_back(a);
                stack_.push_back(b);
                break;
            }

            case OpCode::DefineGlobal: {
                uint16_t idx = read_u16(frame, chunk);
                const std::string& name = std::get<std::string>(chunk.constants[idx].data);
                globals_[name] = pop();
                break;
            }
            case OpCode::GetGlobal: {
                uint16_t idx = read_u16(frame, chunk);
                const std::string& name = std::get<std::string>(chunk.constants[idx].data);
                auto it = globals_.find(name);
                if (it == globals_.end()) {
                    runtime_error("Undefined variable '" + name + "'.");
                    stack_.push_back(Value());
                } else {
                    stack_.push_back(it->second);
                }
                break;
            }
            case OpCode::SetGlobal: {
                uint16_t idx = read_u16(frame, chunk);
                const std::string& name = std::get<std::string>(chunk.constants[idx].data);
                globals_[name] = peek(0);
                break;
            }
            case OpCode::GetLocal: {
                uint16_t slot = read_u16(frame, chunk);
                stack_.push_back(stack_[frame.stack_base + slot]);
                break;
            }
            case OpCode::SetLocal: {
                uint16_t slot = read_u16(frame, chunk);
                stack_[frame.stack_base + slot] = peek(0);
                break;
            }

            case OpCode::BuildList: {
                uint16_t count = read_u16(frame, chunk);
                auto list = std::make_shared<std::vector<Value>>(count);
                for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
                    (*list)[static_cast<size_t>(i)] = pop();
                }
                stack_.push_back(Value(list));
                break;
            }

            case OpCode::GetProp: {
                uint16_t idx = read_u16(frame, chunk);
                const std::string& prop = std::get<std::string>(chunk.constants[idx].data);
                Value obj = pop();
                stack_.push_back(get_property(obj, prop));
                break;
            }
            case OpCode::SetProp: {
                uint16_t idx = read_u16(frame, chunk);
                const std::string& prop = std::get<std::string>(chunk.constants[idx].data);
                Value val = pop();
                Value obj = pop();
                set_property(obj, prop, val);
                stack_.push_back(val);
                break;
            }
            case OpCode::PatchVec: {
                uint8_t axis = read_u8(frame, chunk);
                Value comp = pop();
                Value v = pop();
                if (v.is_vec2() && comp.is_number()) {
                    Vec2 vec = std::get<Vec2>(v.data);
                    double num = std::get<double>(comp.data);
                    if (axis == 0) vec.x = num;
                    else vec.y = num;
                    stack_.push_back(Value(vec));
                } else {
                    runtime_error("Cannot patch vector component on non-vec2 value.");
                    stack_.push_back(Value());
                }
                break;
            }
            case OpCode::GetIndex: {
                Value idx_val = pop();
                Value obj = pop();
                if (obj.is_list() && idx_val.is_number()) {
                    const auto& list = *std::get<ListPtr>(obj.data);
                    int idx = static_cast<int>(std::get<double>(idx_val.data));
                    if (idx >= 0 && idx < static_cast<int>(list.size())) {
                        stack_.push_back(list[static_cast<size_t>(idx)]);
                    } else {
                        stack_.push_back(Value());
                    }
                } else {
                    stack_.push_back(Value());
                }
                break;
            }
            case OpCode::SetIndex: {
                Value val = pop();
                Value idx_val = pop();
                Value obj = pop();
                if (obj.is_list() && idx_val.is_number()) {
                    auto& list = *std::get<ListPtr>(obj.data);
                    int idx = static_cast<int>(std::get<double>(idx_val.data));
                    if (idx >= 0 && idx < static_cast<int>(list.size())) {
                        list[static_cast<size_t>(idx)] = val;
                    }
                }
                stack_.push_back(val);
                break;
            }

            case OpCode::Add: {
                Value b = pop();
                Value a = pop();
                if (a.is_number() && b.is_number()) stack_.push_back(Value(std::get<double>(a.data) + std::get<double>(b.data)));
                else if (a.is_vec2() && b.is_vec2()) stack_.push_back(Value(std::get<Vec2>(a.data) + std::get<Vec2>(b.data)));
                else if (a.is_string() || b.is_string()) stack_.push_back(Value(a.to_string() + b.to_string()));
                else { runtime_error("Invalid operands for '+'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Sub: {
                Value b = pop();
                Value a = pop();
                if (a.is_number() && b.is_number()) stack_.push_back(Value(std::get<double>(a.data) - std::get<double>(b.data)));
                else if (a.is_vec2() && b.is_vec2()) stack_.push_back(Value(std::get<Vec2>(a.data) - std::get<Vec2>(b.data)));
                else { runtime_error("Invalid operands for '-'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Mul: {
                Value b = pop();
                Value a = pop();
                if (a.is_number() && b.is_number()) stack_.push_back(Value(std::get<double>(a.data) * std::get<double>(b.data)));
                else if (a.is_vec2() && b.is_number()) stack_.push_back(Value(std::get<Vec2>(a.data) * std::get<double>(b.data)));
                else if (a.is_number() && b.is_vec2()) stack_.push_back(Value(std::get<Vec2>(b.data) * std::get<double>(a.data)));
                else { runtime_error("Invalid operands for '*'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Div: {
                Value b = pop();
                Value a = pop();
                if (a.is_number() && b.is_number()) stack_.push_back(Value(std::get<double>(a.data) / std::get<double>(b.data)));
                else if (a.is_vec2() && b.is_number()) stack_.push_back(Value(std::get<Vec2>(a.data) / std::get<double>(b.data)));
                else { runtime_error("Invalid operands for '/'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Mod: {
                Value b = pop();
                Value a = pop();
                if (a.is_number() && b.is_number()) stack_.push_back(Value(std::fmod(std::get<double>(a.data), std::get<double>(b.data))));
                else { runtime_error("Invalid operands for '%'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Negate: {
                Value a = pop();
                if (a.is_number()) stack_.push_back(Value(-std::get<double>(a.data)));
                else if (a.is_vec2()) stack_.push_back(Value(-std::get<Vec2>(a.data)));
                else { runtime_error("Invalid operand for unary '-'."); stack_.push_back(Value()); }
                break;
            }
            case OpCode::Not: stack_.push_back(Value(!pop().is_truthy())); break;
            case OpCode::Equal: {
                Value b = pop(); Value a = pop();
                bool eq = false;
                if (a.is_nil() && b.is_nil()) eq = true;
                else if (a.is_number() && b.is_number()) eq = std::get<double>(a.data) == std::get<double>(b.data);
                else if (a.is_bool() && b.is_bool()) eq = std::get<bool>(a.data) == std::get<bool>(b.data);
                else if (a.is_string() && b.is_string()) eq = std::get<std::string>(a.data) == std::get<std::string>(b.data);
                else if (a.is_body() && b.is_body()) eq = std::get<BodyHandle>(a.data) == std::get<BodyHandle>(b.data);
                stack_.push_back(Value(eq));
                break;
            }
            case OpCode::NotEqual: {
                Value b = pop(); Value a = pop();
                bool eq = false;
                if (a.is_nil() && b.is_nil()) eq = true;
                else if (a.is_number() && b.is_number()) eq = std::get<double>(a.data) == std::get<double>(b.data);
                else if (a.is_bool() && b.is_bool()) eq = std::get<bool>(a.data) == std::get<bool>(b.data);
                else if (a.is_string() && b.is_string()) eq = std::get<std::string>(a.data) == std::get<std::string>(b.data);
                else if (a.is_body() && b.is_body()) eq = std::get<BodyHandle>(a.data) == std::get<BodyHandle>(b.data);
                stack_.push_back(Value(!eq));
                break;
            }
            case OpCode::Less: {
                Value b = pop(); Value a = pop();
                stack_.push_back(Value(a.is_number() && b.is_number() ? std::get<double>(a.data) < std::get<double>(b.data) : false));
                break;
            }
            case OpCode::LessEqual: {
                Value b = pop(); Value a = pop();
                stack_.push_back(Value(a.is_number() && b.is_number() ? std::get<double>(a.data) <= std::get<double>(b.data) : false));
                break;
            }
            case OpCode::Greater: {
                Value b = pop(); Value a = pop();
                stack_.push_back(Value(a.is_number() && b.is_number() ? std::get<double>(a.data) > std::get<double>(b.data) : false));
                break;
            }
            case OpCode::GreaterEqual: {
                Value b = pop(); Value a = pop();
                stack_.push_back(Value(a.is_number() && b.is_number() ? std::get<double>(a.data) >= std::get<double>(b.data) : false));
                break;
            }

            case OpCode::Jump: {
                frame.ip = read_u16(frame, chunk);
                break;
            }
            case OpCode::JumpIfFalse: {
                uint16_t target = read_u16(frame, chunk);
                if (!pop().is_truthy()) frame.ip = target;
                break;
            }
            case OpCode::LoopBack: {
                frame.ip = read_u16(frame, chunk);
                break;
            }
            case OpCode::Call: {
                uint8_t argc = read_u8(frame, chunk);
                std::vector<Value> pos_args(argc);
                for (int i = argc - 1; i >= 0; --i) pos_args[static_cast<size_t>(i)] = pop();
                Value callee = pop();
                if (std::holds_alternative<NativeFnObj>(callee.data)) {
                    stack_.push_back(call_native(std::get<NativeFnObj>(callee.data).name, pos_args, {}));
                } else if (std::holds_alternative<std::shared_ptr<BoundMethodObj>>(callee.data)) {
                    stack_.push_back(call_bound_method(std::get<std::shared_ptr<BoundMethodObj>>(callee.data), pos_args));
                } else if (std::holds_alternative<std::shared_ptr<FunctionObj>>(callee.data)) {
                    auto fn = std::get<std::shared_ptr<FunctionObj>>(callee.data);
                    size_t base = stack_.size();
                    for (uint8_t i = 0; i < fn->arity; ++i) {
                        stack_.push_back(i < pos_args.size() ? pos_args[i] : Value());
                    }
                    frames_.push_back(CallFrame{fn->chunk_index, 0, base});
                } else {
                    runtime_error("Attempted to call non-callable value.");
                    stack_.push_back(Value());
                }
                break;
            }
            case OpCode::CallNamed: {
                uint8_t pos_c = read_u8(frame, chunk);
                uint8_t named_c = read_u8(frame, chunk);
                std::vector<std::pair<std::string, Value>> named_args(named_c);
                for (int i = named_c - 1; i >= 0; --i) {
                    Value val = pop();
                    Value key = pop();
                    named_args[static_cast<size_t>(i)] = {key.to_string(), std::move(val)};
                }
                std::vector<Value> pos_args(pos_c);
                for (int i = pos_c - 1; i >= 0; --i) pos_args[static_cast<size_t>(i)] = pop();
                Value callee = pop();
                if (std::holds_alternative<NativeFnObj>(callee.data)) {
                    stack_.push_back(call_native(std::get<NativeFnObj>(callee.data).name, pos_args, named_args));
                } else {
                    runtime_error("Named arguments are only supported on built-in constructors.");
                    stack_.push_back(Value());
                }
                break;
            }
            case OpCode::Return: {
                Value ret = pop();
                size_t base = frame.stack_base;
                frames_.pop_back();
                stack_.resize(base);
                if (frames_.size() >= base_frame_count && frames_.size() > 0) {
                    stack_.push_back(ret);
                }
                break;
            }
            case OpCode::SetGravity: {
                Value v = pop();
                if (v.is_vec2()) world_.config.gravity = std::get<Vec2>(v.data);
                break;
            }
            case OpCode::SetTimestep: {
                Value v = pop();
                if (v.is_number()) world_.config.timestep = std::clamp(std::get<double>(v.data), 1e-4, 0.1);
                break;
            }
            case OpCode::SetSubsteps: {
                Value v = pop();
                if (v.is_number()) world_.config.substeps = std::clamp(static_cast<int>(std::get<double>(v.data)), 1, 16);
                break;
            }
            case OpCode::SetIterations: {
                Value v = pop();
                if (v.is_number()) world_.config.solver_iterations = std::clamp(static_cast<int>(std::get<double>(v.data)), 1, 32);
                break;
            }
            case OpCode::ConfigWorld: {
                uint16_t count = read_u16(frame, chunk);
                for (uint16_t i = 0; i < count; ++i) {
                    Value val = pop();
                    std::string key = pop().to_string();
                    if (key == "width" && val.is_number()) world_.config.width = std::get<double>(val.data);
                    else if (key == "height" && val.is_number()) world_.config.height = std::get<double>(val.data);
                    else if (key == "bg" && val.is_string()) world_.config.bg_color = std::get<std::string>(val.data);
                    else if (key == "grid" && val.is_bool()) world_.config.show_grid = std::get<bool>(val.data);
                    else if (key == "bounds" && val.is_string()) {
                        const auto& s = std::get<std::string>(val.data);
                        if (s == "walls") world_.config.bounds_mode = WorldBoundsMode::Walls;
                        else if (s == "wrap") world_.config.bounds_mode = WorldBoundsMode::Wrap;
                        else world_.config.bounds_mode = WorldBoundsMode::None;
                    }
                }
                break;
            }
            case OpCode::RegisterHook: {
                uint16_t hook_id = read_u16(frame, chunk);
                if (hook_id < module_.hooks.size()) {
                    const auto& h = module_.hooks[hook_id];
                    hooks_.push_back(RegisteredHook{h.kind, h.chunk_index, h.params});
                }
                break;
            }
        }
    }
    return errors_.empty();
}

Value VirtualMachine::get_property(const Value& obj, const std::string& prop) {
    if (obj.is_vec2()) {
        Vec2 v = std::get<Vec2>(obj.data);
        if (prop == "x") return Value(v.x);
        if (prop == "y") return Value(v.y);
        if (prop == "len" || prop == "len_sq" || prop == "norm" || prop == "dot" ||
            prop == "cross" || prop == "perp" || prop == "angle" || prop == "rot") {
            auto bm = std::make_shared<BoundMethodObj>();
            bm->receiver_kind = 3;
            bm->vec_val = v;
            bm->method_name = prop;
            return Value(bm);
        }
        return Value();
    }
    if (obj.is_list()) {
        auto list = std::get<ListPtr>(obj.data);
        if (prop == "len") return Value(static_cast<double>(list->size()));
        if (prop == "push" || prop == "pop") {
            auto bm = std::make_shared<BoundMethodObj>();
            bm->receiver_kind = 2;
            bm->list_val = list;
            bm->method_name = prop;
            return Value(bm);
        }
        return Value();
    }
    if (obj.is_body()) {
        const auto* b = world_.find_body(std::get<BodyHandle>(obj.data).id);
        if (!b) {
            if (prop == "alive") return Value(false);
            return Value();
        }
        if (prop == "pos") return Value(b->pos);
        if (prop == "vel") return Value(b->vel);
        if (prop == "force") return Value(b->force);
        if (prop == "angle") return Value(b->angle);
        if (prop == "ang_vel") return Value(b->ang_vel);
        if (prop == "mass") return Value(b->mass);
        if (prop == "restitution") return Value(b->restitution);
        if (prop == "friction") return Value(b->friction);
        if (prop == "radius") return Value(b->radius);
        if (prop == "width") return Value(b->width);
        if (prop == "height") return Value(b->height);
        if (prop == "static") return Value(b->is_static);
        if (prop == "sensor") return Value(b->is_sensor);
        if (prop == "alive") return Value(b->alive);
        if (prop == "age") return Value(b->age);
        if (prop == "color") return Value(b->color);
        if (prop == "tag") return Value(b->tag);
        if (prop == "id") return Value(static_cast<double>(b->id));
    }
    if (obj.is_joint()) {
        const auto* j = world_.find_joint(std::get<JointHandle>(obj.data).id);
        if (!j) {
            if (prop == "broken") return Value(true);
            return Value();
        }
        if (prop == "length") return Value(j->length);
        if (prop == "stiffness") return Value(j->stiffness);
        if (prop == "damping") return Value(j->damping);
        if (prop == "broken") return Value(j->broken);
        if (prop == "color") return Value(j->color);
    }
    return Value();
}

void VirtualMachine::set_property(const Value& obj, const std::string& prop, const Value& val) {
    if (obj.is_body()) {
        auto* b = world_.find_body(std::get<BodyHandle>(obj.data).id);
        if (!b) return;
        if (prop == "pos" && val.is_vec2()) b->pos = std::get<Vec2>(val.data);
        else if (prop == "vel" && val.is_vec2()) b->vel = std::get<Vec2>(val.data);
        else if (prop == "force" && val.is_vec2()) b->force = std::get<Vec2>(val.data);
        else if (prop == "angle" && val.is_number()) b->angle = std::get<double>(val.data);
        else if (prop == "ang_vel" && val.is_number()) b->ang_vel = std::get<double>(val.data);
        else if (prop == "mass" && val.is_number()) b->mass = std::get<double>(val.data);
        else if (prop == "restitution" && val.is_number()) b->restitution = std::get<double>(val.data);
        else if (prop == "friction" && val.is_number()) b->friction = std::get<double>(val.data);
        else if (prop == "static" && val.is_bool()) b->is_static = std::get<bool>(val.data);
        else if (prop == "sensor" && val.is_bool()) b->is_sensor = std::get<bool>(val.data);
        else if (prop == "color" && val.is_string()) b->color = std::get<std::string>(val.data);
        else if (prop == "tag" && val.is_string()) b->tag = std::get<std::string>(val.data);
    } else if (obj.is_joint()) {
        auto* j = world_.find_joint(std::get<JointHandle>(obj.data).id);
        if (!j) return;
        if (prop == "length" && val.is_number()) j->length = std::get<double>(val.data);
        else if (prop == "stiffness" && val.is_number()) j->stiffness = std::get<double>(val.data);
        else if (prop == "damping" && val.is_number()) j->damping = std::get<double>(val.data);
        else if (prop == "broken" && val.is_bool()) j->broken = std::get<bool>(val.data);
        else if (prop == "color" && val.is_string()) j->color = std::get<std::string>(val.data);
    }
}

Value VirtualMachine::call_bound_method(const std::shared_ptr<BoundMethodObj>& bm, const std::vector<Value>& args) {
    if (bm->receiver_kind == 3) {
        Vec2 v = bm->vec_val;
        if (bm->method_name == "len") return Value(v.len());
        if (bm->method_name == "len_sq") return Value(v.len_sq());
        if (bm->method_name == "norm") return Value(v.norm());
        if (bm->method_name == "perp") return Value(v.perp());
        if (bm->method_name == "angle") return Value(std::atan2(v.y, v.x));
        if (bm->method_name == "dot" && !args.empty() && args[0].is_vec2()) return Value(v.dot(std::get<Vec2>(args[0].data)));
        if (bm->method_name == "cross" && !args.empty() && args[0].is_vec2()) return Value(v.cross(std::get<Vec2>(args[0].data)));
        if (bm->method_name == "rot" && !args.empty() && args[0].is_number()) return Value(v.rot(std::get<double>(args[0].data)));
    } else if (bm->receiver_kind == 2 && bm->list_val) {
        if (bm->method_name == "push" && !args.empty()) {
            bm->list_val->push_back(args[0]);
            return Value(static_cast<double>(bm->list_val->size()));
        }
        if (bm->method_name == "pop" && !bm->list_val->empty()) {
            Value v = bm->list_val->back();
            bm->list_val->pop_back();
            return v;
        }
    }
    return Value();
}

Value VirtualMachine::call_native(const std::string& name, const std::vector<Value>& pos_args,
                                  const std::vector<std::pair<std::string, Value>>& named_args) {
    auto num = [&](size_t idx, double def = 0.0) -> double {
        return idx < pos_args.size() && pos_args[idx].is_number() ? std::get<double>(pos_args[idx].data) : def;
    };

    if (name == "vec2") return Value(Vec2{num(0, 0.0), num(1, 0.0)});
    if (name == "sin") return Value(std::sin(num(0)));
    if (name == "cos") return Value(std::cos(num(0)));
    if (name == "tan") return Value(std::tan(num(0)));
    if (name == "atan2") return Value(std::atan2(num(0), num(1)));
    if (name == "sqrt") return Value(std::sqrt(std::max(0.0, num(0))));
    if (name == "abs") return Value(std::abs(num(0)));
    if (name == "min") return Value(std::min(num(0), num(1)));
    if (name == "max") return Value(std::max(num(0), num(1)));
    if (name == "clamp") return Value(std::clamp(num(0), num(1), num(2)));
    if (name == "floor") return Value(std::floor(num(0)));
    if (name == "ceil") return Value(std::ceil(num(0)));
    if (name == "round") return Value(std::round(num(0)));
    if (name == "pow") return Value(std::pow(num(0), num(1)));
    if (name == "lerp") {
        if (pos_args.size() >= 3 && pos_args[0].is_vec2() && pos_args[1].is_vec2()) {
            Vec2 a = std::get<Vec2>(pos_args[0].data);
            Vec2 b = std::get<Vec2>(pos_args[1].data);
            double t = num(2);
            return Value(a + (b - a) * t);
        }
        return Value(num(0) + (num(1) - num(0)) * num(2));
    }
    if (name == "dist") {
        if (pos_args.size() >= 2 && pos_args[0].is_vec2() && pos_args[1].is_vec2()) {
            return Value((std::get<Vec2>(pos_args[0].data) - std::get<Vec2>(pos_args[1].data)).len());
        }
        return Value(0.0);
    }
    if (name == "rand") {
        std::uniform_real_distribution<double> d(0.0, 1.0);
        return Value(d(rng()));
    }
    if (name == "rand_range") {
        double lo = num(0, 0.0), hi = num(1, 1.0);
        if (lo > hi) std::swap(lo, hi);
        std::uniform_real_distribution<double> d(lo, hi);
        return Value(d(rng()));
    }
    if (name == "time") return Value(world_.elapsed_time);
    if (name == "tick") return Value(static_cast<double>(world_.tick_count));
    if (name == "mouse_pos") return Value(mouse_pos_);
    if (name == "mouse_down") return Value(mouse_down_);
    if (name == "key_down" && !pos_args.empty()) return Value(is_key_down(pos_args[0].to_string()));
    if (name == "collision_normal") return Value(has_active_contact_ ? active_contact_.normal : Vec2{0.0, 0.0});
    if (name == "collision_point") return Value(has_active_contact_ ? active_contact_.point : Vec2{0.0, 0.0});
    if (name == "collision_impulse") return Value(has_active_contact_ ? active_contact_.impulse : 0.0);

    if (name == "print") {
        std::string line;
        for (size_t i = 0; i < pos_args.size(); ++i) {
            if (i > 0) line += " ";
            line += pos_args[i].to_string();
        }
        output_.push_back(line);
        std::cout << "[gravion] " << line << "\n";
        return Value();
    }

    if (name == "spawn") {
        RigidBody spec;
        if (!pos_args.empty() && pos_args[0].to_string() == "box") spec.shape = ShapeKind::Box;
        else spec.shape = ShapeKind::Circle;
        for (const auto& [k, v] : named_args) {
            if (k == "pos" && v.is_vec2()) spec.pos = std::get<Vec2>(v.data);
            else if (k == "vel" && v.is_vec2()) spec.vel = std::get<Vec2>(v.data);
            else if (k == "radius" && v.is_number()) spec.radius = std::get<double>(v.data);
            else if (k == "width" && v.is_number()) spec.width = std::get<double>(v.data);
            else if (k == "height" && v.is_number()) spec.height = std::get<double>(v.data);
            else if (k == "mass" && v.is_number()) spec.mass = std::get<double>(v.data);
            else if (k == "restitution" && v.is_number()) spec.restitution = std::get<double>(v.data);
            else if (k == "friction" && v.is_number()) spec.friction = std::get<double>(v.data);
            else if (k == "angle" && v.is_number()) spec.angle = std::get<double>(v.data);
            else if (k == "ang_vel" && v.is_number()) spec.ang_vel = std::get<double>(v.data);
            else if (k == "linear_damping" && v.is_number()) spec.linear_damping = std::get<double>(v.data);
            else if (k == "angular_damping" && v.is_number()) spec.angular_damping = std::get<double>(v.data);
            else if (k == "static" && v.is_bool()) spec.is_static = std::get<bool>(v.data);
            else if (k == "sensor" && v.is_bool()) spec.is_sensor = std::get<bool>(v.data);
            else if (k == "trail" && v.is_bool()) spec.trail = std::get<bool>(v.data);
            else if (k == "color" && v.is_string()) spec.color = std::get<std::string>(v.data);
            else if (k == "tag" && v.is_string()) spec.tag = std::get<std::string>(v.data);
            else if (k == "layer" && v.is_number()) spec.layer = static_cast<uint32_t>(std::get<double>(v.data));
            else if (k == "mask" && v.is_number()) spec.mask = static_cast<uint32_t>(std::get<double>(v.data));
        }
        const auto& created = world_.spawn_body(std::move(spec));
        return Value(BodyHandle{created.id});
    }

    if (name == "joint") {
        Joint spec;
        std::string kind = !pos_args.empty() ? pos_args[0].to_string() : "distance";
        if (kind == "spring") { spec.kind = JointKind::Spring; spec.stiffness = 120.0; spec.damping = 4.0; }
        else if (kind == "pin") { spec.kind = JointKind::Pin; spec.stiffness = 0.85; }
        else { spec.kind = JointKind::Distance; spec.stiffness = 1.0; }

        if (pos_args.size() >= 2 && pos_args[1].is_body()) spec.body_a = std::get<BodyHandle>(pos_args[1].data).id;
        if (pos_args.size() >= 3 && pos_args[2].is_body()) spec.body_b = std::get<BodyHandle>(pos_args[2].data).id;

        bool has_length = false;
        for (const auto& [k, v] : named_args) {
            if (k == "length" && v.is_number()) { spec.length = std::get<double>(v.data); has_length = true; }
            else if (k == "stiffness" && v.is_number()) spec.stiffness = std::get<double>(v.data);
            else if (k == "damping" && v.is_number()) spec.damping = std::get<double>(v.data);
            else if (k == "break_force" && v.is_number()) spec.break_force = std::get<double>(v.data);
            else if (k == "anchor" && v.is_vec2()) spec.anchor_b = std::get<Vec2>(v.data);
            else if (k == "color" && v.is_string()) spec.color = std::get<std::string>(v.data);
        }
        if (!has_length && spec.kind != JointKind::Pin) {
            const auto* a = world_.find_body(spec.body_a);
            const auto* b = world_.find_body(spec.body_b);
            if (a && b) spec.length = (b->pos - a->pos).len();
        }
        const auto& created = world_.add_joint(std::move(spec));
        return Value(JointHandle{created.id});
    }

    if (name == "destroy" && !pos_args.empty()) {
        if (pos_args[0].is_body()) world_.destroy_body(std::get<BodyHandle>(pos_args[0].data).id);
        return Value();
    }
    if (name == "apply_force" && pos_args.size() >= 2 && pos_args[0].is_body() && pos_args[1].is_vec2()) {
        world_.apply_force(std::get<BodyHandle>(pos_args[0].data).id, std::get<Vec2>(pos_args[1].data));
        return Value();
    }
    if (name == "apply_impulse" && pos_args.size() >= 2 && pos_args[0].is_body() && pos_args[1].is_vec2()) {
        std::optional<Vec2> pt;
        if (pos_args.size() >= 3 && pos_args[2].is_vec2()) pt = std::get<Vec2>(pos_args[2].data);
        world_.apply_impulse(std::get<BodyHandle>(pos_args[0].data).id, std::get<Vec2>(pos_args[1].data), pt);
        return Value();
    }
    if (name == "apply_torque" && pos_args.size() >= 2 && pos_args[0].is_body() && pos_args[1].is_number()) {
        world_.apply_torque(std::get<BodyHandle>(pos_args[0].data).id, std::get<double>(pos_args[1].data));
        return Value();
    }
    if (name == "query_bodies") {
        auto list = std::make_shared<std::vector<Value>>();
        std::string filter = !pos_args.empty() ? pos_args[0].to_string() : "";
        for (const auto& b : world_.bodies) {
            if (!b.alive) continue;
            if (filter.empty() || b.tag == filter) list->push_back(Value(BodyHandle{b.id}));
        }
        return Value(list);
    }
    if (name == "draw_line" && pos_args.size() >= 2 && pos_args[0].is_vec2() && pos_args[1].is_vec2()) {
        DrawCommand cmd;
        cmd.kind = DrawCommand::Kind::Line;
        cmd.a = std::get<Vec2>(pos_args[0].data);
        cmd.b = std::get<Vec2>(pos_args[1].data);
        cmd.color = pos_args.size() >= 3 ? pos_args[2].to_string() : "#F8FAFC";
        cmd.width = pos_args.size() >= 4 && pos_args[3].is_number() ? std::get<double>(pos_args[3].data) : 1.5;
        world_.draw_commands.push_back(std::move(cmd));
        return Value();
    }
    if (name == "draw_circle" && pos_args.size() >= 2 && pos_args[0].is_vec2() && pos_args[1].is_number()) {
        DrawCommand cmd;
        cmd.kind = DrawCommand::Kind::Circle;
        cmd.a = std::get<Vec2>(pos_args[0].data);
        cmd.radius = std::get<double>(pos_args[1].data);
        cmd.color = pos_args.size() >= 3 ? pos_args[2].to_string() : "#38BDF8";
        world_.draw_commands.push_back(std::move(cmd));
        return Value();
    }
    if (name == "draw_text" && pos_args.size() >= 2 && pos_args[0].is_vec2()) {
        DrawCommand cmd;
        cmd.kind = DrawCommand::Kind::Text;
        cmd.a = std::get<Vec2>(pos_args[0].data);
        cmd.text = pos_args[1].to_string();
        cmd.color = pos_args.size() >= 3 ? pos_args[2].to_string() : "#E2E8F0";
        world_.draw_commands.push_back(std::move(cmd));
        return Value();
    }

    return Value();
}

void VirtualMachine::step_simulation() {
    world_.draw_commands.clear();
    world_.step(
        [&](double dt) {
            for (const auto& h : hooks_) {
                if (h.kind == HookStmt::Kind::OnStep) {
                    execute_chunk(h.chunk_index, {Value(dt)});
                }
            }
        },
        [&](const ContactEvent& ce) {
            const RigidBody* a = world_.find_body(ce.body_a);
            const RigidBody* b = world_.find_body(ce.body_b);
            if (!a || !b) return;

            for (const auto& h : hooks_) {
                if (h.kind != HookStmt::Kind::OnCollide) continue;
                auto match_param = [&](const HookParam& p, const RigidBody* body, uint32_t& out_id) -> bool {
                    if (p.tag_filter.has_value()) {
                        if (body->tag == *p.tag_filter) { out_id = body->id; return true; }
                        return false;
                    }
                    auto it = globals_.find(p.name);
                    if (it != globals_.end() && it->second.is_body()) {
                        if (std::get<BodyHandle>(it->second.data).id == body->id) {
                            out_id = body->id;
                            return true;
                        }
                        return false;
                    }
                    out_id = body->id;
                    return true;
                };

                if (h.params.size() == 2) {
                    uint32_t id_a = 0, id_b = 0;
                    if (match_param(h.params[0], a, id_a) && match_param(h.params[1], b, id_b)) {
                        active_contact_ = ce;
                        has_active_contact_ = true;
                        execute_chunk(h.chunk_index, {Value(BodyHandle{id_a}), Value(BodyHandle{id_b})});
                        has_active_contact_ = false;
                    } else if (match_param(h.params[0], b, id_a) && match_param(h.params[1], a, id_b)) {
                        active_contact_ = ce;
                        active_contact_.normal = -ce.normal;
                        has_active_contact_ = true;
                        execute_chunk(h.chunk_index, {Value(BodyHandle{id_a}), Value(BodyHandle{id_b})});
                        has_active_contact_ = false;
                    }
                } else {
                    active_contact_ = ce;
                    has_active_contact_ = true;
                    execute_chunk(h.chunk_index, {});
                    has_active_contact_ = false;
                }
            }
        }
    );
}

void VirtualMachine::trigger_draw_hooks() {
    for (const auto& h : hooks_) {
        if (h.kind == HookStmt::Kind::OnDraw) execute_chunk(h.chunk_index, {});
    }
}

void VirtualMachine::trigger_key_hooks(const std::string& key) {
    for (const auto& h : hooks_) {
        if (h.kind == HookStmt::Kind::OnKey) execute_chunk(h.chunk_index, {Value(key)});
    }
}

void VirtualMachine::trigger_click_hooks(Vec2 pos) {
    for (const auto& h : hooks_) {
        if (h.kind == HookStmt::Kind::OnClick) execute_chunk(h.chunk_index, {Value(pos)});
    }
}

} // namespace gravion
