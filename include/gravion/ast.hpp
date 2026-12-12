#pragma once

#include "gravion/token.hpp"
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace gravion {

struct Expr;
struct Stmt;

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

struct NamedArg {
    std::optional<std::string> name;
    ExprPtr value;
    SourceLocation loc;
};

struct NumberExpr { double value; };
struct BoolExpr { bool value; };
struct StringExpr { std::string value; };
struct NilExpr {};
struct IdentExpr { std::string name; };
struct ListExpr { std::vector<ExprPtr> elements; };
struct UnaryExpr { TokenType op; ExprPtr right; };
struct BinaryExpr { TokenType op; ExprPtr left; ExprPtr right; };
struct CallExpr { ExprPtr callee; std::vector<NamedArg> args; };
struct MemberExpr { ExprPtr object; std::string property; };
struct IndexExpr { ExprPtr object; ExprPtr index; };

struct AssignTarget {
    enum class Kind { Variable, Member, Index };
    Kind kind;
    std::string var_name;
    ExprPtr object;
    std::string property;
    ExprPtr index;
};

struct AssignExpr {
    AssignTarget target;
    TokenType op;
    ExprPtr value;
};

struct Expr {
    SourceLocation loc;
    std::variant<
        NumberExpr,
        BoolExpr,
        StringExpr,
        NilExpr,
        IdentExpr,
        ListExpr,
        UnaryExpr,
        BinaryExpr,
        CallExpr,
        MemberExpr,
        IndexExpr,
        AssignExpr
    > node;
};

struct BlockStmt { std::vector<StmtPtr> statements; };
struct ExprStmt { ExprPtr expr; };
struct LetStmt { std::string name; ExprPtr initializer; };
struct IfStmt { ExprPtr condition; StmtPtr then_branch; StmtPtr else_branch; };
struct WhileStmt { ExprPtr condition; StmtPtr body; };
struct LoopStmt { ExprPtr count; StmtPtr body; };
struct ForInStmt { std::string item_name; ExprPtr iterable; StmtPtr body; };
struct BreakStmt {};
struct ContinueStmt {};
struct ReturnStmt { ExprPtr value; };
struct FnStmt { std::string name; std::vector<std::string> params; StmtPtr body; };
struct WorldConfigStmt { std::vector<NamedArg> entries; };

struct DirectiveStmt {
    enum class Kind { Gravity, Timestep, Substeps, Iterations };
    Kind kind;
    ExprPtr value;
};

struct HookParam {
    std::string name;
    std::optional<std::string> tag_filter;
};

struct HookStmt {
    enum class Kind { OnStep, OnCollide, OnDraw, OnKey, OnClick };
    Kind kind;
    std::vector<HookParam> params;
    StmtPtr body;
};

struct Stmt {
    SourceLocation loc;
    std::variant<
        BlockStmt,
        ExprStmt,
        LetStmt,
        IfStmt,
        WhileStmt,
        LoopStmt,
        ForInStmt,
        BreakStmt,
        ContinueStmt,
        ReturnStmt,
        FnStmt,
        WorldConfigStmt,
        DirectiveStmt,
        HookStmt
    > node;
};

struct Program {
    std::vector<StmtPtr> statements;
};

} // namespace gravion
