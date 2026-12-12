#pragma once

#include <cstdint>
#include <string_view>

namespace gravion {

enum class OpCode : uint8_t {
    Constant = 0,
    Nil,
    True,
    False,

    GetGlobal,
    SetGlobal,
    DefineGlobal,
    GetLocal,
    SetLocal,

    BuildList,
    GetProp,
    SetProp,
    GetIndex,
    SetIndex,
    PatchVec,

    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Negate,
    Not,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,

    Jump,
    JumpIfFalse,
    LoopBack,
    Call,
    CallNamed,
    Return,
    Pop,
    Dup,
    Dup2,

    SetGravity,
    SetTimestep,
    SetSubsteps,
    SetIterations,
    ConfigWorld,
    RegisterHook,

    Halt
};

constexpr std::string_view opcode_name(OpCode op) noexcept {
    switch (op) {
        case OpCode::Constant: return "OP_CONSTANT";
        case OpCode::Nil: return "OP_NIL";
        case OpCode::True: return "OP_TRUE";
        case OpCode::False: return "OP_FALSE";
        case OpCode::GetGlobal: return "OP_GET_GLOBAL";
        case OpCode::SetGlobal: return "OP_SET_GLOBAL";
        case OpCode::DefineGlobal: return "OP_DEFINE_GLOBAL";
        case OpCode::GetLocal: return "OP_GET_LOCAL";
        case OpCode::SetLocal: return "OP_SET_LOCAL";
        case OpCode::BuildList: return "OP_BUILD_LIST";
        case OpCode::GetProp: return "OP_GET_PROP";
        case OpCode::SetProp: return "OP_SET_PROP";
        case OpCode::GetIndex: return "OP_GET_INDEX";
        case OpCode::SetIndex: return "OP_SET_INDEX";
        case OpCode::PatchVec: return "OP_PATCH_VEC";
        case OpCode::Add: return "OP_ADD";
        case OpCode::Sub: return "OP_SUB";
        case OpCode::Mul: return "OP_MUL";
        case OpCode::Div: return "OP_DIV";
        case OpCode::Mod: return "OP_MOD";
        case OpCode::Negate: return "OP_NEGATE";
        case OpCode::Not: return "OP_NOT";
        case OpCode::Equal: return "OP_EQUAL";
        case OpCode::NotEqual: return "OP_NOT_EQUAL";
        case OpCode::Less: return "OP_LESS";
        case OpCode::LessEqual: return "OP_LESS_EQUAL";
        case OpCode::Greater: return "OP_GREATER";
        case OpCode::GreaterEqual: return "OP_GREATER_EQUAL";
        case OpCode::Jump: return "OP_JUMP";
        case OpCode::JumpIfFalse: return "OP_JUMP_IF_FALSE";
        case OpCode::LoopBack: return "OP_LOOP";
        case OpCode::Call: return "OP_CALL";
        case OpCode::CallNamed: return "OP_CALL_NAMED";
        case OpCode::Return: return "OP_RETURN";
        case OpCode::Pop: return "OP_POP";
        case OpCode::Dup: return "OP_DUP";
        case OpCode::Dup2: return "OP_DUP2";
        case OpCode::SetGravity: return "OP_SET_GRAVITY";
        case OpCode::SetTimestep: return "OP_SET_TIMESTEP";
        case OpCode::SetSubsteps: return "OP_SET_SUBSTEPS";
        case OpCode::SetIterations: return "OP_SET_ITERATIONS";
        case OpCode::ConfigWorld: return "OP_CONFIG_WORLD";
        case OpCode::RegisterHook: return "OP_REGISTER_HOOK";
        case OpCode::Halt: return "OP_HALT";
    }
    return "OP_UNKNOWN";
}

} // namespace gravion
