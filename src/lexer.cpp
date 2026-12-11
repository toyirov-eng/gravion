#include "gravion/lexer.hpp"
#include <cctype>
#include <cstdlib>

namespace gravion {

Lexer::Lexer(std::string_view source) : source_(source) {}

bool Lexer::is_at_end() const noexcept {
    return cursor_ >= source_.size();
}

char Lexer::peek(size_t offset) const noexcept {
    if (cursor_ + offset >= source_.size()) return '\0';
    return source_[cursor_ + offset];
}

char Lexer::advance() noexcept {
    char c = source_[cursor_++];
    if (c == '\n') {
        line_++;
        column_ = 1;
    } else {
        column_++;
    }
    return c;
}

bool Lexer::match(char expected) noexcept {
    if (is_at_end() || source_[cursor_] != expected) return false;
    advance();
    return true;
}

void Lexer::skip_whitespace_and_comments() {
    while (!is_at_end()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek(1) == '/') {
            while (!is_at_end() && peek() != '\n') advance();
        } else if (c == '/' && peek(1) == '*') {
            advance();
            advance();
            int depth = 1;
            while (!is_at_end() && depth > 0) {
                if (peek() == '/' && peek(1) == '*') {
                    advance();
                    advance();
                    depth++;
                } else if (peek() == '*' && peek(1) == '/') {
                    advance();
                    advance();
                    depth--;
                } else {
                    advance();
                }
            }
        } else {
            break;
        }
    }
}

Token Lexer::scan_number() {
    const SourceLocation loc{line_, column_};
    const size_t start = cursor_;
    while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
    if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
        advance();
        while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
    }
    if (peek() == 'e' || peek() == 'E') {
        advance();
        if (peek() == '+' || peek() == '-') advance();
        while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
    }
    std::string lexeme(source_.substr(start, cursor_ - start));
    double val = std::strtod(lexeme.c_str(), nullptr);
    return Token{TokenType::Number, std::move(lexeme), val, loc};
}

Token Lexer::scan_string(LexResult& result) {
    const SourceLocation loc{line_, column_};
    advance(); // opening '"'
    std::string value;
    while (!is_at_end() && peek() != '"') {
        char c = advance();
        if (c == '\\' && !is_at_end()) {
            char esc = advance();
            switch (esc) {
                case 'n': value.push_back('\n'); break;
                case 't': value.push_back('\t'); break;
                case 'r': value.push_back('\r'); break;
                case '\\': value.push_back('\\'); break;
                case '"': value.push_back('"'); break;
                default: value.push_back(esc); break;
            }
        } else {
            value.push_back(c);
        }
    }
    if (is_at_end()) {
        result.errors.push_back({loc, "Unterminated string literal."});
        return Token{TokenType::Error, value, 0.0, loc};
    }
    advance(); // closing '"'
    return Token{TokenType::String, std::move(value), 0.0, loc};
}

TokenType Lexer::classify_keyword(std::string_view text) noexcept {
    if (text == "true") return TokenType::True;
    if (text == "false") return TokenType::False;
    if (text == "nil") return TokenType::Nil;
    if (text == "let") return TokenType::Let;
    if (text == "fn") return TokenType::Fn;
    if (text == "return") return TokenType::Return;
    if (text == "if") return TokenType::If;
    if (text == "else") return TokenType::Else;
    if (text == "while") return TokenType::While;
    if (text == "loop") return TokenType::Loop;
    if (text == "for") return TokenType::For;
    if (text == "in") return TokenType::In;
    if (text == "break") return TokenType::Break;
    if (text == "continue") return TokenType::Continue;
    if (text == "world") return TokenType::World;
    if (text == "gravity") return TokenType::Gravity;
    if (text == "timestep") return TokenType::Timestep;
    if (text == "substeps") return TokenType::Substeps;
    if (text == "iterations") return TokenType::Iterations;
    if (text == "on_step") return TokenType::OnStep;
    if (text == "on_collide") return TokenType::OnCollide;
    if (text == "on_draw") return TokenType::OnDraw;
    if (text == "on_key") return TokenType::OnKey;
    if (text == "on_click") return TokenType::OnClick;
    return TokenType::Identifier;
}

Token Lexer::scan_identifier_or_keyword() {
    const SourceLocation loc{line_, column_};
    const size_t start = cursor_;
    while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') advance();
    std::string_view text = source_.substr(start, cursor_ - start);
    TokenType type = classify_keyword(text);
    return Token{type, std::string(text), 0.0, loc};
}

LexResult Lexer::tokenize() {
    LexResult result;
    while (true) {
        skip_whitespace_and_comments();
        const SourceLocation loc{line_, column_};
        if (is_at_end()) {
            result.tokens.push_back(Token{TokenType::Eof, "", 0.0, loc});
            break;
        }
        const char c = peek();
        if (std::isdigit(static_cast<unsigned char>(c))) {
            result.tokens.push_back(scan_number());
            continue;
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            result.tokens.push_back(scan_identifier_or_keyword());
            continue;
        }
        if (c == '"') {
            result.tokens.push_back(scan_string(result));
            continue;
        }

        advance();
        switch (c) {
            case '(': result.tokens.push_back({TokenType::LParen, "(", 0.0, loc}); break;
            case ')': result.tokens.push_back({TokenType::RParen, ")", 0.0, loc}); break;
            case '{': result.tokens.push_back({TokenType::LBrace, "{", 0.0, loc}); break;
            case '}': result.tokens.push_back({TokenType::RBrace, "}", 0.0, loc}); break;
            case '[': result.tokens.push_back({TokenType::LBracket, "[", 0.0, loc}); break;
            case ']': result.tokens.push_back({TokenType::RBracket, "]", 0.0, loc}); break;
            case ',': result.tokens.push_back({TokenType::Comma, ",", 0.0, loc}); break;
            case ':': result.tokens.push_back({TokenType::Colon, ":", 0.0, loc}); break;
            case '.': result.tokens.push_back({TokenType::Dot, ".", 0.0, loc}); break;
            case ';': result.tokens.push_back({TokenType::Semicolon, ";", 0.0, loc}); break;
            case '%': result.tokens.push_back({TokenType::Percent, "%", 0.0, loc}); break;
            case '+':
                result.tokens.push_back(match('=') ? Token{TokenType::PlusEqual, "+=", 0.0, loc}
                                                   : Token{TokenType::Plus, "+", 0.0, loc});
                break;
            case '-':
                result.tokens.push_back(match('=') ? Token{TokenType::MinusEqual, "-=", 0.0, loc}
                                                   : Token{TokenType::Minus, "-", 0.0, loc});
                break;
            case '*':
                result.tokens.push_back(match('=') ? Token{TokenType::StarEqual, "*=", 0.0, loc}
                                                   : Token{TokenType::Star, "*", 0.0, loc});
                break;
            case '/':
                result.tokens.push_back(match('=') ? Token{TokenType::SlashEqual, "/=", 0.0, loc}
                                                   : Token{TokenType::Slash, "/", 0.0, loc});
                break;
            case '=':
                result.tokens.push_back(match('=') ? Token{TokenType::EqualEqual, "==", 0.0, loc}
                                                   : Token{TokenType::Equal, "=", 0.0, loc});
                break;
            case '!':
                result.tokens.push_back(match('=') ? Token{TokenType::BangEqual, "!=", 0.0, loc}
                                                   : Token{TokenType::Bang, "!", 0.0, loc});
                break;
            case '<':
                result.tokens.push_back(match('=') ? Token{TokenType::LessEqual, "<=", 0.0, loc}
                                                   : Token{TokenType::Less, "<", 0.0, loc});
                break;
            case '>':
                result.tokens.push_back(match('=') ? Token{TokenType::GreaterEqual, ">=", 0.0, loc}
                                                   : Token{TokenType::Greater, ">", 0.0, loc});
                break;
            case '&':
                if (match('&')) result.tokens.push_back({TokenType::AmpAmp, "&&", 0.0, loc});
                else result.errors.push_back({loc, "Unexpected '&'. Did you mean '&&'?"});
                break;
            case '|':
                if (match('|')) result.tokens.push_back({TokenType::PipePipe, "||", 0.0, loc});
                else result.errors.push_back({loc, "Unexpected '|'. Did you mean '||'?"});
                break;
            default:
                result.errors.push_back({loc, std::string("Unexpected character: '") + c + "'"});
                break;
        }
    }
    return result;
}

} // namespace gravion
