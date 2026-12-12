#pragma once

#include "gravion/compiler.hpp"
#include "gravion/physics.hpp"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gravion {

struct CallFrame {
    size_t chunk_index = 0;
    size_t ip = 0;
    size_t stack_base = 0;
};

struct RegisteredHook {
    HookStmt::Kind kind;
    size_t chunk_index = 0;
    std::vector<HookParam> params;
};

struct VMError {
    uint32_t line = 0;
    std::string message;
};

class VirtualMachine {
public:
    explicit VirtualMachine(PhysicsWorld& world);

    void load(BytecodeModule module);
    bool run_main();
    void step_simulation();
    void trigger_draw_hooks();
    void trigger_key_hooks(const std::string& key);
    void trigger_click_hooks(Vec2 pos);

    [[nodiscard]] const std::vector<std::string>& console_output() const noexcept { return output_; }
    [[nodiscard]] const std::vector<VMError>& errors() const noexcept { return errors_; }
    [[nodiscard]] const std::unordered_map<std::string, Value>& globals() const noexcept { return globals_; }
    [[nodiscard]] bool is_key_down(const std::string& key) const;

    void set_input_state(Vec2 mouse_pos, bool mouse_down, std::vector<std::string> keys_down);

private:
    PhysicsWorld& world_;
    BytecodeModule module_;
    std::vector<Value> stack_;
    std::vector<CallFrame> frames_;
    std::unordered_map<std::string, Value> globals_;
    std::vector<RegisteredHook> hooks_;
    std::vector<std::string> output_;
    std::vector<VMError> errors_;

    ContactEvent active_contact_;
    bool has_active_contact_ = false;
    Vec2 mouse_pos_{0.0, 0.0};
    bool mouse_down_ = false;
    std::vector<std::string> keys_down_;

    void register_natives();
    bool execute_chunk(size_t chunk_index, const std::vector<Value>& args);
    bool run_until_frame_base(size_t base_frame_count);
    void runtime_error(const std::string& msg);

    Value get_property(const Value& obj, const std::string& prop);
    void set_property(const Value& obj, const std::string& prop, const Value& val);
    Value call_native(const std::string& name, const std::vector<Value>& pos_args,
                      const std::vector<std::pair<std::string, Value>>& named_args);
    Value call_bound_method(const std::shared_ptr<BoundMethodObj>& bm, const std::vector<Value>& pos_args);
};

} // namespace gravion
