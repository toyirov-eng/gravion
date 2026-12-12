#include "gravion/parser.hpp"
#include <stdexcept>

namespace gravion {

namespace {
struct ParsePanic : std::runtime_error {
    using std::runtime_error::runtime_error;
};

template <typename T>
ExprPtr make_expr(SourceLocation loc, T&& node) {
    auto e = std::make_unique<Expr>();
    e->loc = loc;
    e->node = std::forward<T>(node);
    return e;
}

template <typename T>
StmtPtr make_stmt(SourceLocation loc, T&& node) {
    auto s = std::make_unique<Stmt>();
    s->loc = loc;
    s->node = std::forward<T>(node);
    return s;
}
} // namespace

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

const Token& Parser::peek(size_t offset) const noexcept {
    size_t idx = current_ + offset;
    if (idx >= tokens_.size()) return tokens_.back();
    return tokens_[idx];
}

const Token& Parser::previous() const noexcept {
    return tokens_[current_ > 0 ? current_ - 1 : 0];
}

bool Parser::is_at_end() const noexcept {
    return peek().type == TokenType::Eof;
}

bool Parser::check(TokenType type) const noexcept {
    if (is_at_end()) return false;
    return peek().type == type;
}

bool Parser::match(TokenType type) noexcept {
    if (!check(type)) return false;
    advance();
    return true;
}

const Token& Parser::advance() noexcept {
    if (!is_at_end()) current_++;
    return previous();
}

void Parser::report_error(const Token& token, const std::string& message) {
    errors_.push_back({token.loc, message});
}

const Token& Parser::consume(TokenType type, const char* message) {
    if (check(type)) return advance();
    report_error(peek(), message);
    throw ParsePanic(message);
}

void Parser::synchronize() {
    advance();
    while (!is_at_end()) {
        if (previous().type == TokenType::Semicolon || previous().type == TokenType::RBrace) return;
        switch (peek().type) {
            case TokenType::Fn:
            case TokenType::Let:
            case TokenType::If:
            case TokenType::While:
            case TokenType::Loop:
            case TokenType::For:
            case TokenType::Return:
            case TokenType::World:
            case TokenType::Gravity:
            case TokenType::Timestep:
            case TokenType::Substeps:
            case TokenType::Iterations:
            case TokenType::OnStep:
            case TokenType::OnCollide:
            case TokenType::OnDraw:
            case TokenType::OnKey:
            case TokenType::OnClick:
                return;
            default:
                advance();
        }
    }
}

ParseResult Parser::parse() {
    ParseResult result;
    while (!is_at_end()) {
        try {
            if (match(TokenType::Semicolon)) continue;
            result.program.statements.push_back(declaration());
        } catch (const ParsePanic&) {
            synchronize();
        }
    }
    result.errors = std::move(errors_);
    return result;
}

StmtPtr Parser::declaration() {
    if (match(TokenType::Fn)) return fn_declaration();
    if (match(TokenType::Let)) return let_declaration();
    if (match(TokenType::World)) return world_declaration();
    if (match(TokenType::Gravity)) return directive_statement(DirectiveStmt::Kind::Gravity);
    if (match(TokenType::Timestep)) return directive_statement(DirectiveStmt::Kind::Timestep);
    if (match(TokenType::Substeps)) return directive_statement(DirectiveStmt::Kind::Substeps);
    if (match(TokenType::Iterations)) return directive_statement(DirectiveStmt::Kind::Iterations);
    if (match(TokenType::OnStep)) return hook_declaration(HookStmt::Kind::OnStep);
    if (match(TokenType::OnCollide)) return hook_declaration(HookStmt::Kind::OnCollide);
    if (match(TokenType::OnDraw)) return hook_declaration(HookStmt::Kind::OnDraw);
    if (match(TokenType::OnKey)) return hook_declaration(HookStmt::Kind::OnKey);
    if (match(TokenType::OnClick)) return hook_declaration(HookStmt::Kind::OnClick);
    return statement();
}

StmtPtr Parser::fn_declaration() {
    SourceLocation loc = previous().loc;
    const Token& name = consume(TokenType::Identifier, "Expected function name.");
    consume(TokenType::LParen, "Expected '(' after function name.");
    std::vector<std::string> params;
    if (!check(TokenType::RParen)) {
        do {
            params.push_back(consume(TokenType::Identifier, "Expected parameter name.").lexeme);
        } while (match(TokenType::Comma));
    }
    consume(TokenType::RParen, "Expected ')' after parameters.");
    consume(TokenType::LBrace, "Expected '{' before function body.");
    StmtPtr body = block_statement();
    return make_stmt(loc, FnStmt{name.lexeme, std::move(params), std::move(body)});
}

StmtPtr Parser::let_declaration() {
    SourceLocation loc = previous().loc;
    const Token& name = consume(TokenType::Identifier, "Expected variable name after 'let'.");
    ExprPtr init = match(TokenType::Equal) ? expression() : make_expr(loc, NilExpr{});
    match(TokenType::Semicolon);
    return make_stmt(loc, LetStmt{name.lexeme, std::move(init)});
}

StmtPtr Parser::world_declaration() {
    SourceLocation loc = previous().loc;
    consume(TokenType::LBrace, "Expected '{' after 'world'.");
    std::vector<NamedArg> entries;
    while (!check(TokenType::RBrace) && !is_at_end()) {
        const Token& key = consume(TokenType::Identifier, "Expected world property name.");
        consume(TokenType::Colon, "Expected ':' after world property name.");
        ExprPtr val = expression();
        entries.push_back(NamedArg{key.lexeme, std::move(val), key.loc});
        if (!match(TokenType::Comma)) match(TokenType::Semicolon);
    }
    consume(TokenType::RBrace, "Expected '}' after world block.");
    return make_stmt(loc, WorldConfigStmt{std::move(entries)});
}

StmtPtr Parser::directive_statement(DirectiveStmt::Kind kind) {
    SourceLocation loc = previous().loc;
    ExprPtr val = expression();
    match(TokenType::Semicolon);
    return make_stmt(loc, DirectiveStmt{kind, std::move(val)});
}

StmtPtr Parser::hook_declaration(HookStmt::Kind kind) {
    SourceLocation loc = previous().loc;
    std::vector<HookParam> params;
    if (match(TokenType::LParen)) {
        if (!check(TokenType::RParen)) {
            do {
                const Token& p = consume(TokenType::Identifier, "Expected hook parameter name.");
                std::optional<std::string> tag_filter;
                if (match(TokenType::Colon)) {
                    const Token& tag = consume(TokenType::String, "Expected tag filter string after ':'.");
                    tag_filter = tag.lexeme;
                }
                params.push_back(HookParam{p.lexeme, std::move(tag_filter)});
            } while (match(TokenType::Comma));
        }
        consume(TokenType::RParen, "Expected ')' after hook parameters.");
    }
    consume(TokenType::LBrace, "Expected '{' before hook body.");
    StmtPtr body = block_statement();
    return make_stmt(loc, HookStmt{kind, std::move(params), std::move(body)});
}

StmtPtr Parser::statement() {
    if (match(TokenType::If)) return if_statement();
    if (match(TokenType::While)) return while_statement();
    if (match(TokenType::Loop)) return loop_statement();
    if (match(TokenType::For)) return for_statement();
    if (match(TokenType::Return)) return return_statement();
    if (match(TokenType::Break)) {
        SourceLocation loc = previous().loc;
        match(TokenType::Semicolon);
        return make_stmt(loc, BreakStmt{});
    }
    if (match(TokenType::Continue)) {
        SourceLocation loc = previous().loc;
        match(TokenType::Semicolon);
        return make_stmt(loc, ContinueStmt{});
    }
    if (match(TokenType::LBrace)) return block_statement();

    SourceLocation loc = peek().loc;
    ExprPtr expr = expression();
    match(TokenType::Semicolon);
    return make_stmt(loc, ExprStmt{std::move(expr)});
}

StmtPtr Parser::block_statement() {
    SourceLocation loc = previous().loc;
    std::vector<StmtPtr> stmts;
    while (!check(TokenType::RBrace) && !is_at_end()) {
        if (match(TokenType::Semicolon)) continue;
        stmts.push_back(declaration());
    }
    consume(TokenType::RBrace, "Expected '}' after block.");
    return make_stmt(loc, BlockStmt{std::move(stmts)});
}

StmtPtr Parser::if_statement() {
    SourceLocation loc = previous().loc;
    ExprPtr cond = expression();
    consume(TokenType::LBrace, "Expected '{' after if condition.");
    StmtPtr then_branch = block_statement();
    StmtPtr else_branch;
    if (match(TokenType::Else)) {
        if (match(TokenType::If)) {
            else_branch = if_statement();
        } else {
            consume(TokenType::LBrace, "Expected '{' after else.");
            else_branch = block_statement();
        }
    }
    return make_stmt(loc, IfStmt{std::move(cond), std::move(then_branch), std::move(else_branch)});
}

StmtPtr Parser::while_statement() {
    SourceLocation loc = previous().loc;
    ExprPtr cond = expression();
    consume(TokenType::LBrace, "Expected '{' after while condition.");
    StmtPtr body = block_statement();
    return make_stmt(loc, WhileStmt{std::move(cond), std::move(body)});
}

StmtPtr Parser::loop_statement() {
    SourceLocation loc = previous().loc;
    ExprPtr count = expression();
    consume(TokenType::LBrace, "Expected '{' after loop count.");
    StmtPtr body = block_statement();
    return make_stmt(loc, LoopStmt{std::move(count), std::move(body)});
}

StmtPtr Parser::for_statement() {
    SourceLocation loc = previous().loc;
    const Token& item = consume(TokenType::Identifier, "Expected loop variable name after 'for'.");
    consume(TokenType::In, "Expected 'in' after loop variable.");
    ExprPtr iterable = expression();
    consume(TokenType::LBrace, "Expected '{' after for iterable.");
    StmtPtr body = block_statement();
    return make_stmt(loc, ForInStmt{item.lexeme, std::move(iterable), std::move(body)});
}

StmtPtr Parser::return_statement() {
    SourceLocation loc = previous().loc;
    ExprPtr value = (!check(TokenType::RBrace) && !check(TokenType::Semicolon) && !is_at_end())
        ? expression()
        : make_expr(loc, NilExpr{});
    match(TokenType::Semicolon);
    return make_stmt(loc, ReturnStmt{std::move(value)});
}

ExprPtr Parser::expression() {
    return assignment();
}

ExprPtr Parser::assignment() {
    ExprPtr expr = logical_or();
    if (match(TokenType::Equal) || match(TokenType::PlusEqual) ||
        match(TokenType::MinusEqual) || match(TokenType::StarEqual) ||
        match(TokenType::SlashEqual)) {
        Token op = previous();
        ExprPtr value = assignment();
        if (auto* id = std::get_if<IdentExpr>(&expr->node)) {
            AssignTarget target{AssignTarget::Kind::Variable, id->name, nullptr, "", nullptr};
            return make_expr(op.loc, AssignExpr{std::move(target), op.type, std::move(value)});
        }
        if (auto* mem = std::get_if<MemberExpr>(&expr->node)) {
            AssignTarget target{AssignTarget::Kind::Member, "", std::move(mem->object), mem->property, nullptr};
            return make_expr(op.loc, AssignExpr{std::move(target), op.type, std::move(value)});
        }
        if (auto* idx = std::get_if<IndexExpr>(&expr->node)) {
            AssignTarget target{AssignTarget::Kind::Index, "", std::move(idx->object), "", std::move(idx->index)};
            return make_expr(op.loc, AssignExpr{std::move(target), op.type, std::move(value)});
        }
        report_error(op, "Invalid assignment target.");
    }
    return expr;
}

ExprPtr Parser::logical_or() {
    ExprPtr expr = logical_and();
    while (match(TokenType::PipePipe)) {
        Token op = previous();
        ExprPtr right = logical_and();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::logical_and() {
    ExprPtr expr = equality();
    while (match(TokenType::AmpAmp)) {
        Token op = previous();
        ExprPtr right = equality();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::equality() {
    ExprPtr expr = comparison();
    while (match(TokenType::EqualEqual) || match(TokenType::BangEqual)) {
        Token op = previous();
        ExprPtr right = comparison();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::comparison() {
    ExprPtr expr = term();
    while (match(TokenType::Less) || match(TokenType::LessEqual) ||
           match(TokenType::Greater) || match(TokenType::GreaterEqual)) {
        Token op = previous();
        ExprPtr right = term();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::term() {
    ExprPtr expr = factor();
    while (match(TokenType::Plus) || match(TokenType::Minus)) {
        Token op = previous();
        ExprPtr right = factor();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::factor() {
    ExprPtr expr = unary();
    while (match(TokenType::Star) || match(TokenType::Slash) || match(TokenType::Percent)) {
        Token op = previous();
        ExprPtr right = unary();
        expr = make_expr(op.loc, BinaryExpr{op.type, std::move(expr), std::move(right)});
    }
    return expr;
}

ExprPtr Parser::unary() {
    if (match(TokenType::Bang) || match(TokenType::Minus)) {
        Token op = previous();
        ExprPtr right = unary();
        return make_expr(op.loc, UnaryExpr{op.type, std::move(right)});
    }
    return postfix();
}

ExprPtr Parser::postfix() {
    ExprPtr expr = primary();
    while (true) {
        if (match(TokenType::LParen)) {
            SourceLocation loc = previous().loc;
            std::vector<NamedArg> args;
            if (!check(TokenType::RParen)) {
                do {
                    if (check(TokenType::Identifier) && peek(1).type == TokenType::Colon) {
                        Token key = advance();
                        advance();
                        ExprPtr val = expression();
                        args.push_back(NamedArg{key.lexeme, std::move(val), key.loc});
                    } else {
                        SourceLocation arg_loc = peek().loc;
                        ExprPtr val = expression();
                        args.push_back(NamedArg{std::nullopt, std::move(val), arg_loc});
                    }
                } while (match(TokenType::Comma));
            }
            consume(TokenType::RParen, "Expected ')' after arguments.");
            expr = make_expr(loc, CallExpr{std::move(expr), std::move(args)});
        } else if (match(TokenType::Dot)) {
            SourceLocation loc = previous().loc;
            const Token& prop = consume(TokenType::Identifier, "Expected property name after '.'.");
            expr = make_expr(loc, MemberExpr{std::move(expr), prop.lexeme});
        } else if (match(TokenType::LBracket)) {
            SourceLocation loc = previous().loc;
            ExprPtr idx = expression();
            consume(TokenType::RBracket, "Expected ']' after index.");
            expr = make_expr(loc, IndexExpr{std::move(expr), std::move(idx)});
        } else {
            break;
        }
    }
    return expr;
}

ExprPtr Parser::primary() {
    if (match(TokenType::Number)) return make_expr(previous().loc, NumberExpr{previous().number_value});
    if (match(TokenType::String)) return make_expr(previous().loc, StringExpr{previous().lexeme});
    if (match(TokenType::True)) return make_expr(previous().loc, BoolExpr{true});
    if (match(TokenType::False)) return make_expr(previous().loc, BoolExpr{false});
    if (match(TokenType::Nil)) return make_expr(previous().loc, NilExpr{});
    if (match(TokenType::Identifier)) return make_expr(previous().loc, IdentExpr{previous().lexeme});
    if (match(TokenType::LParen)) {
        ExprPtr expr = expression();
        consume(TokenType::RParen, "Expected ')' after expression.");
        return expr;
    }
    if (match(TokenType::LBracket)) {
        SourceLocation loc = previous().loc;
        std::vector<ExprPtr> elements;
        if (!check(TokenType::RBracket)) {
            do {
                elements.push_back(expression());
            } while (match(TokenType::Comma));
        }
        consume(TokenType::RBracket, "Expected ']' after list elements.");
        return make_expr(loc, ListExpr{std::move(elements)});
    }
    report_error(peek(), "Expected expression.");
    throw ParsePanic("Expected expression.");
}

} // namespace gravion
