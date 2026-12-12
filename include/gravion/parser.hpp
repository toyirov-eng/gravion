#pragma once

#include "gravion/ast.hpp"
#include "gravion/token.hpp"
#include <string>
#include <vector>

namespace gravion {

struct ParseError {
    SourceLocation loc;
    std::string message;
};

struct ParseResult {
    Program program;
    std::vector<ParseError> errors;
    [[nodiscard]] bool ok() const noexcept { return errors.empty(); }
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    [[nodiscard]] ParseResult parse();

private:
    std::vector<Token> tokens_;
    size_t current_ = 0;
    std::vector<ParseError> errors_;

    [[nodiscard]] const Token& peek(size_t offset = 0) const noexcept;
    [[nodiscard]] const Token& previous() const noexcept;
    [[nodiscard]] bool is_at_end() const noexcept;
    [[nodiscard]] bool check(TokenType type) const noexcept;
    bool match(TokenType type) noexcept;
    const Token& advance() noexcept;
    const Token& consume(TokenType type, const char* message);
    void synchronize();
    void report_error(const Token& token, const std::string& message);

    StmtPtr declaration();
    StmtPtr fn_declaration();
    StmtPtr let_declaration();
    StmtPtr world_declaration();
    StmtPtr directive_statement(DirectiveStmt::Kind kind);
    StmtPtr hook_declaration(HookStmt::Kind kind);
    StmtPtr statement();
    StmtPtr block_statement();
    StmtPtr if_statement();
    StmtPtr while_statement();
    StmtPtr loop_statement();
    StmtPtr for_statement();
    StmtPtr return_statement();

    ExprPtr expression();
    ExprPtr assignment();
    ExprPtr logical_or();
    ExprPtr logical_and();
    ExprPtr equality();
    ExprPtr comparison();
    ExprPtr term();
    ExprPtr factor();
    ExprPtr unary();
    ExprPtr postfix();
    ExprPtr primary();
};

} // namespace gravion
