#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace swift2ftlc {

enum class TokenKind : std::uint8_t {
    Eof,
    Error,

    // Identifiers & keywords
    Ident,
    BacktickIdent,
    DollarIdent,   // $0, $1, $binding
    PoundIdent,    // #if, #else, #endif, #available, #file, #expect, ...

    // Literals
    IntLit,
    FloatLit,
    StringStart,   // opening " or """ or #"
    StringSegment, // literal text chunk inside string
    InterpStart,   // \(
    InterpEnd,     // matching ) of \(
    StringEnd,     // closing " or """ or "#
    RegexLit,      // #/.../#

    // Delimiters
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Colon,
    Semicolon,
    Dot,
    At,
    Backslash,
    Underscore,

    // Punctuation / Operators
    Arrow,         // ->
    Ellipsis,      // ...
    HalfOpen,      // ..<
    Equal,         // =
    Question,      // ?
    Bang,          // !
    LAngle,        // <
    RAngle,        // >
    Amp,           // &
    Pipe,          // |
    Operator,      // ==, !=, <=, >=, &&, ||, +, -, *, /, %, +=, etc.
};

struct Token {
    std::string_view text;
    std::uint32_t line = 1;
    std::uint32_t col = 1;
    TokenKind kind = TokenKind::Eof;
    bool newline_before = false;
    bool space_before = false;
    bool space_after = false;

    bool is(TokenKind k) const { return kind == k; }
    bool is_kw(std::string_view kw) const {
        return kind == TokenKind::Ident && text == kw;
    }
    bool is_pound(std::string_view kw) const {
        return kind == TokenKind::PoundIdent && text == kw;
    }
    bool is_op(std::string_view op) const {
        return (kind == TokenKind::Operator || kind == TokenKind::Equal ||
                kind == TokenKind::LAngle || kind == TokenKind::RAngle ||
                kind == TokenKind::Amp || kind == TokenKind::Pipe ||
                kind == TokenKind::Question || kind == TokenKind::Bang ||
                kind == TokenKind::Ellipsis || kind == TokenKind::HalfOpen) &&
               text == op;
    }
};

struct LexResult {
    std::vector<Token> tokens;
    std::vector<std::unique_ptr<std::string>> arena;
    std::string error;
    std::uint32_t error_line = 0;
};

LexResult lex_swift(const std::string& src);

}  // namespace swift2ftlc
