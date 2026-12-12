#pragma once

#include "gravion/token.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace gravion {

struct LexError {
    SourceLocation loc;
    std::string message;
};

struct LexResult {
    std::vector<Token> tokens;
    std::vector<LexError> errors;
    [[nodiscard]] bool ok() const noexcept { return errors.empty(); }
};

class Lexer {
public:
    explicit Lexer(std::string_view source);

    [[nodiscard]] LexResult tokenize();

private:
    std::string_view source_;
    size_t cursor_ = 0;
    uint32_t line_ = 1;
    uint32_t column_ = 1;

    [[nodiscard]] bool is_at_end() const noexcept;
    [[nodiscard]] char peek(size_t offset = 0) const noexcept;
    char advance() noexcept;
    bool match(char expected) noexcept;
    void skip_whitespace_and_comments();

    Token scan_number();
    Token scan_string(LexResult& result);
    Token scan_identifier_or_keyword();
    [[nodiscard]] static TokenType classify_keyword(std::string_view text) noexcept;
};

} // namespace gravion
