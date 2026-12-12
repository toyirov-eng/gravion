#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace gravion {

enum class TokenType : uint8_t {
    // Literals & Identifiers
    Number,
    String,
    Identifier,
    True,
    False,
    Nil,

    // Keywords - Declarations & Control Flow
    Let,
    Fn,
    Return,
    If,
    Else,
    While,
    Loop,
    For,
    In,
    Break,
    Continue,

    // Keywords - World Directives & Physics Hooks
    World,
    Gravity,
    Timestep,
    Substeps,
    Iterations,
    OnStep,
    OnCollide,
    OnDraw,
    OnKey,
    OnClick,

    // Operators
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Equal,
    PlusEqual,
    MinusEqual,
    StarEqual,
    SlashEqual,
    EqualEqual,
    BangEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    Bang,
    AmpAmp,
    PipePipe,

    // Delimiters
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Colon,
    Dot,
    Semicolon,

    // Special
    Eof,
    Error
};

struct SourceLocation {
    uint32_t line = 1;
    uint32_t column = 1;
};

struct Token {
    TokenType type = TokenType::Eof;
    std::string lexeme;
    double number_value = 0.0;
    SourceLocation loc;
};

constexpr std::string_view token_type_name(TokenType type) noexcept {
    switch (type) {
        case TokenType::Number: return "NUMBER";
        case TokenType::String: return "STRING";
        case TokenType::Identifier: return "IDENT";
        case TokenType::True: return "TRUE";
        case TokenType::False: return "FALSE";
        case TokenType::Nil: return "NIL";
        case TokenType::Let: return "LET";
        case TokenType::Fn: return "FN";
        case TokenType::Return: return "RETURN";
        case TokenType::If: return "IF";
        case TokenType::Else: return "ELSE";
        case TokenType::While: return "WHILE";
        case TokenType::Loop: return "LOOP";
        case TokenType::For: return "FOR";
        case TokenType::In: return "IN";
        case TokenType::Break: return "BREAK";
        case TokenType::Continue: return "CONTINUE";
        case TokenType::World: return "WORLD";
        case TokenType::Gravity: return "GRAVITY";
        case TokenType::Timestep: return "TIMESTEP";
        case TokenType::Substeps: return "SUBSTEPS";
        case TokenType::Iterations: return "ITERATIONS";
        case TokenType::OnStep: return "ON_STEP";
        case TokenType::OnCollide: return "ON_COLLIDE";
        case TokenType::OnDraw: return "ON_DRAW";
        case TokenType::OnKey: return "ON_KEY";
        case TokenType::OnClick: return "ON_CLICK";
        case TokenType::Plus: return "PLUS";
        case TokenType::Minus: return "MINUS";
        case TokenType::Star: return "STAR";
        case TokenType::Slash: return "SLASH";
        case TokenType::Percent: return "PERCENT";
        case TokenType::Equal: return "EQUAL";
        case TokenType::PlusEqual: return "PLUS_EQUAL";
        case TokenType::MinusEqual: return "MINUS_EQUAL";
        case TokenType::StarEqual: return "STAR_EQUAL";
        case TokenType::SlashEqual: return "SLASH_EQUAL";
        case TokenType::EqualEqual: return "EQUAL_EQUAL";
        case TokenType::BangEqual: return "BANG_EQUAL";
        case TokenType::Less: return "LESS";
        case TokenType::LessEqual: return "LESS_EQUAL";
        case TokenType::Greater: return "GREATER";
        case TokenType::GreaterEqual: return "GREATER_EQUAL";
        case TokenType::Bang: return "BANG";
        case TokenType::AmpAmp: return "AND";
        case TokenType::PipePipe: return "OR";
        case TokenType::LParen: return "LPAREN";
        case TokenType::RParen: return "RPAREN";
        case TokenType::LBrace: return "LBRACE";
        case TokenType::RBrace: return "RBRACE";
        case TokenType::LBracket: return "LBRACKET";
        case TokenType::RBracket: return "RBRACKET";
        case TokenType::Comma: return "COMMA";
        case TokenType::Colon: return "COLON";
        case TokenType::Dot: return "DOT";
        case TokenType::Semicolon: return "SEMICOLON";
        case TokenType::Eof: return "EOF";
        case TokenType::Error: return "ERROR";
    }
    return "UNKNOWN";
}

} // namespace gravion
