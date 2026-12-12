#pragma once

#include "gravion/ast.hpp"
#include "gravion/opcode.hpp"
#include "gravion/value.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace gravion {

struct Chunk {
    std::string name;
    std::vector<uint8_t> code;
    std::vector<uint32_t> lines;
    std::vector<Value> constants;

    size_t emit_byte(uint8_t byte, uint32_t line);
    size_t emit_op(OpCode op, uint32_t line);
    uint16_t add_constant(Value value);
    void patch_u16(size_t offset, uint16_t val);
    [[nodiscard]] std::string disassemble() const;
};

struct HookDescriptor {
    HookStmt::Kind kind;
    size_t chunk_index = 0;
    std::vector<HookParam> params;
};

struct BytecodeModule {
    std::vector<Chunk> chunks; // chunk 0 is top-level script
    std::vector<HookDescriptor> hooks;
};

struct CompileError {
    SourceLocation loc;
    std::string message;
};

struct CompileResult {
    BytecodeModule module;
    std::vector<CompileError> errors;
    [[nodiscard]] bool ok() const noexcept { return errors.empty(); }
};

class Compiler {
public:
    [[nodiscard]] CompileResult compile(const Program& program);

private:
    struct LocalVar {
        std::string name;
        int depth = 0;
    };

    struct LoopContext {
        size_t start_offset = 0;
        int scope_depth = 0;
        std::vector<size_t> break_jumps;
        std::vector<size_t> continue_jumps;
    };

    struct FnContext {
        size_t chunk_index = 0;
        std::vector<LocalVar> locals;
        int scope_depth = 0;
        std::vector<LoopContext> loops;
    };

    BytecodeModule module_;
    std::vector<CompileError> errors_;
    std::vector<FnContext> stack_;

    Chunk& current_chunk();
    FnContext& current_fn();

    void begin_scope();
    void end_scope(uint32_t line);
    int resolve_local(const std::string& name) const;
    void declare_local(const std::string& name, SourceLocation loc);

    void emit_u16(uint16_t val, uint32_t line);
    void emit_op_u16(OpCode op, uint16_t val, uint32_t line);
    size_t emit_jump(OpCode op, uint32_t line);
    void patch_jump(size_t jump_operand_offset);
    void emit_loop(size_t loop_start, uint32_t line);

    void compile_stmt(const Stmt& stmt);
    void compile_expr(const Expr& expr);
    void compile_assign(const AssignExpr& node, SourceLocation loc);
    void error(SourceLocation loc, const std::string& message);
};

} // namespace gravion
