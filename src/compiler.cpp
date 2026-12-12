#include "gravion/compiler.hpp"
#include <iomanip>
#include <sstream>

namespace gravion {

size_t Chunk::emit_byte(uint8_t byte, uint32_t line) {
    code.push_back(byte);
    lines.push_back(line);
    return code.size() - 1;
}

size_t Chunk::emit_op(OpCode op, uint32_t line) {
    return emit_byte(static_cast<uint8_t>(op), line);
}

uint16_t Chunk::add_constant(Value value) {
    constants.push_back(std::move(value));
    return static_cast<uint16_t>(constants.size() - 1);
}

void Chunk::patch_u16(size_t offset, uint16_t val) {
    code[offset] = static_cast<uint8_t>((val >> 8) & 0xFF);
    code[offset + 1] = static_cast<uint8_t>(val & 0xFF);
}

std::string Chunk::disassemble() const {
    std::ostringstream oss;
    oss << "== Chunk: " << name << " ==\n";
    size_t i = 0;
    while (i < code.size()) {
        auto op = static_cast<OpCode>(code[i]);
        oss << std::setw(4) << std::setfill('0') << i << "  "
            << std::left << std::setw(18) << std::setfill(' ') << opcode_name(op);
        auto read_u16 = [&](size_t off) -> uint16_t {
            return static_cast<uint16_t>((code[off] << 8) | code[off + 1]);
        };
        switch (op) {
            case OpCode::Constant:
            case OpCode::GetGlobal:
            case OpCode::SetGlobal:
            case OpCode::DefineGlobal:
            case OpCode::GetProp:
            case OpCode::SetProp: {
                uint16_t idx = read_u16(i + 1);
                oss << " #" << idx << " (" << constants[idx].to_string() << ")";
                i += 3;
                break;
            }
            case OpCode::GetLocal:
            case OpCode::SetLocal:
            case OpCode::BuildList:
            case OpCode::ConfigWorld:
            case OpCode::RegisterHook: {
                uint16_t idx = read_u16(i + 1);
                oss << " " << idx;
                i += 3;
                break;
            }
            case OpCode::PatchVec: {
                oss << " axis=" << (code[i + 1] == 0 ? "x" : "y");
                i += 2;
                break;
            }
            case OpCode::Jump:
            case OpCode::JumpIfFalse:
            case OpCode::LoopBack: {
                uint16_t jump = read_u16(i + 1);
                oss << " -> " << jump;
                i += 3;
                break;
            }
            case OpCode::Call: {
                uint8_t argc = code[i + 1];
                oss << " argc=" << static_cast<int>(argc);
                i += 2;
                break;
            }
            case OpCode::CallNamed: {
                uint8_t pos_c = code[i + 1];
                uint8_t named_c = code[i + 2];
                oss << " pos=" << static_cast<int>(pos_c) << " named=" << static_cast<int>(named_c);
                i += 3;
                break;
            }
            default:
                i += 1;
                break;
        }
        oss << "\n";
    }
    return oss.str();
}

Chunk& Compiler::current_chunk() { return module_.chunks[stack_.back().chunk_index]; }
Compiler::FnContext& Compiler::current_fn() { return stack_.back(); }

void Compiler::error(SourceLocation loc, const std::string& message) {
    errors_.push_back({loc, message});
}

void Compiler::begin_scope() { current_fn().scope_depth++; }

void Compiler::end_scope(uint32_t line) {
    auto& fn = current_fn();
    fn.scope_depth--;
    while (!fn.locals.empty() && fn.locals.back().depth > fn.scope_depth) {
        current_chunk().emit_op(OpCode::Pop, line);
        fn.locals.pop_back();
    }
}

int Compiler::resolve_local(const std::string& name) const {
    const auto& locals = stack_.back().locals;
    for (int i = static_cast<int>(locals.size()) - 1; i >= 0; --i) {
        if (locals[static_cast<size_t>(i)].name == name) return i;
    }
    return -1;
}

void Compiler::declare_local(const std::string& name, SourceLocation loc) {
    auto& fn = current_fn();
    for (int i = static_cast<int>(fn.locals.size()) - 1; i >= 0; --i) {
        const auto& local = fn.locals[static_cast<size_t>(i)];
        if (local.depth < fn.scope_depth) break;
        if (local.name == name) {
            error(loc, "Variable '" + name + "' already declared in this scope.");
        }
    }
    fn.locals.push_back({name, fn.scope_depth});
}

void Compiler::emit_u16(uint16_t val, uint32_t line) {
    current_chunk().emit_byte(static_cast<uint8_t>((val >> 8) & 0xFF), line);
    current_chunk().emit_byte(static_cast<uint8_t>(val & 0xFF), line);
}

void Compiler::emit_op_u16(OpCode op, uint16_t val, uint32_t line) {
    current_chunk().emit_op(op, line);
    emit_u16(val, line);
}

size_t Compiler::emit_jump(OpCode op, uint32_t line) {
    current_chunk().emit_op(op, line);
    size_t offset = current_chunk().code.size();
    emit_u16(0xFFFF, line);
    return offset;
}

void Compiler::patch_jump(size_t jump_operand_offset) {
    size_t target = current_chunk().code.size();
    current_chunk().patch_u16(jump_operand_offset, static_cast<uint16_t>(target));
}

void Compiler::emit_loop(size_t loop_start, uint32_t line) {
    emit_op_u16(OpCode::LoopBack, static_cast<uint16_t>(loop_start), line);
}

CompileResult Compiler::compile(const Program& program) {
    module_ = BytecodeModule{};
    errors_.clear();
    stack_.clear();

    module_.chunks.push_back(Chunk{"<script>", {}, {}, {}});
    stack_.push_back(FnContext{0, {}, 0, {}});

    for (const auto& stmt : program.statements) compile_stmt(*stmt);
    current_chunk().emit_op(OpCode::Halt, 0);

    CompileResult res;
    res.module = std::move(module_);
    res.errors = std::move(errors_);
    return res;
}

void Compiler::compile_stmt(const Stmt& stmt) {
    const uint32_t line = stmt.loc.line;
    std::visit([&](const auto& node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, BlockStmt>) {
            begin_scope();
            for (const auto& s : node.statements) compile_stmt(*s);
            end_scope(line);
        } else if constexpr (std::is_same_v<T, ExprStmt>) {
            compile_expr(*node.expr);
            current_chunk().emit_op(OpCode::Pop, line);
        } else if constexpr (std::is_same_v<T, LetStmt>) {
            compile_expr(*node.initializer);
            if (current_fn().scope_depth > 0) {
                declare_local(node.name, stmt.loc);
            } else {
                uint16_t name_idx = current_chunk().add_constant(Value(node.name));
                emit_op_u16(OpCode::DefineGlobal, name_idx, line);
            }
        } else if constexpr (std::is_same_v<T, IfStmt>) {
            compile_expr(*node.condition);
            size_t else_jump = emit_jump(OpCode::JumpIfFalse, line);
            compile_stmt(*node.then_branch);
            if (node.else_branch) {
                size_t end_jump = emit_jump(OpCode::Jump, line);
                patch_jump(else_jump);
                compile_stmt(*node.else_branch);
                patch_jump(end_jump);
            } else {
                patch_jump(else_jump);
            }
        } else if constexpr (std::is_same_v<T, WhileStmt>) {
            size_t loop_start = current_chunk().code.size();
            current_fn().loops.push_back({loop_start, current_fn().scope_depth, {}, {}});
            compile_expr(*node.condition);
            size_t exit_jump = emit_jump(OpCode::JumpIfFalse, line);
            compile_stmt(*node.body);
            for (size_t cont : current_fn().loops.back().continue_jumps) {
                current_chunk().patch_u16(cont, static_cast<uint16_t>(loop_start));
            }
            emit_loop(loop_start, line);
            patch_jump(exit_jump);
            for (size_t brk : current_fn().loops.back().break_jumps) patch_jump(brk);
            current_fn().loops.pop_back();
        } else if constexpr (std::is_same_v<T, LoopStmt>) {
            begin_scope();
            compile_expr(*node.count);
            declare_local("__loop_rem", stmt.loc);
            int slot = resolve_local("__loop_rem");
            size_t loop_start = current_chunk().code.size();
            current_fn().loops.push_back({loop_start, current_fn().scope_depth, {}, {}});

            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(slot), line);
            uint16_t zero_idx = current_chunk().add_constant(Value(0.0));
            emit_op_u16(OpCode::Constant, zero_idx, line);
            current_chunk().emit_op(OpCode::Greater, line);
            size_t exit_jump = emit_jump(OpCode::JumpIfFalse, line);

            compile_stmt(*node.body);

            size_t dec_target = current_chunk().code.size();
            for (size_t cont : current_fn().loops.back().continue_jumps) {
                current_chunk().patch_u16(cont, static_cast<uint16_t>(dec_target));
            }
            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(slot), line);
            uint16_t one_idx = current_chunk().add_constant(Value(1.0));
            emit_op_u16(OpCode::Constant, one_idx, line);
            current_chunk().emit_op(OpCode::Sub, line);
            emit_op_u16(OpCode::SetLocal, static_cast<uint16_t>(slot), line);
            current_chunk().emit_op(OpCode::Pop, line);

            emit_loop(loop_start, line);
            patch_jump(exit_jump);
            for (size_t brk : current_fn().loops.back().break_jumps) patch_jump(brk);
            current_fn().loops.pop_back();
            end_scope(line);
        } else if constexpr (std::is_same_v<T, ForInStmt>) {
            begin_scope();
            compile_expr(*node.iterable);
            declare_local("__for_list", stmt.loc);
            int list_slot = resolve_local("__for_list");
            uint16_t zero_idx = current_chunk().add_constant(Value(0.0));
            emit_op_u16(OpCode::Constant, zero_idx, line);
            declare_local("__for_idx", stmt.loc);
            int idx_slot = resolve_local("__for_idx");

            size_t loop_start = current_chunk().code.size();
            current_fn().loops.push_back({loop_start, current_fn().scope_depth, {}, {}});

            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(idx_slot), line);
            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(list_slot), line);
            uint16_t len_prop = current_chunk().add_constant(Value(std::string("len")));
            emit_op_u16(OpCode::GetProp, len_prop, line);
            current_chunk().emit_op(OpCode::Less, line);
            size_t exit_jump = emit_jump(OpCode::JumpIfFalse, line);

            begin_scope();
            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(list_slot), line);
            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(idx_slot), line);
            current_chunk().emit_op(OpCode::GetIndex, line);
            declare_local(node.item_name, stmt.loc);
            compile_stmt(*node.body);
            end_scope(line);

            size_t inc_target = current_chunk().code.size();
            for (size_t cont : current_fn().loops.back().continue_jumps) {
                current_chunk().patch_u16(cont, static_cast<uint16_t>(inc_target));
            }
            emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(idx_slot), line);
            uint16_t one_idx = current_chunk().add_constant(Value(1.0));
            emit_op_u16(OpCode::Constant, one_idx, line);
            current_chunk().emit_op(OpCode::Add, line);
            emit_op_u16(OpCode::SetLocal, static_cast<uint16_t>(idx_slot), line);
            current_chunk().emit_op(OpCode::Pop, line);

            emit_loop(loop_start, line);
            patch_jump(exit_jump);
            for (size_t brk : current_fn().loops.back().break_jumps) patch_jump(brk);
            current_fn().loops.pop_back();
            end_scope(line);
        } else if constexpr (std::is_same_v<T, BreakStmt>) {
            if (current_fn().loops.empty()) {
                error(stmt.loc, "'break' used outside of loop.");
                return;
            }
            current_fn().loops.back().break_jumps.push_back(emit_jump(OpCode::Jump, line));
        } else if constexpr (std::is_same_v<T, ContinueStmt>) {
            if (current_fn().loops.empty()) {
                error(stmt.loc, "'continue' used outside of loop.");
                return;
            }
            current_fn().loops.back().continue_jumps.push_back(emit_jump(OpCode::LoopBack, line));
        } else if constexpr (std::is_same_v<T, ReturnStmt>) {
            compile_expr(*node.value);
            current_chunk().emit_op(OpCode::Return, line);
        } else if constexpr (std::is_same_v<T, FnStmt>) {
            size_t chunk_idx = module_.chunks.size();
            module_.chunks.push_back(Chunk{"fn " + node.name, {}, {}, {}});
            stack_.push_back(FnContext{chunk_idx, {}, 1, {}});
            for (const auto& p : node.params) declare_local(p, stmt.loc);
            compile_stmt(*node.body);
            current_chunk().emit_op(OpCode::Nil, line);
            current_chunk().emit_op(OpCode::Return, line);
            stack_.pop_back();

            auto fn_obj = std::make_shared<FunctionObj>(
                FunctionObj{node.name, static_cast<uint8_t>(node.params.size()), chunk_idx}
            );
            uint16_t fn_const = current_chunk().add_constant(Value(fn_obj));
            emit_op_u16(OpCode::Constant, fn_const, line);
            if (current_fn().scope_depth > 0) {
                declare_local(node.name, stmt.loc);
            } else {
                uint16_t name_idx = current_chunk().add_constant(Value(node.name));
                emit_op_u16(OpCode::DefineGlobal, name_idx, line);
            }
        } else if constexpr (std::is_same_v<T, WorldConfigStmt>) {
            for (const auto& entry : node.entries) {
                uint16_t key_idx = current_chunk().add_constant(Value(*entry.name));
                emit_op_u16(OpCode::Constant, key_idx, entry.loc.line);
                compile_expr(*entry.value);
            }
            emit_op_u16(OpCode::ConfigWorld, static_cast<uint16_t>(node.entries.size()), line);
        } else if constexpr (std::is_same_v<T, DirectiveStmt>) {
            compile_expr(*node.value);
            switch (node.kind) {
                case DirectiveStmt::Kind::Gravity: current_chunk().emit_op(OpCode::SetGravity, line); break;
                case DirectiveStmt::Kind::Timestep: current_chunk().emit_op(OpCode::SetTimestep, line); break;
                case DirectiveStmt::Kind::Substeps: current_chunk().emit_op(OpCode::SetSubsteps, line); break;
                case DirectiveStmt::Kind::Iterations: current_chunk().emit_op(OpCode::SetIterations, line); break;
            }
        } else if constexpr (std::is_same_v<T, HookStmt>) {
            size_t chunk_idx = module_.chunks.size();
            std::string hook_name = "hook";
            if (node.kind == HookStmt::Kind::OnStep) hook_name = "on_step";
            else if (node.kind == HookStmt::Kind::OnCollide) hook_name = "on_collide";
            else if (node.kind == HookStmt::Kind::OnDraw) hook_name = "on_draw";
            else if (node.kind == HookStmt::Kind::OnKey) hook_name = "on_key";
            else if (node.kind == HookStmt::Kind::OnClick) hook_name = "on_click";

            module_.chunks.push_back(Chunk{hook_name, {}, {}, {}});
            stack_.push_back(FnContext{chunk_idx, {}, 1, {}});
            for (const auto& p : node.params) declare_local(p.name, stmt.loc);
            compile_stmt(*node.body);
            current_chunk().emit_op(OpCode::Nil, line);
            current_chunk().emit_op(OpCode::Return, line);
            stack_.pop_back();

            uint16_t hook_id = static_cast<uint16_t>(module_.hooks.size());
            module_.hooks.push_back(HookDescriptor{node.kind, chunk_idx, node.params});
            emit_op_u16(OpCode::RegisterHook, hook_id, line);
        }
    }, stmt.node);
}

void Compiler::compile_assign(const AssignExpr& node, SourceLocation loc) {
    const uint32_t line = loc.line;
    auto emit_compound_op = [&](TokenType op) {
        switch (op) {
            case TokenType::PlusEqual: current_chunk().emit_op(OpCode::Add, line); break;
            case TokenType::MinusEqual: current_chunk().emit_op(OpCode::Sub, line); break;
            case TokenType::StarEqual: current_chunk().emit_op(OpCode::Mul, line); break;
            case TokenType::SlashEqual: current_chunk().emit_op(OpCode::Div, line); break;
            default: break;
        }
    };

    if (node.target.kind == AssignTarget::Kind::Variable) {
        int slot = resolve_local(node.target.var_name);
        if (node.op == TokenType::Equal) {
            compile_expr(*node.value);
        } else {
            if (slot >= 0) emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(slot), line);
            else {
                uint16_t idx = current_chunk().add_constant(Value(node.target.var_name));
                emit_op_u16(OpCode::GetGlobal, idx, line);
            }
            compile_expr(*node.value);
            emit_compound_op(node.op);
        }
        if (slot >= 0) {
            emit_op_u16(OpCode::SetLocal, static_cast<uint16_t>(slot), line);
        } else {
            uint16_t idx = current_chunk().add_constant(Value(node.target.var_name));
            emit_op_u16(OpCode::SetGlobal, idx, line);
        }
        return;
    }

    if (node.target.kind == AssignTarget::Kind::Member) {
        const bool is_vec_axis = (node.target.property == "x" || node.target.property == "y");
        if (is_vec_axis) {
            if (auto* parent_mem = std::get_if<MemberExpr>(&node.target.object->node)) {
                // e.g. ball.vel.x *= 0.95
                uint8_t axis = (node.target.property == "x") ? 0 : 1;
                compile_expr(*parent_mem->object);
                current_chunk().emit_op(OpCode::Dup, line);
                uint16_t mid_prop = current_chunk().add_constant(Value(parent_mem->property));
                emit_op_u16(OpCode::GetProp, mid_prop, line);
                if (node.op == TokenType::Equal) {
                    compile_expr(*node.value);
                } else {
                    current_chunk().emit_op(OpCode::Dup, line);
                    uint16_t axis_prop = current_chunk().add_constant(Value(node.target.property));
                    emit_op_u16(OpCode::GetProp, axis_prop, line);
                    compile_expr(*node.value);
                    emit_compound_op(node.op);
                }
                current_chunk().emit_op(OpCode::PatchVec, line);
                current_chunk().emit_byte(axis, line);
                emit_op_u16(OpCode::SetProp, mid_prop, line);
                return;
            }
            if (auto* parent_id = std::get_if<IdentExpr>(&node.target.object->node)) {
                // e.g. v.x = 10
                uint8_t axis = (node.target.property == "x") ? 0 : 1;
                int slot = resolve_local(parent_id->name);
                if (slot >= 0) emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(slot), line);
                else {
                    uint16_t idx = current_chunk().add_constant(Value(parent_id->name));
                    emit_op_u16(OpCode::GetGlobal, idx, line);
                }
                if (node.op == TokenType::Equal) {
                    compile_expr(*node.value);
                } else {
                    current_chunk().emit_op(OpCode::Dup, line);
                    uint16_t axis_prop = current_chunk().add_constant(Value(node.target.property));
                    emit_op_u16(OpCode::GetProp, axis_prop, line);
                    compile_expr(*node.value);
                    emit_compound_op(node.op);
                }
                current_chunk().emit_op(OpCode::PatchVec, line);
                current_chunk().emit_byte(axis, line);
                if (slot >= 0) emit_op_u16(OpCode::SetLocal, static_cast<uint16_t>(slot), line);
                else {
                    uint16_t idx = current_chunk().add_constant(Value(parent_id->name));
                    emit_op_u16(OpCode::SetGlobal, idx, line);
                }
                return;
            }
        }

        // Standard 1-level property mutation: body.color = "red" or body.ang_vel *= 0.9
        compile_expr(*node.target.object);
        uint16_t prop = current_chunk().add_constant(Value(node.target.property));
        if (node.op == TokenType::Equal) {
            compile_expr(*node.value);
        } else {
            current_chunk().emit_op(OpCode::Dup, line);
            emit_op_u16(OpCode::GetProp, prop, line);
            compile_expr(*node.value);
            emit_compound_op(node.op);
        }
        emit_op_u16(OpCode::SetProp, prop, line);
        return;
    }

    // Index assignment: list[i] = val
    compile_expr(*node.target.object);
    compile_expr(*node.target.index);
    if (node.op == TokenType::Equal) {
        compile_expr(*node.value);
    } else {
        current_chunk().emit_op(OpCode::Dup2, line);
        current_chunk().emit_op(OpCode::GetIndex, line);
        compile_expr(*node.value);
        emit_compound_op(node.op);
    }
    current_chunk().emit_op(OpCode::SetIndex, line);
}

void Compiler::compile_expr(const Expr& expr) {
    const uint32_t line = expr.loc.line;
    std::visit([&](const auto& node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, NumberExpr>) {
            uint16_t idx = current_chunk().add_constant(Value(node.value));
            emit_op_u16(OpCode::Constant, idx, line);
        } else if constexpr (std::is_same_v<T, BoolExpr>) {
            current_chunk().emit_op(node.value ? OpCode::True : OpCode::False, line);
        } else if constexpr (std::is_same_v<T, StringExpr>) {
            uint16_t idx = current_chunk().add_constant(Value(node.value));
            emit_op_u16(OpCode::Constant, idx, line);
        } else if constexpr (std::is_same_v<T, NilExpr>) {
            current_chunk().emit_op(OpCode::Nil, line);
        } else if constexpr (std::is_same_v<T, IdentExpr>) {
            int slot = resolve_local(node.name);
            if (slot >= 0) {
                emit_op_u16(OpCode::GetLocal, static_cast<uint16_t>(slot), line);
            } else {
                uint16_t idx = current_chunk().add_constant(Value(node.name));
                emit_op_u16(OpCode::GetGlobal, idx, line);
            }
        } else if constexpr (std::is_same_v<T, ListExpr>) {
            for (const auto& elem : node.elements) compile_expr(*elem);
            emit_op_u16(OpCode::BuildList, static_cast<uint16_t>(node.elements.size()), line);
        } else if constexpr (std::is_same_v<T, UnaryExpr>) {
            compile_expr(*node.right);
            current_chunk().emit_op(node.op == TokenType::Minus ? OpCode::Negate : OpCode::Not, line);
        } else if constexpr (std::is_same_v<T, BinaryExpr>) {
            if (node.op == TokenType::AmpAmp) {
                compile_expr(*node.left);
                size_t jump = emit_jump(OpCode::JumpIfFalse, line);
                compile_expr(*node.right);
                size_t end = emit_jump(OpCode::Jump, line);
                patch_jump(jump);
                current_chunk().emit_op(OpCode::False, line);
                patch_jump(end);
                return;
            }
            if (node.op == TokenType::PipePipe) {
                compile_expr(*node.left);
                size_t else_jump = emit_jump(OpCode::JumpIfFalse, line);
                current_chunk().emit_op(OpCode::True, line);
                size_t end = emit_jump(OpCode::Jump, line);
                patch_jump(else_jump);
                compile_expr(*node.right);
                patch_jump(end);
                return;
            }
            compile_expr(*node.left);
            compile_expr(*node.right);
            switch (node.op) {
                case TokenType::Plus: current_chunk().emit_op(OpCode::Add, line); break;
                case TokenType::Minus: current_chunk().emit_op(OpCode::Sub, line); break;
                case TokenType::Star: current_chunk().emit_op(OpCode::Mul, line); break;
                case TokenType::Slash: current_chunk().emit_op(OpCode::Div, line); break;
                case TokenType::Percent: current_chunk().emit_op(OpCode::Mod, line); break;
                case TokenType::EqualEqual: current_chunk().emit_op(OpCode::Equal, line); break;
                case TokenType::BangEqual: current_chunk().emit_op(OpCode::NotEqual, line); break;
                case TokenType::Less: current_chunk().emit_op(OpCode::Less, line); break;
                case TokenType::LessEqual: current_chunk().emit_op(OpCode::LessEqual, line); break;
                case TokenType::Greater: current_chunk().emit_op(OpCode::Greater, line); break;
                case TokenType::GreaterEqual: current_chunk().emit_op(OpCode::GreaterEqual, line); break;
                default: break;
            }
        } else if constexpr (std::is_same_v<T, MemberExpr>) {
            compile_expr(*node.object);
            uint16_t prop = current_chunk().add_constant(Value(node.property));
            emit_op_u16(OpCode::GetProp, prop, line);
        } else if constexpr (std::is_same_v<T, IndexExpr>) {
            compile_expr(*node.object);
            compile_expr(*node.index);
            current_chunk().emit_op(OpCode::GetIndex, line);
        } else if constexpr (std::is_same_v<T, CallExpr>) {
            bool has_named = false;
            for (const auto& a : node.args) {
                if (a.name.has_value()) { has_named = true; break; }
            }
            compile_expr(*node.callee);
            if (!has_named) {
                for (const auto& a : node.args) compile_expr(*a.value);
                current_chunk().emit_op(OpCode::Call, line);
                current_chunk().emit_byte(static_cast<uint8_t>(node.args.size()), line);
            } else {
                uint8_t pos_count = 0;
                uint8_t named_count = 0;
                for (const auto& a : node.args) {
                    if (!a.name.has_value()) {
                        compile_expr(*a.value);
                        pos_count++;
                    }
                }
                for (const auto& a : node.args) {
                    if (a.name.has_value()) {
                        uint16_t k = current_chunk().add_constant(Value(*a.name));
                        emit_op_u16(OpCode::Constant, k, line);
                        compile_expr(*a.value);
                        named_count++;
                    }
                }
                current_chunk().emit_op(OpCode::CallNamed, line);
                current_chunk().emit_byte(pos_count, line);
                current_chunk().emit_byte(named_count, line);
            }
        } else if constexpr (std::is_same_v<T, AssignExpr>) {
            compile_assign(node, expr.loc);
        }
    }, expr.node);
}

} // namespace gravion
