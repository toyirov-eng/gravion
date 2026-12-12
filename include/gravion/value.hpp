#pragma once

#include <cmath>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

namespace gravion {

struct Vec2 {
    double x = 0.0;
    double y = 0.0;

    constexpr Vec2 operator+(Vec2 o) const noexcept { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const noexcept { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(double s) const noexcept { return {x * s, y * s}; }
    constexpr Vec2 operator/(double s) const noexcept { return {x / s, y / s}; }
    constexpr Vec2 operator-() const noexcept { return {-x, -y}; }

    [[nodiscard]] constexpr double dot(Vec2 o) const noexcept { return x * o.x + y * o.y; }
    [[nodiscard]] constexpr double cross(Vec2 o) const noexcept { return x * o.y - y * o.x; }
    [[nodiscard]] constexpr double len_sq() const noexcept { return x * x + y * y; }
    [[nodiscard]] double len() const noexcept { return std::sqrt(len_sq()); }
    [[nodiscard]] Vec2 norm() const noexcept {
        const double l = len();
        return l > 1e-9 ? Vec2{x / l, y / l} : Vec2{0.0, 0.0};
    }
    [[nodiscard]] constexpr Vec2 perp() const noexcept { return {-y, x}; }
    [[nodiscard]] Vec2 rot(double rad) const noexcept {
        const double c = std::cos(rad);
        const double s = std::sin(rad);
        return {x * c - y * s, x * s + y * c};
    }
};

struct BodyHandle {
    uint32_t id = 0;
    bool operator==(const BodyHandle& o) const noexcept { return id == o.id; }
};

struct JointHandle {
    uint32_t id = 0;
    bool operator==(const JointHandle& o) const noexcept { return id == o.id; }
};

struct FunctionObj {
    std::string name;
    uint8_t arity = 0;
    size_t chunk_index = 0;
};

struct NativeFnObj {
    std::string name;
};

struct BoundMethodObj {
    uint32_t receiver_kind = 0; // 1 = body, 2 = list, 3 = vec2
    uint32_t body_id = 0;
    Vec2 vec_val{0.0, 0.0};
    std::shared_ptr<std::vector<struct Value>> list_val;
    std::string method_name;
};

struct Value;
using ListPtr = std::shared_ptr<std::vector<Value>>;

struct Value {
    using Variant = std::variant<
        std::monostate,
        double,
        bool,
        std::string,
        Vec2,
        BodyHandle,
        JointHandle,
        ListPtr,
        std::shared_ptr<FunctionObj>,
        NativeFnObj,
        std::shared_ptr<BoundMethodObj>
    >;

    Variant data;

    Value() : data(std::monostate{}) {}
    explicit Value(double v) : data(v) {}
    explicit Value(bool v) : data(v) {}
    explicit Value(std::string v) : data(std::move(v)) {}
    explicit Value(Vec2 v) : data(v) {}
    explicit Value(BodyHandle v) : data(v) {}
    explicit Value(JointHandle v) : data(v) {}
    explicit Value(ListPtr v) : data(std::move(v)) {}
    explicit Value(std::shared_ptr<FunctionObj> v) : data(std::move(v)) {}
    explicit Value(NativeFnObj v) : data(std::move(v)) {}
    explicit Value(std::shared_ptr<BoundMethodObj> v) : data(std::move(v)) {}

    [[nodiscard]] bool is_nil() const noexcept { return std::holds_alternative<std::monostate>(data); }
    [[nodiscard]] bool is_number() const noexcept { return std::holds_alternative<double>(data); }
    [[nodiscard]] bool is_bool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool is_string() const noexcept { return std::holds_alternative<std::string>(data); }
    [[nodiscard]] bool is_vec2() const noexcept { return std::holds_alternative<Vec2>(data); }
    [[nodiscard]] bool is_body() const noexcept { return std::holds_alternative<BodyHandle>(data); }
    [[nodiscard]] bool is_joint() const noexcept { return std::holds_alternative<JointHandle>(data); }
    [[nodiscard]] bool is_list() const noexcept { return std::holds_alternative<ListPtr>(data); }

    [[nodiscard]] bool is_truthy() const noexcept {
        if (is_nil()) return false;
        if (is_bool()) return std::get<bool>(data);
        if (is_number()) return std::get<double>(data) != 0.0;
        return true;
    }

    [[nodiscard]] std::string to_string() const {
        if (is_nil()) return "nil";
        if (is_bool()) return std::get<bool>(data) ? "true" : "false";
        if (is_number()) {
            std::ostringstream oss;
            oss << std::get<double>(data);
            return oss.str();
        }
        if (is_string()) return std::get<std::string>(data);
        if (is_vec2()) {
            const auto v = std::get<Vec2>(data);
            std::ostringstream oss;
            oss << "vec2(" << v.x << ", " << v.y << ")";
            return oss.str();
        }
        if (is_body()) return "body#" + std::to_string(std::get<BodyHandle>(data).id);
        if (is_joint()) return "joint#" + std::to_string(std::get<JointHandle>(data).id);
        if (is_list()) return "[list(" + std::to_string(std::get<ListPtr>(data)->size()) + ")]";
        if (std::holds_alternative<std::shared_ptr<FunctionObj>>(data)) {
            return "<fn " + std::get<std::shared_ptr<FunctionObj>>(data)->name + ">";
        }
        if (std::holds_alternative<NativeFnObj>(data)) {
            return "<native " + std::get<NativeFnObj>(data).name + ">";
        }
        if (std::holds_alternative<std::shared_ptr<BoundMethodObj>>(data)) {
            return "<method " + std::get<std::shared_ptr<BoundMethodObj>>(data)->method_name + ">";
        }
        return "unknown";
    }
};

} // namespace gravion
