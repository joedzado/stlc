// objc2ftlc — General-purpose Objective-C / Objective-C++ -> C++23 transpiler for FTLC.
// Supports --parse-only (fast corpus validation) and -o <out.cpp> (transpilation).

#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <chrono>
#include <mutex>
#include <pthread.h>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

enum class TokKind : std::uint8_t {
    Eof,
    Preproc,
    Ident,
    AtIdent,
    AtString,
    AtNumber,
    AtLParen,
    AtLBracket,
    AtLBrace,
    String,
    Char,
    Number,
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    Semi,
    Comma,
    Colon,
    ColonColon,
    Question,
    Dot,
    Arrow,
    Ellipsis,
    Caret,
    Star,
    Amp,
    Plus,
    Minus,
    Slash,
    Percent,
    Tilde,
    Bang,
    Pipe,
    Assign,
    LT,
    GT,
    Op,
    At,
};

struct Token {
    TokKind kind = TokKind::Eof;
    std::uint32_t trivia_start = 0;
    std::uint32_t offset = 0;
    std::uint32_t length = 0;
    std::uint32_t line = 1;
    std::uint32_t col = 1;
};

struct Error {
    std::uint32_t line = 1;
    std::uint32_t col = 1;
    std::string msg;
};

inline bool is_ident_start(unsigned char c) {
    return std::isalpha(c) || c == '_' || c == '$' || c >= 0x80;
}

inline bool is_ident_cont(unsigned char c) {
    return std::isalnum(c) || c == '_' || c == '$' || c >= 0x80;
}

struct Lexer {
    std::string_view src;
    std::size_t pos = 0;
    Error err;
    std::uint32_t line = 1;
    std::uint32_t col = 1;
    bool at_line_start = true;
    bool has_err = false;

    void set_error(std::uint32_t l, std::uint32_t c, std::string m) {
        if (!has_err) {
            has_err = true;
            err = {l, c, std::move(m)};
        }
    }

    char peek(std::size_t ahead = 0) const {
        return pos + ahead < src.size() ? src[pos + ahead] : '\0';
    }

    char advance() {
        char c = src[pos++];
        if (c == '\n') {
            ++line;
            col = 1;
            at_line_start = true;
        } else {
            ++col;
            if (c != ' ' && c != '\t' && c != '\r') at_line_start = false;
        }
        return c;
    }

    void skip_quoted(char quote, std::uint32_t start_line, std::uint32_t start_col) {
        advance();  // opening quote
        while (pos < src.size()) {
            char c = peek();
            if (c == '\\') {
                advance();
                if (pos < src.size()) advance();
            } else if (c == quote) {
                advance();
                return;
            } else if (c == '\n' && quote == '"') {
                set_error(start_line, start_col, "unterminated string literal");
                return;
            } else {
                advance();
            }
        }
        set_error(start_line, start_col, quote == '"' ? "unterminated string literal" : "unterminated char literal");
    }

    void skip_raw_string(std::uint32_t start_line, std::uint32_t start_col) {
        // pos points at '"' after R
        advance();  // '"'
        std::size_t dstart = pos;
        while (pos < src.size() && peek() != '(' && peek() != '\n') advance();
        if (pos >= src.size() || peek() != '(') {
            set_error(start_line, start_col, "malformed raw string literal");
            return;
        }
        std::string_view delim = src.substr(dstart, pos - dstart);
        advance();  // '('
        while (pos < src.size()) {
            if (peek() == ')') {
                advance();
                if (pos + delim.size() < src.size() &&
                    src.substr(pos, delim.size()) == delim &&
                    src[pos + delim.size()] == '"') {
                    for (std::size_t k = 0; k <= delim.size(); ++k) advance();
                    return;
                }
            } else {
                advance();
            }
        }
        set_error(start_line, start_col, "unterminated raw string literal");
    }

    void skip_number() {
        if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X' || peek(1) == 'b' || peek(1) == 'B')) {
            advance();
            advance();
        }
        while (pos < src.size()) {
            unsigned char c = static_cast<unsigned char>(peek());
            if (std::isalnum(c) || c == '_' || c == '.') {
                if ((c == 'e' || c == 'E' || c == 'p' || c == 'P') && (peek(1) == '+' || peek(1) == '-')) {
                    advance();
                    advance();
                } else {
                    advance();
                }
            } else if (c == '\'' && std::isalnum(static_cast<unsigned char>(peek(1)))) {
                advance();
            } else {
                break;
            }
        }
    }

    bool tokenize(std::vector<Token>& out) {
        out.clear();
        out.reserve(src.size() / 4 + 16);

        while (pos < src.size() && !has_err) {
            std::uint32_t trivia_start = static_cast<std::uint32_t>(pos);

            // Skip whitespace and comments
            while (pos < src.size()) {
                char c = peek();
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v') {
                    advance();
                } else if (c == '/' && peek(1) == '/') {
                    while (pos < src.size() && peek() != '\n') {
                        if (peek() == '\\' && peek(1) == '\n') {
                            advance();
                            advance();
                        } else if (peek() == '\\' && peek(1) == '\r' && peek(2) == '\n') {
                            advance();
                            advance();
                            advance();
                        } else {
                            advance();
                        }
                    }
                } else if (c == '/' && peek(1) == '*') {
                    std::uint32_t cl = line, cc = col;
                    advance();
                    advance();
                    bool closed = false;
                    while (pos < src.size()) {
                        if (peek() == '*' && peek(1) == '/') {
                            advance();
                            advance();
                            closed = true;
                            break;
                        }
                        advance();
                    }
                    if (!closed) {
                        set_error(cl, cc, "unterminated block comment");
                        return false;
                    }
                } else {
                    break;
                }
            }

            if (pos >= src.size() || has_err) break;

            std::uint32_t tok_off = static_cast<std::uint32_t>(pos);
            std::uint32_t tok_line = line;
            std::uint32_t tok_col = col;
            char c = peek();

            // Preprocessor directive at line start
            if (c == '#' && at_line_start) {
                while (pos < src.size()) {
                    char ch = peek();
                    if (ch == '\n') break;
                    if (ch == '\\' && peek(1) == '\n') {
                        advance();
                        advance();
                    } else if (ch == '\\' && peek(1) == '\r' && peek(2) == '\n') {
                        advance();
                        advance();
                        advance();
                    } else if (ch == '/' && peek(1) == '*') {
                        std::uint32_t cl = line, cc = col;
                        advance();
                        advance();
                        bool closed = false;
                        while (pos < src.size()) {
                            if (peek() == '*' && peek(1) == '/') {
                                advance();
                                advance();
                                closed = true;
                                break;
                            }
                            advance();
                        }
                        if (!closed) {
                            set_error(cl, cc, "unterminated block comment in preprocessor directive");
                            return false;
                        }
                    } else if (ch == '/' && peek(1) == '/') {
                        while (pos < src.size() && peek() != '\n') advance();
                        break;
                    } else {
                        advance();
                    }
                }
                std::string_view dir = src.substr(tok_off, pos - tok_off);
                // Check for `#if 0` dead-code block so unbalanced braces inside `#if 0 ... #endif` don't break parsing
                auto is_if0 = [](std::string_view d) -> bool {
                    std::size_t k = 1;
                    while (k < d.size() && (d[k] == ' ' || d[k] == '\t')) ++k;
                    if (d.substr(k, 2) != "if") return false;
                    k += 2;
                    if (k >= d.size() || (d[k] != ' ' && d[k] != '\t')) return false;
                    while (k < d.size() && (d[k] == ' ' || d[k] == '\t')) ++k;
                    if (k >= d.size() || d[k] != '0') return false;
                    ++k;
                    while (k < d.size() && (d[k] == ' ' || d[k] == '\t' || d[k] == '\r')) ++k;
                    return k == d.size() || (k + 1 < d.size() && d[k] == '/' && (d[k + 1] == '/' || d[k + 1] == '*'));
                };
                if (is_if0(dir)) {
                    int depth = 1;
                    while (pos < src.size() && depth > 0) {
                        if (peek() == '\n') {
                            advance();
                            // Check if next line starts with `#`
                            std::size_t scan = pos;
                            while (scan < src.size() && (src[scan] == ' ' || src[scan] == '\t')) ++scan;
                            if (scan < src.size() && src[scan] == '#') {
                                ++scan;
                                while (scan < src.size() && (src[scan] == ' ' || src[scan] == '\t')) ++scan;
                                std::size_t wstart = scan;
                                while (scan < src.size() && std::isalpha(static_cast<unsigned char>(src[scan]))) ++scan;
                                std::string_view kw = src.substr(wstart, scan - wstart);
                                if (kw == "if" || kw == "ifdef" || kw == "ifndef") {
                                    ++depth;
                                } else if (kw == "endif") {
                                    --depth;
                                    if (depth == 0) {
                                        while (pos < src.size() && peek() != '\n') advance();
                                        break;
                                    }
                                } else if ((kw == "else" || kw == "elif") && depth == 1) {
                                    // Stop before #else/#elif so the live branch is tokenized normally
                                    break;
                                }
                            }
                        } else {
                            advance();
                        }
                    }
                }
                out.push_back({TokKind::Preproc, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            // Objective-C @ constructs (allow whitespace between `@` and `(`, `[`, `{`)
            if (c == '@') {
                advance();
                std::size_t saved_pos = pos;
                std::uint32_t saved_line = line;
                std::uint32_t saved_col = col;
                while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\n' || src[pos] == '\r')) advance();
                char n = peek();
                if (n == '(') {
                    advance();
                    out.push_back({TokKind::AtLParen, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                    continue;
                } else if (n == '[') {
                    advance();
                    out.push_back({TokKind::AtLBracket, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                    continue;
                } else if (n == '{') {
                    advance();
                    out.push_back({TokKind::AtLBrace, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                    continue;
                }
                pos = saved_pos;
                line = saved_line;
                col = saved_col;
                n = peek();
                if (n == '"') {
                    skip_quoted('"', tok_line, tok_col);
                    out.push_back({TokKind::AtString, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (n == 'R' && peek(1) == '"') {
                    advance();  // 'R'
                    skip_raw_string(tok_line, tok_col);
                    out.push_back({TokKind::AtString, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (n == '\'') {
                    skip_quoted('\'', tok_line, tok_col);
                    out.push_back({TokKind::AtNumber, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (std::isdigit(static_cast<unsigned char>(n)) ||
                           (n == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) ||
                           ((n == '-' || n == '+') && (std::isdigit(static_cast<unsigned char>(peek(1))) || (peek(1) == '.' && std::isdigit(static_cast<unsigned char>(peek(2))))))) {
                    if (n == '-' || n == '+') advance();
                    if (peek() == '.') advance();
                    skip_number();
                    out.push_back({TokKind::AtNumber, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (is_ident_start(static_cast<unsigned char>(n))) {
                    while (pos < src.size() && is_ident_cont(static_cast<unsigned char>(peek()))) advance();
                    out.push_back({TokKind::AtIdent, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else {
                    out.push_back({TokKind::At, trivia_start, tok_off, 1, tok_line, tok_col});
                }
                continue;
            }

            // Raw strings and prefixed strings/chars: R"...", u8"...", u8R"...", L"...", u"...", U"...", L'...'
            if ((c == 'R' && peek(1) == '"') ||
                ((c == 'L' || c == 'u' || c == 'U') && (peek(1) == '"' || peek(1) == '\'' || (peek(1) == 'R' && peek(2) == '"'))) ||
                (c == 'u' && peek(1) == '8' && (peek(2) == '"' || peek(2) == '\'' || (peek(2) == 'R' && peek(3) == '"')))) {
                bool is_raw = false;
                bool is_char = false;
                if (c == 'u' && peek(1) == '8') {
                    advance();
                    advance();
                } else if (c != 'R') {
                    advance();
                }
                if (peek() == 'R' && peek(1) == '"') {
                    advance();
                    is_raw = true;
                }
                if (is_raw) {
                    skip_raw_string(tok_line, tok_col);
                } else if (peek() == '\'') {
                    is_char = true;
                    skip_quoted('\'', tok_line, tok_col);
                } else {
                    skip_quoted('"', tok_line, tok_col);
                }
                out.push_back({is_char ? TokKind::Char : TokKind::String, trivia_start, tok_off,
                               static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            if (c == '"') {
                skip_quoted('"', tok_line, tok_col);
                out.push_back({TokKind::String, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            if (c == '\'') {
                skip_quoted('\'', tok_line, tok_col);
                out.push_back({TokKind::Char, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(c)) ||
                (c == '.' && std::isdigit(static_cast<unsigned char>(peek(1))))) {
                skip_number();
                out.push_back({TokKind::Number, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            if (is_ident_start(static_cast<unsigned char>(c))) {
                while (pos < src.size() && is_ident_cont(static_cast<unsigned char>(peek()))) advance();
                if (std::string_view(src.data() + tok_off, pos - tok_off) == "RTC_OBJC_TYPE") {
                    std::size_t save_p = pos;
                    std::uint32_t save_l = line, save_c = col;
                    auto skip_ws = [&]() { while (pos < src.size() && std::isspace(static_cast<unsigned char>(peek()))) advance(); };
                    skip_ws();
                    if (peek() == '(') {
                        advance();
                        skip_ws();
                        std::uint32_t inner_off = static_cast<std::uint32_t>(pos);
                        std::uint32_t inner_line = line, inner_col = col;
                        if (is_ident_start(static_cast<unsigned char>(peek()))) {
                            while (pos < src.size() && is_ident_cont(static_cast<unsigned char>(peek()))) advance();
                            std::uint32_t inner_len = static_cast<std::uint32_t>(pos - inner_off);
                            skip_ws();
                            if (peek() == ')') {
                                advance();
                                // Keep `inner_off` as trivia_start so `"RTC_OBJC_TYPE("` is not re-emitted as leading trivia
                                out.push_back({TokKind::Ident, inner_off, inner_off, inner_len, inner_line, inner_col});
                                continue;
                            }
                        }
                    }
                    pos = save_p; line = save_l; col = save_c;
                }
                out.push_back({TokKind::Ident, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                continue;
            }

            // Punctuation & operators
            auto emit_tok = [&](TokKind k, std::size_t n) {
                for (std::size_t i = 0; i < n; ++i) advance();
                out.push_back({k, trivia_start, tok_off, static_cast<std::uint32_t>(n), tok_line, tok_col});
            };

            char c1 = peek(1);
            char c2 = peek(2);
            switch (c) {
                case '(': emit_tok(TokKind::LParen, 1); break;
                case ')': emit_tok(TokKind::RParen, 1); break;
                case '[': emit_tok(TokKind::LBracket, 1); break;
                case ']': emit_tok(TokKind::RBracket, 1); break;
                case '{': emit_tok(TokKind::LBrace, 1); break;
                case '}': emit_tok(TokKind::RBrace, 1); break;
                case ';': emit_tok(TokKind::Semi, 1); break;
                case ',': emit_tok(TokKind::Comma, 1); break;
                case '?': emit_tok(TokKind::Question, 1); break;
                case '~': emit_tok(TokKind::Tilde, 1); break;
                case ':':
                    if (c1 == ':') emit_tok(TokKind::ColonColon, 2);
                    else emit_tok(TokKind::Colon, 1);
                    break;
                case '.':
                    if (c1 == '.' && c2 == '.') emit_tok(TokKind::Ellipsis, 3);
                    else if (c1 == '*') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Dot, 1);
                    break;
                case '-':
                    if (c1 == '>' && c2 == '*') emit_tok(TokKind::Op, 3);
                    else if (c1 == '>') emit_tok(TokKind::Arrow, 2);
                    else if (c1 == '-' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Minus, 1);
                    break;
                case '+':
                    if (c1 == '+' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Plus, 1);
                    break;
                case '*':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Star, 1);
                    break;
                case '/':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Slash, 1);
                    break;
                case '%':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Percent, 1);
                    break;
                case '^':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Caret, 1);
                    break;
                case '&':
                    if (c1 == '&' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Amp, 1);
                    break;
                case '|':
                    if (c1 == '|' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Pipe, 1);
                    break;
                case '!':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Bang, 1);
                    break;
                case '=':
                    if (c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Assign, 1);
                    break;
                case '<':
                    if (c1 == '=' && c2 == '>') emit_tok(TokKind::Op, 3);
                    else if (c1 == '<' && c2 == '=') emit_tok(TokKind::Op, 3);
                    else if (c1 == '<' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::LT, 1);
                    break;
                case '>':
                    if (c1 == '>' && c2 == '=') emit_tok(TokKind::Op, 3);
                    else if (c1 == '>' || c1 == '=') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::GT, 1);
                    break;
                case '#':
                    if (c1 == '#') emit_tok(TokKind::Op, 2);
                    else emit_tok(TokKind::Op, 1);
                    break;
                default:
                    emit_tok(TokKind::Op, 1);
                    break;
            }
        }

        std::uint32_t end_off = static_cast<std::uint32_t>(src.size());
        std::uint32_t eof_trivia = out.empty() ? 0U : (out.back().offset + out.back().length);
        out.push_back({TokKind::Eof, eof_trivia, end_off, 0, line, col});
        return !has_err;
    }
};

struct FrameworkInfo {
    const char* name;
    const char* header;
    const char* dylib;
};

constexpr FrameworkInfo kKnownFrameworks[] = {
    {"CoreFoundation", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"},
    {"Foundation", "fw/Cocoa.hpp", "/System/Library/Frameworks/Foundation.framework/Foundation"},
    {"Cocoa", "fw/Cocoa.hpp", "/System/Library/Frameworks/Cocoa.framework/Cocoa"},
    {"AppKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/AppKit.framework/AppKit"},
    {"CoreGraphics", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"},
    {"CoreText", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreText.framework/CoreText"},
    {"ImageIO", "fw/Cocoa.hpp", "/System/Library/Frameworks/ImageIO.framework/ImageIO"},
    {"QuartzCore", "fw/Cocoa.hpp", "/System/Library/Frameworks/QuartzCore.framework/QuartzCore"},
    {"Quartz", "fw/Cocoa.hpp", "/System/Library/Frameworks/Quartz.framework/Quartz"},
    {"Metal", "fw/Cocoa.hpp", "/System/Library/Frameworks/Metal.framework/Metal"},
    {"MetalKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/MetalKit.framework/MetalKit"},
    {"WebKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/WebKit.framework/WebKit"},
    {"CoreData", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreData.framework/CoreData"},
    {"Security", "fw/Cocoa.hpp", "/System/Library/Frameworks/Security.framework/Security"},
    {"Carbon", "fw/Cocoa.hpp", "/System/Library/Frameworks/Carbon.framework/Carbon"},
    {"UniformTypeIdentifiers", "fw/Cocoa.hpp", "/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers"},
    {"UserNotifications", "fw/Cocoa.hpp", "/System/Library/Frameworks/UserNotifications.framework/UserNotifications"},
    {"OpenDirectory", "fw/Cocoa.hpp", "/System/Library/Frameworks/OpenDirectory.framework/OpenDirectory"},
    {"SystemConfiguration", "fw/Cocoa.hpp", "/System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration"},
    {"IOKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/IOKit.framework/IOKit"},
    {"CoreVideo", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreVideo.framework/CoreVideo"},
    {"CoreImage", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreImage.framework/CoreImage"},
    {"CoreServices", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreServices.framework/CoreServices"},
    {"ApplicationServices", "fw/Cocoa.hpp", "/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices"},
    {"NaturalLanguage", "fw/Cocoa.hpp", "/System/Library/Frameworks/NaturalLanguage.framework/NaturalLanguage"},
    {"ScriptingBridge", "fw/Cocoa.hpp", "/System/Library/Frameworks/ScriptingBridge.framework/ScriptingBridge"},
    {"AVFoundation", "fw/Cocoa.hpp", "/System/Library/Frameworks/AVFoundation.framework/AVFoundation"},
    {"AVKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/AVKit.framework/AVKit"},
    {"AudioToolbox", "fw/Cocoa.hpp", "/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox"},
    {"UIKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/UIKit.framework/UIKit"},
    {"UIKitCore", "fw/Cocoa.hpp", "/System/Library/Frameworks/UIKit.framework/UIKit"},
    {"MobileCoreServices", "fw/Cocoa.hpp", "/System/Library/Frameworks/MobileCoreServices.framework/MobileCoreServices"},
    {"Photos", "fw/Cocoa.hpp", "/System/Library/Frameworks/Photos.framework/Photos"},
    {"PhotosUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/PhotosUI.framework/PhotosUI"},
    {"CallKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/CallKit.framework/CallKit"},
    {"Contacts", "fw/Cocoa.hpp", "/System/Library/Frameworks/Contacts.framework/Contacts"},
    {"ContactsUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/ContactsUI.framework/ContactsUI"},
    {"CoreLocation", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreLocation.framework/CoreLocation"},
    {"CoreMotion", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreMotion.framework/CoreMotion"},
    {"CoreTelephony", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreTelephony.framework/CoreTelephony"},
    {"CoreAudio", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreAudio.framework/CoreAudio"},
    {"CoreMedia", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreMedia.framework/CoreMedia"},
    {"CoreHaptics", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreHaptics.framework/CoreHaptics"},
    {"CFNetwork", "fw/Cocoa.hpp", "/System/Library/Frameworks/CFNetwork.framework/CFNetwork"},
    {"MapKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/MapKit.framework/MapKit"},
    {"MediaPlayer", "fw/Cocoa.hpp", "/System/Library/Frameworks/MediaPlayer.framework/MediaPlayer"},
    {"MessageUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/MessageUI.framework/MessageUI"},
    {"LocalAuthentication", "fw/Cocoa.hpp", "/System/Library/Frameworks/LocalAuthentication.framework/LocalAuthentication"},
    {"Intents", "fw/Cocoa.hpp", "/System/Library/Frameworks/Intents.framework/Intents"},
    {"SafariServices", "fw/Cocoa.hpp", "/System/Library/Frameworks/SafariServices.framework/SafariServices"},
    {"StoreKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/StoreKit.framework/StoreKit"},
    {"VideoToolbox", "fw/Cocoa.hpp", "/System/Library/Frameworks/VideoToolbox.framework/VideoToolbox"},
    {"Vision", "fw/Cocoa.hpp", "/System/Library/Frameworks/Vision.framework/Vision"},
    {"WatchConnectivity", "fw/Cocoa.hpp", "/System/Library/Frameworks/WatchConnectivity.framework/WatchConnectivity"},
    {"WidgetKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/WidgetKit.framework/WidgetKit"},
    {"Accelerate", "fw/Cocoa.hpp", "/System/Library/Frameworks/Accelerate.framework/Accelerate"},
    {"OpenGLES", "fw/OpenGLES.hpp", "/System/Library/Frameworks/OpenGLES.framework/OpenGLES"},
    {"GLKit", "fw/OpenGLES.hpp", "/System/Library/Frameworks/GLKit.framework/GLKit"},
    {"SceneKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/SceneKit.framework/SceneKit"},
    {"SpriteKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/SpriteKit.framework/SpriteKit"},
    {"ARKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/ARKit.framework/ARKit"},
    {"AuthenticationServices", "fw/Cocoa.hpp", "/System/Library/Frameworks/AuthenticationServices.framework/AuthenticationServices"},
    {"BackgroundTasks", "fw/Cocoa.hpp", "/System/Library/Frameworks/BackgroundTasks.framework/BackgroundTasks"},
    {"CarPlay", "fw/Cocoa.hpp", "/System/Library/Frameworks/CarPlay.framework/CarPlay"},
    {"CloudKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/CloudKit.framework/CloudKit"},
    {"Combine", "fw/Cocoa.hpp", "/System/Library/Frameworks/Combine.framework/Combine"},
    {"CoreBluetooth", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreBluetooth.framework/CoreBluetooth"},
    {"CoreML", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreML.framework/CoreML"},
    {"CoreNFC", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreNFC.framework/CoreNFC"},
    {"CoreSpotlight", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreSpotlight.framework/CoreSpotlight"},
    {"CryptoKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/CryptoKit.framework/CryptoKit"},
    {"DeviceCheck", "fw/Cocoa.hpp", "/System/Library/Frameworks/DeviceCheck.framework/DeviceCheck"},
    {"EventKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/EventKit.framework/EventKit"},
    {"FileProvider", "fw/Cocoa.hpp", "/System/Library/Frameworks/FileProvider.framework/FileProvider"},
    {"GameController", "fw/Cocoa.hpp", "/System/Library/Frameworks/GameController.framework/GameController"},
    {"GroupActivities", "fw/Cocoa.hpp", "/System/Library/Frameworks/GroupActivities.framework/GroupActivities"},
    {"HealthKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/HealthKit.framework/HealthKit"},
    {"HomeKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/HomeKit.framework/HomeKit"},
    {"LinkPresentation", "fw/Cocoa.hpp", "/System/Library/Frameworks/LinkPresentation.framework/LinkPresentation"},
    {"MetricKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/MetricKit.framework/MetricKit"},
    {"MultipeerConnectivity", "fw/Cocoa.hpp", "/System/Library/Frameworks/MultipeerConnectivity.framework/MultipeerConnectivity"},
    {"Network", "fw/Cocoa.hpp", "/System/Library/Frameworks/Network.framework/Network"},
    {"NetworkExtension", "fw/Cocoa.hpp", "/System/Library/Frameworks/NetworkExtension.framework/NetworkExtension"},
    {"PassKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/PassKit.framework/PassKit"},
    {"PDFKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/PDFKit.framework/PDFKit"},
    {"PencilKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/PencilKit.framework/PencilKit"},
    {"PushKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/PushKit.framework/PushKit"},
    {"QuickLook", "fw/Cocoa.hpp", "/System/Library/Frameworks/QuickLook.framework/QuickLook"},
    {"ReplayKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/ReplayKit.framework/ReplayKit"},
    {"SwiftUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/SwiftUI.framework/SwiftUI"},
    {"UserNotificationsUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/UserNotificationsUI.framework/UserNotificationsUI"},
    {"MetalPerformanceShaders", "fw/Cocoa.hpp", "/System/Library/Frameworks/MetalPerformanceShaders.framework/MetalPerformanceShaders"},
    {"MetalPerformanceShadersGraph", "fw/Cocoa.hpp", "/System/Library/Frameworks/MetalPerformanceShadersGraph.framework/MetalPerformanceShadersGraph"},
    {"OSLog", "fw/Cocoa.hpp", "/System/Library/Frameworks/OSLog.framework/OSLog"},
    {"Speech", "fw/Cocoa.hpp", "/System/Library/Frameworks/Speech.framework/Speech"},
    {"AdSupport", "fw/Cocoa.hpp", "/System/Library/Frameworks/AdSupport.framework/AdSupport"},
    {"AppTrackingTransparency", "fw/Cocoa.hpp", "/System/Library/Frameworks/AppTrackingTransparency.framework/AppTrackingTransparency"},
    {"AssetsLibrary", "fw/Cocoa.hpp", "/System/Library/Frameworks/AssetsLibrary.framework/AssetsLibrary"},
    {"AddressBook", "fw/Cocoa.hpp", "/System/Library/Frameworks/AddressBook.framework/AddressBook"},
    {"AddressBookUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/AddressBookUI.framework/AddressBookUI"},
    {"ImageCaptureCore", "fw/Cocoa.hpp", "/System/Library/Frameworks/ImageCaptureCore.framework/ImageCaptureCore"},
    {"CoreMIDI", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI"},
    {"ModelIO", "fw/Cocoa.hpp", "/System/Library/Frameworks/ModelIO.framework/ModelIO"},
    {"GameplayKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/GameplayKit.framework/GameplayKit"},
    {"ExternalAccessory", "fw/Cocoa.hpp", "/System/Library/Frameworks/ExternalAccessory.framework/ExternalAccessory"},
    {"CoreAudioKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreAudioKit.framework/CoreAudioKit"},
    {"MediaAccessibility", "fw/Cocoa.hpp", "/System/Library/Frameworks/MediaAccessibility.framework/MediaAccessibility"},
    {"Social", "fw/Cocoa.hpp", "/System/Library/Frameworks/Social.framework/Social"},
    {"Accounts", "fw/Cocoa.hpp", "/System/Library/Frameworks/Accounts.framework/Accounts"},
    {"Twitter", "fw/Cocoa.hpp", "/System/Library/Frameworks/Twitter.framework/Twitter"},
    {"PushToTalk", "fw/Cocoa.hpp", "/System/Library/Frameworks/PushToTalk.framework/PushToTalk"},
    {"LiveCommunicationKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/LiveCommunicationKit.framework/LiveCommunicationKit"},
    {"ActivityKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/ActivityKit.framework/ActivityKit"},
    {"AppIntents", "fw/Cocoa.hpp", "/System/Library/Frameworks/AppIntents.framework/AppIntents"},
    {"VisionKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/VisionKit.framework/VisionKit"},
    {"Translation", "fw/Cocoa.hpp", "/System/Library/Frameworks/Translation.framework/Translation"},
    {"ShazamKit", "fw/Cocoa.hpp", "/System/Library/Frameworks/ShazamKit.framework/ShazamKit"},
    {"SoundAnalysis", "fw/Cocoa.hpp", "/System/Library/Frameworks/SoundAnalysis.framework/SoundAnalysis"},
    {"PhotosUI", "fw/Cocoa.hpp", "/System/Library/Frameworks/PhotosUI.framework/PhotosUI"},
    {"CoreAudioTypes", "fw/Cocoa.hpp", "/System/Library/Frameworks/CoreAudioTypes.framework/CoreAudioTypes"},
    {"IOSurface", "fw/Cocoa.hpp", "/System/Library/Frameworks/IOSurface.framework/IOSurface"},
    {"MetalFX", "fw/Cocoa.hpp", "/System/Library/Frameworks/MetalFX.framework/MetalFX"},
    {"FoundationModels", "fw/Cocoa.hpp", "/System/Library/Frameworks/FoundationModels.framework/FoundationModels"},
    {"Sparkle", "fw/Cocoa.hpp", "@rpath/Sparkle.framework/Sparkle"},
    {"BetterFontPicker", "fw/Cocoa.hpp", "@rpath/BetterFontPicker.framework/BetterFontPicker"},
    {"ColorPicker", "fw/Cocoa.hpp", "@rpath/ColorPicker.framework/ColorPicker"},
    {"SearchableComboListView", "fw/Cocoa.hpp", "@rpath/SearchableComboListView.framework/SearchableComboListView"},
    {"CoreParse", "fw/Cocoa.hpp", "@rpath/CoreParse.framework/CoreParse"},
    {"Highlightr", "fw/Cocoa.hpp", "@rpath/Highlightr.framework/Highlightr"},
    {"NMSSH", "fw/Cocoa.hpp", "@rpath/NMSSH.framework/NMSSH"},
    {"SwiftyMarkdown", "fw/Cocoa.hpp", "@rpath/SwiftyMarkdown.framework/SwiftyMarkdown"},
    {"CommonCrypto", "fw/Cocoa.hpp", "/usr/lib/libSystem.B.dylib"},
};

const FrameworkInfo* lookup_framework(std::string_view fw) {
    for (const auto& info : kKnownFrameworks) {
        if (fw == info.name) return &info;
    }
    return nullptr;
}

bool is_known_apple_prefix(std::string_view name) {
    if (name.size() < 3) return false;
    static constexpr const char* kPrefixes[] = {
        "NS", "CG", "CI", "CT", "CF", "CA", "CV", "CM", "CL", "CN",
        "AV", "VN", "ML", "MT", "UI", "WK", "SC", "SK", "SN", "UN",
        "UT", "EK", "MK", "PH", "GL", "AU", "IO", "OS", "NW", "NE",
        "GC", "GK", "HM", "IN", "LA", "PK", "SF", "AS", "AR", "CH",
        "CK", "CS", "DC", "FP", "FS", "MP", "MX", "NL", "QL", "RP",
        "SS", "TV", "VS", "XC",
    };
    std::string_view p = name.substr(0, 2);
    for (const char* kp : kPrefixes) {
        if (p == kp && std::isupper(static_cast<unsigned char>(name[2]))) return true;
    }
    return false;
}

bool is_objc_qualifier(std::string_view s) {
    return s == "__strong" || s == "__weak" || s == "__unsafe_unretained" ||
           s == "__autoreleasing" || s == "_Nonnull" || s == "_Nullable" ||
           s == "_Null_unspecified" || s == "__kindof" || s == "__nonnull" ||
           s == "__nullable" || s == "__null_unspecified" || s == "NS_NOESCAPE" || s == "CF_NOESCAPE";
}

bool is_non_receiver_keyword(std::string_view s) {
    return s == "return" || s == "throw" || s == "case" || s == "else" ||
           s == "do" || s == "new" || s == "delete" || s == "sizeof" ||
           s == "alignof" || s == "typeof" || s == "__typeof__" ||
           s == "const" || s == "volatile" || s == "restrict" || s == "static" ||
           s == "unsigned" || s == "signed" || s == "long" || s == "short" ||
           s == "struct" || s == "enum" || s == "union" ||
           s == "typename" || s == "and" || s == "or" || s == "not" ||
           s == "xor" || s == "bitand" || s == "bitor" || s == "compl" ||
           s == "not_eq" || s == "co_await" || s == "co_return" || s == "co_yield";
}

bool read_file_all(const std::string& path, std::string& out);

// Name anonymous `typedef union { ... } Foo;` and `typedef struct { ... } Foo;`
// so C++23 cross-TU linkage matches across Obj-C, _inl headers, and Swift units.
void name_anon_typedefs(std::string& s, bool allow_union = true) {
    std::size_t pos = 0;
    while (pos < s.size()) {
        std::size_t td = s.find("typedef", pos);
        if (td == std::string::npos) break;
        if (td > 0 && (std::isalnum(static_cast<unsigned char>(s[td - 1])) || s[td - 1] == '_')) {
            pos = td + 7;
            continue;
        }
        std::size_t p = td + 7;
        if (p < s.size() && (std::isalnum(static_cast<unsigned char>(s[p])) || s[p] == '_')) {
            pos = p;
            continue;
        }
        while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p]))) ++p;
        std::size_t kw_len = 0;
        bool is_struct_kw = false;
        if (allow_union && s.compare(p, 5, "union") == 0 && p + 5 < s.size() &&
            !std::isalnum(static_cast<unsigned char>(s[p + 5])) && s[p + 5] != '_') {
            kw_len = 5;
        } else if (s.compare(p, 6, "struct") == 0 && p + 6 < s.size() &&
                   !std::isalnum(static_cast<unsigned char>(s[p + 6])) && s[p + 6] != '_') {
            kw_len = 6;
            is_struct_kw = true;
        } else {
            pos = p;
            continue;
        }
        std::size_t after_kw = p + kw_len;
        std::size_t q = after_kw;
        while (q < s.size() && std::isspace(static_cast<unsigned char>(s[q]))) ++q;
        if (q >= s.size() || s[q] != '{') {
            pos = after_kw;
            continue;
        }
        int depth = 0;
        std::size_t r = q;
        bool in_str = false;
        char quote = 0;
        while (r < s.size()) {
            char c = s[r];
            if (in_str) {
                if (c == '\\' && r + 1 < s.size()) { r += 2; continue; }
                if (c == quote) in_str = false;
                ++r;
                continue;
            }
            if (c == '"' || c == '\'') { in_str = true; quote = c; ++r; continue; }
            if (c == '/' && r + 1 < s.size() && s[r + 1] == '/') {
                while (r < s.size() && s[r] != '\n') ++r;
                continue;
            }
            if (c == '/' && r + 1 < s.size() && s[r + 1] == '*') {
                r += 2;
                while (r + 1 < s.size() && !(s[r] == '*' && s[r + 1] == '/')) ++r;
                if (r + 1 < s.size()) r += 2;
                continue;
            }
            if (c == '{') ++depth;
            else if (c == '}') {
                --depth;
                if (depth == 0) { ++r; break; }
            }
            ++r;
        }
        if (depth != 0) { pos = after_kw; continue; }
        while (r < s.size() && std::isspace(static_cast<unsigned char>(s[r]))) ++r;
        std::size_t id_s = r;
        while (r < s.size() && (std::isalnum(static_cast<unsigned char>(s[r])) || s[r] == '_')) ++r;
        std::size_t id_e = r;
        while (r < s.size() && std::isspace(static_cast<unsigned char>(s[r]))) ++r;
        if (id_e > id_s && r < s.size() && s[r] == ';') {
            std::string tname = s.substr(id_s, id_e - id_s);
            if (is_struct_kw && !s.contains("struct " + tname + ";")) {
                pos = r + 1;
                continue;
            }
            std::string ins = " " + tname;
            s.insert(after_kw, ins);
            pos = r + ins.size() + 1;
        } else {
            pos = after_kw;
        }
    }
}

struct Transpiler {
    std::string_view src;
    const std::vector<Token>& toks;
    Error err;
    const std::unordered_set<std::string>* sdk_classes_ptr = nullptr;
    std::string sdk_dir_str;
    const std::unordered_set<std::string>* project_classes_ptr = nullptr;
    const std::unordered_set<std::string>* project_enum_types_ptr = nullptr;
    const std::unordered_set<std::string>* sdk_extern_ids_ptr = nullptr;
    const std::unordered_map<std::string, std::string>* sdk_selectors_ptr = nullptr;
    const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>* sdk_class_selectors_ptr = nullptr;
    const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>* sdk_class_ret_class_ptr = nullptr;
    const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>* project_class_ret_elem_ptr = nullptr;
    const std::unordered_map<std::string, std::string>* sdk_ret_class_ptr = nullptr;
    const std::unordered_map<std::string, std::vector<std::string>>* project_class_protocols_ptr = nullptr;
    const std::unordered_map<std::string, std::string>* sdk_super_ptr = nullptr;
    const std::unordered_map<std::string, std::string>* header_index_ptr = nullptr;
    const std::unordered_map<std::string, std::string>* header_cache_ptr = nullptr;
    const std::unordered_map<std::string, std::vector<Token>>* header_tok_cache_ptr = nullptr;
    std::string prepend_pch_include;
    bool in_standalone_hdr = false;
    std::unordered_set<std::string> emitted_fw_headers;
    std::vector<std::string> required_frameworks;
    std::unordered_set<std::string> required_fw_set;
    std::unordered_set<std::string> declared_classes;
    std::unordered_set<std::string> nsstring_macros;
    std::unordered_set<std::string> active_macro_params;
    struct FileRegEntry {
        std::string reg_id;
        std::string cls_name;
        std::string super_name;
        bool is_category = false;
    };
    std::vector<FileRegEntry> file_reg_entries;
    bool parse_only = false;
    bool is_objcxx = false;
    bool is_c_source = false;
    bool no_arc = false;
    bool swift_c_decls = false;
    bool has_err = false;
    bool needs_runtime = false;
    std::size_t impl_serial = 0;
    std::unordered_map<std::string, std::string> selector_ret_types;
    static std::string_view lookup_builtin_sel_ret(std::string_view sel) {
        static const std::unordered_map<std::string_view, std::string_view> kBuiltin = {
            {"UTF8String", "const char*"},
            {"fileSystemRepresentation", "const char*"},
            {"characterAtIndex:", "unsigned short"},
            {"count", "unsigned long"},
            {"length", "unsigned long"},
            {"hash", "unsigned long"},
            {"location", "unsigned long"},
            {"indexOfObject:", "unsigned long"},
            {"modifierFlags", "unsigned long"},
            {"compare:", "long"},
            {"type", "long"},
            {"tag", "long"},
            {"state", "long"},
            {"intValue", "int"},
            {"integerValue", "long"},
            {"integerForKey:", "long"},
            {"unsignedIntegerValue", "unsigned long"},
            {"longLongValue", "long long"},
            {"unsignedLongLongValue", "unsigned long long"},
            {"doubleValue", "double"},
            {"doubleForKey:", "double"},
            {"floatValue", "float"},
            {"floatForKey:", "float"},
            {"timestamp", "double"},
            {"timeIntervalSinceNow", "double"},
            {"timeIntervalSinceReferenceDate", "double"},
            {"boolValue", "signed char"},
            {"boolForKey:", "signed char"},
            {"isEqual:", "signed char"},
            {"isEqualToString:", "signed char"},
            {"isKindOfClass:", "signed char"},
            {"isMemberOfClass:", "signed char"},
            {"respondsToSelector:", "signed char"},
            {"conformsToProtocol:", "signed char"},
            {"containsObject:", "signed char"},
            {"frame", "NSRect"},
            {"bounds", "NSRect"},
            {"visibleRect", "NSRect"},
            {"size", "NSSize"},
            {"origin", "NSPoint"},
            {"range", "NSRange"},
            {"rangeOfString:", "NSRange"},
            {"contentInset", "UIEdgeInsets"},
            {"safeAreaInsets", "UIEdgeInsets"},
            {"alignmentRectInsets", "UIEdgeInsets"},
            {"layoutMargins", "UIEdgeInsets"},
            {"capInsets", "UIEdgeInsets"},
            {"scrollIndicatorInsets", "UIEdgeInsets"},
            {"textContainerInset", "UIEdgeInsets"},
            {"imageEdgeInsets", "UIEdgeInsets"},
            {"titleEdgeInsets", "UIEdgeInsets"},
            {"contentEdgeInsets", "UIEdgeInsets"},
            {"insets", "UIEdgeInsets"},
            {"edgeInsets", "UIEdgeInsets"},
            {"adjustedContentInset", "UIEdgeInsets"},
            {"hitTestSlop", "UIEdgeInsets"},
            {"currentTime", "CMTime"},
            {"itemTimeForHostTime:", "CMTime"},
            {"timeRange", "CMTimeRange"},
            {"objectAtIndex:", "::ftlc_objc::id"},
            {"objectForKey:", "::ftlc_objc::id"},
            {"objectAtIndexedSubscript:", "::ftlc_objc::id"},
            {"objectForKeyedSubscript:", "::ftlc_objc::id"},
            {"firstObject", "::ftlc_objc::id"},
            {"lastObject", "::ftlc_objc::id"},
            {"nextObject", "::ftlc_objc::id"},
            {"allObjects", "::ftlc_objc::id"},
            {"allKeys", "::ftlc_objc::id"},
            {"allValues", "::ftlc_objc::id"},
            {"copy", "::ftlc_objc::id"},
            {"mutableCopy", "::ftlc_objc::id"},
            {"stringValue", "::ftlc_objc::id"},
            {"description", "::ftlc_objc::id"},
            {"class", "::ftlc_objc::id"},
            {"superclass", "::ftlc_objc::id"},
            {"self", "::ftlc_objc::id"},
            {"delegate", "::ftlc_objc::id"},
            {"window", "::ftlc_objc::id"},
            {"view", "::ftlc_objc::id"},
            {"superview", "::ftlc_objc::id"},
            {"contentView", "::ftlc_objc::id"},
            {"screen", "::ftlc_objc::id"},
            {"sharedInstance", "::ftlc_objc::id"},
            {"defaultCenter", "::ftlc_objc::id"},
            {"standardUserDefaults", "::ftlc_objc::id"},
            {"mainBundle", "::ftlc_objc::id"},
            {"sharedApplication", "::ftlc_objc::id"},
            {"value", "::ftlc_objc::id"},
            {"identifier", "::ftlc_objc::id"},
            {"target", "::ftlc_objc::id"},
            {"name", "::ftlc_objc::id"},
            {"title", "::ftlc_objc::id"},
            {"label", "::ftlc_objc::id"},
            {"representedObject", "::ftlc_objc::id"},
            {"anyObject", "::ftlc_objc::id"},
            {"key", "::ftlc_objc::id"},
            {"bytes", "::ftlc_objc::AnyVoidPtr"},
            {"mutableBytes", "::ftlc_objc::AnyVoidPtr"},
        };
        auto it = kBuiltin.find(sel);
        return it != kBuiltin.end() ? it->second : std::string_view{};
    }
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret_class;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret_elem;
    std::unordered_set<std::string> void_ret_funcs;
    std::unordered_set<std::string> objc_ret_funcs;
    std::unordered_map<std::string, std::string> struct_objc_fields;
    std::unordered_map<std::string, std::vector<std::string>> struct_type_objc_fields;
    std::unordered_map<std::string, std::string> var_struct_type;
    std::unordered_map<std::string, std::string> objc_method_macros;
    struct FuncMacroDef {
        std::vector<std::string> params;
        std::string body;
    };
    std::unordered_map<std::string, FuncMacroDef> objc_func_method_macros;
    std::unordered_set<std::string> macro_used_idents;
    std::unordered_map<std::string, std::string> objc_ptr_ptr_vars;
    std::unordered_set<std::string> c_void_ptr_vars;
    std::size_t arr_init_serial = 0;
    bool in_goto_func = false;
    struct PreprocSnapshot {
        std::unordered_set<std::string> imported;
        std::unordered_set<std::string> ivar_tags;
        std::unordered_set<std::string> class_aliases;
    };
    std::vector<std::string> include_dirs;
    std::unordered_set<std::string>* imported_headers = nullptr;
    std::vector<PreprocSnapshot> preproc_import_stack;
    std::unordered_map<std::string, std::string> objc_var_class = {{"NSApp", "NSApplication"}};
    std::unordered_map<std::string, std::string> objc_ptr_array_vars;
    std::unordered_map<std::string, std::string> objc_ret_blocks;
    std::unordered_set<std::string> block_typedefs;
    bool is_block_val_type(std::string_view t) const {
        while (!t.empty() && t.front() == ' ') t.remove_prefix(1);
        while (!t.empty() && t.back() == ' ') t.remove_suffix(1);
        if (t.starts_with("const ")) {
            t.remove_prefix(6);
            while (!t.empty() && t.front() == ' ') t.remove_prefix(1);
        }
        if (t.ends_with("*") || t.ends_with("&") || t.ends_with("]")) return false;
        if (t.starts_with("::ftlc_objc::Block<")) return true;
        if (t == "dispatch_block_t" || t == "NSComparator") return true;
        return block_typedefs.contains(std::string(t));
    }
    std::unordered_map<std::string, std::string> pending_param_var_class;
    std::unordered_set<std::string> emitted_class_aliases;
    std::unordered_set<std::string> emitted_ivar_tags;
    std::unordered_set<std::string> typedef_names;
    std::string current_impl_class;
    std::unordered_set<std::string> current_generic_params;
    std::unordered_map<std::string, std::string> class_super;
    std::unordered_map<std::string, std::string> class_alias_macros;
    std::unordered_map<std::string, std::vector<std::string>> class_protocols;
    std::unordered_map<std::string, std::unordered_set<std::string>> class_generic_params;
    std::unordered_map<std::string, std::string> selector_ret_class;
    std::unordered_map<std::string, std::vector<std::string>> selector_param_types;
    void record_sel_float_params(const std::string& sel, const std::vector<std::string>& pts) {
        bool any_fp = false;
        for (const auto& p : pts) if (p == "double" || p == "float") { any_fp = true; break; }
        auto it = selector_param_types.find(sel);
        if (it == selector_param_types.end()) {
            if (any_fp) selector_param_types.emplace(sel, pts);
        } else {
            const std::size_t n = std::min(it->second.size(), pts.size());
            for (std::size_t i = 0; i < n; ++i) {
                if (it->second[i] != pts[i]) it->second[i].clear();
            }
        }
    }
    std::string lookup_sel_float_param(const std::string& sel, std::size_t idx) const {
        if (auto it = selector_param_types.find(sel); it != selector_param_types.end() && idx < it->second.size()) {
            return it->second[idx];
        }
        static const std::unordered_map<std::string, std::vector<std::string>> kCoreFpSels = {
            {"performSelector:withObject:afterDelay:", {"", "", "double"}},
            {"performSelector:withObject:afterDelay:inModes:", {"", "", "double", ""}},
            {"scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:", {"double", "", "", "", ""}},
            {"scheduledTimerWithTimeInterval:repeats:block:", {"double", "", ""}},
            {"timerWithTimeInterval:target:selector:userInfo:repeats:", {"double", "", "", "", ""}},
            {"timerWithTimeInterval:repeats:block:", {"double", "", ""}},
            {"dateWithTimeIntervalSinceNow:", {"double"}},
            {"dateByAddingTimeInterval:", {"double"}},
            {"initWithTimeIntervalSinceNow:", {"double"}},
            {"initWithTimeIntervalSinceReferenceDate:", {"double"}},
            {"initWithTimeIntervalSince1970:", {"double"}},
            {"sleepForTimeInterval:", {"double"}},
            {"setAlphaValue:", {"double"}},
            {"setDoubleValue:", {"double"}},
            {"setFloatValue:", {"float"}},
            {"setMinValue:", {"double"}},
            {"setMaxValue:", {"double"}},
        };
        if (auto it = kCoreFpSels.find(sel); it != kCoreFpSels.end() && idx < it->second.size()) {
            return it->second[idx];
        }
        return {};
    }
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivars;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivar_accessor;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivar_objc_class;
    struct PropInfo {
        std::string name;
        std::string type;
        std::string getter;
        std::string setter;
        bool is_readonly = false;
        bool is_class_prop = false;
        bool is_strong_obj = false;
        bool is_copy = false;
    };
    std::unordered_map<std::string, std::vector<PropInfo>> class_props;
    std::unordered_set<std::string> impl_defined_instance_sels;
    struct DirectMethodReg { bool is_class; std::string sel; std::string np_fn; };
    std::string external_mlist_name;
    std::vector<DirectMethodReg>* external_direct_methods = nullptr;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_prop_ivars;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_prop_ivar_objc_class;
    bool in_method_body = false;
    bool in_instance_method = false;
    bool in_block_params = false;
    std::unordered_set<std::string> local_shadow_vars;
    std::unordered_map<std::string, std::string> objc_elem_class;
    int brace_depth = 0;

    struct HdrState {
        std::unordered_set<std::string> emitted_fw_headers;
        std::vector<std::string> required_frameworks;
        std::unordered_set<std::string> required_fw_set;
        std::unordered_set<std::string> declared_classes;
        std::unordered_set<std::string> nsstring_macros;
        std::unordered_map<std::string, std::string> selector_ret_types;
        std::unordered_map<std::string, std::string> selector_ret_class;
        std::unordered_map<std::string, std::vector<std::string>> selector_param_types;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret_class;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret_elem;
        std::unordered_set<std::string> void_ret_funcs;
        std::unordered_set<std::string> objc_ret_funcs;
        std::unordered_map<std::string, std::string> struct_objc_fields;
        std::unordered_map<std::string, std::vector<std::string>> struct_type_objc_fields;
        std::unordered_map<std::string, std::string> objc_method_macros;
        std::unordered_map<std::string, FuncMacroDef> objc_func_method_macros;
        std::unordered_set<std::string> macro_used_idents;
        std::unordered_set<std::string> emitted_class_aliases;
        std::unordered_set<std::string> emitted_ivar_tags;
        std::unordered_set<std::string> typedef_names;
        std::unordered_set<std::string> block_typedefs;
        std::unordered_map<std::string, std::string> class_super;
        std::unordered_map<std::string, std::string> class_alias_macros;
        std::unordered_map<std::string, std::vector<std::string>> class_protocols;
        std::unordered_map<std::string, std::unordered_set<std::string>> class_generic_params;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivars;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivar_accessor;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_ivar_objc_class;
        std::unordered_map<std::string, std::vector<PropInfo>> class_props;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_prop_ivars;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_prop_ivar_objc_class;
        bool needs_runtime = false;
    };

    struct MemoHdrEntry {
        bool ok = false;
        std::string hfname;
        std::string inline_body;
        std::unordered_set<std::string> sub_imported;
        std::vector<std::string> cycle_deps;
        HdrState delta;
    };

    struct MemoHdrTable {
        std::mutex mu;
        std::condition_variable cv;
        std::unordered_map<std::string, std::shared_ptr<const MemoHdrEntry>> entries;
        std::unordered_map<std::string, std::thread::id> inflight;
        std::unordered_map<std::thread::id, std::thread::id> waiting_on;
        std::unordered_set<std::string> disk_required;
        const HdrState* base_state = nullptr;
        const std::unordered_set<std::string>* base_imported = nullptr;
        std::string pch_include;
        std::string pch_inline;
    };
    MemoHdrTable* memo_table_ptr = nullptr;

    void save_hdr_state(HdrState& s) const {
        s.emitted_fw_headers = emitted_fw_headers;
        s.required_frameworks = required_frameworks;
        s.required_fw_set = required_fw_set;
        s.declared_classes = declared_classes;
        s.nsstring_macros = nsstring_macros;
        s.selector_ret_types = selector_ret_types;
        s.selector_ret_class = selector_ret_class;
        s.selector_param_types = selector_param_types;
        s.class_selector_ret = class_selector_ret;
        s.class_selector_ret_class = class_selector_ret_class;
        s.class_selector_ret_elem = class_selector_ret_elem;
        s.void_ret_funcs = void_ret_funcs;
        s.objc_ret_funcs = objc_ret_funcs;
        s.struct_objc_fields = struct_objc_fields;
        s.struct_type_objc_fields = struct_type_objc_fields;
        s.objc_method_macros = objc_method_macros;
        s.objc_func_method_macros = objc_func_method_macros;
        s.macro_used_idents = macro_used_idents;
        s.emitted_class_aliases = emitted_class_aliases;
        s.emitted_ivar_tags = emitted_ivar_tags;
        s.typedef_names = typedef_names;
        s.block_typedefs = block_typedefs;
        s.class_super = class_super;
        s.class_alias_macros = class_alias_macros;
        s.class_protocols = class_protocols;
        s.class_generic_params = class_generic_params;
        s.class_ivars = class_ivars;
        s.class_ivar_accessor = class_ivar_accessor;
        s.class_ivar_objc_class = class_ivar_objc_class;
        s.class_props = class_props;
        s.class_prop_ivars = class_prop_ivars;
        s.class_prop_ivar_objc_class = class_prop_ivar_objc_class;
        s.needs_runtime = needs_runtime;
    }

    void load_hdr_state(const HdrState& s) {
        emitted_fw_headers = s.emitted_fw_headers;
        required_frameworks = s.required_frameworks;
        required_fw_set = s.required_fw_set;
        declared_classes = s.declared_classes;
        nsstring_macros = s.nsstring_macros;
        selector_ret_types = s.selector_ret_types;
        selector_ret_class = s.selector_ret_class;
        selector_param_types = s.selector_param_types;
        class_selector_ret = s.class_selector_ret;
        class_selector_ret_class = s.class_selector_ret_class;
        class_selector_ret_elem = s.class_selector_ret_elem;
        void_ret_funcs = s.void_ret_funcs;
        objc_ret_funcs = s.objc_ret_funcs;
        struct_objc_fields = s.struct_objc_fields;
        struct_type_objc_fields = s.struct_type_objc_fields;
        objc_method_macros = s.objc_method_macros;
        objc_func_method_macros = s.objc_func_method_macros;
        macro_used_idents = s.macro_used_idents;
        emitted_class_aliases = s.emitted_class_aliases;
        emitted_ivar_tags = s.emitted_ivar_tags;
        typedef_names = s.typedef_names;
        block_typedefs = s.block_typedefs;
        class_super = s.class_super;
        class_alias_macros = s.class_alias_macros;
        class_protocols = s.class_protocols;
        class_generic_params = s.class_generic_params;
        class_ivars = s.class_ivars;
        class_ivar_accessor = s.class_ivar_accessor;
        class_ivar_objc_class = s.class_ivar_objc_class;
        class_props = s.class_props;
        class_prop_ivars = s.class_prop_ivars;
        class_prop_ivar_objc_class = s.class_prop_ivar_objc_class;
        needs_runtime = s.needs_runtime;
    }

    void extract_hdr_delta(const HdrState& b, HdrState& d) const {
        auto diff_set = [](const std::unordered_set<std::string>& cur,
                           const std::unordered_set<std::string>& base,
                           std::unordered_set<std::string>& out) {
            for (const auto& k : cur) if (!base.contains(k)) out.insert(k);
        };
        auto diff_map = [](const std::unordered_map<std::string, std::string>& cur,
                           const std::unordered_map<std::string, std::string>& base,
                           std::unordered_map<std::string, std::string>& out) {
            for (const auto& [k, v] : cur) {
                auto it = base.find(k);
                if (it == base.end() || it->second != v) out.emplace(k, v);
            }
        };
        auto diff_map2 = [](const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& cur,
                            const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& base,
                            std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& out) {
            for (const auto& [k1, m] : cur) {
                auto bit = base.find(k1);
                if (bit == base.end()) { out.emplace(k1, m); continue; }
                for (const auto& [k2, v] : m) {
                    auto it2 = bit->second.find(k2);
                    if (it2 == bit->second.end() || it2->second != v) out[k1][k2] = v;
                }
            }
        };
        auto diff_map_g = [](const std::unordered_map<std::string, std::string>& cur,
                             const std::unordered_map<std::string, std::string>& base,
                             const std::unordered_map<std::string, std::string>* glob,
                             std::unordered_map<std::string, std::string>& out) {
            for (const auto& [k, v] : cur) {
                auto it = base.find(k);
                if (it != base.end() && it->second == v) continue;
                if (glob) {
                    auto git = glob->find(k);
                    if (git != glob->end() && git->second == v) continue;
                }
                out.emplace(k, v);
            }
        };
        auto diff_map2_g = [](const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& cur,
                              const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& base,
                              const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>* glob,
                              std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& out) {
            for (const auto& [k1, m] : cur) {
                auto bit = base.find(k1);
                const std::unordered_map<std::string, std::string>* gm = nullptr;
                if (glob) {
                    auto git = glob->find(k1);
                    if (git != glob->end()) gm = &git->second;
                }
                if (bit == base.end() && !gm) { out.emplace(k1, m); continue; }
                for (const auto& [k2, v] : m) {
                    if (bit != base.end()) {
                        auto it2 = bit->second.find(k2);
                        if (it2 != bit->second.end() && it2->second == v) continue;
                    }
                    if (gm) {
                        auto it2 = gm->find(k2);
                        if (it2 != gm->end() && it2->second == v) continue;
                    }
                    out[k1][k2] = v;
                }
            }
        };
        diff_set(emitted_fw_headers, b.emitted_fw_headers, d.emitted_fw_headers);
        for (const auto& fw : required_frameworks) {
            if (!b.required_fw_set.contains(fw)) {
                d.required_frameworks.push_back(fw);
                d.required_fw_set.insert(fw);
            }
        }
        diff_set(declared_classes, b.declared_classes, d.declared_classes);
        diff_set(nsstring_macros, b.nsstring_macros, d.nsstring_macros);
        diff_map(selector_ret_types, b.selector_ret_types, d.selector_ret_types);
        diff_map(selector_ret_class, b.selector_ret_class, d.selector_ret_class);
        for (const auto& [k, v] : selector_param_types) {
            auto it = b.selector_param_types.find(k);
            if (it == b.selector_param_types.end() || it->second != v) d.selector_param_types.emplace(k, v);
        }
        diff_map2_g(class_selector_ret, b.class_selector_ret, sdk_class_selectors_ptr, d.class_selector_ret);
        diff_map2_g(class_selector_ret_class, b.class_selector_ret_class, sdk_class_ret_class_ptr, d.class_selector_ret_class);
        diff_map2_g(class_selector_ret_elem, b.class_selector_ret_elem, project_class_ret_elem_ptr, d.class_selector_ret_elem);
        diff_set(void_ret_funcs, b.void_ret_funcs, d.void_ret_funcs);
        diff_set(objc_ret_funcs, b.objc_ret_funcs, d.objc_ret_funcs);
        diff_map(struct_objc_fields, b.struct_objc_fields, d.struct_objc_fields);
        for (const auto& [k, v] : struct_type_objc_fields) {
            if (!b.struct_type_objc_fields.contains(k)) d.struct_type_objc_fields.emplace(k, v);
        }
        diff_map(objc_method_macros, b.objc_method_macros, d.objc_method_macros);
        for (const auto& [k, v] : objc_func_method_macros) {
            if (!b.objc_func_method_macros.contains(k)) d.objc_func_method_macros.emplace(k, v);
        }
        diff_set(macro_used_idents, b.macro_used_idents, d.macro_used_idents);
        d.emitted_class_aliases = emitted_class_aliases;
        d.emitted_ivar_tags = emitted_ivar_tags;
        diff_set(typedef_names, b.typedef_names, d.typedef_names);
        diff_set(block_typedefs, b.block_typedefs, d.block_typedefs);
        diff_map(class_super, b.class_super, d.class_super);
        diff_map(class_alias_macros, b.class_alias_macros, d.class_alias_macros);
        for (const auto& [k, v] : class_protocols) {
            auto it = b.class_protocols.find(k);
            if (it == b.class_protocols.end() || it->second.size() != v.size()) d.class_protocols[k] = v;
        }
        for (const auto& [k, v] : class_generic_params) {
            if (!b.class_generic_params.contains(k)) d.class_generic_params.emplace(k, v);
        }
        diff_map2(class_ivars, b.class_ivars, d.class_ivars);
        diff_map2(class_ivar_accessor, b.class_ivar_accessor, d.class_ivar_accessor);
        diff_map2(class_ivar_objc_class, b.class_ivar_objc_class, d.class_ivar_objc_class);
        for (const auto& [cls, plist] : class_props) {
            auto bit = b.class_props.find(cls);
            std::size_t start_i = (bit == b.class_props.end()) ? 0 : bit->second.size();
            if (start_i < plist.size()) {
                auto& dst = d.class_props[cls];
                dst.insert(dst.end(), plist.begin() + static_cast<std::ptrdiff_t>(start_i), plist.end());
            }
        }
        diff_map2(class_prop_ivars, b.class_prop_ivars, d.class_prop_ivars);
        diff_map2(class_prop_ivar_objc_class, b.class_prop_ivar_objc_class, d.class_prop_ivar_objc_class);
        d.needs_runtime = needs_runtime;
    }

    void apply_hdr_delta(const HdrState& d) {
        for (const auto& k : d.emitted_fw_headers) emitted_fw_headers.insert(k);
        for (const auto& fw : d.required_frameworks) {
            if (required_fw_set.insert(fw).second) required_frameworks.push_back(fw);
        }
        for (const auto& k : d.declared_classes) declared_classes.insert(k);
        for (const auto& k : d.nsstring_macros) nsstring_macros.insert(k);
        for (const auto& [k, v] : d.selector_ret_types) selector_ret_types[k] = v;
        for (const auto& [k, v] : d.selector_ret_class) selector_ret_class[k] = v;
        for (const auto& [k, v] : d.selector_param_types) record_sel_float_params(k, v);
        auto merge_map2 = [](const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& src_m,
                             std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& dst_m) {
            for (const auto& [k1, m] : src_m) {
                auto& dm = dst_m[k1];
                for (const auto& [k2, v] : m) dm[k2] = v;
            }
        };
        merge_map2(d.class_selector_ret, class_selector_ret);
        merge_map2(d.class_selector_ret_class, class_selector_ret_class);
        merge_map2(d.class_selector_ret_elem, class_selector_ret_elem);
        for (const auto& k : d.void_ret_funcs) void_ret_funcs.insert(k);
        for (const auto& k : d.objc_ret_funcs) objc_ret_funcs.insert(k);
        for (const auto& [k, v] : d.struct_objc_fields) struct_objc_fields[k] = v;
        for (const auto& [k, v] : d.struct_type_objc_fields) struct_type_objc_fields[k] = v;
        for (const auto& [k, v] : d.objc_method_macros) objc_method_macros[k] = v;
        for (const auto& [k, v] : d.objc_func_method_macros) objc_func_method_macros[k] = v;
        for (const auto& k : d.macro_used_idents) macro_used_idents.insert(k);
        for (const auto& k : d.emitted_class_aliases) emitted_class_aliases.insert(k);
        for (const auto& k : d.emitted_ivar_tags) emitted_ivar_tags.insert(k);
        for (const auto& k : d.typedef_names) typedef_names.insert(k);
        for (const auto& k : d.block_typedefs) block_typedefs.insert(k);
        for (const auto& [k, v] : d.class_super) class_super[k] = v;
        for (const auto& [k, v] : d.class_alias_macros) class_alias_macros[k] = v;
        for (const auto& [k, v] : d.class_protocols) {
            auto& dp = class_protocols[k];
            for (const auto& pr : v) {
                if (std::find(dp.begin(), dp.end(), pr) == dp.end()) dp.push_back(pr);
            }
        }
        for (const auto& [k, v] : d.class_generic_params) class_generic_params[k] = v;
        merge_map2(d.class_ivars, class_ivars);
        merge_map2(d.class_ivar_accessor, class_ivar_accessor);
        merge_map2(d.class_ivar_objc_class, class_ivar_objc_class);
        for (const auto& [cls, plist] : d.class_props) {
            auto& dp = class_props[cls];
            for (const auto& pr : plist) {
                bool exists = false;
                for (const auto& e : dp) if (e.name == pr.name) { exists = true; break; }
                if (!exists) dp.push_back(pr);
            }
        }
        merge_map2(d.class_prop_ivars, class_prop_ivars);
        merge_map2(d.class_prop_ivar_objc_class, class_prop_ivar_objc_class);
        if (d.needs_runtime) needs_runtime = true;
    }

    struct IvarLookup {
        bool found = false;
        std::string type;
        std::string accessor;
        std::string objc_class;
    };

    IvarLookup lookup_ivar_info(const std::string& cls, const std::string& ivar) const {
        std::string cur = cls;
        int depth = 0;
        while (!cur.empty() && depth++ < 10) {
            if (auto cit = class_ivars.find(cur); cit != class_ivars.end()) {
                if (auto ivit = cit->second.find(ivar); ivit != cit->second.end()) {
                    IvarLookup res;
                    res.found = true;
                    res.type = ivit->second;
                    if (auto ait = class_ivar_accessor.find(cur); ait != class_ivar_accessor.end()) {
                        if (auto a2 = ait->second.find(ivar); a2 != ait->second.end()) res.accessor = a2->second;
                    }
                    if (res.accessor.empty()) res.accessor = "__ftlc_get_iv_" + cur + "_impl";
                    if (auto oit = class_ivar_objc_class.find(cur); oit != class_ivar_objc_class.end()) {
                        if (auto o2 = oit->second.find(ivar); o2 != oit->second.end()) res.objc_class = o2->second;
                    }
                    return res;
                }
            }
            auto sit = class_super.find(cur);
            cur = (sit != class_super.end()) ? sit->second : "";
        }
        return {};
    }

    std::string extract_objc_class_from_type(const std::string& raw) const {
        // Also handle protocol-qualified `id<Proto>` -> `"Proto"`
        if (raw.contains("id")) {
            std::size_t lt = raw.find('<');
            std::size_t gt = (lt != std::string::npos) ? raw.find('>', lt + 1) : std::string::npos;
            if (lt != std::string::npos && gt != std::string::npos) {
                std::size_t s = lt + 1;
                while (s < gt && std::isspace(static_cast<unsigned char>(raw[s]))) ++s;
                std::size_t e = s;
                while (e < gt && is_ident_cont(static_cast<unsigned char>(raw[e]))) ++e;
                if (e > s) return raw.substr(s, e - s);
            }
        }
        std::string last_id;
        bool has_star = false;
        std::size_t i = 0;
        while (i < raw.size()) {
            if (raw[i] == '<') {
                int d = 1; ++i;
                while (i < raw.size() && d > 0) {
                    if (raw[i] == '<') ++d;
                    else if (raw[i] == '>') --d;
                    ++i;
                }
                continue;
            }
            if (raw[i] == '*') { has_star = true; ++i; continue; }
            if (is_ident_start(static_cast<unsigned char>(raw[i]))) {
                std::size_t st = i;
                while (i < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[i]))) ++i;
                std::string_view tok(raw.data() + st, i - st);
                if (!is_objc_qualifier(tok) && tok != "const" && tok != "volatile" &&
                    tok != "nullable" && tok != "nonnull" && tok != "_Nullable" && tok != "_Nonnull") {
                    if (!has_star) last_id = std::string(tok);
                }
            } else {
                ++i;
            }
        }
        if (has_star && is_known_objc_class(last_id)) return last_id;
        return {};
    }

    void record_sel_ret(const std::string& sel, const std::string& ret_ty) {
        if (sel.empty() || ret_ty.empty()) return;
        // Protect core Foundation/AppKit selectors from conflicting overrides
        static const std::unordered_set<std::string> kPinnedSels = {
            "compare:", "length", "count", "hash", "frame", "bounds", "origin", "size",
            "range", "type", "tag", "state", "boolValue", "intValue", "integerValue",
            "doubleValue", "floatValue", "UTF8String", "fileSystemRepresentation", "characterAtIndex:", "isEqual:", "isEqualToString:",
            "isKindOfClass:", "respondsToSelector:", "containsObject:",
            "objectAtIndex:", "objectForKey:", "objectAtIndexedSubscript:", "objectForKeyedSubscript:",
            "firstObject", "lastObject", "nextObject", "allObjects", "allKeys", "allValues",
            "copy", "mutableCopy", "stringValue", "description", "class", "superclass", "self",
            "delegate", "window", "view", "superview", "contentView", "screen",
            "sharedInstance", "defaultCenter", "standardUserDefaults", "mainBundle", "sharedApplication",
            "value", "identifier", "target", "name", "title", "label", "representedObject", "anyObject", "key", "bytes", "mutableBytes"
        };
        if (kPinnedSels.contains(sel)) return;
        // Never overwrite an already-known concrete non-id/non-void return type declared in THIS TU
        if (ret_ty == "::ftlc_objc::id" || ret_ty == "void") {
            if (auto it = selector_ret_types.find(sel);
                it != selector_ret_types.end() && it->second != "::ftlc_objc::id" && it->second != "void") {
                return;
            }
        }
        selector_ret_types[sel] = ret_ty;
    }

    std::string extract_objc_elem_class_from_type(const std::string& raw) const {
        // Extract element Obj-C class from generic container types: `NSArray<Foo *> *`, `NSDictionary<K, Bar *> *`, `NSSet<Baz *> *`
        std::size_t lt = raw.find('<');
        std::size_t gt = (lt != std::string::npos) ? raw.rfind('>') : std::string::npos;
        if (lt == std::string::npos || gt == std::string::npos || gt <= lt + 1) return {};
        std::string_view before(raw.data(), lt);
        while (!before.empty() && std::isspace(static_cast<unsigned char>(before.back()))) before.remove_suffix(1);
        std::size_t bs = before.size();
        while (bs > 0 && is_ident_cont(static_cast<unsigned char>(before[bs - 1]))) --bs;
        std::string_view container = before.substr(bs);
        if (container != "NSArray" && container != "NSMutableArray" &&
            container != "NSSet" && container != "NSMutableSet" &&
            container != "NSOrderedSet" && container != "NSMutableOrderedSet" &&
            container != "NSDictionary" && container != "NSMutableDictionary" &&
            container != "NSEnumerator") {
            return {};
        }
        std::string inner = raw.substr(lt + 1, gt - lt - 1);
        // For NSDictionary<K, V>, take the value type after the last top-level comma
        int d = 0;
        std::size_t last_comma = std::string::npos;
        for (std::size_t i = 0; i < inner.size(); ++i) {
            if (inner[i] == '<') ++d;
            else if (inner[i] == '>') --d;
            else if (d == 0 && inner[i] == ',') last_comma = i;
        }
        if (last_comma != std::string::npos) inner = inner.substr(last_comma + 1);
        return extract_objc_class_from_type(inner);
    }

    void record_class_sel(const std::string& cls, const std::string& sel, const std::string& ret_ty,
                          const std::string& ret_cls = {}, const std::string& ret_elem = {}, bool is_class_method = false) {
        if (!cls.empty() && !sel.empty() && !ret_ty.empty()) {
            if (is_class_method) {
                class_selector_ret["+" + cls][sel] = ret_ty;
                if (!ret_cls.empty()) class_selector_ret_class["+" + cls][sel] = ret_cls;
                if (!ret_elem.empty()) class_selector_ret_elem["+" + cls][sel] = ret_elem;
                // Only fill unsuffixed entry if not already defined by an instance method
                class_selector_ret[cls].try_emplace(sel, ret_ty);
                if (!ret_cls.empty()) class_selector_ret_class[cls].try_emplace(sel, ret_cls);
                if (!ret_elem.empty()) class_selector_ret_elem[cls].try_emplace(sel, ret_elem);
            } else {
                class_selector_ret[cls][sel] = ret_ty;
                if (!ret_cls.empty()) class_selector_ret_class[cls][sel] = ret_cls;
                if (!ret_elem.empty()) class_selector_ret_elem[cls][sel] = ret_elem;
            }
        }
    }

    std::string lookup_sel_ret_for(const std::string& cls, const std::string& sel, bool is_class_recv = false) const {
        if (sel == "duration" && (cls == "AVAsset" || cls == "AVURLAsset" || cls == "AVPlayerItem" || cls == "AVComposition")) {
            return "CMTime";
        }
        static const std::unordered_set<std::string> kForceStructPinned = {
            "contentInset", "layoutMargins", "capInsets",
            "scrollIndicatorInsets", "imageEdgeInsets", "titleEdgeInsets",
            "contentEdgeInsets", "insets", "edgeInsets", "adjustedContentInset", "hitTestSlop",
            "itemTimeForHostTime:", "currentTime", "timeRange"
        };
        if (kForceStructPinned.contains(sel)) return lookup_sel_ret(sel);
        static const std::unordered_set<std::string> kCorePinned = {
            "compare:", "length", "count", "hash", "frame", "bounds", "origin", "size",
            "contentInset", "safeAreaInsets", "alignmentRectInsets", "layoutMargins", "capInsets",
            "scrollIndicatorInsets", "textContainerInset", "imageEdgeInsets", "titleEdgeInsets",
            "contentEdgeInsets", "insets", "edgeInsets", "adjustedContentInset", "hitTestSlop",
            "itemTimeForHostTime:", "currentTime", "timeRange",
            "range", "type", "tag", "state", "boolValue", "intValue", "integerValue",
            "doubleValue", "floatValue", "UTF8String", "fileSystemRepresentation", "characterAtIndex:", "isEqual:", "isEqualToString:",
            "isKindOfClass:", "respondsToSelector:", "containsObject:",
            "objectAtIndex:", "objectForKey:", "objectAtIndexedSubscript:", "objectForKeyedSubscript:",
            "firstObject", "lastObject", "nextObject", "allObjects", "allKeys", "allValues",
            "copy", "mutableCopy", "stringValue", "description", "class", "superclass", "self",
            "delegate", "window", "view", "superview", "contentView", "screen",
            "sharedInstance", "defaultCenter", "standardUserDefaults", "mainBundle", "sharedApplication",
            "value", "identifier", "target", "name", "title", "label", "representedObject", "anyObject", "key",
            "bytes", "mutableBytes"
        };
        // Project-declared class-scoped selectors (including transitive protocols & inheritance) take highest priority
        auto lookup_in_map = [&](const auto& cmap, const std::string& start_cls) -> std::string {
            std::vector<std::string> queue = {start_cls};
            std::unordered_set<std::string> seen = {start_cls};
            for (std::size_t qi = 0; qi < queue.size() && qi < 32; ++qi) {
                const std::string cur = queue[qi];
                if (is_class_recv) {
                    if (auto cit = cmap.find("+" + cur); cit != cmap.end()) {
                        if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                    }
                }
                if (auto cit = cmap.find(cur); cit != cmap.end()) {
                    if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                }
                if (auto pit = class_protocols.find(cur); pit != class_protocols.end()) {
                    for (const auto& pr : pit->second) {
                        if (seen.insert(pr).second) queue.push_back(pr);
                    }
                }
                if (project_class_protocols_ptr) {
                    if (auto pit = project_class_protocols_ptr->find(cur); pit != project_class_protocols_ptr->end()) {
                        for (const auto& pr : pit->second) {
                            if (seen.insert(pr).second) queue.push_back(pr);
                        }
                    }
                }
                auto sup = class_super.find(cur);
                if (sup != class_super.end() && !sup->second.empty()) {
                    if (seen.insert(sup->second).second) queue.push_back(sup->second);
                } else if (sdk_super_ptr) {
                    if (auto s2 = sdk_super_ptr->find(cur); s2 != sdk_super_ptr->end() && !s2->second.empty()) {
                        if (seen.insert(s2->second).second) queue.push_back(s2->second);
                    }
                }
            }
            return {};
        };
        if (!cls.empty()) {
            if (std::string r = lookup_in_map(class_selector_ret, cls); !r.empty()) return r;
            if (sdk_class_selectors_ptr) {
                if (std::string r = lookup_in_map(*sdk_class_selectors_ptr, cls); !r.empty()) return r;
            }
        }
        if (kCorePinned.contains(sel)) return lookup_sel_ret(sel);
        return lookup_sel_ret(sel);
    }

    std::string lookup_sel_ret_class_for(const std::string& cls, const std::string& sel, bool is_class_recv = false) const {
        auto search_map = [&](const auto& cmap, const std::string& start_cls) -> std::string {
            std::vector<std::string> queue = {start_cls};
            std::unordered_set<std::string> seen = {start_cls};
            for (std::size_t qi = 0; qi < queue.size() && qi < 32; ++qi) {
                const std::string cur = queue[qi];
                if (is_class_recv) {
                    if (auto cit = cmap.find("+" + cur); cit != cmap.end()) {
                        if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                    }
                }
                if (auto cit = cmap.find(cur); cit != cmap.end()) {
                    if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                }
                if (auto pit = class_protocols.find(cur); pit != class_protocols.end()) {
                    for (const auto& pr : pit->second) {
                        if (seen.insert(pr).second) queue.push_back(pr);
                    }
                }
                if (project_class_protocols_ptr) {
                    if (auto pit = project_class_protocols_ptr->find(cur); pit != project_class_protocols_ptr->end()) {
                        for (const auto& pr : pit->second) {
                            if (seen.insert(pr).second) queue.push_back(pr);
                        }
                    }
                }
                auto sup = class_super.find(cur);
                if (sup != class_super.end() && !sup->second.empty()) {
                    if (seen.insert(sup->second).second) queue.push_back(sup->second);
                } else if (sdk_super_ptr) {
                    if (auto s2 = sdk_super_ptr->find(cur); s2 != sdk_super_ptr->end() && !s2->second.empty()) {
                        if (seen.insert(s2->second).second) queue.push_back(s2->second);
                    }
                }
            }
            return {};
        };
        auto resolve_inst = [&](std::string r) -> std::string {
            return (r == "__INSTANCETYPE__") ? cls : r;
        };
        if (!cls.empty()) {
            if (std::string r = search_map(class_selector_ret_class, cls); !r.empty()) return resolve_inst(std::move(r));
            if (sdk_class_ret_class_ptr) {
                if (std::string r = search_map(*sdk_class_ret_class_ptr, cls); !r.empty()) return resolve_inst(std::move(r));
            }
        }
        if (auto rit = selector_ret_class.find(sel); rit != selector_ret_class.end()) return resolve_inst(rit->second);
        if (sdk_ret_class_ptr) {
            if (auto rit = sdk_ret_class_ptr->find(sel); rit != sdk_ret_class_ptr->end()) return resolve_inst(rit->second);
        }
        return {};
    }

    std::string lookup_sel_ret_elem_for(const std::string& cls, const std::string& sel, bool is_class_recv = false) const {
        auto search_map = [&](const auto& cmap, const std::string& start_cls) -> std::string {
            std::string cur = start_cls;
            int depth = 0;
            while (!cur.empty() && depth++ < 10) {
                if (is_class_recv) {
                    if (auto cit = cmap.find("+" + cur); cit != cmap.end()) {
                        if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                    }
                }
                if (auto cit = cmap.find(cur); cit != cmap.end()) {
                    if (auto sit = cit->second.find(sel); sit != cit->second.end()) return sit->second;
                }
                if (auto pit = class_protocols.find(cur); pit != class_protocols.end()) {
                    for (const auto& pr : pit->second) {
                        if (auto pcit = cmap.find(pr); pcit != cmap.end()) {
                            if (auto psit = pcit->second.find(sel); psit != pcit->second.end()) return psit->second;
                        }
                    }
                }
                if (project_class_protocols_ptr) {
                    if (auto pit = project_class_protocols_ptr->find(cur); pit != project_class_protocols_ptr->end()) {
                        for (const auto& pr : pit->second) {
                            if (auto pcit = cmap.find(pr); pcit != cmap.end()) {
                                if (auto psit = pcit->second.find(sel); psit != pcit->second.end()) return psit->second;
                            }
                        }
                    }
                }
                auto sup = class_super.find(cur);
                if (sup != class_super.end()) cur = sup->second;
                else if (sdk_super_ptr) {
                    auto s2 = sdk_super_ptr->find(cur);
                    cur = (s2 != sdk_super_ptr->end()) ? s2->second : "";
                } else cur.clear();
            }
            return {};
        };
        if (!cls.empty()) {
            if (std::string r = search_map(class_selector_ret_elem, cls); !r.empty()) return r;
            if (project_class_ret_elem_ptr) {
                if (std::string r = search_map(*project_class_ret_elem_ptr, cls); !r.empty()) return r;
            }
        }
        return {};
    }

    std::string mangle_c_ident(std::string_view s) const {
        if (!is_objcxx) {
            if (s == "template" || s == "namespace" || s == "typename" ||
                s == "explicit" || s == "mutable" || s == "virtual" ||
                s == "friend" || s == "export" || s == "requires" ||
                s == "concept" || s == "operator" ||
                s == "or" || s == "and" || s == "not" || s == "xor" ||
                s == "bitand" || s == "bitor" || s == "compl" ||
                s == "and_eq" || s == "or_eq" || s == "xor_eq" || s == "not_eq") {
                return "_objc_" + std::string(s);
            }
            if (in_method_body && brace_depth > 0) {
                if (s == "class" || s == "this" || s == "new" || s == "delete" ||
                    s == "private" || s == "protected" || s == "public") {
                    return "_objc_" + std::string(s);
                }
            }
        }
        return std::string(s);
    }

    bool is_known_objc_class(std::string_view name) const {
        if (name.empty()) return false;
        std::string s(name);
        if (declared_classes.contains(s)) return true;
        if (sdk_classes_ptr && sdk_classes_ptr->contains(s)) return true;
        if (project_classes_ptr && project_classes_ptr->contains(s)) return true;
        return false;
    }

    std::string normalize_objc_type(const std::string& raw) const {
        // Strip Obj-C <Proto>/<Generic> angle brackets (never C++ std:: templates)
        // and leading/trailing Obj-C qualifiers.
        static const std::unordered_set<std::string> kCppTemplateNames = {
            "vector", "map", "unordered_map", "set", "unordered_set", "function",
            "shared_ptr", "unique_ptr", "weak_ptr", "optional", "pair", "tuple",
            "array", "span", "deque", "list", "queue", "stack", "atomic", "variant",
            "basic_string", "basic_string_view", "initializer_list", "reference_wrapper"
        };
        std::string cleaned;
        std::string last_ident;
        bool stripped_objc_generic = false;
        std::size_t i = 0;
        while (i < raw.size()) {
            if (raw[i] == '<' && !cleaned.contains("::") && !kCppTemplateNames.contains(last_ident) &&
                (last_ident == "id" || is_known_objc_class(last_ident) || raw.find('*', i) != std::string::npos)) {
                int d = 1;
                ++i;
                while (i < raw.size() && d > 0) {
                    if (raw[i] == '<') ++d;
                    else if (raw[i] == '>') --d;
                    ++i;
                }
                stripped_objc_generic = true;
                continue;
            }
            if (is_ident_start(static_cast<unsigned char>(raw[i]))) {
                std::size_t st = i;
                while (i < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[i]))) ++i;
                std::string_view tok(raw.data() + st, i - st);
                if (is_objc_qualifier(tok) || tok == "oneway" || tok == "IBAction" || tok == "IBOutlet" ||
                    tok == "nullable" || tok == "nonnull" || tok == "_Nullable" || tok == "_Nonnull" ||
                    tok == "__nullable" || tok == "__nonnull" || tok == "__kindof" ||
                    tok == "NS_NOESCAPE" || tok == "CF_NOESCAPE" || tok == "_Null_unspecified" || tok == "_Atomic" ||
                    tok == "in" || tok == "out" || tok == "inout" || tok == "bycopy" || tok == "byref" ||
                    tok == "__autoreleasing" || tok == "__strong" || tok == "__weak" || tok == "__unsafe_unretained") {
                    continue;
                }
                last_ident = std::string(tok);
                if (!cleaned.empty() && cleaned.back() != ' ') cleaned += ' ';
                cleaned += tok;
            } else {
                cleaned += raw[i++];
            }
        }
        while (!cleaned.empty() && std::isspace(static_cast<unsigned char>(cleaned.front()))) cleaned.erase(cleaned.begin());
        while (!cleaned.empty() && std::isspace(static_cast<unsigned char>(cleaned.back()))) cleaned.pop_back();
        std::string s;
        for (char c : cleaned) {
            if (c != ' ' && c != '\t') s += c;
        }
        if (s.empty() || s == "void") return "void";
        // Block parameter type: `Ret ( ^ )(Args...)` (any spacing) -> `std::function<Ret(Args...)>`
        if (const std::size_t caret = cleaned.find('^'); caret != std::string::npos) {
            std::size_t lp_c = cleaned.rfind('(', caret);
            std::size_t rp_c = cleaned.find(')', caret);
            if (lp_c != std::string::npos && rp_c != std::string::npos) {
                std::string rpart = cleaned.substr(0, lp_c);
                std::size_t lp = cleaned.find('(', rp_c + 1);
                std::size_t rp = (lp != std::string::npos) ? cleaned.rfind(')') : std::string::npos;
                std::string apart = (lp != std::string::npos && rp != std::string::npos && rp > lp)
                                        ? cleaned.substr(lp + 1, rp - lp - 1) : "";
                std::string ac = apart;
                while (!ac.empty() && ac.front() == ' ') ac.erase(ac.begin());
                while (!ac.empty() && ac.back() == ' ') ac.pop_back();
                if (ac == "void") ac.clear();
                // Recursively normalize nested Obj-C block types & decay C99 array/VLA params inside block parameter list
                if (ac.contains('^') || ac.contains('[')) {
                    std::vector<std::string> params_out;
                    std::size_t ps = 0;
                    int pd = 0;
                    for (std::size_t j = 0; j <= ac.size(); ++j) {
                        if (j < ac.size()) {
                            if (ac[j] == '(') ++pd;
                            else if (ac[j] == ')') --pd;
                        }
                        if (j == ac.size() || (pd == 0 && ac[j] == ',')) {
                            std::string part = ac.substr(ps, j - ps);
                            while (!part.empty() && part.front() == ' ') part.erase(part.begin());
                            while (!part.empty() && part.back() == ' ') part.pop_back();
                            if (part.contains('^')) {
                                part = normalize_objc_type(part);
                            } else if (const std::size_t lb = part.find('['); lb != std::string::npos && part.back() == ']') {
                                // Decay `T name [ N ]` -> `T * name` (matches C/Obj-C function parameter array decay)
                                std::string head = part.substr(0, lb);
                                while (!head.empty() && head.back() == ' ') head.pop_back();
                                std::size_t id_end = head.size();
                                std::size_t id_start = id_end;
                                while (id_start > 0 && is_ident_cont(static_cast<unsigned char>(head[id_start - 1]))) --id_start;
                                if (id_start > 0 && id_start < id_end) {
                                    part = head.substr(0, id_start) + "* " + head.substr(id_start);
                                } else {
                                    part = head + " *";
                                }
                            }
                            params_out.push_back(std::move(part));
                            ps = j + 1;
                        }
                    }
                    ac.clear();
                    for (std::size_t pi = 0; pi < params_out.size(); ++pi) {
                        if (pi > 0) ac += ", ";
                        ac += params_out[pi];
                    }
                }
                const bool is_block_ptr = cleaned.substr(caret + 1, rp_c - caret - 1).contains('*');
                return "::ftlc_objc::Block<" + normalize_objc_type(rpart) + "(" + ac + ")>" + (is_block_ptr ? "*" : "");
            }
        }
        if (s == "id" || s == "instancetype" || s == "::ftlc_objc::id") return "::ftlc_objc::id";
        if (current_generic_params.contains(s) || s == "ObjectType" || s == "KeyType") return "::ftlc_objc::id";
        if (s == "void*" || s == "constvoid*") return "::ftlc_objc::AnyVoidPtr";
        if (s == "NSInteger" || s == "NSComparisonResult") return "long";
        if (s == "NSUInteger") return "unsigned long";
        if (s == "BOOL") return "signed char";
        if (s == "CGFloat" || s == "NSTimeInterval" || s == "CFTimeInterval") return "double";
        if (s == "constchar*" || s == "char*") return cleaned;
        if (s.ends_with("[]")) {
            std::string base = s.substr(0, s.size() - 2);
            if (base == "id" || is_known_objc_class(base)) {
                return "::ftlc_objc::id*";
            }
            std::size_t lb = cleaned.rfind('[');
            std::string cbase = (lb != std::string::npos) ? cleaned.substr(0, lb) : cleaned;
            while (!cbase.empty() && std::isspace(static_cast<unsigned char>(cbase.back()))) cbase.pop_back();
            return cbase + " *";
        }
        if (s.ends_with("**")) {
            std::string base = s.substr(0, s.size() - 2);
            if (stripped_objc_generic || base == "id" || is_known_objc_class(base)) {
                return "::ftlc_objc::id*";
            }
        }
        if (stripped_objc_generic && !s.empty() && s.back() == '*') return "::ftlc_objc::id";
        if (!s.empty() && s.back() == '*') {
            std::string base = s.substr(0, s.size() - 1);
            if (base == "id") return "::ftlc_objc::id*";
            if (is_known_objc_class(base)) {
                return "::ftlc_objc::id";
            }
            // Macro-wrapped generic Obj-C class pointer: e.g. `ErasedGeneric(KnownCls, ...) *`
            if (auto lp = base.find('('); lp != std::string::npos && base.back() == ')') {
                std::size_t a0 = lp + 1;
                std::size_t a1 = a0;
                while (a1 < base.size() && is_ident_cont(static_cast<unsigned char>(base[a1]))) ++a1;
                if (a1 > a0 && is_known_objc_class(std::string_view(base).substr(a0, a1 - a0))) {
                    return "::ftlc_objc::id";
                }
            }
        }
        return cleaned;
    }

    std::string lookup_sel_ret(const std::string& sel) const {
        if (std::string_view b = lookup_builtin_sel_ret(sel); !b.empty()) return std::string(b);
        if (auto it = selector_ret_types.find(sel); it != selector_ret_types.end()) return it->second;
        if (sdk_selectors_ptr) {
            if (auto it = sdk_selectors_ptr->find(sel); it != sdk_selectors_ptr->end()) return it->second;
        }
        return "::ftlc_objc::id";
    }

    std::string_view text(std::size_t i) const {
        return src.substr(toks[i].offset, toks[i].length);
    }

    std::string_view trivia(std::size_t i) const {
        return src.substr(toks[i].trivia_start, toks[i].offset - toks[i].trivia_start);
    }

    void fail(std::size_t i, std::string msg) {
        if (!has_err) {
            has_err = true;
            std::size_t idx = i < toks.size() ? i : toks.size() - 1;
            err = {toks[idx].line, toks[idx].col, std::move(msg)};
        }
    }

    bool is_class_receiver(std::string_view name) const {
        if (name.empty()) return false;
        std::string s(name);
        if (declared_classes.contains(s)) return true;
        if (sdk_classes_ptr && sdk_classes_ptr->contains(s)) return true;
        if (project_classes_ptr && project_classes_ptr->contains(s)) return true;
        if (name.contains('_')) return false;
        if (is_known_apple_prefix(name)) return true;
        if (std::isupper(static_cast<unsigned char>(name[0]))) {
            for (std::size_t i = 1; i < name.size(); ++i) {
                if (std::islower(static_cast<unsigned char>(name[i]))) return true;
            }
        }
        return false;
    }

    // Find matching closing delimiter for LParen/LBracket/LBrace/AtLParen/AtLBracket/AtLBrace.
    // Returns toks.size() on failure.
    std::size_t find_matching(std::size_t open_idx) const {
        TokKind open_k = toks[open_idx].kind;
        TokKind close_k = TokKind::Eof;
        if (open_k == TokKind::LParen || open_k == TokKind::AtLParen) close_k = TokKind::RParen;
        else if (open_k == TokKind::LBracket || open_k == TokKind::AtLBracket) close_k = TokKind::RBracket;
        else if (open_k == TokKind::LBrace || open_k == TokKind::AtLBrace) close_k = TokKind::RBrace;
        else return toks.size();

        int p_depth = 0, b_depth = 0, c_depth = 0;
        struct PpDepth { int p, b, c; };
        std::vector<PpDepth> pp_stack;
        for (std::size_t i = open_idx + 1; i < toks.size(); ++i) {
            TokKind k = toks[i].kind;
            if (k == TokKind::Eof) return toks.size();
            if (k == TokKind::Preproc) {
                std::string_view pt = text(i);
                std::size_t q = 0;
                while (q < pt.size() && (pt[q] == ' ' || pt[q] == '\t' || pt[q] == '#')) ++q;
                std::string_view dir = pt.substr(q);
                if (dir.starts_with("if")) pp_stack.push_back({p_depth, b_depth, c_depth});
                else if (dir.starts_with("else") || dir.starts_with("elif")) {
                    if (!pp_stack.empty()) {
                        p_depth = pp_stack.back().p;
                        b_depth = pp_stack.back().b;
                        c_depth = pp_stack.back().c;
                    } else {
                        // Opened inside `#if`: skip mutually-exclusive `#else`/`#elif` branch to matching `#endif`
                        int skip_d = 1;
                        while (skip_d > 0 && ++i < toks.size()) {
                            if (toks[i].kind != TokKind::Preproc) continue;
                            std::string_view pt2 = text(i);
                            std::size_t q2 = 0;
                            while (q2 < pt2.size() && (pt2[q2] == ' ' || pt2[q2] == '\t' || pt2[q2] == '#')) ++q2;
                            std::string_view d2 = pt2.substr(q2);
                            if (d2.starts_with("if")) ++skip_d;
                            else if (d2.starts_with("endif")) --skip_d;
                        }
                    }
                } else if (dir.starts_with("endif") && !pp_stack.empty()) {
                    pp_stack.pop_back();
                }
                continue;
            }
            if (p_depth == 0 && b_depth == 0 && c_depth == 0 && k == close_k) return i;
            if (k == TokKind::LParen || k == TokKind::AtLParen) ++p_depth;
            else if (k == TokKind::RParen) {
                if (p_depth > 0) --p_depth;
                else if (close_k != TokKind::RParen) return toks.size();
            } else if (k == TokKind::LBracket || k == TokKind::AtLBracket) ++b_depth;
            else if (k == TokKind::RBracket) {
                if (b_depth > 0) --b_depth;
                else if (close_k != TokKind::RBracket) return toks.size();
            } else if (k == TokKind::LBrace || k == TokKind::AtLBrace) ++c_depth;
            else if (k == TokKind::RBrace) {
                if (c_depth > 0) --c_depth;
                else if (close_k != TokKind::RBrace) return toks.size();
            }
        }
        return toks.size();
    }

    // Find matching '>' for lightweight ObjC generic/protocol angle brackets '<...>'.
    std::size_t find_matching_angle(std::size_t lt_idx) const {
        int depth = 1;
        for (std::size_t i = lt_idx + 1; i < toks.size(); ++i) {
            TokKind k = toks[i].kind;
            if (k == TokKind::Eof || k == TokKind::Semi || k == TokKind::LBrace || k == TokKind::RBrace) return toks.size();
            if (k == TokKind::LT) ++depth;
            else if (k == TokKind::GT) {
                if (--depth == 0) return i;
            } else if (k == TokKind::Op && text(i) == ">>") {
                depth -= 2;
                if (depth <= 0) return i;
            }
        }
        return toks.size();
    }

    // Analyze `[ ... ]` to determine if it is an Objective-C message send.
    struct MsgAnalysis {
        std::size_t recv_end = 0;  // exclusive index of receiver tokens
        bool is_msg = false;
        bool has_keywords = false;
    };

    MsgAnalysis analyze_bracket(std::size_t open_idx, std::size_t close_idx) const {
        MsgAnalysis res;
        if (close_idx <= open_idx + 1) return res;  // empty []

        // C++ attribute [[attr]] check
        if (toks[open_idx + 1].kind == TokKind::LBracket &&
            close_idx >= open_idx + 3 &&
            toks[close_idx - 1].kind == TokKind::RBracket) {
            std::size_t inner_close = find_matching(open_idx + 1);
            if (inner_close == close_idx - 1) {
                // If inner is NOT a message send, outer [[...]] is a C++ attribute
                MsgAnalysis inner = analyze_bracket(open_idx + 1, inner_close);
                if (!inner.is_msg) return res;
            }
        }

        // C++ lambda capture heuristics
        TokKind first_k = toks[open_idx + 1].kind;
        if (first_k == TokKind::Assign || first_k == TokKind::Amp) {
            if (open_idx + 2 == close_idx ||
                toks[open_idx + 2].kind == TokKind::Comma ||
                toks[open_idx + 2].kind == TokKind::Ident) {
                // [&] or [=] or [&, x] or [&x] — check if followed by ( or { or mutable or <
                if (close_idx + 1 < toks.size()) {
                    TokKind after = toks[close_idx + 1].kind;
                    std::string_view after_t = text(close_idx + 1);
                    if (after == TokKind::LParen || after == TokKind::LBrace || after == TokKind::LT ||
                        after_t == "mutable" || after_t == "constexpr" || after_t == "consteval") {
                        return res;
                    }
                }
            }
        }
        // If immediately followed by '{' or 'mutable' -> C++ lambda
        if (close_idx + 1 < toks.size()) {
            TokKind after = toks[close_idx + 1].kind;
            std::string_view after_t = text(close_idx + 1);
            if (after == TokKind::LBrace || after_t == "mutable" || after_t == "constexpr" || after_t == "consteval") {
                return res;
            }
        }

        // Scan top-level tokens inside [open_idx+1 .. close_idx-1]
        int p = 0, b = 0, c = 0;
        int ternary_depth = 0;
        std::size_t first_colon = toks.size();
        for (std::size_t i = open_idx + 1; i < close_idx; ++i) {
            TokKind k = toks[i].kind;
            if (k == TokKind::LParen || k == TokKind::AtLParen) { ++p; continue; }
            if (k == TokKind::RParen) { --p; continue; }
            if (k == TokKind::LBracket || k == TokKind::AtLBracket) { ++b; continue; }
            if (k == TokKind::RBracket) { --b; continue; }
            if (k == TokKind::LBrace || k == TokKind::AtLBrace) { ++c; continue; }
            if (k == TokKind::RBrace) { --c; continue; }
            if (p != 0 || b != 0 || c != 0) continue;

            if (k == TokKind::Question) {
                ++ternary_depth;
            } else if (k == TokKind::Colon) {
                if (ternary_depth > 0) {
                    --ternary_depth;
                } else {
                    first_colon = i;
                    break;
                }
            }
        }

        // Case A: keyword selector `[recv key:arg ...]` (including macro token-pasted `pref##PARAM##suf:arg`)
        if (first_colon < close_idx) {
            // Check for token before colon
            if (first_colon == open_idx + 1) return res;  // `[:...]` no receiver
            if (toks[first_colon - 1].kind == TokKind::Ident) {
                std::size_t kw_start = first_colon - 1;
                while (kw_start >= open_idx + 3 &&
                       toks[kw_start - 1].kind == TokKind::Op && text(kw_start - 1) == "##" &&
                       toks[kw_start - 2].kind == TokKind::Ident) {
                    kw_start -= 2;
                }
                // Must have at least 1 token before the keyword ident as receiver
                if (kw_start <= open_idx + 1) return res;
                res.is_msg = true;
                res.recv_end = kw_start;
                res.has_keywords = true;
                return res;
            }
            // Unnamed selector `[recv :arg]`
            res.is_msg = true;
            res.recv_end = first_colon;
            res.has_keywords = true;
            return res;
        }

        // Case B: unary selector `[recv sel]`
        // Last token must be Ident, and token before it must be able to end a receiver expr.
        if (close_idx >= open_idx + 3 && toks[close_idx - 1].kind == TokKind::Ident) {
            TokKind prev_k = toks[close_idx - 2].kind;
            bool can_end_recv = false;
            if (prev_k == TokKind::Ident) {
                bool prev_is_member = (close_idx >= open_idx + 3 &&
                                       (toks[close_idx - 3].kind == TokKind::Dot ||
                                        toks[close_idx - 3].kind == TokKind::Arrow));
                can_end_recv = prev_is_member || !is_non_receiver_keyword(text(close_idx - 2));
            } else if (prev_k == TokKind::RParen) {
                // Never treat a C cast inside an array subscript like `arr[(size_t)idx]` as an Obj-C unary message send
                bool is_c_type_cast = false;
                if (toks[open_idx + 1].kind == TokKind::LParen && find_matching(open_idx + 1) == close_idx - 2) {
                    if (open_idx + 3 == close_idx - 2 && toks[open_idx + 2].kind == TokKind::Ident) {
                        std::string_view ct = text(open_idx + 2);
                        if (ct == "size_t" || ct == "ssize_t" || ct == "int" || ct == "long" || ct == "short" ||
                            ct == "char" || ct == "unsigned" || ct == "signed" || ct == "NSInteger" ||
                            ct == "NSUInteger" || ct == "int32_t" || ct == "uint32_t" || ct == "int64_t" ||
                            ct == "uint64_t" || ct == "intptr_t" || ct == "uintptr_t" || ct == "ptrdiff_t" ||
                            ct == "CFIndex" || ct == "unichar") {
                            is_c_type_cast = true;
                        }
                    } else if (open_idx + 4 == close_idx - 2 && toks[open_idx + 2].kind == TokKind::Ident &&
                               toks[open_idx + 3].kind == TokKind::Ident &&
                               (text(open_idx + 2) == "unsigned" || text(open_idx + 2) == "signed" || text(open_idx + 2) == "long")) {
                        is_c_type_cast = true;
                    }
                }
                can_end_recv = !is_c_type_cast;
            } else if (prev_k == TokKind::RBracket ||
                       prev_k == TokKind::RBrace || prev_k == TokKind::AtString ||
                       prev_k == TokKind::AtNumber || prev_k == TokKind::String) {
                can_end_recv = true;
            } else if (prev_k == TokKind::AtIdent) {
                std::string_view at = text(close_idx - 2);
                can_end_recv = (at == "@YES" || at == "@NO" || at == "@true" || at == "@false");
            }
            if (can_end_recv) {
                // Extra guard: if there's a comma at depth 0, it's not a unary msg send
                // (e.g., C++ lambda capture `[a, b]` or C++23 subscript `arr[a, b]`)
                int dp = 0, db = 0, dc = 0;
                bool has_comma = false;
                for (std::size_t i = open_idx + 1; i < close_idx - 1; ++i) {
                    TokKind k = toks[i].kind;
                    if (k == TokKind::LParen || k == TokKind::AtLParen) ++dp;
                    else if (k == TokKind::RParen) --dp;
                    else if (k == TokKind::LBracket || k == TokKind::AtLBracket) ++db;
                    else if (k == TokKind::RBracket) --db;
                    else if (k == TokKind::LBrace || k == TokKind::AtLBrace) ++dc;
                    else if (k == TokKind::RBrace) --dc;
                    else if (dp == 0 && db == 0 && dc == 0 && k == TokKind::Comma) {
                        has_comma = true;
                        break;
                    }
                }
                if (!has_comma) {
                    res.is_msg = true;
                    res.recv_end = close_idx - 1;
                    res.has_keywords = false;
                    return res;
                }
            }
        }

        return res;
    }

    // Lower a preprocessor directive line
    void emit_preproc(std::size_t i, std::string& out) {
        std::string_view raw = text(i);
        // Rewrite Clang Obj-C feature checks and inline-asm __aarch64__ guards when lowering for FTLC
        if (!parse_only && (raw.contains("__has_feature(objc_fixed_enum)") || raw.contains("__has_feature(objc_arc)"))) {
            std::string patched(raw);
            std::size_t fp = 0;
            while ((fp = patched.find("__has_feature(objc_fixed_enum)", fp)) != std::string::npos) {
                patched.replace(fp, 30, "1");
            }
            fp = 0;
            const char* arc_val = no_arc ? "0" : "1";
            while ((fp = patched.find("__has_feature(objc_arc)", fp)) != std::string::npos) {
                patched.replace(fp, 23, arc_val);
            }
            out += patched;
            return;
        }
        if (!parse_only && raw.starts_with("#define ")) {
            if (raw.starts_with("#define ASDynamicCast(x, c)")) {
                out += "#define ASDynamicCast(x, c) ([&](::ftlc_objc::id __val) -> c* { return (::ftlc_objc::msg_send<BOOL>(__val, FTLC_SEL(\"isKindOfClass:\"), ::ftlc_objc::get_class(#c)) ? (c*)__val : nullptr); }(x))";
                return;
            }
            if (raw.starts_with("#define ASDynamicCastStrict(x, c)")) {
                out += "#define ASDynamicCastStrict(x, c) ([&](::ftlc_objc::id __val) -> c* { return (::ftlc_objc::msg_send<::ftlc_objc::Class>(__val, FTLC_SEL(\"class\")) == ::ftlc_objc::get_class(#c) ? (c*)__val : nullptr); }(x))";
                return;
            }
            if (raw.starts_with("#define RTCLogString(format, ...)")) {
                out += "#define RTCLogString(format, ...) (::ftlc_objc::ns_string(\"\"))";
                return;
            }
            if (auto at_cls = raw.find("@class "); at_cls != std::string_view::npos) {
                std::string patched(raw);
                patched.replace(at_cls, 7, "using ");
                while (!patched.empty() && (patched.back() == '\n' || patched.back() == '\r')) patched.pop_back();
                patched += " = void";
                out += patched;
                return;
            }
            if (auto at_sp = raw.find(") @ "); at_sp != std::string_view::npos) {
                std::string patched(raw.substr(0, at_sp + 2));
                std::string_view rest = raw.substr(at_sp + 4);
                while (!rest.empty() && (rest.back() == '\n' || rest.back() == '\r')) rest.remove_suffix(1);
                patched += "::ftlc_objc::ns_string(";
                patched += rest;
                patched += ")";
                out += patched;
                return;
            }
        }
        if (!parse_only && raw.contains("defined(__aarch64__)")) {
            std::string patched(raw);
            std::size_t fp = 0;
            while ((fp = patched.find("defined(__aarch64__)", fp)) != std::string::npos) {
                patched.replace(fp, 20, "0");
            }
            out += patched;
            return;
        }
        // Expose C-only `#ifndef __cplusplus` (without `#else`) declarations (e.g. C99 `restrict` prototypes) in `.m` files
        if (!parse_only && !is_objcxx && raw == "#ifndef __cplusplus") {
            int depth = 1;
            bool has_else = false;
            for (std::size_t q = i + 1; q < toks.size() && depth > 0; ++q) {
                if (toks[q].kind != TokKind::Preproc) continue;
                std::string_view pr = text(q);
                if (pr.starts_with("#if")) ++depth;
                else if (pr.starts_with("#endif")) --depth;
                else if (depth == 1 && (pr.starts_with("#else") || pr.starts_with("#elif"))) has_else = true;
            }
            if (!has_else) {
                out += "#if 1";
                return;
            }
        }
        if (!parse_only && raw.starts_with("#undef ")) {
            std::size_t ns = 7;
            while (ns < raw.size() && (raw[ns] == ' ' || raw[ns] == '\t')) ++ns;
            std::size_t ne = ns;
            while (ne < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[ne]))) ++ne;
            if (ne > ns) class_alias_macros.erase(std::string(raw.substr(ns, ne - ns)));
            out += raw;
            return;
        }
        if (!parse_only && raw.starts_with("#define ")) {
            // Rewrite forward-enum macros `#define MACRO(X) enum X : <T>` to `typedef <T> X` so they match integer-typed `NS_ENUM` in C++23
            if (raw.contains("enum ") && raw.contains(':')) {
                std::size_t lp = raw.find('(');
                std::size_t rp = (lp != std::string_view::npos) ? raw.find(')', lp + 1) : std::string_view::npos;
                if (lp != std::string_view::npos && rp != std::string_view::npos) {
                    std::string_view mparam = raw.substr(lp + 1, rp - lp - 1);
                    while (!mparam.empty() && mparam.front() == ' ') mparam.remove_prefix(1);
                    while (!mparam.empty() && mparam.back() == ' ') mparam.remove_suffix(1);
                    std::string_view body = raw.substr(rp + 1);
                    while (!body.empty() && (body.front() == ' ' || body.front() == '\t')) body.remove_prefix(1);
                    if (body.starts_with("enum ") && !body.contains('{') && !mparam.empty() && !mparam.contains(',')) {
                        std::string_view after_enum = body.substr(5);
                        while (!after_enum.empty() && after_enum.front() == ' ') after_enum.remove_prefix(1);
                        if (after_enum.starts_with(mparam)) {
                            std::string_view rest = after_enum.substr(mparam.size());
                            while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
                            if (rest.starts_with(":")) {
                                std::string_view underlying = rest.substr(1);
                                while (!underlying.empty() && underlying.front() == ' ') underlying.remove_prefix(1);
                                while (!underlying.empty() && (underlying.back() == ' ' || underlying.back() == '\r' || underlying.back() == '\t')) underlying.remove_suffix(1);
                                if (!underlying.empty()) {
                                    out += raw.substr(0, rp + 1);
                                    out += " typedef ";
                                    out += underlying;
                                    out += ' ';
                                    out += mparam;
                                    return;
                                }
                            }
                        }
                    }
                }
            }
            // Track `#define Alias KnownObjCClass` (e.g. `#define Profile NSDictionary`) and NSString macros (single or multiline)
            std::size_t ns = 8;
            while (ns < raw.size() && (raw[ns] == ' ' || raw[ns] == '\t')) ++ns;
            std::size_t ne = ns;
            while (ne < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[ne]))) ++ne;
            std::string_view mname = raw.substr(ns, ne - ns);
            // Record identifiers referenced inside `#define` bodies (e.g. ivars used in local helper macros)
            {
                std::size_t scan_k = ne;
                if (scan_k < raw.size() && raw[scan_k] == '(') {
                    std::size_t rp = raw.find(')', scan_k + 1);
                    if (rp != std::string_view::npos) scan_k = rp + 1;
                }
                while (scan_k < raw.size()) {
                    if (is_ident_start(static_cast<unsigned char>(raw[scan_k]))) {
                        std::size_t is = scan_k;
                        while (scan_k < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[scan_k]))) ++scan_k;
                        std::string_view idw = raw.substr(is, scan_k - is);
                        if (idw.size() >= 2 && idw[0] == '_' && idw[1] != '_') {
                            macro_used_idents.insert(std::string(idw));
                        }
                    } else {
                        ++scan_k;
                    }
                }
            }
            // Flatten line continuations `\\\n` for macro body classification
            auto flatten_macro_body = [](std::string_view body) -> std::string {
                std::string flat;
                flat.reserve(body.size());
                for (std::size_t k = 0; k < body.size(); ++k) {
                    if (body[k] == '\\' && k + 1 < body.size() && (body[k + 1] == '\n' || body[k + 1] == '\r')) {
                        if (body[k + 1] == '\r' && k + 2 < body.size() && body[k + 2] == '\n') k += 2;
                        else ++k;
                        flat += ' ';
                    } else if (body[k] == '\n' || body[k] == '\r') {
                        flat += ' ';
                    } else {
                        flat += body[k];
                    }
                }
                return flat;
            };
            if (!mname.empty() && ne < raw.size() && (raw[ne] == ' ' || raw[ne] == '\t' || raw[ne] == '\\')) {
                std::string flat = flatten_macro_body(raw.substr(ne));
                std::size_t fs = 0;
                while (fs < flat.size() && std::isspace(static_cast<unsigned char>(flat[fs]))) ++fs;
                if (fs + 1 < flat.size() && flat[fs] == '@' && flat[fs + 1] == '"') {
                    nsstring_macros.insert(std::string(mname));
                }
                std::size_t ve = fs;
                while (ve < flat.size() && is_ident_cont(static_cast<unsigned char>(flat[ve]))) ++ve;
                std::size_t tail = ve;
                while (tail < flat.size() && std::isspace(static_cast<unsigned char>(flat[tail]))) ++tail;
                if (ve > fs && tail == flat.size()) {
                    std::string_view target_cls = std::string_view(flat).substr(fs, ve - fs);
                    if (is_known_objc_class(target_cls)) {
                        declared_classes.insert(std::string(mname));
                        if (!class_alias_macros.contains(std::string(mname))) {
                            class_alias_macros[std::string(mname)] = std::string(target_cls);
                        }
                    }
                }
                // Detect object-like `#define MACRO` whose body is an Obj-C method (`- (...)sel { ... }` or `+ (...)sel { ... }`)
                if (fs + 2 < flat.size() && (flat[fs] == '-' || flat[fs] == '+') &&
                    flat.find('(', fs) != std::string::npos && flat.find('{', fs) != std::string::npos) {
                    objc_method_macros[std::string(mname)] = flat.substr(fs);
                    out += "#define " + std::string(mname);
                    return;
                }
            } else if (!mname.empty() && ne < raw.size() && raw[ne] == '(') {
                // Detect function-like `#define NAME(p1, p2, ...)` whose body defines Obj-C methods (`+ (...)` / `- (...)`)
                // or forwards to another recorded function-like Obj-C method macro!
                std::size_t rp = raw.find(')', ne + 1);
                if (rp != std::string_view::npos) {
                    std::string flat = flatten_macro_body(raw.substr(rp + 1));
                    std::size_t fs = 0;
                    while (fs < flat.size() && std::isspace(static_cast<unsigned char>(flat[fs]))) ++fs;
                    std::string_view fv = (fs < flat.size()) ? std::string_view(flat).substr(fs) : std::string_view{};
                    auto has_objc_method_def = [](std::string_view s) {
                        for (std::size_t p = 0; p + 3 < s.size(); ++p) {
                            if ((s[p] == '+' || s[p] == '-') && (p == 0 || s[p - 1] == ' ' || s[p - 1] == ';' || s[p - 1] == '}')) {
                                std::size_t q = p + 1;
                                while (q < s.size() && s[q] == ' ') ++q;
                                if (q < s.size() && s[q] == '(') {
                                    std::size_t cl = s.find(')', q + 1);
                                    if (cl != std::string_view::npos && cl + 1 < s.size() && s.find('{', cl + 1) != std::string_view::npos) {
                                        std::size_t ns2 = cl + 1;
                                        while (ns2 < s.size() && s[ns2] == ' ') ++ns2;
                                        if (ns2 < s.size() && is_ident_start(static_cast<unsigned char>(s[ns2]))) return true;
                                    }
                                }
                            }
                        }
                        return false;
                    };
                    std::size_t fi = 0;
                    while (fi < fv.size() && is_ident_cont(static_cast<unsigned char>(fv[fi]))) ++fi;
                    std::string first_id(fv.substr(0, fi));
                    bool calls_known_method_macro = (!first_id.empty() && fi < fv.size() && fv[fi] == '(' &&
                                                     objc_func_method_macros.contains(first_id));
                    if (has_objc_method_def(fv) || calls_known_method_macro) {
                        FuncMacroDef def;
                        std::size_t q = ne + 1;
                        while (q < rp) {
                            while (q < rp && !is_ident_start(static_cast<unsigned char>(raw[q]))) ++q;
                            std::size_t qs = q;
                            while (q < rp && is_ident_cont(static_cast<unsigned char>(raw[q]))) ++q;
                            if (q > qs) def.params.emplace_back(raw.substr(qs, q - qs));
                        }
                        def.body = std::string(fv);
                        objc_func_method_macros[std::string(mname)] = std::move(def);
                        out += "#define " + std::string(mname) + "(...)";
                        return;
                    }
                }
            }
        }
        // Track #if/#ifdef/#ifndef/#else/#elif/#endif so headers imported inside a false #if branch
        // never block the #else branch (or later unconditional imports) from inlining the same header!
        if (!parse_only && imported_headers) {
            std::size_t dp = 1;
            while (dp < raw.size() && (raw[dp] == ' ' || raw[dp] == '\t')) ++dp;
            std::size_t de = dp;
            while (de < raw.size() && std::isalpha(static_cast<unsigned char>(raw[de]))) ++de;
            std::string_view dkw = raw.substr(dp, de - dp);
            if (dkw == "pragma") {
                std::size_t po = de;
                while (po < raw.size() && (raw[po] == ' ' || raw[po] == '\t')) ++po;
                if (raw.substr(po, 4) == "once" &&
                    (po + 4 == raw.size() || !is_ident_cont(static_cast<unsigned char>(raw[po + 4])))) {
                    if (in_standalone_hdr || !imported_headers->empty()) return;
                }
            } else if (dkw == "if" || dkw == "ifdef" || dkw == "ifndef") {
                preproc_import_stack.push_back(PreprocSnapshot{*imported_headers, emitted_ivar_tags, emitted_class_aliases});
            } else if (dkw == "else" || dkw == "elif") {
                if (!preproc_import_stack.empty()) {
                    *imported_headers = preproc_import_stack.back().imported;
                    emitted_ivar_tags = preproc_import_stack.back().ivar_tags;
                    emitted_class_aliases = preproc_import_stack.back().class_aliases;
                }
            } else if (dkw == "endif") {
                if (!preproc_import_stack.empty()) {
                    *imported_headers = std::move(preproc_import_stack.back().imported);
                    emitted_ivar_tags = std::move(preproc_import_stack.back().ivar_tags);
                    emitted_class_aliases = std::move(preproc_import_stack.back().class_aliases);
                    preproc_import_stack.pop_back();
                }
            }
        }
        // Check for #import or #include "..." of Obj-C headers
        std::size_t p = 1;  // skip '#'
        while (p < raw.size() && (raw[p] == ' ' || raw[p] == '\t')) ++p;
        const bool is_import = (raw.substr(p, 6) == "import" && p + 6 < raw.size() &&
                                (raw[p + 6] == ' ' || raw[p + 6] == '\t' || raw[p + 6] == '<' || raw[p + 6] == '"'));
        const bool is_include = (!is_import && raw.substr(p, 7) == "include" && p + 7 < raw.size() &&
                                 (raw[p + 7] == ' ' || raw[p + 7] == '\t' || raw[p + 7] == '"'));
        if (is_import || is_include) {
            p += is_import ? 6 : 7;
            while (p < raw.size() && (raw[p] == ' ' || raw[p] == '\t')) ++p;
            if (p < raw.size() && raw[p] == '<') {
                std::size_t end = raw.find('>', p + 1);
                if (end != std::string_view::npos) {
                    std::string_view path = raw.substr(p + 1, end - (p + 1));
                    std::size_t slash = path.find('/');
                    std::string_view fw = slash != std::string_view::npos ? path.substr(0, slash) : path;
                    if (!parse_only) {
                        if (const FrameworkInfo* info = lookup_framework(fw)) {
                            if (required_fw_set.insert(info->name).second) {
                                required_frameworks.push_back(info->name);
                            }
                            if (emitted_fw_headers.insert(info->header).second) {
                                out += "#include \"";
                                out += info->header;
                                out += "\"";
                            }
                            if (fw == "Foundation") needs_runtime = true;
                            return;
                        }
                        // Check if <Dir/Header.h> resolves to a local project/ThirdParty Obj-C header (e.g. <SSKeychain/SSKeychain.h>)
                        std::string rel_path(path);
                        std::string base_name = (slash != std::string_view::npos) ? std::string(path.substr(slash + 1)) : rel_path;
                        std::string resolved;
                        if (header_index_ptr) {
                            if (auto it = header_index_ptr->find(rel_path); it != header_index_ptr->end()) resolved = it->second;
                            else if (auto it2 = header_index_ptr->find(base_name); it2 != header_index_ptr->end()) resolved = it2->second;
                        }
                        if (resolved.empty()) {
                            for (const auto& dir : include_dirs) {
                                std::string cand = dir.empty() ? rel_path : (dir + "/" + rel_path);
                                if (std::filesystem::exists(cand)) { resolved = cand; break; }
                            }
                        }
                        if (!resolved.empty() && resolved.contains("/.")) {
                            resolved = std::filesystem::path(resolved).lexically_normal().string();
                        }
                        if (!resolved.empty()) {
                            if (inline_objc_header(resolved, out)) return;
                        }
                        if (required_fw_set.insert(std::string(fw)).second) {
                            required_frameworks.push_back(std::string(fw));
                        }
                        out += "#include <";
                        out += path;
                        out += ">";
                    }
                    return;
                }
            } else if (p < raw.size() && raw[p] == '"') {
                if (!parse_only) {
                    std::size_t qend = raw.find('"', p + 1);
                    if (qend != std::string_view::npos) {
                        std::string rel(raw.substr(p + 1, qend - (p + 1)));
                        std::string resolved;
                        if (rel.starts_with("/") && std::filesystem::exists(rel)) {
                            resolved = rel;
                        } else if (header_index_ptr) {
                            if (auto it = header_index_ptr->find(rel); it != header_index_ptr->end()) {
                                resolved = it->second;
                            } else if (auto sl = rel.find_last_of('/'); sl != std::string::npos) {
                                std::string bn = rel.substr(sl + 1);
                                if (auto it2 = header_index_ptr->find(bn); it2 != header_index_ptr->end()) {
                                    resolved = it2->second;
                                }
                            }
                        }
                        if (resolved.empty()) {
                            for (const auto& dir : include_dirs) {
                                std::string cand = dir.empty() ? rel : (dir + "/" + rel);
                                if (std::filesystem::exists(cand)) {
                                    resolved = cand;
                                    break;
                                }
                            }
                        }
                        if (!resolved.empty() && resolved.contains("/.")) {
                            resolved = std::filesystem::path(resolved).lexically_normal().string();
                        }
                        if (!resolved.empty()) {
                            if (inline_objc_header(resolved, out)) return;
                            if (in_standalone_hdr) {
                                if (is_import) {
                                    const std::string ig = "__FTLC_IMP_" + std::to_string(std::hash<std::string>{}(resolved));
                                    out += "#ifndef " + ig + "\n#define " + ig + "\n#include \"" + resolved + "\"\n#endif";
                                } else {
                                    out += "#include \"" + resolved + "\"";
                                }
                                return;
                            }
                        }
                        if (is_import) {
                            const std::string key = !resolved.empty() ? resolved : rel;
                            const std::string ig = "__FTLC_IMP_" + std::to_string(std::hash<std::string>{}(key));
                            out += "#ifndef " + ig + "\n#define " + ig + "\n#include ";
                            out += !resolved.empty() ? ("\"" + resolved + "\"") : std::string(raw.substr(p));
                            out += "\n#endif";
                            return;
                        }
                    }
                    out += "#include ";
                    out += raw.substr(p);
                }
                return;
            }
        }
        // Lower Obj-C constructs inside #define macros (`@"..."`, `@#X`, `@selector(...)`, `^(...)`, `[...]`, `self.prop`, `for (... in ...)`, `obj->ivar_`)
        if (!parse_only && raw.starts_with("#define ") &&
            (raw.contains("@\"") || raw.contains("@#") || raw.contains("self.") ||
             raw.contains("@selector(") || raw.contains("^(") || raw.contains("^{") ||
             raw.contains("->") || (raw.contains("for (") && raw.contains(" in ")) ||
             (raw.contains('[') && raw.contains(']')))) {
            // Split `#define NAME[(params)] ` header from macro body
            std::size_t ns = 8;
            while (ns < raw.size() && (raw[ns] == ' ' || raw[ns] == '\t')) ++ns;
            std::size_t ne = ns;
            while (ne < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[ne]))) ++ne;
            std::size_t hdr_end = ne;
            std::unordered_set<std::string> mparams;
            if (hdr_end < raw.size() && raw[hdr_end] == '(') {
                std::size_t rp = raw.find(')', hdr_end + 1);
                if (rp != std::string_view::npos) {
                    std::size_t q = hdr_end + 1;
                    while (q < rp) {
                        while (q < rp && !is_ident_start(static_cast<unsigned char>(raw[q]))) ++q;
                        std::size_t qs = q;
                        while (q < rp && is_ident_cont(static_cast<unsigned char>(raw[q]))) ++q;
                        if (q > qs) mparams.insert(std::string(raw.substr(qs, q - qs)));
                    }
                    hdr_end = rp + 1;
                }
            }
            // Invoke mini-transpiler on macro bodies containing Obj-C selectors, blocks, or message sends
            auto has_objc_bracket_in_macro = [](std::string_view s) {
                std::size_t lb = s.find('[');
                while (lb != std::string_view::npos) {
                    std::size_t rb = s.find(']', lb + 1);
                    if (rb == std::string_view::npos) break;
                    std::string_view inside = s.substr(lb + 1, rb - lb - 1);
                    // Obj-C message send has receiver + space + selector, or keyword selector `:`
                    if (inside.contains(' ') || inside.contains(':')) {
                        return true;
                    }
                    lb = s.find('[', lb + 1);
                }
                return false;
            };
            if (raw.contains("@selector(") || raw.contains("^(") || raw.contains("^{") ||
                (raw.contains("for (") && raw.contains(" in ")) ||
                has_objc_bracket_in_macro(raw.substr(hdr_end))) {
                std::string mhead(raw.substr(0, hdr_end));
                std::string raw_body(raw.substr(hdr_end));
                // Strip line continuations `\\\n`
                std::string flat;
                flat.reserve(raw_body.size());
                for (std::size_t k = 0; k < raw_body.size(); ++k) {
                    if (raw_body[k] == '\\' && k + 1 < raw_body.size() && (raw_body[k + 1] == '\n' || raw_body[k + 1] == '\r')) {
                        if (raw_body[k + 1] == '\r' && k + 2 < raw_body.size() && raw_body[k + 2] == '\n') k += 2;
                        else ++k;
                        flat += ' ';
                    } else if (raw_body[k] == '\n' || raw_body[k] == '\r') {
                        flat += ' ';
                    } else {
                        flat += raw_body[k];
                    }
                }
                // Rewrite `@#ident` (including `@#ident "lit" varargs` prefix-concat) and `@selector(A##B)` before lexing
                std::string pre;
                pre.reserve(flat.size() + 32);
                for (std::size_t k = 0; k < flat.size(); ) {
                    if (flat[k] == '@' && k + 1 < flat.size() && flat[k + 1] == '#') {
                        needs_runtime = true;
                        std::size_t q = k + 2;
                        std::string pref_expr = "#";
                        while (q < flat.size() && is_ident_cont(static_cast<unsigned char>(flat[q]))) pref_expr += flat[q++];
                        // Check for adjacent C string literals and/or trailing variadic macro param (e.g. `@#cond ": " args`)
                        std::size_t scan = q;
                        while (scan < flat.size()) {
                            std::size_t ws = scan;
                            while (ws < flat.size() && std::isspace(static_cast<unsigned char>(flat[ws]))) ++ws;
                            if (ws < flat.size() && flat[ws] == '"') {
                                std::size_t se = ws + 1;
                                while (se < flat.size() && flat[se] != '"') {
                                    if (flat[se] == '\\' && se + 1 < flat.size()) ++se;
                                    ++se;
                                }
                                if (se < flat.size()) {
                                    pref_expr += ' ';
                                    pref_expr.append(flat, ws, se - ws + 1);
                                    scan = se + 1;
                                    continue;
                                }
                            }
                            break;
                        }
                        std::size_t ws2 = scan;
                        while (ws2 < flat.size() && std::isspace(static_cast<unsigned char>(flat[ws2]))) ++ws2;
                        std::size_t id2 = ws2;
                        while (id2 < flat.size() && is_ident_cont(static_cast<unsigned char>(flat[id2]))) ++id2;
                        std::string tail_id = (id2 > ws2) ? flat.substr(ws2, id2 - ws2) : std::string{};
                        if (!tail_id.empty() && mparams.contains(tail_id)) {
                            pre += " ftlc_objc::fmt_prefix(";
                            pre += pref_expr;
                            pre += "), ";
                            pre += tail_id;
                            k = id2;
                        } else {
                            pre += " ftlc_objc::ns_string(";
                            pre += pref_expr;
                            pre += ')';
                            k = scan;
                        }
                        continue;
                    }
                    if (flat.compare(k, 10, "@selector(") == 0) {
                        std::size_t rp = flat.find(')', k + 10);
                        if (rp != std::string::npos) {
                            std::string inner = flat.substr(k + 10, rp - (k + 10));
                            if (inner.contains("##")) {
                                needs_runtime = true;
                                pre += "::ftlc_objc::register_sel(";
                                std::size_t p2 = 0;
                                bool first_p = true;
                                while (p2 < inner.size()) {
                                    std::size_t pp = inner.find("##", p2);
                                    std::string piece = (pp == std::string::npos) ? inner.substr(p2) : inner.substr(p2, pp - p2);
                                    while (!piece.empty() && piece.front() == ' ') piece.erase(piece.begin());
                                    while (!piece.empty() && piece.back() == ' ') piece.pop_back();
                                    if (!piece.empty()) {
                                        if (!first_p) pre += ' ';
                                        first_p = false;
                                        if (mparams.contains(piece)) { pre += '#'; pre += piece; }
                                        else { pre += '"'; pre += piece; pre += '"'; }
                                    }
                                    if (pp == std::string::npos) break;
                                    p2 = pp + 2;
                                }
                                pre += ')';
                                k = rp + 1;
                                continue;
                            }
                        }
                    }
                    pre += flat[k++];
                }
                Lexer mlex{pre};
                std::vector<Token> mtoks;
                if (mlex.tokenize(mtoks)) {
                    Transpiler mtp{pre, mtoks};
                    mtp.sdk_classes_ptr = sdk_classes_ptr;
                    mtp.project_classes_ptr = project_classes_ptr;
                    mtp.project_enum_types_ptr = project_enum_types_ptr;
                    mtp.sdk_extern_ids_ptr = sdk_extern_ids_ptr;
                    mtp.sdk_selectors_ptr = sdk_selectors_ptr;
                    mtp.sdk_class_selectors_ptr = sdk_class_selectors_ptr;
                    mtp.declared_classes = declared_classes;
                    mtp.selector_ret_types = selector_ret_types;
                    mtp.class_selector_ret = class_selector_ret;
                    mtp.active_macro_params = mparams;
                    mtp.is_objcxx = is_objcxx;
                    mtp.swift_c_decls = swift_c_decls;
                    std::string mlower;
                    mtp.lower_range(0, mtoks.empty() ? 0 : mtoks.size() - 1, mlower, false);
                    if (!mtp.has_err) {
                        needs_runtime = needs_runtime || mtp.needs_runtime;
                        for (char& ch : mlower) { if (ch == '\n' || ch == '\r') ch = ' '; }
                        out += mhead;
                        if (!mlower.empty() && mlower.front() != ' ') out += ' ';
                        out += mlower;
                        return;
                    }
                }
            }
            std::string patched;
            patched.reserve(raw.size() + 64);
            for (std::size_t k = 0; k < raw.size(); ) {
                if (raw[k] == '@' && k + 1 < raw.size() && raw[k + 1] == '#') {
                    needs_runtime = true;
                    patched += "::ftlc_objc::ns_string(#";
                    k += 2;
                    while (k < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[k]))) patched += raw[k++];
                    patched += ')';
                } else if (raw[k] == '@' && k + 1 < raw.size() && raw[k + 1] == '"') {
                    needs_runtime = true;
                    patched += "::ftlc_objc::ns_string(\"";
                    k += 2;
                    while (k < raw.size() && raw[k] != '"') {
                        if (raw[k] == '\\' && k + 1 < raw.size()) {
                            patched += raw[k++];
                        }
                        patched += raw[k++];
                    }
                    if (k < raw.size()) { patched += '"'; ++k; }
                    patched += ')';
                } else if (raw.compare(k, 5, "self.") == 0 &&
                           (k == 0 || !is_ident_cont(static_cast<unsigned char>(raw[k - 1]))) &&
                           k + 5 < raw.size() && is_ident_start(static_cast<unsigned char>(raw[k + 5]))) {
                    std::size_t ps = k + 5;
                    std::size_t pe = ps;
                    while (pe < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[pe]))) ++pe;
                    std::string prop(raw.substr(ps, pe - ps));
                    needs_runtime = true;
                    patched += "::ftlc_objc::msg_send<" + lookup_sel_ret(prop) + ">(self, FTLC_SEL(\"" + prop + "\"))";
                    k = pe;
                } else if (is_ident_start(static_cast<unsigned char>(raw[k]))) {
                    std::size_t is = k;
                    while (k < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[k]))) ++k;
                    std::string idw(raw.substr(is, k - is));
                    // Inside a `#define`, rewrite `objcVar->ivar_` if `ivar_` uniquely matches a known Obj-C ivar
                    if (k + 2 < raw.size() && raw[k] == '-' && raw[k + 1] == '>' &&
                        is_ident_start(static_cast<unsigned char>(raw[k + 2]))) {
                        std::size_t fs = k + 2;
                        std::size_t fe = fs;
                        while (fe < raw.size() && is_ident_cont(static_cast<unsigned char>(raw[fe]))) ++fe;
                        std::string iv(raw.substr(fs, fe - fs));
                        if (iv.starts_with("_") || iv.ends_with("_")) {
                            std::string found_acc;
                            if (auto vit = objc_var_class.find(idw); vit != objc_var_class.end() && !vit->second.empty()) {
                                IvarLookup info = lookup_ivar_info(vit->second, iv);
                                if (info.found) found_acc = info.accessor;
                            }
                            if (found_acc.empty()) {
                                int hits = 0;
                                for (const auto& [cn, amap] : class_ivar_accessor) {
                                    if (auto ait = amap.find(iv); ait != amap.end()) {
                                        found_acc = ait->second;
                                        ++hits;
                                    }
                                }
                                if (hits != 1) found_acc.clear();
                            }
                            if (!found_acc.empty()) {
                                needs_runtime = true;
                                patched += found_acc + "(" + idw + ")." + iv;
                                k = fe;
                                continue;
                            }
                        }
                    }
                    patched += idw;
                } else {
                    patched += raw[k++];
                }
            }
            out += patched;
            return;
        }
        if (!parse_only) out += raw;
    }

    static bool write_shared_hdr_atomic(const std::string& path, const std::string& data) {
        {
            FILE* ef = std::fopen(path.c_str(), "rb");
            if (ef) {
                struct stat est {};
                if (fstat(fileno(ef), &est) == 0 && static_cast<std::size_t>(est.st_size) == data.size()) {
                    std::string cur(data.size(), '\0');
                    const std::size_t n = data.empty() ? 0 : std::fread(cur.data(), 1, data.size(), ef);
                    std::fclose(ef);
                    if (n == data.size() && cur == data) return true;
                } else {
                    std::fclose(ef);
                }
            }
        }
        static std::atomic<std::uint64_t> tmp_seq{0};
        std::string tmp = path + ".tmp." + std::to_string(++tmp_seq);
        FILE* f = std::fopen(tmp.c_str(), "wb");
        if (!f) return false;
        const std::size_t put = data.empty() ? 0 : std::fwrite(data.data(), 1, data.size(), f);
        std::fclose(f);
        if (put != data.size()) {
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
            return false;
        }
        std::error_code ec;
        std::filesystem::rename(tmp, path, ec);
        if (ec) {
            std::filesystem::remove(tmp, ec);
            return false;
        }
        return true;
    }

    bool inline_objc_header(const std::string& resolved_in, std::string& out) {
        std::string norm_buf;
        const std::string& resolved = resolved_in.contains("/.")
            ? (norm_buf = std::filesystem::path(resolved_in).lexically_normal().string())
            : resolved_in;
        const bool is_reinclude_m = resolved.ends_with(".m") || resolved.ends_with(".mm");
        if (!is_reinclude_m && imported_headers && !imported_headers->insert(resolved).second) {
            return true;
        }
        const std::string* hdr_src_p = nullptr;
        std::string local_hdr_src;
        if (header_cache_ptr) {
            if (auto cit = header_cache_ptr->find(resolved); cit != header_cache_ptr->end()) {
                hdr_src_p = &cit->second;
            }
        }
        if (!hdr_src_p) {
            FILE* f = std::fopen(resolved.c_str(), "rb");
            if (f) {
                struct stat st {};
                if (fstat(fileno(f), &st) == 0 && st.st_size >= 0) {
                    local_hdr_src.resize(static_cast<std::size_t>(st.st_size));
                    if (st.st_size > 0) {
                        local_hdr_src.resize(std::fread(local_hdr_src.data(), 1, static_cast<std::size_t>(st.st_size), f));
                    }
                    hdr_src_p = &local_hdr_src;
                }
                std::fclose(f);
            }
        }
        if (!hdr_src_p) return false;
        const std::string& hdr_src = *hdr_src_p;
        const bool is_objc_file = resolved.ends_with(".m") || resolved.ends_with(".mm") || resolved.ends_with(".pch");
        const bool needs_lower =
            is_objc_file ||
            hdr_src.contains("@interface") ||
            hdr_src.contains("@protocol") ||
            hdr_src.contains("@property") ||
            hdr_src.contains("@class") ||
            hdr_src.contains("#import") ||
            hdr_src.contains("#include \"") ||
            hdr_src.contains("@\"") ||
            hdr_src.contains("NS_INLINE") ||
            hdr_src.contains("NS_ENUM") ||
            hdr_src.contains("NS_OPTIONS") ||
            hdr_src.contains("NS_CLOSED_ENUM");
        if (!needs_lower) return false;

        const std::vector<Token>* htoks_p = nullptr;
        std::vector<Token> local_htoks;
        if (header_tok_cache_ptr) {
            if (auto tit = header_tok_cache_ptr->find(resolved); tit != header_tok_cache_ptr->end()) {
                htoks_p = &tit->second;
            }
        }
        if (!htoks_p) {
            Lexer hlex{hdr_src};
            if (!hlex.tokenize(local_htoks)) return false;
            htoks_p = &local_htoks;
        }
        const std::vector<Token>& htoks = *htoks_p;

        const bool has_cxx_only_hdr = hdr_src.contains("namespace ") || hdr_src.contains("template<") ||
                                      hdr_src.contains("template <") || hdr_src.contains("#ifdef __cplusplus") ||
                                      hdr_src.contains("#if __cplusplus") || hdr_src.contains("public:") ||
                                      hdr_src.contains("private:");
        if (has_cxx_only_hdr && !is_objc_file &&
            !hdr_src.contains("@interface") && !hdr_src.contains("@protocol") &&
            !hdr_src.contains("@property") && !hdr_src.contains("@class") &&
            !hdr_src.contains("#import") && !hdr_src.contains("@\"") &&
            !hdr_src.contains("NS_ENUM") && !hdr_src.contains("NS_OPTIONS")) {
            return false;
        }
        if (has_cxx_only_hdr && in_standalone_hdr && !is_objcxx) {
            has_err = true;
            return false;
        }
        const bool can_memo = memo_table_ptr && memo_table_ptr->base_state && memo_table_ptr->base_imported &&
                              !sdk_dir_str.empty() && !swift_c_decls && !parse_only && !is_objc_file &&
                              !is_c_source && !has_cxx_only_hdr && !no_arc && !in_method_body && current_impl_class.empty();
        static thread_local std::unordered_set<std::string> tl_memo_stack;
        static thread_local std::vector<std::vector<std::string>*> tl_cycle_sinks;
        if (can_memo) {
            if (tl_memo_stack.contains(resolved)) {
                if (imported_headers) imported_headers->erase(resolved);
                if (!tl_cycle_sinks.empty()) tl_cycle_sinks.back()->push_back(resolved);
                {
                    std::lock_guard<std::mutex> lk(memo_table_ptr->mu);
                    memo_table_ptr->disk_required.insert(resolved);
                }
                const std::size_t chval = std::hash<std::string>{}(resolved);
                out += "\n#include \"_inl_" + std::to_string(chval) + ".hpp\"\n";
                return true;
            }
            const auto my_tid = std::this_thread::get_id();
            std::shared_ptr<const MemoHdrEntry> cached;
            bool claimed_inflight = false;
            bool cross_thread_cycle = false;
            {
                std::unique_lock<std::mutex> lk(memo_table_ptr->mu);
                while (true) {
                    auto mit = memo_table_ptr->entries.find(resolved);
                    if (mit != memo_table_ptr->entries.end()) {
                        cached = mit->second;
                        break;
                    }
                    auto iit = memo_table_ptr->inflight.find(resolved);
                    if (iit == memo_table_ptr->inflight.end()) {
                        memo_table_ptr->inflight.emplace(resolved, my_tid);
                        claimed_inflight = true;
                        break;
                    }
                    std::thread::id owner = iit->second;
                    bool would_cycle = (owner == my_tid);
                    std::thread::id cur = owner;
                    for (int hop = 0; !would_cycle && hop < 64; ++hop) {
                        auto wit = memo_table_ptr->waiting_on.find(cur);
                        if (wit == memo_table_ptr->waiting_on.end()) break;
                        cur = wit->second;
                        if (cur == my_tid) would_cycle = true;
                    }
                    if (would_cycle) {
                        memo_table_ptr->disk_required.insert(resolved);
                        cross_thread_cycle = true;
                        break;
                    }
                    memo_table_ptr->waiting_on[my_tid] = owner;
                    memo_table_ptr->cv.wait(lk, [&]() {
                        return memo_table_ptr->entries.contains(resolved) ||
                               !memo_table_ptr->inflight.contains(resolved);
                    });
                    memo_table_ptr->waiting_on.erase(my_tid);
                }
            }
            if (cross_thread_cycle) {
                if (imported_headers) imported_headers->erase(resolved);
                if (!tl_cycle_sinks.empty()) tl_cycle_sinks.back()->push_back(resolved);
                const std::size_t chval = std::hash<std::string>{}(resolved);
                out += "\n#include \"_inl_" + std::to_string(chval) + ".hpp\"\n";
                return true;
            }
            if (cached && cached->ok) {
                apply_hdr_delta(cached->delta);
                if (imported_headers) {
                    for (const auto& si : cached->sub_imported) imported_headers->insert(si);
                }
                for (const auto& cd : cached->cycle_deps) {
                    std::string dummy_inc;
                    inline_objc_header(cd, dummy_inc);
                }
                if (!cached->hfname.empty()) {
                    out += "\n#include \"" + cached->hfname + "\"\n";
                } else {
                    out += cached->inline_body;
                }
                return true;
            }
            if (claimed_inflight) {
                struct InflightRelease {
                    MemoHdrTable* tbl;
                    const std::string& key;
                    bool released = false;
                    ~InflightRelease() {
                        if (!released) {
                            {
                                std::lock_guard<std::mutex> lk(tbl->mu);
                                tbl->inflight.erase(key);
                            }
                            tbl->cv.notify_all();
                        }
                    }
                } rel{memo_table_ptr, resolved};
                std::vector<std::string> my_cycle_deps;
                tl_memo_stack.insert(resolved);
                tl_cycle_sinks.push_back(&my_cycle_deps);
                Transpiler htp{hdr_src, htoks};
                htp.sdk_classes_ptr = sdk_classes_ptr;
                htp.sdk_dir_str = sdk_dir_str;
                htp.project_classes_ptr = project_classes_ptr;
                htp.project_enum_types_ptr = project_enum_types_ptr;
                htp.sdk_extern_ids_ptr = sdk_extern_ids_ptr;
                htp.sdk_selectors_ptr = sdk_selectors_ptr;
                htp.sdk_class_selectors_ptr = sdk_class_selectors_ptr;
                htp.sdk_class_ret_class_ptr = sdk_class_ret_class_ptr;
                htp.project_class_ret_elem_ptr = project_class_ret_elem_ptr;
                htp.sdk_ret_class_ptr = sdk_ret_class_ptr;
                htp.project_class_protocols_ptr = project_class_protocols_ptr;
                htp.sdk_super_ptr = sdk_super_ptr;
                htp.header_index_ptr = header_index_ptr;
                htp.header_cache_ptr = header_cache_ptr;
                htp.header_tok_cache_ptr = header_tok_cache_ptr;
                htp.memo_table_ptr = memo_table_ptr;
                htp.in_standalone_hdr = true;
                htp.load_hdr_state(*memo_table_ptr->base_state);
                htp.emitted_ivar_tags.clear();
                htp.emitted_class_aliases.clear();
                std::vector<std::string> hdirs;
                if (auto sl = resolved.find_last_of('/'); sl != std::string::npos) {
                    hdirs.push_back(resolved.substr(0, sl));
                }
                for (const auto& d : include_dirs) hdirs.push_back(d);
                htp.include_dirs = std::move(hdirs);
                std::unordered_set<std::string> local_imp = *memo_table_ptr->base_imported;
                local_imp.insert(resolved);
                htp.imported_headers = &local_imp;
                htp.prescan_local_selectors();
                std::string hbody;
                hbody.reserve(hdr_src.size() + 256);
                htp.lower_range(0, htoks.empty() ? 0 : htoks.size() - 1, hbody, false);
                tl_cycle_sinks.pop_back();
                tl_memo_stack.erase(resolved);

                bool must_disk = false;
                {
                    std::lock_guard<std::mutex> lk(memo_table_ptr->mu);
                    must_disk = (memo_table_ptr->disk_required.erase(resolved) > 0);
                }
                if (!htp.has_err && htp.file_reg_entries.empty()) {
                    name_anon_typedefs(hbody);
                    const std::size_t hval = std::hash<std::string>{}(resolved);
                    const std::string guard = "__FTLC_INL_" + std::to_string(hval);
                    const bool use_disk_hdr = must_disk || !my_cycle_deps.empty() || hbody.size() >= 4096 || hbody.contains("namespace ");
                    auto ent = std::make_shared<MemoHdrEntry>();
                    ent->ok = true;
                    ent->cycle_deps = std::move(my_cycle_deps);
                    htp.extract_hdr_delta(*memo_table_ptr->base_state, ent->delta);
                    for (const auto& li : local_imp) {
                        if (!memo_table_ptr->base_imported->contains(li)) ent->sub_imported.insert(li);
                    }
                    bool ready_ok = false;
                    if (use_disk_hdr) {
                        const std::string hfname = "_inl_" + std::to_string(hval) + ".hpp";
                        const std::string hfpath = sdk_dir_str + "/" + hfname;
                        std::string file_txt;
                        file_txt.reserve(hbody.size() + 512);
                        file_txt += "#ifndef " + guard + "\n#define " + guard + "\n";
                        if (!memo_table_ptr->pch_include.empty()) {
                            file_txt += "#include \"" + memo_table_ptr->pch_include + "\"\n";
                        } else if (!memo_table_ptr->pch_inline.empty()) {
                            file_txt += memo_table_ptr->pch_inline;
                        } else if (htp.needs_runtime || hbody.contains("::ftlc_objc::")) {
                            file_txt += "#include \"ftlc_objc.hpp\"\n";
                        }
                        std::string lead_incs;
                        std::size_t body_pos = 0;
                        while (body_pos < hbody.size()) {
                            std::size_t nl = hbody.find('\n', body_pos);
                            std::size_t next_pos = (nl == std::string::npos) ? hbody.size() : nl + 1;
                            std::string_view ln(hbody.data() + body_pos, (nl == std::string::npos ? hbody.size() : nl) - body_pos);
                            std::size_t s = 0;
                            while (s < ln.size() && (ln[s] == ' ' || ln[s] == '\t' || ln[s] == '\r')) ++s;
                            std::string_view tr = ln.substr(s);
                            if (tr.empty() || tr.starts_with("//") || tr.starts_with("#include ")) {
                                if (tr.starts_with("#include ")) {
                                    lead_incs.append(tr);
                                    lead_incs.push_back('\n');
                                }
                                body_pos = next_pos;
                                continue;
                            }
                            break;
                        }
                        file_txt += lead_incs;
                        for (const auto& ca : htp.emitted_class_aliases) {
                            file_txt += "#ifndef FTLC_SWIFT_OBJC_CLASSES\nusing " + ca + " = void;\n#endif\n";
                        }
                        file_txt.append(hbody, body_pos, hbody.size() - body_pos);
                        file_txt += "\n#endif\n";
                        if (write_shared_hdr_atomic(hfpath, file_txt)) {
                            ent->hfname = hfname;
                            ready_ok = true;
                        }
                    } else {
                        std::string inl_txt;
                        inl_txt.reserve(hbody.size() + 256);
                        inl_txt += "\n#ifndef " + guard + "\n#define " + guard + "\n";
                        for (const auto& ca : htp.emitted_class_aliases) {
                            inl_txt += "#ifndef FTLC_SWIFT_OBJC_CLASSES\nusing " + ca + " = void;\n#endif\n";
                        }
                        inl_txt += hbody;
                        inl_txt += "\n#endif\n";
                        ent->inline_body = std::move(inl_txt);
                        ready_ok = true;
                    }
                    if (ready_ok) {
                        {
                            std::lock_guard<std::mutex> lk(memo_table_ptr->mu);
                            memo_table_ptr->entries.try_emplace(resolved, ent);
                            memo_table_ptr->inflight.erase(resolved);
                        }
                        rel.released = true;
                        memo_table_ptr->cv.notify_all();
                        apply_hdr_delta(ent->delta);
                        if (imported_headers) {
                            for (const auto& si : ent->sub_imported) imported_headers->insert(si);
                        }
                        for (const auto& cd : ent->cycle_deps) {
                            std::string dummy_inc;
                            inline_objc_header(cd, dummy_inc);
                        }
                        if (!ent->hfname.empty()) {
                            out += "\n#include \"" + ent->hfname + "\"\n";
                        } else {
                            out += ent->inline_body;
                        }
                        return true;
                    }
                }
                auto bad = std::make_shared<MemoHdrEntry>();
                bad->ok = false;
                {
                    std::lock_guard<std::mutex> lk(memo_table_ptr->mu);
                    memo_table_ptr->entries.try_emplace(resolved, bad);
                    memo_table_ptr->inflight.erase(resolved);
                }
                rel.released = true;
                memo_table_ptr->cv.notify_all();
            }
        }

        {
            static thread_local std::unordered_set<std::string> tl_active_inlines;
            if (!is_reinclude_m && !tl_active_inlines.insert(resolved).second) {
                return true;
            }
            struct ActiveInlineGuard {
                std::unordered_set<std::string>& s;
                std::string k;
                bool active;
                ~ActiveInlineGuard() { if (active) s.erase(k); }
            } active_guard{tl_active_inlines, resolved, !is_reinclude_m};
            Transpiler htp{hdr_src, htoks};
            htp.sdk_classes_ptr = sdk_classes_ptr;
            htp.sdk_dir_str = sdk_dir_str;
            htp.project_classes_ptr = project_classes_ptr;
            htp.project_enum_types_ptr = project_enum_types_ptr;
            htp.sdk_extern_ids_ptr = sdk_extern_ids_ptr;
            htp.sdk_selectors_ptr = sdk_selectors_ptr;
            htp.sdk_class_selectors_ptr = sdk_class_selectors_ptr;
            htp.sdk_class_ret_class_ptr = sdk_class_ret_class_ptr;
            htp.project_class_ret_elem_ptr = project_class_ret_elem_ptr;
            htp.sdk_ret_class_ptr = sdk_ret_class_ptr;
            htp.project_class_protocols_ptr = project_class_protocols_ptr;
            htp.sdk_super_ptr = sdk_super_ptr;
            htp.header_index_ptr = header_index_ptr;
            htp.header_cache_ptr = header_cache_ptr;
            htp.header_tok_cache_ptr = header_tok_cache_ptr;
            htp.memo_table_ptr = memo_table_ptr;
            htp.is_objcxx = is_objcxx || has_cxx_only_hdr;
            htp.swift_c_decls = swift_c_decls;
            htp.emitted_fw_headers = std::move(emitted_fw_headers);
            htp.required_frameworks = std::move(required_frameworks);
            htp.required_fw_set = std::move(required_fw_set);
            htp.declared_classes = std::move(declared_classes);
            htp.nsstring_macros = std::move(nsstring_macros);
            htp.no_arc = no_arc;
            htp.selector_ret_types = std::move(selector_ret_types);
            htp.selector_ret_class = std::move(selector_ret_class);
            htp.selector_param_types = std::move(selector_param_types);
            htp.class_selector_ret = std::move(class_selector_ret);
            htp.class_selector_ret_class = std::move(class_selector_ret_class);
            htp.class_selector_ret_elem = std::move(class_selector_ret_elem);
            htp.void_ret_funcs = std::move(void_ret_funcs);
            htp.objc_ret_funcs = std::move(objc_ret_funcs);
            htp.struct_objc_fields = std::move(struct_objc_fields);
            htp.struct_type_objc_fields = std::move(struct_type_objc_fields);
            htp.objc_method_macros = std::move(objc_method_macros);
            htp.objc_func_method_macros = std::move(objc_func_method_macros);
            htp.macro_used_idents = std::move(macro_used_idents);
            htp.emitted_class_aliases = std::move(emitted_class_aliases);
            htp.emitted_ivar_tags = std::move(emitted_ivar_tags);
            htp.typedef_names = std::move(typedef_names);
            htp.block_typedefs = std::move(block_typedefs);
            htp.class_super = std::move(class_super);
            htp.class_alias_macros = class_alias_macros;
            htp.class_protocols = std::move(class_protocols);
            htp.class_generic_params = std::move(class_generic_params);
            htp.class_ivars = std::move(class_ivars);
            htp.class_ivar_accessor = std::move(class_ivar_accessor);
            htp.class_ivar_objc_class = std::move(class_ivar_objc_class);
            htp.class_props = std::move(class_props);
            htp.class_prop_ivars = std::move(class_prop_ivars);
            htp.class_prop_ivar_objc_class = std::move(class_prop_ivar_objc_class);
            htp.include_dirs = include_dirs;
            std::unordered_set<std::string> local_imp;
            std::unordered_set<std::string> saved_ivar_tags;
            if (!sdk_dir_str.empty() && hdr_src.contains("namespace ")) {
                local_imp.insert(resolved);
                htp.imported_headers = &local_imp;
                saved_ivar_tags = std::move(htp.emitted_ivar_tags);
                htp.emitted_ivar_tags.clear();
            } else {
                htp.imported_headers = imported_headers;
            }
            htp.needs_runtime = needs_runtime;
            htp.current_impl_class = current_impl_class;
            htp.in_method_body = in_method_body;
            htp.prescan_local_selectors();
            std::string hbody;
            htp.lower_range(0, htoks.empty() ? 0 : htoks.size() - 1, hbody, false);
            emitted_fw_headers = std::move(htp.emitted_fw_headers);
            required_frameworks = std::move(htp.required_frameworks);
            required_fw_set = std::move(htp.required_fw_set);
            declared_classes = std::move(htp.declared_classes);
            nsstring_macros = std::move(htp.nsstring_macros);
            selector_ret_types = std::move(htp.selector_ret_types);
            selector_ret_class = std::move(htp.selector_ret_class);
            selector_param_types = std::move(htp.selector_param_types);
            class_selector_ret = std::move(htp.class_selector_ret);
            class_selector_ret_class = std::move(htp.class_selector_ret_class);
            class_selector_ret_elem = std::move(htp.class_selector_ret_elem);
            void_ret_funcs = std::move(htp.void_ret_funcs);
            objc_ret_funcs = std::move(htp.objc_ret_funcs);
            struct_objc_fields = std::move(htp.struct_objc_fields);
            struct_type_objc_fields = std::move(htp.struct_type_objc_fields);
            objc_method_macros = std::move(htp.objc_method_macros);
            objc_func_method_macros = std::move(htp.objc_func_method_macros);
            macro_used_idents = std::move(htp.macro_used_idents);
            emitted_class_aliases = std::move(htp.emitted_class_aliases);
            emitted_ivar_tags = std::move(htp.emitted_ivar_tags);
            for (const auto& t : saved_ivar_tags) emitted_ivar_tags.insert(t);
            typedef_names = std::move(htp.typedef_names);
            block_typedefs = std::move(htp.block_typedefs);
            class_super = std::move(htp.class_super);
            class_protocols = std::move(htp.class_protocols);
            class_generic_params = std::move(htp.class_generic_params);
            class_ivars = std::move(htp.class_ivars);
            class_ivar_accessor = std::move(htp.class_ivar_accessor);
            class_ivar_objc_class = std::move(htp.class_ivar_objc_class);
            class_props = std::move(htp.class_props);
            class_prop_ivars = std::move(htp.class_prop_ivars);
            class_prop_ivar_objc_class = std::move(htp.class_prop_ivar_objc_class);
            for (auto& re : htp.file_reg_entries) file_reg_entries.push_back(std::move(re));
            needs_runtime = needs_runtime || htp.needs_runtime;
            if (!htp.has_err) {
                if (is_objc_file) {
                    out += hbody;
                } else {
                    std::size_t hval = std::hash<std::string>{}(resolved);
                    std::string guard = "__FTLC_INL_" + std::to_string(hval);
                    if (!sdk_dir_str.empty() && hbody.contains("namespace ")) {
                        std::string hfname = "_inl_" + std::to_string(hval) + ".hpp";
                        std::string hfpath = sdk_dir_str + "/" + hfname;
                        name_anon_typedefs(hbody);
                        std::string file_txt = "#ifndef " + guard + "\n#define " + guard + "\n";
                        for (const auto& ca : emitted_class_aliases) {
                            file_txt += "#ifndef FTLC_SWIFT_OBJC_CLASSES\nusing " + ca + " = void;\n#endif\n";
                        }
                        file_txt += hbody + "\n#endif\n";
                        write_shared_hdr_atomic(hfpath, file_txt);
                        out += "\n#include \"" + hfname + "\"\n";
                        return true;
                    }
                    out += "\n#ifndef " + guard + "\n#define " + guard + "\n";
                    out += hbody;
                    out += "\n#endif\n";
                }
                return true;
            }
        }
        return false;
    }

    // Unified postfix lowering for Obj-C expressions (`.prop`, `.prop = rhs`, `[idx]`, `[idx] = rhs`).
    // Automatically terminates as soon as `cur_ty != "::ftlc_objc::id"` (e.g. `NSRect`, `CGSize`, `NSRange`),
    // leaving subsequent C struct field accesses (`.origin.y`, `.size.width`, `.location`) intact.
    std::size_t scan_assign_rhs_end(std::size_t start, std::size_t limit) const {
        std::size_t rhs_end = start;
        int ternary_depth = 0;
        while (rhs_end < limit) {
            TokKind rk = toks[rhs_end].kind;
            if (rk == TokKind::Semi || rk == TokKind::Comma || rk == TokKind::RParen ||
                rk == TokKind::RBracket || rk == TokKind::RBrace) {
                break;
            }
            if (rk == TokKind::Question) {
                ++ternary_depth;
                ++rhs_end;
            } else if (rk == TokKind::Colon) {
                if (ternary_depth > 0) { --ternary_depth; ++rhs_end; }
                else break;
            } else if (rk == TokKind::LParen || rk == TokKind::LBracket || rk == TokKind::LBrace ||
                       rk == TokKind::AtLParen || rk == TokKind::AtLBracket || rk == TokKind::AtLBrace) {
                std::size_t mc = find_matching(rhs_end);
                rhs_end = (mc < limit) ? (mc + 1) : limit;
            } else {
                ++rhs_end;
            }
        }
        return rhs_end;
    }

    std::size_t lower_objc_postfix(std::string expr, std::string cur_ty, std::string cur_cls,
                                   std::size_t next_i, std::size_t limit, std::string& out,
                                   std::string cur_elem_cls = {}) {
        while (!parse_only && next_i < limit) {
            if (cur_ty != "::ftlc_objc::id") {
                if (toks[next_i].kind == TokKind::LBracket && cur_ty.ends_with("*")) {
                    std::size_t rb = find_matching(next_i);
                    if (rb + 2 < limit && toks[rb + 1].kind == TokKind::Dot && toks[rb + 2].kind == TokKind::Ident &&
                        struct_objc_fields.contains(std::string(text(rb + 2)))) {
                        std::string idx_s;
                        lower_range(next_i + 1, rb, idx_s, false);
                        expr += "[" + idx_s + "]";
                        next_i = rb + 1;
                        continue;
                    }
                }
                if (next_i + 1 < limit && (toks[next_i].kind == TokKind::Dot || toks[next_i].kind == TokKind::Arrow) &&
                    toks[next_i + 1].kind == TokKind::Ident) {
                    std::string fn_f(text(next_i + 1));
                    if (auto fit = struct_objc_fields.find(fn_f); fit != struct_objc_fields.end()) {
                        expr += std::string(text(next_i)) + fn_f;
                        cur_ty = "::ftlc_objc::id";
                        cur_cls = fit->second;
                        cur_elem_cls.clear();
                        next_i += 2;
                        continue;
                    }
                }
                break;
            }
            if (next_i + 1 < limit && toks[next_i].kind == TokKind::Arrow && toks[next_i + 1].kind == TokKind::Ident) {
                std::string iv(text(next_i + 1));
                IvarLookup info;
                if (!cur_cls.empty()) {
                    info = lookup_ivar_info(cur_cls, iv);
                }
                // Fallback when container element class was erased (e.g. `_rows[y]->_line`):
                // resolve unique Obj-C ivar across `@interface` associated-object structs in this TU.
                if (!info.found && iv.starts_with("_")) {
                    std::string found_cls;
                    int hits = 0;
                    for (const auto& [cn, amap] : class_ivar_accessor) {
                        if (amap.contains(iv)) { found_cls = cn; ++hits; }
                    }
                    if (hits == 1) info = lookup_ivar_info(found_cls, iv);
                }
                if (info.found) {
                    needs_runtime = true;
                    expr = info.accessor + "(" + expr + ")." + iv;
                    cur_ty = info.type;
                    cur_cls = info.objc_class;
                    next_i += 2;
                    continue;
                }
            }
            if (next_i + 1 < limit && toks[next_i].kind == TokKind::Dot && toks[next_i + 1].kind == TokKind::Ident) {
                std::string prop(text(next_i + 1));
                needs_runtime = true;
                auto make_setter = [&]() {
                    std::string s = "set";
                    s += static_cast<char>(std::toupper(static_cast<unsigned char>(prop[0])));
                    s += prop.substr(1);
                    s += ":";
                    return s;
                };
                if (next_i + 2 < limit && toks[next_i + 2].kind == TokKind::Assign) {
                    std::size_t rhs_end = scan_assign_rhs_end(next_i + 3, limit);
                    std::string setter = make_setter();
                    std::string rhs_str;
                    lower_range(next_i + 3, rhs_end, rhs_str, false);
                    out += "::ftlc_objc::prop_set(" + expr + ", FTLC_SEL(\"" + setter + "\"), " + rhs_str + ")";
                    return rhs_end;
                }
                if (next_i + 2 < limit && toks[next_i + 2].kind == TokKind::Op) {
                    std::string_view op = text(next_i + 2);
                    if (op == "++" || op == "--") {
                        std::string pty = lookup_sel_ret_for(cur_cls, prop);
                        std::string setter = make_setter();
                        std::string get_e = "::ftlc_objc::msg_send<" + pty + ">(" + expr + ", FTLC_SEL(\"" + prop + "\"))";
                        out += "::ftlc_objc::prop_set(" + expr + ", FTLC_SEL(\"" + setter + "\"), (" + get_e + (op == "++" ? " + 1))" : " - 1))");
                        return next_i + 3;
                    }
                    if (op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "|=" || op == "&=" || op == "^=") {
                        std::size_t rhs_end = scan_assign_rhs_end(next_i + 3, limit);
                        std::string pty = lookup_sel_ret_for(cur_cls, prop);
                        std::string setter = make_setter();
                        std::string rhs_str;
                        lower_range(next_i + 3, rhs_end, rhs_str, false);
                        std::string get_e = "::ftlc_objc::msg_send<" + pty + ">(" + expr + ", FTLC_SEL(\"" + prop + "\"))";
                        std::string bin_op(1, op[0]);
                        out += "::ftlc_objc::prop_set(" + expr + ", FTLC_SEL(\"" + setter + "\"), (" + get_e + " " + bin_op + " (" + rhs_str + ")))";
                        return rhs_end;
                    }
                }
                const bool is_cls_recv_expr = expr.starts_with("FTLC_CLASS(");
                cur_ty = lookup_sel_ret_for(cur_cls, prop, is_cls_recv_expr);
                if ((prop == "firstObject" || prop == "lastObject" || prop == "anyObject") && !cur_elem_cls.empty()) {
                    cur_cls = cur_elem_cls;
                    cur_elem_cls.clear();
                } else {
                    std::string next_elem = lookup_sel_ret_elem_for(cur_cls, prop, is_cls_recv_expr);
                    cur_cls = lookup_sel_ret_class_for(cur_cls, prop, is_cls_recv_expr);
                    cur_elem_cls = std::move(next_elem);
                }
                expr = "ftlc_objc::msg_send<" + cur_ty + ">(" + expr + ", FTLC_SEL(\"" + prop + "\"))";
                next_i += 2;
                continue;
            }
            if (toks[next_i].kind == TokKind::LBracket) {
                std::size_t rb = find_matching(next_i);
                if (rb >= limit) break;
                std::string idx_str;
                lower_range(next_i + 1, rb, idx_str, false);
                needs_runtime = true;
                if (rb + 1 < limit && toks[rb + 1].kind == TokKind::Assign) {
                    std::size_t rhs_end = scan_assign_rhs_end(rb + 2, limit);
                    std::string rhs_str;
                    lower_range(rb + 2, rhs_end, rhs_str, false);
                    out += "::ftlc_objc::subscript_set(" + expr + ", " + idx_str + ", " + rhs_str + ")";
                    return rhs_end;
                }
                expr = "::ftlc_objc::subscript_get(" + expr + ", " + idx_str + ")";
                cur_ty = "::ftlc_objc::id";
                cur_cls = cur_elem_cls;
                cur_elem_cls.clear();
                next_i = rb + 1;
                continue;
            }
            if (toks[next_i].kind == TokKind::LParen) {
                std::size_t rp = find_matching(next_i);
                if (rp >= limit) break;
                std::string args_str;
                lower_range(next_i + 1, rp, args_str, false);
                needs_runtime = true;
                expr = "::ftlc_objc::invoke_id_block(" + expr + (args_str.empty() ? "" : (", " + args_str)) + ")";
                cur_ty = "::ftlc_objc::id";
                cur_cls.clear();
                next_i = rp + 1;
                continue;
            }
            break;
        }
        if (!parse_only) out += expr;
        return next_i;
    }

    // Parse a cast operand starting at `start` up to `limit` (exclusive), returning next index.
    std::size_t parse_cast_operand(std::size_t start, std::size_t limit, std::string& out) {
        std::size_t i = start;
        // Unary prefix operators
        while (i < limit) {
            TokKind k = toks[i].kind;
            if (k == TokKind::Star || k == TokKind::Amp || k == TokKind::Plus ||
                k == TokKind::Minus || k == TokKind::Bang || k == TokKind::Tilde ||
                (k == TokKind::Op && (text(i) == "++" || text(i) == "--"))) {
                if (!parse_only) out += text(i);
                ++i;
            } else {
                break;
            }
        }
        if (i >= limit) return i;

        // Primary expression
        TokKind k = toks[i].kind;
        if (k == TokKind::LParen) {
            // Could be C-style cast or parenthesized expr
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '('");
                return limit;
            }
            i = lower_paren(i, close, out);
        } else if (k == TokKind::LBracket) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '['");
                return limit;
            }
            i = lower_bracket(i, close, limit, out);
        } else if (k == TokKind::AtString || k == TokKind::AtNumber || k == TokKind::AtLParen ||
                   k == TokKind::AtLBracket || k == TokKind::AtLBrace || k == TokKind::AtIdent) {
            i = lower_at(i, limit, out);
        } else if (k == TokKind::Ident && text(i) == "CFSTR" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
            i = lower_cfstr(i, limit, out);
        } else if (k == TokKind::Ident) {
            i = lower_one(i, limit, out, false);
        } else {
            if (!parse_only) emit_simple_token(i, out);
            ++i;
        }

        // Postfix operators: ::id, .id, ->id, (args), [idx], ++, --
        while (i < limit && !has_err) {
            TokKind pk = toks[i].kind;
            if (pk == TokKind::ColonColon || pk == TokKind::Dot || pk == TokKind::Arrow) {
                if (!parse_only) out += text(i);
                ++i;
                if (i < limit && toks[i].kind == TokKind::Ident) {
                    if (!parse_only) out += text(i);
                    ++i;
                }
            } else if (pk == TokKind::LParen) {
                std::size_t close = find_matching(i);
                if (close >= limit) {
                    fail(i, "unmatched '('");
                    return limit;
                }
                if (!parse_only) out += '(';
                lower_range(i + 1, close, out, false);
                if (!parse_only) out += ')';
                i = close + 1;
            } else if (pk == TokKind::LBracket) {
                std::size_t close = find_matching(i);
                if (close >= limit) {
                    fail(i, "unmatched '['");
                    return limit;
                }
                if (!parse_only) out += '[';
                lower_range(i + 1, close, out, false);
                if (!parse_only) out += ']';
                i = close + 1;
            } else if (pk == TokKind::Op && (text(i) == "++" || text(i) == "--")) {
                if (!parse_only) out += text(i);
                ++i;
            } else {
                break;
            }
        }
        return i;
    }

    // Lower `CFSTR("...")` -> `::ftlc_objc::cfstr("...")`
    std::size_t lower_cfstr(std::size_t i, std::size_t limit, std::string& out) {
        std::size_t close = find_matching(i + 1);
        if (close >= limit) {
            fail(i + 1, "unmatched '(' in CFSTR");
            return limit;
        }
        needs_runtime = true;
        if (!parse_only) {
            out += "::ftlc_objc::cfstr(";
            lower_range(i + 2, close, out, false);
            out += ')';
        }
        return close + 1;
    }

    // Lower `(__bridge T)expr`, `(__bridge_retained T)expr`, `(__bridge_transfer T)expr`, or normal `(...)`.
    std::size_t lower_paren(std::size_t open_idx, std::size_t close_idx, std::string& out) {
        if (open_idx + 2 < close_idx && toks[open_idx + 1].kind == TokKind::Ident) {
            std::string_view kw = text(open_idx + 1);
            if (kw == "__bridge" || kw == "__bridge_retained" || kw == "__bridge_transfer") {
                needs_runtime = true;
                std::string cast_type;
                for (std::size_t t = open_idx + 2; t < close_idx; ++t) {
                    if (toks[t].kind == TokKind::Ident && is_objc_qualifier(text(t))) continue;
                    if (!cast_type.empty()) cast_type += ' ';
                    cast_type += text(t);
                }
                if (cast_type.contains('^') || cast_type.contains('<')) {
                    cast_type = normalize_objc_type(cast_type);
                }
                std::string operand;
                std::size_t next = parse_cast_operand(close_idx + 1, toks.size() - 1, operand);
                if (!parse_only) {
                    if (kw == "__bridge") out += "::ftlc_objc::bridge_cast<";
                    else if (kw == "__bridge_retained") out += "::ftlc_objc::bridge_retained_cast<";
                    else out += "::ftlc_objc::bridge_transfer_cast<";
                    out += cast_type;
                    out += ">(";
                    out += operand;
                    out += ')';
                }
                return next;
            }
        }

        // Detect parenthesized Obj-C cast followed by subscript or dot-property: `((NSDictionary *)x)[key]` / `((Foo *)x).prop`
        if (!parse_only && open_idx + 4 < close_idx && toks[open_idx + 1].kind == TokKind::LParen) {
            std::size_t cast_close = find_matching(open_idx + 1);
            if (cast_close < close_idx && close_idx + 1 < toks.size()) {
                TokKind after = toks[close_idx + 1].kind;
                if (after == TokKind::LBracket || after == TokKind::Dot || after == TokKind::Arrow) {
                    std::string cast_raw;
                    for (std::size_t t = open_idx + 2; t < cast_close; ++t) {
                        if (!cast_raw.empty()) cast_raw += ' ';
                        cast_raw += text(t);
                    }
                    std::string cast_cls = extract_objc_class_from_type(cast_raw);
                    if (!cast_cls.empty() || cast_raw == "id") {
                        std::string inner_expr = "(";
                        lower_range(open_idx + 1, close_idx, inner_expr, true);
                        inner_expr += trivia(close_idx);
                        inner_expr += ')';
                        return lower_objc_postfix(std::move(inner_expr), "::ftlc_objc::id", std::move(cast_cls),
                                                  close_idx + 1, toks.size() - 1, out);
                    }
                }
            }
        }

        // Detect parenthesized Obj-C expression followed by `.prop` or `[idx]`, e.g. `(self.a ?: b).CGColor`, `(cond ? x : y).prop`
        // Never treat a C/C++ function call argument list `fn(...)` as a parenthesized expression,
        // but DO allow C/C++ keywords like `return (...).prop`!
        bool is_call_args = false;
        if (open_idx > 0 && toks[open_idx - 1].kind == TokKind::Ident) {
            std::string_view prev_w = text(open_idx - 1);
            is_call_args = (prev_w != "return" && prev_w != "throw" && prev_w != "co_return" &&
                            prev_w != "co_await" && prev_w != "case" && prev_w != "else" && prev_w != "delete");
        }
        if (!parse_only && !is_call_args && brace_depth > 0 && close_idx + 1 < toks.size()) {
            TokKind after = toks[close_idx + 1].kind;
            const bool is_dot_or_sub =
                (after == TokKind::LBracket) ||
                (after == TokKind::Dot && close_idx + 2 < toks.size() && toks[close_idx + 2].kind == TokKind::Ident);
            if (is_dot_or_sub) {
                std::string inner_buf;
                lower_range(open_idx + 1, close_idx, inner_buf, true);
                bool looks_objc_id = false;
                std::string deduced_cls;
                // Trim leading whitespace of inner_buf for prefix check
                std::size_t ns = 0;
                while (ns < inner_buf.size() && std::isspace(static_cast<unsigned char>(inner_buf[ns]))) ++ns;
                std::string_view iv(inner_buf.data() + ns, inner_buf.size() - ns);
                if (iv.starts_with("::ftlc_objc::msg_send<::ftlc_objc::id>") ||
                    iv.starts_with("ftlc_objc::msg_send<::ftlc_objc::id>") ||
                    iv.starts_with("::ftlc_objc::subscript_get(") ||
                    iv.starts_with("::ftlc_objc::ns_") ||
                    iv.starts_with("FTLC_CLASS(")) {
                    // Make sure it didn't already end in a C struct field access
                    if (!iv.ends_with(".origin") && !iv.ends_with(".size") && !iv.ends_with(".x") &&
                        !iv.ends_with(".y") && !iv.ends_with(".width") && !iv.ends_with(".height") &&
                        !iv.ends_with(".location") && !iv.ends_with(".length")) {
                        looks_objc_id = true;
                    }
                }
                if (!looks_objc_id) {
                    // Dereferenced pointer to Obj-C object: `(*eaOut).url`
                    if (open_idx + 3 == close_idx && toks[open_idx + 1].kind == TokKind::Star &&
                        toks[open_idx + 2].kind == TokKind::Ident) {
                        std::string mv = mangle_c_ident(text(open_idx + 2));
                        if (auto pit = objc_ptr_ptr_vars.find(mv); pit != objc_ptr_ptr_vars.end()) {
                            looks_objc_id = true;
                            deduced_cls = pit->second;
                        }
                    }
                }
                if (!looks_objc_id) {
                    // Check for ternary / Elvis `?:` containing Obj-C `id` expressions or Obj-C vars
                    bool has_q = false;
                    for (std::size_t q = open_idx + 1; q < close_idx; ++q) {
                        if (toks[q].kind == TokKind::Question) { has_q = true; break; }
                    }
                    if (has_q && (inner_buf.contains("ftlc_objc::msg_send<::ftlc_objc::id>") ||
                                  inner_buf.contains("::ftlc_objc::subscript_get(") ||
                                  inner_buf.contains("::ftlc_objc::ns_") ||
                                  inner_buf.contains("nullptr"))) {
                        looks_objc_id = true;
                    } else if (has_q) {
                        for (std::size_t q = open_idx + 1; q < close_idx; ++q) {
                            if (toks[q].kind == TokKind::Ident) {
                                std::string mv = mangle_c_ident(text(q));
                                if (mv == "self" || objc_var_class.contains(mv)) {
                                    looks_objc_id = true;
                                    break;
                                }
                            }
                        }
                    } else if (open_idx + 2 == close_idx && toks[open_idx + 1].kind == TokKind::Ident) {
                        std::string mv = mangle_c_ident(text(open_idx + 1));
                        if (mv == "self") { looks_objc_id = true; deduced_cls = current_impl_class; }
                        else if (auto vit = objc_var_class.find(mv); vit != objc_var_class.end()) {
                            looks_objc_id = true;
                            deduced_cls = vit->second;
                        }
                    }
                }
                if (looks_objc_id) {
                    std::string wrapped = "(" + inner_buf + std::string(trivia(close_idx)) + ")";
                    return lower_objc_postfix(std::move(wrapped), "::ftlc_objc::id", std::move(deduced_cls),
                                              close_idx + 1, toks.size() - 1, out);
                }
                out += '(';
                out += inner_buf;
                out += trivia(close_idx);
                out += ')';
                return close_idx + 1;
            }
        }

        if (!parse_only) out += '(';
        if (!parse_only && brace_depth == 0) {
            auto saved_vars = objc_var_class;
            lower_range(open_idx + 1, close_idx, out, true);
            for (const auto& [v, vc] : objc_var_class) {
                if (!saved_vars.contains(v)) pending_param_var_class[v] = vc;
            }
            objc_var_class = std::move(saved_vars);
        } else {
            lower_range(open_idx + 1, close_idx, out, true);
        }
        if (!parse_only) {
            out += trivia(close_idx);
            out += ')';
        }
        return close_idx + 1;
    }

    // Lower Objective-C message send or C/C++ `[...]`.
    std::size_t lower_bracket(std::size_t open_idx, std::size_t close_idx, std::size_t limit, std::string& out) {
        MsgAnalysis ma = analyze_bracket(open_idx, close_idx);
        if (!ma.is_msg) {
            if (!parse_only) out += '[';
            lower_range(open_idx + 1, close_idx, out, true);
            if (!parse_only) {
                out += trivia(close_idx);
                out += ']';
            }
            return close_idx + 1;
        }

        needs_runtime = true;

        // Lower receiver and deduce its static Obj-C class for class-scoped selector dispatch
        std::string recv_str;
        std::string recv_cls;
        bool is_super_call = false;
        bool is_class_recv = false;
        if (ma.recv_end == open_idx + 2 && toks[open_idx + 1].kind == TokKind::Ident) {
            std::string_view rname = text(open_idx + 1);
            if (rname == "super" && !current_impl_class.empty()) {
                is_super_call = true;
                is_class_recv = !in_instance_method;
                recv_str = "self";
                if (auto sit = class_super.find(current_impl_class); sit != class_super.end()) recv_cls = sit->second;
            } else if (rname == "super") {
                recv_str = "self";
            } else if (rname == "self") {
                is_class_recv = !in_instance_method;
                recv_str = "self";
                recv_cls = current_impl_class;
            } else {
                std::string mangled = mangle_c_ident(rname);
                if (auto vit = objc_var_class.find(mangled); vit != objc_var_class.end()) {
                    recv_str = mangled;
                    recv_cls = vit->second;
                } else if (is_class_receiver(rname)) {
                    is_class_recv = true;
                    std::string resolved_rname(rname);
                    if (auto ait = class_alias_macros.find(resolved_rname); ait != class_alias_macros.end()) {
                        resolved_rname = ait->second;
                    }
                    recv_str = "FTLC_CLASS(\"";
                    recv_str += resolved_rname;
                    recv_str += "\")";
                    recv_cls = resolved_rname;
                } else if (in_method_body && !current_impl_class.empty()) {
                    IvarLookup info = lookup_ivar_info(current_impl_class, std::string(rname));
                    if (info.found) {
                        recv_str = info.accessor + "(self)." + std::string(rname);
                        recv_cls = info.objc_class;
                    } else {
                        recv_str = mangled;
                    }
                } else {
                    recv_str = mangled;
                }
            }
        } else if (open_idx + 2 < ma.recv_end && toks[open_idx + 1].kind == TokKind::Ident &&
                   toks[open_idx + 2].kind == TokKind::LT &&
                   find_matching_angle(open_idx + 2) + 1 == ma.recv_end &&
                   is_class_receiver(text(open_idx + 1))) {
            is_class_recv = true;
            std::string_view rname = text(open_idx + 1);
            recv_str = "FTLC_CLASS(\"";
            recv_str += rname;
            recv_str += "\")";
            recv_cls = std::string(rname);
        } else {
            lower_range(open_idx + 1, ma.recv_end, recv_str, false);
            // Deduce receiver class when receiver is a simple dot/message chain like `self.dataSource` or `[self foo]`
            if (ma.recv_end >= open_idx + 4 && toks[ma.recv_end - 2].kind == TokKind::Dot &&
                toks[ma.recv_end - 1].kind == TokKind::Ident) {
                std::string last_prop(text(ma.recv_end - 1));
                std::string base_cls;
                if (ma.recv_end == open_idx + 4 && toks[open_idx + 1].kind == TokKind::Ident) {
                    std::string bn = mangle_c_ident(text(open_idx + 1));
                    if (bn == "self") base_cls = current_impl_class;
                    else if (auto vit = objc_var_class.find(bn); vit != objc_var_class.end()) base_cls = vit->second;
                    else if (is_class_receiver(text(open_idx + 1))) base_cls = std::string(text(open_idx + 1));
                }
                recv_cls = lookup_sel_ret_class_for(base_cls, last_prop);
            } else if (ma.recv_end == open_idx + 3 && toks[open_idx + 1].kind == TokKind::LBracket) {
                // Single nested message send `[inner sel]` — find inner's last selector to propagate return class
            } else if (toks[open_idx + 1].kind == TokKind::LBracket &&
                       find_matching(open_idx + 1) + 1 == ma.recv_end) {
                std::size_t in_open = open_idx + 1;
                std::size_t in_close = ma.recv_end - 1;
                MsgAnalysis in_ma = analyze_bracket(in_open, in_close);
                if (in_ma.is_msg) {
                    std::string in_recv_cls;
                    if (in_ma.recv_end == in_open + 2 && toks[in_open + 1].kind == TokKind::Ident) {
                        std::string bn = mangle_c_ident(text(in_open + 1));
                        if (bn == "self") in_recv_cls = current_impl_class;
                        else if (auto vit = objc_var_class.find(bn); vit != objc_var_class.end()) in_recv_cls = vit->second;
                        else if (is_class_receiver(text(in_open + 1))) in_recv_cls = std::string(text(in_open + 1));
                    }
                    std::string in_sel;
                    if (!in_ma.has_keywords) {
                        in_sel = std::string(text(in_ma.recv_end));
                    } else {
                        int ip = 0, ib = 0, ic = 0, itern = 0;
                        for (std::size_t j = in_ma.recv_end; j < in_close; ++j) {
                            TokKind jk = toks[j].kind;
                            if (jk == TokKind::LParen || jk == TokKind::AtLParen) ++ip;
                            else if (jk == TokKind::RParen) --ip;
                            else if (jk == TokKind::LBracket || jk == TokKind::AtLBracket) ++ib;
                            else if (jk == TokKind::RBracket) --ib;
                            else if (jk == TokKind::LBrace || jk == TokKind::AtLBrace) ++ic;
                            else if (jk == TokKind::RBrace) --ic;
                            else if (ip == 0 && ib == 0 && ic == 0) {
                                if (jk == TokKind::Question) ++itern;
                                else if (jk == TokKind::Colon) {
                                    if (itern > 0) --itern;
                                    else {
                                        if (j > in_ma.recv_end && toks[j - 1].kind == TokKind::Ident) in_sel += text(j - 1);
                                        in_sel += ':';
                                    }
                                }
                            }
                        }
                    }
                    if (!in_sel.empty()) recv_cls = lookup_sel_ret_class_for(in_recv_cls, in_sel);
                }
            }
        }

        // Unary message send `[recv sel]`
        if (!ma.has_keywords) {
            std::string_view sel_name = text(ma.recv_end);
            if (!parse_only) {
                std::string sel_s(sel_name);
                if (active_macro_params.contains(sel_s)) {
                    std::string msg_expr = "::ftlc_objc::msg_send_dyn(" + recv_str + ", ::ftlc_objc::register_sel(#" + sel_s + "))";
                    return lower_objc_postfix(std::move(msg_expr), "::ftlc_objc::id", {}, close_idx + 1, limit, out);
                }
                std::string ret_ty = lookup_sel_ret_for(recv_cls, sel_s, is_class_recv);
                std::string ret_cls = lookup_sel_ret_class_for(recv_cls, sel_s, is_class_recv);
                std::string ret_elem = lookup_sel_ret_elem_for(recv_cls, sel_s, is_class_recv);
                std::string msg_expr;
                if (is_super_call) {
                    msg_expr = " ftlc_objc::msg_send_super<" + ret_ty + ">(self, FTLC_CLASS(\"" +
                               current_impl_class + "\"), FTLC_SEL(\"" + sel_s + "\"))";
                } else {
                    msg_expr = " ftlc_objc::msg_send<" + ret_ty + ">(" + recv_str +
                               ", FTLC_SEL(\"" + sel_s + "\"))";
                }
                return lower_objc_postfix(std::move(msg_expr), std::move(ret_ty), std::move(ret_cls), close_idx + 1, limit, out, std::move(ret_elem));
            }
            return close_idx + 1;
        }

        // Keyword message send `[recv k1:a1 k2:a2 ... (, varargs...)]`
        std::string selector;
        std::string dyn_sel_expr;
        bool has_macro_paste_sel = false;
        std::vector<std::string> args;

        std::size_t cur = ma.recv_end;
        while (cur < close_idx && !has_err) {
            if (toks[cur].kind == TokKind::Ident) {
                // Check for macro token-pasted keyword: e.g. `write##TYPE:` or `enumerate##NAME##ValuesWithBlock:`
                std::size_t kp = cur;
                std::vector<std::string> pieces;
                pieces.emplace_back(text(kp));
                bool pasted = false;
                while (kp + 2 < close_idx && toks[kp + 1].kind == TokKind::Op && text(kp + 1) == "##" &&
                       toks[kp + 2].kind == TokKind::Ident) {
                    pasted = true;
                    pieces.emplace_back(text(kp + 2));
                    kp += 2;
                }
                if (kp + 1 < close_idx && toks[kp + 1].kind == TokKind::Colon) {
                    if (pasted) {
                        has_macro_paste_sel = true;
                        for (const auto& pc : pieces) {
                            if (!dyn_sel_expr.empty()) dyn_sel_expr += ' ';
                            if (active_macro_params.contains(pc)) { dyn_sel_expr += '#'; dyn_sel_expr += pc; }
                            else { dyn_sel_expr += '"'; dyn_sel_expr += pc; dyn_sel_expr += '"'; }
                        }
                        dyn_sel_expr += " \":\"";
                    } else {
                        selector += pieces[0];
                        selector += ':';
                        if (!dyn_sel_expr.empty()) dyn_sel_expr += ' ';
                        if (active_macro_params.contains(pieces[0])) {
                            has_macro_paste_sel = true;
                            dyn_sel_expr += '#' + pieces[0] + " \":\"";
                        } else {
                            dyn_sel_expr += '"' + pieces[0] + ":\"";
                        }
                    }
                    cur = kp + 2;
                } else {
                    fail(cur, "expected selector keyword in Objective-C message send");
                    return close_idx + 1;
                }
            } else if (toks[cur].kind == TokKind::Colon) {
                selector += ':';
                if (!dyn_sel_expr.empty()) dyn_sel_expr += ' ';
                dyn_sel_expr += "\":\"";
                ++cur;
            } else {
                // Unexpected token where keyword was expected; break cleanly
                fail(cur, "expected selector keyword in Objective-C message send");
                return close_idx + 1;
            }

            // Find end of this argument: next top-level non-ternary `:` (preceded by optional Ident), or top-level `,` (variadic), or close_idx
            int p = 0, b = 0, c = 0;
            int ternary_depth = 0;
            std::size_t arg_end = close_idx;
            std::size_t next_kw = close_idx;
            bool hit_varargs = false;

            for (std::size_t j = cur; j < close_idx; ++j) {
                TokKind k = toks[j].kind;
                if (k == TokKind::LParen || k == TokKind::AtLParen) { ++p; continue; }
                if (k == TokKind::RParen) { --p; continue; }
                if (k == TokKind::LBracket || k == TokKind::AtLBracket) { ++b; continue; }
                if (k == TokKind::RBracket) { --b; continue; }
                if (k == TokKind::LBrace || k == TokKind::AtLBrace) { ++c; continue; }
                if (k == TokKind::RBrace) { --c; continue; }
                if (p != 0 || b != 0 || c != 0) continue;
                // Skip Obj-C generic `<A, B>` inside block return types so `,` isn't mistaken for varargs
                if (k == TokKind::LT && j > cur && toks[j - 1].kind == TokKind::Ident &&
                    (text(j - 1) == "id" || is_known_objc_class(text(j - 1)))) {
                    std::size_t gt = find_matching_angle(j);
                    if (gt < close_idx) { j = gt; continue; }
                }

                if (k == TokKind::Question) {
                    ++ternary_depth;
                } else if (k == TokKind::Colon) {
                    if (ternary_depth > 0) {
                        --ternary_depth;
                    } else {
                        if (j > cur + 1 && toks[j - 1].kind == TokKind::Ident) {
                            std::size_t kw_s = j - 1;
                            while (kw_s > cur + 2 && toks[kw_s - 1].kind == TokKind::Op &&
                                   text(kw_s - 1) == "##" && toks[kw_s - 2].kind == TokKind::Ident) {
                                kw_s -= 2;
                            }
                            arg_end = kw_s;
                            next_kw = kw_s;
                        } else {
                            arg_end = j;
                            next_kw = j;
                        }
                        break;
                    }
                } else if (k == TokKind::Comma) {
                    arg_end = j;
                    next_kw = j + 1;
                    hit_varargs = true;
                    break;
                }
            }

            std::string arg_str;
            lower_range(cur, arg_end, arg_str, false);
            args.push_back(std::move(arg_str));

            if (hit_varargs) {
                // Split remaining comma-separated variadic args
                std::size_t vcur = next_kw;
                while (vcur < close_idx && !has_err) {
                    int vp = 0, vb = 0, vc = 0;
                    std::size_t vend = close_idx;
                    for (std::size_t j = vcur; j < close_idx; ++j) {
                        TokKind k = toks[j].kind;
                        if (k == TokKind::LParen || k == TokKind::AtLParen) ++vp;
                        else if (k == TokKind::RParen) --vp;
                        else if (k == TokKind::LBracket || k == TokKind::AtLBracket) ++vb;
                        else if (k == TokKind::RBracket) --vb;
                        else if (k == TokKind::LBrace || k == TokKind::AtLBrace) ++vc;
                        else if (k == TokKind::RBrace) --vc;
                        else if (vp == 0 && vb == 0 && vc == 0 && k == TokKind::Comma) {
                            vend = j;
                            break;
                        }
                    }
                    std::string vstr;
                    lower_range(vcur, vend, vstr, false);
                    args.push_back(std::move(vstr));
                    vcur = (vend < close_idx) ? vend + 1 : close_idx;
                }
                break;
            }
            cur = next_kw;
        }

        if (!parse_only) {
            if (has_macro_paste_sel && !dyn_sel_expr.empty()) {
                std::string msg_expr = "::ftlc_objc::msg_send_dyn(" + recv_str + ", ::ftlc_objc::register_sel(" + dyn_sel_expr + ")";
                for (const auto& a : args) { msg_expr += ", "; msg_expr += a; }
                msg_expr += ')';
                return lower_objc_postfix(std::move(msg_expr), "::ftlc_objc::id", {}, close_idx + 1, limit, out);
            }
            // Handle macro-parameterized 1-arg selector like `[resultSet sel:0]` inside a `#define` body
            if (args.size() == 1 && !selector.empty() && selector.back() == ':') {
                std::string bare = selector.substr(0, selector.size() - 1);
                if (active_macro_params.contains(bare)) {
                    std::string msg_expr = "::ftlc_objc::msg_send_dyn(" + recv_str + ", ::ftlc_objc::register_sel(#" + bare + " \":\"), " + args[0] + ")";
                    return lower_objc_postfix(std::move(msg_expr), "::ftlc_objc::id", {}, close_idx + 1, limit, out);
                }
            }
            std::string ret_ty = lookup_sel_ret_for(recv_cls, selector, is_class_recv);
            std::string ret_cls = lookup_sel_ret_class_for(recv_cls, selector, is_class_recv);
            std::string ret_elem = lookup_sel_ret_elem_for(recv_cls, selector, is_class_recv);
            const bool is_varargs = (selector == "stringWithFormat:" ||
                                     selector == "localizedStringWithFormat:" ||
                                     selector == "initWithFormat:" ||
                                     selector == "appendFormat:");
            const bool is_nil_term = (selector == "arrayWithObjects:" ||
                                      selector == "initWithObjects:" ||
                                      selector == "setWithObjects:" ||
                                      selector == "orderedSetWithObjects:" ||
                                      selector == "dictionaryWithObjectsAndKeys:" ||
                                      selector == "initWithObjectsAndKeys:");
            std::string msg_expr;
            if (is_super_call) {
                msg_expr = " ftlc_objc::msg_send_super<" + ret_ty + ">(self, FTLC_CLASS(\"" +
                           current_impl_class + "\"), FTLC_SEL(\"" + selector + "\")";
            } else {
                const char* fn_name = is_varargs ? " ftlc_objc::msg_send_varargs<"
                                    : is_nil_term ? " ftlc_objc::msg_send_nil_term<"
                                    : " ftlc_objc::msg_send<";
                msg_expr = std::string(fn_name) +
                           ret_ty + ">(" + recv_str + ", FTLC_SEL(\"" + selector + "\")";
            }
            for (std::size_t ai = 0; ai < args.size(); ++ai) {
                msg_expr += ", ";
                std::string fp = lookup_sel_float_param(selector, ai);
                if (fp == "double" || fp == "float") {
                    msg_expr += "::ftlc_objc::fp_arg<" + fp + ">(" + args[ai] + ")";
                } else {
                    msg_expr += args[ai];
                }
            }
            msg_expr += ')';
            return lower_objc_postfix(std::move(msg_expr), std::move(ret_ty), std::move(ret_cls), close_idx + 1, limit, out, std::move(ret_elem));
        }
        return close_idx + 1;
    }

    // Lower `for (...)` — detects ObjC fast enumeration `for (Type var in expr)`
    std::size_t lower_for(std::size_t for_idx, std::size_t limit, std::string& out) {
        if (for_idx + 1 >= limit || toks[for_idx + 1].kind != TokKind::LParen) {
            if (!parse_only) out += "for";
            return for_idx + 1;
        }
        std::size_t lp = for_idx + 1;
        std::size_t rp = find_matching(lp);
        if (rp >= limit) {
            fail(lp, "unmatched '(' in for statement");
            return limit;
        }

        // Scan top-level inside for (...) for `;`, `:`, or `in`
        int p = 0, b = 0, c = 0;
        std::size_t in_idx = toks.size();
        bool is_cpp_for = false;
        for (std::size_t j = lp + 1; j < rp; ++j) {
            TokKind k = toks[j].kind;
            if (k == TokKind::LParen || k == TokKind::AtLParen) ++p;
            else if (k == TokKind::RParen) --p;
            else if (k == TokKind::LBracket || k == TokKind::AtLBracket) ++b;
            else if (k == TokKind::RBracket) --b;
            else if (k == TokKind::LBrace || k == TokKind::AtLBrace) ++c;
            else if (k == TokKind::RBrace) --c;
            else if (p == 0 && b == 0 && c == 0) {
                if (k == TokKind::Semi || k == TokKind::Colon) {
                    is_cpp_for = true;
                    break;
                }
                if (k == TokKind::Ident && text(j) == "in") {
                    in_idx = j;
                    break;
                }
            }
        }

        if (is_cpp_for || in_idx == toks.size()) {
            if (!parse_only) out += "for (";
            lower_range(lp + 1, rp, out, true);
            if (!parse_only) {
                out += trivia(rp);
                out += ')';
            }
            return rp + 1;
        }

        // ObjC fast enumeration: `for (LHS in RHS) body`
        needs_runtime = true;
        std::string rhs;
        lower_range(in_idx + 1, rp, rhs, false);

        // Parse LHS: either `var` (existing variable), `Ret (^var)(Args)`, or `Type var`
        std::string lhs_var;
        bool is_decl = (in_idx - (lp + 1) > 1);
        if (is_decl) {
            std::string lhs_type;
            std::string lhs_cls;
            bool is_block_var = false;
            // Detect `for (Ret (^var)(Args) in expr)`
            std::size_t lp_c = in_idx;
            for (std::size_t j = lp + 1; j + 1 < in_idx; ++j) {
                if (toks[j].kind == TokKind::LParen && toks[j + 1].kind == TokKind::Caret) {
                    lp_c = j;
                    break;
                }
            }
            if (lp_c < in_idx) {
                std::size_t rp_c = find_matching(lp_c);
                if (rp_c + 1 < in_idx && toks[rp_c + 1].kind == TokKind::LParen) {
                    std::size_t ac = find_matching(rp_c + 1);
                    if (ac < in_idx) {
                        std::string ret_s;
                        lower_range(lp + 1, lp_c, ret_s, false);
                        for (std::size_t t = lp_c + 2; t < rp_c; ++t) {
                            if (toks[t].kind == TokKind::Ident && !is_objc_qualifier(text(t))) lhs_var = std::string(text(t));
                        }
                        std::string args_s;
                        lower_range(rp_c + 2, ac, args_s, false);
                        while (!args_s.empty() && args_s.front() == ' ') args_s.erase(args_s.begin());
                        while (!args_s.empty() && args_s.back() == ' ') args_s.pop_back();
                        if (args_s == "void") args_s.clear();
                        lhs_type = "::ftlc_objc::Block<" + normalize_objc_type(ret_s) + "(" + args_s + ")>";
                        is_block_var = true;
                    }
                }
            }
            if (!is_block_var) {
                std::size_t var_idx = in_idx - 1;
                std::string prev_id;
                std::string lhs_type_raw;
                for (std::size_t j = lp + 1; j < var_idx; ++j) {
                    if (!lhs_type_raw.empty()) lhs_type_raw += ' ';
                    lhs_type_raw += text(j);
                    if (toks[j].kind == TokKind::Ident && is_objc_qualifier(text(j))) continue;
                    if (toks[j].kind == TokKind::LT && (prev_id == "id" || is_known_objc_class(prev_id))) {
                        std::size_t gt = find_matching_angle(j);
                        if (gt < var_idx) {
                            for (std::size_t g = j + 1; g <= gt; ++g) { lhs_type_raw += ' '; lhs_type_raw += text(g); }
                            j = gt;
                            continue;
                        }
                    }
                    if (toks[j].kind == TokKind::Ident) prev_id = std::string(text(j));
                    if (!lhs_type.empty()) lhs_type += ' ';
                    lhs_type += text(j);
                }
                lhs_var = mangle_c_ident(text(var_idx));
                lhs_cls = extract_objc_class_from_type(lhs_type_raw);
            }
            if (!parse_only) {
                out += "for (::ftlc_objc::id _ftlc_enum = ::ftlc_objc::fast_enumerator(";
                out += rhs;
                out += "), _ftlc_item = nullptr; "
                       "(_ftlc_item = ::ftlc_objc::msg_send<::ftlc_objc::id>(_ftlc_enum, FTLC_SEL(\"nextObject\"))) != nullptr; ) ";
            }
            auto saved_for_vars = objc_var_class;
            if (!is_block_var && (normalize_objc_type(lhs_type) == "::ftlc_objc::id" || !lhs_cls.empty())) {
                objc_var_class[lhs_var] = lhs_cls;
            }
            std::string init_expr = is_block_var
                ? (lhs_type + " " + lhs_var + " = _ftlc_item;")
                : (lhs_type + " " + lhs_var + " = static_cast<" + lhs_type + ">(_ftlc_item);");
            std::size_t body_start = rp + 1;
            if (body_start < limit && toks[body_start].kind == TokKind::LBrace) {
                std::size_t body_end = find_matching(body_start);
                if (body_end >= limit) {
                    objc_var_class = std::move(saved_for_vars);
                    fail(body_start, "unmatched '{' in for-in loop");
                    return limit;
                }
                if (!parse_only) {
                    out += "{ ";
                    out += init_expr;
                }
                ++brace_depth;
                lower_range(body_start + 1, body_end, out, true);
                --brace_depth;
                objc_var_class = std::move(saved_for_vars);
                if (!parse_only) {
                    out += trivia(body_end);
                    out += '}';
                }
                return body_end + 1;
            }
            if (!parse_only) {
                out += "{ ";
                out += init_expr;
                out += ' ';
            }
            std::size_t next = lower_single_stmt(body_start, limit, out);
            objc_var_class = std::move(saved_for_vars);
            if (!parse_only) out += " }";
            return next;
        } else {
            lhs_var = std::string(text(lp + 1));
            if (!parse_only) {
                out += "for (::ftlc_objc::id _ftlc_enum = ::ftlc_objc::fast_enumerator(";
                out += rhs;
                out += "), _ftlc_item = nullptr; "
                       "(_ftlc_item = ::ftlc_objc::msg_send<::ftlc_objc::id>(_ftlc_enum, FTLC_SEL(\"nextObject\"))) != nullptr && (";
                out += lhs_var;
                out += " = _ftlc_item, true); )";
            }
            return rp + 1;
        }
    }

    std::size_t lower_single_stmt(std::size_t start, std::size_t limit, std::string& out) {
        if (start >= limit) return start;
        if (toks[start].kind == TokKind::LBrace) {
            std::size_t close = find_matching(start);
            if (close == limit) {
                if (!parse_only) out += '{';
                return start + 1;
            }
            if (close > limit) {
                fail(start, "unmatched '{'");
                return limit;
            }
            if (!parse_only) out += '{';
            lower_range(start + 1, close, out, true);
            if (!parse_only) {
                out += trivia(close);
                out += '}';
            }
            return close + 1;
        }
        std::size_t i = start;
        while (i < limit && !has_err) {
            if (toks[i].kind == TokKind::Semi) {
                if (!parse_only) out += ';';
                return i + 1;
            }
            i = lower_one(i, limit, out, i > start);
        }
        return i;
    }

    // Parse & lower `@interface` / `@protocol` / `@implementation` ... `@end`
    std::size_t lower_objc_block_decl(std::size_t start, std::size_t limit, std::string& out) {
        std::string_view kind = text(start);
        std::size_t i = start + 1;

        // Forward `@protocol A, B;` (ends with `;` before any `@end` or body)
        if (kind == "@protocol") {
            std::size_t scan = i;
            bool is_fwd = false;
            while (scan < limit) {
                TokKind k = toks[scan].kind;
                if (k == TokKind::Semi) { is_fwd = true; break; }
                if (k == TokKind::Ident || k == TokKind::Comma) { ++scan; continue; }
                break;
            }
            if (is_fwd) {
                if (!parse_only) {
                    out += "/* ";
                    out += src.substr(toks[start].offset, toks[scan].offset + toks[scan].length - toks[start].offset);
                    out += " */";
                }
                return scan + 1;
            }
        }

        // Capture class/protocol name, optional lightweight generics `<T, U>`, category `(CatName)`, and superclass
        std::string cls_name;
        std::string cat_name;
        bool is_category = false;
        std::string super_name = "NSObject";
        if (i < limit && toks[i].kind == TokKind::Ident) {
            cls_name = std::string(text(i));
            if (auto ait = class_alias_macros.find(cls_name); ait != class_alias_macros.end()) {
                cls_name = ait->second;
            }
            if (kind == "@interface" || kind == "@implementation") {
                declared_classes.insert(cls_name);
            }
            ++i;
            // Lightweight Obj-C class generic params: `@interface Foo<__covariant T, U : NSObject *> : NSObject`
            if (i < limit && toks[i].kind == TokKind::LT) {
                std::size_t gt = find_matching_angle(i);
                if (gt < limit) {
                    if (!parse_only && !cls_name.empty()) {
                        std::size_t gp = i + 1;
                        while (gp < gt) {
                            while (gp < gt && toks[gp].kind == TokKind::Ident &&
                                   (text(gp) == "__covariant" || text(gp) == "__contravariant")) ++gp;
                            if (gp < gt && toks[gp].kind == TokKind::Ident) {
                                class_generic_params[cls_name].insert(std::string(text(gp)));
                            }
                            while (gp < gt && toks[gp].kind != TokKind::Comma) ++gp;
                            if (gp < gt && toks[gp].kind == TokKind::Comma) ++gp;
                        }
                    }
                    i = gt + 1;
                }
            }
            if (i + 1 < limit && toks[i].kind == TokKind::Colon && toks[i + 1].kind == TokKind::Ident) {
                super_name = std::string(text(i + 1));
                if (!cls_name.empty()) class_super[cls_name] = super_name;
            } else if (i < limit && toks[i].kind == TokKind::LParen) {
                std::size_t close = find_matching(i);
                if (close < limit) {
                    is_category = true;
                    if (i + 1 < close && toks[i + 1].kind == TokKind::Ident) {
                        cat_name = std::string(text(i + 1));
                    } else {
                        cat_name = "Ext";
                    }
                }
            }
            if (!is_category && !cls_name.empty() && super_name == "NSObject") {
                if (auto sit = class_super.find(cls_name); sit != class_super.end() && !sit->second.empty()) {
                    super_name = sit->second;
                }
            }
        }

        auto saved_generic_params = current_generic_params;
        if (!cls_name.empty()) {
            if (auto git = class_generic_params.find(cls_name); git != class_generic_params.end()) {
                for (const auto& gp : git->second) current_generic_params.insert(gp);
            }
        }

        // Collect ivars declared in this block's `{ ... }` so `@interface` ivar blocks get cross-TU shared structs
        struct IvarField { std::string name; std::string type; std::string dims; std::string pp_guard; int pp_endifs = 0; };
        std::vector<IvarField> iface_block_ivars;
        int iv_outer_endifs = 0;
        std::vector<std::string> hoisted_ivar_enums;
        std::unordered_map<std::string, std::string> impl_ivar_dims;
        std::unordered_map<std::string, std::pair<std::string, int>> impl_ivar_guards;

        // Parse ivar `{ ... }` block and skip header up to body
        while (i < limit) {
            TokKind k = toks[i].kind;
            if (k == TokKind::AtIdent && text(i) == "@end") break;
            if (k == TokKind::AtIdent && (text(i) == "@property" || text(i) == "@optional" ||
                                          text(i) == "@required" || text(i) == "@synthesize" ||
                                          text(i) == "@dynamic")) break;
            if (k == TokKind::Minus || k == TokKind::Plus) {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) break;
            }
            if (k == TokKind::LBrace) {
                std::size_t close = find_matching(i);
                if (close >= limit) {
                    current_generic_params = std::move(saved_generic_params);
                    fail(i, "unmatched '{' in " + std::string(kind) + " ivar block");
                    return limit;
                }
                // Count any `#endif` inside `{ ... }` that closes a `#if` opened before `@interface` (e.g. `#if X @interface A { #else @interface A { #endif ... }`)
                {
                    int local_pp = 0;
                    for (std::size_t t = i + 1; t < close; ++t) {
                        if (toks[t].kind != TokKind::Preproc) continue;
                        std::string_view pr = text(t);
                        if (pr.starts_with("#if")) ++local_pp;
                        else if (pr.starts_with("#endif")) {
                            if (local_pp > 0) --local_pp;
                            else ++iv_outer_endifs;
                        }
                    }
                }
                // Extract ivar declarations `Type _name;`, array ivars `Type _arr[N];`, and block ivars `Ret (^_name)(Args);`
                if (!parse_only && !cls_name.empty()) {
                    std::size_t iv = i + 1;
                    std::vector<std::string> iv_pp_stack;
                    auto make_iv_guard = [&]() -> std::pair<std::string, int> {
                        if (iv_pp_stack.empty()) return {{}, 0};
                        std::string g;
                        for (const auto& s : iv_pp_stack) { g += s; g += '\n'; }
                        return {g, static_cast<int>(iv_pp_stack.size())};
                    };
                    while (iv < close) {
                        if (toks[iv].kind == TokKind::AtIdent) { ++iv; continue; }
                        if (toks[iv].kind == TokKind::Preproc) {
                            std::string_view pr = text(iv);
                            if (pr.starts_with("#if")) iv_pp_stack.emplace_back(pr);
                            else if (pr.starts_with("#else") && !iv_pp_stack.empty()) {
                                std::string& top = iv_pp_stack.back();
                                if (top.starts_with("#ifdef ")) top = "#ifndef " + top.substr(7);
                                else if (top.starts_with("#ifndef ")) top = "#ifdef " + top.substr(8);
                                else if (top.starts_with("#if ")) top = "#if !(" + top.substr(4) + ")";
                            } else if (pr.starts_with("#elif ") && !iv_pp_stack.empty()) {
                                iv_pp_stack.back() = "#if " + std::string(pr.substr(6));
                            } else if (pr.starts_with("#endif")) {
                                if (!iv_pp_stack.empty()) iv_pp_stack.pop_back();
                            }
                            ++iv;
                            continue;
                        }
                        std::size_t st = iv;
                        while (iv < close && toks[iv].kind != TokKind::Semi) {
                            if (toks[iv].kind == TokKind::LBrace || toks[iv].kind == TokKind::LParen || toks[iv].kind == TokKind::LBracket) {
                                std::size_t mc = find_matching(iv);
                                iv = (mc < close) ? (mc + 1) : close;
                            } else ++iv;
                        }
                        if (iv > st + 1) {
                            // Only match top-level (angle-depth 0) block ivar `Ret (^_name)(Args)`, NOT `<void (^)(void)>` inside generics!
                            std::size_t lp_c = iv;
                            int ang_d = 0;
                            for (std::size_t t = st; t + 1 < iv; ++t) {
                                if (toks[t].kind == TokKind::LT) ++ang_d;
                                else if (toks[t].kind == TokKind::GT && ang_d > 0) --ang_d;
                                else if (toks[t].kind == TokKind::Op && text(t) == ">>" && ang_d > 0) ang_d = std::max(0, ang_d - 2);
                                else if (ang_d == 0 && toks[t].kind == TokKind::LParen && toks[t + 1].kind == TokKind::Caret) {
                                    lp_c = t;
                                    break;
                                }
                            }
                            if (lp_c < iv) {
                                std::size_t rp_c = find_matching(lp_c);
                                if (rp_c + 1 < iv && toks[rp_c + 1].kind == TokKind::LParen) {
                                    std::size_t ac = find_matching(rp_c + 1);
                                    if (ac < iv) {
                                        std::string rpart;
                                        for (std::size_t t = st; t < lp_c; ++t) {
                                            if (!rpart.empty()) rpart += ' ';
                                            rpart += text(t);
                                        }
                                        std::string bname;
                                        for (std::size_t t = lp_c + 2; t < rp_c; ++t) {
                                            if (toks[t].kind == TokKind::Ident && !is_objc_qualifier(text(t)) && text(t) != "NS_NOESCAPE") {
                                                bname = std::string(text(t));
                                            }
                                        }
                                        std::string apart;
                                        lower_range(rp_c + 2, ac, apart, false);
                                        while (!apart.empty() && apart.front() == ' ') apart.erase(apart.begin());
                                        while (!apart.empty() && apart.back() == ' ') apart.pop_back();
                                        if (apart == "void") apart.clear();
                                        if (!bname.empty()) {
                                            std::string norm_bt = "::ftlc_objc::Block<" + normalize_objc_type(rpart) + "(" + apart + ")>";
                                            auto [g, ge] = make_iv_guard();
                                            class_ivars[cls_name].emplace(bname, norm_bt);
                                            if (ge > 0) impl_ivar_guards[bname] = {g, ge};
                                            if (kind == "@interface") iface_block_ivars.push_back({bname, norm_bt, "", g, ge});
                                        }
                                    }
                                }
                            } else {
                                // Handle comma-separated ivar declarators (e.g. `GLint a, b;`, `NSString *a, *b;`)
                                std::vector<std::size_t> comma_pos;
                                {
                                    int pd = 0, bd = 0, ad = 0, cd = 0;
                                    for (std::size_t t = st; t < iv; ++t) {
                                        if (toks[t].kind == TokKind::LParen) ++pd;
                                        else if (toks[t].kind == TokKind::RParen && pd > 0) --pd;
                                        else if (toks[t].kind == TokKind::LBracket) ++bd;
                                        else if (toks[t].kind == TokKind::RBracket && bd > 0) --bd;
                                        else if (toks[t].kind == TokKind::LBrace) ++cd;
                                        else if (toks[t].kind == TokKind::RBrace && cd > 0) --cd;
                                        else if (toks[t].kind == TokKind::LT) ++ad;
                                        else if (toks[t].kind == TokKind::GT && ad > 0) --ad;
                                        else if (toks[t].kind == TokKind::Comma && pd == 0 && bd == 0 && cd == 0 && ad == 0) {
                                            comma_pos.push_back(t);
                                        }
                                    }
                                }
                                comma_pos.push_back(iv);
                                std::string base_raw_ty;
                                std::string base_raw_ty_with_angles;
                                for (std::size_t ci = 0; ci < comma_pos.size(); ++ci) {
                                    std::size_t seg_st = (ci == 0) ? st : (comma_pos[ci - 1] + 1);
                                    std::size_t name_end = comma_pos[ci];
                                    if (name_end >= seg_st + 3 && toks[name_end - 2].kind == TokKind::Colon) {
                                        name_end -= 2;
                                    }
                                    // Peel trailing `[dim]` array brackets if present (e.g. `uint32_t _values[2];`)
                                    std::string arr_dims;
                                    while (name_end > seg_st + 1 && toks[name_end - 1].kind == TokKind::RBracket) {
                                        int bd = 1;
                                        std::size_t lb = name_end - 2;
                                        while (lb > seg_st && bd > 0) {
                                            if (toks[lb].kind == TokKind::RBracket) ++bd;
                                            else if (toks[lb].kind == TokKind::LBracket) --bd;
                                            if (bd > 0) --lb;
                                        }
                                        if (bd == 0) {
                                            std::string one_dim;
                                            for (std::size_t q = lb; q < name_end; ++q) one_dim += text(q);
                                            arr_dims = one_dim + arr_dims;
                                            name_end = lb;
                                        } else break;
                                    }
                                    if (name_end > seg_st && toks[name_end - 1].kind == TokKind::Ident) {
                                        std::string iv_name(text(name_end - 1));
                                        std::string raw_ty;
                                        std::string raw_ty_with_angles;
                                        if (ci == 0) {
                                            std::string prev_id;
                                            for (std::size_t t = seg_st; t < name_end - 1; ++t) {
                                                if (!raw_ty_with_angles.empty()) raw_ty_with_angles += ' ';
                                                raw_ty_with_angles += text(t);
                                                if (toks[t].kind == TokKind::LT && (prev_id == "id" || is_known_objc_class(prev_id))) {
                                                    std::size_t gt = find_matching_angle(t);
                                                    if (gt < name_end - 1) {
                                                        for (std::size_t g = t + 1; g <= gt; ++g) {
                                                            raw_ty_with_angles += ' ';
                                                            raw_ty_with_angles += text(g);
                                                        }
                                                        t = gt;
                                                        continue;
                                                    }
                                                }
                                                std::string_view tt = text(t);
                                                if (toks[t].kind == TokKind::Ident && tt == "_Atomic" &&
                                                    t + 1 < name_end - 1 && toks[t + 1].kind == TokKind::LParen) {
                                                    std::size_t pc = find_matching(t + 1);
                                                    if (pc < name_end - 1) {
                                                        for (std::size_t a = t + 2; a < pc; ++a) {
                                                            if (!raw_ty.empty()) raw_ty += ' ';
                                                            raw_ty += text(a);
                                                        }
                                                        t = pc;
                                                        continue;
                                                    }
                                                }
                                                if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                                                if (toks[t].kind == TokKind::Ident) prev_id = std::string(tt);
                                                if (!raw_ty.empty()) raw_ty += ' ';
                                                raw_ty += tt;
                                            }
                                            base_raw_ty = raw_ty;
                                            base_raw_ty_with_angles = raw_ty_with_angles;
                                            // Strip trailing `*` from base type for subsequent comma declarators
                                            while (!base_raw_ty.empty() && (base_raw_ty.back() == '*' || base_raw_ty.back() == ' ')) {
                                                base_raw_ty.pop_back();
                                            }
                                            while (!base_raw_ty_with_angles.empty() && (base_raw_ty_with_angles.back() == '*' || base_raw_ty_with_angles.back() == ' ')) {
                                                base_raw_ty_with_angles.pop_back();
                                            }
                                        } else {
                                            raw_ty = base_raw_ty;
                                            raw_ty_with_angles = base_raw_ty_with_angles;
                                            for (std::size_t t = seg_st; t < name_end - 1; ++t) {
                                                if (toks[t].kind == TokKind::Star) {
                                                    raw_ty += " *";
                                                    raw_ty_with_angles += " *";
                                                }
                                            }
                                        }
                                        if (!iv_name.empty() && !raw_ty.empty()) {
                                            std::string norm_ty = normalize_objc_type(raw_ty);
                                            if (!arr_dims.empty() && norm_ty == "::ftlc_objc::AnyVoidPtr") norm_ty = "void*";
                                            std::string ocls = extract_objc_class_from_type(raw_ty_with_angles);
                                            if (raw_ty.starts_with("enum ") && raw_ty.contains('{')) {
                                                hoisted_ivar_enums.push_back(raw_ty + ";\n");
                                                norm_ty = "int";
                                                ocls.clear();
                                            }
                                            if (ci == 0) {
                                                for (std::size_t t = seg_st; t < name_end - 1; ++t) {
                                                    if (toks[t].kind == TokKind::LT) {
                                                        std::size_t gt = find_matching_angle(t);
                                                        if (gt < name_end - 1) {
                                                            std::string last_cls;
                                                            for (std::size_t g = t + 1; g < gt; ++g) {
                                                                if (toks[g].kind == TokKind::Ident && is_known_objc_class(text(g))) {
                                                                    last_cls = std::string(text(g));
                                                                }
                                                            }
                                                            if (!last_cls.empty()) objc_elem_class[iv_name] = last_cls;
                                                        }
                                                        break;
                                                    }
                                                }
                                            }
                                            auto [g, ge] = make_iv_guard();
                                            if (!ocls.empty()) class_ivar_objc_class[cls_name][iv_name] = ocls;
                                            class_ivars[cls_name].emplace(iv_name, norm_ty);
                                            if (!arr_dims.empty()) impl_ivar_dims[iv_name] = arr_dims;
                                            if (ge > 0) impl_ivar_guards[iv_name] = {g, ge};
                                            if (kind == "@interface") iface_block_ivars.push_back({iv_name, norm_ty, arr_dims, g, ge});
                                        }
                                    }
                                }
                            }
                        }
                        if (iv < close && toks[iv].kind == TokKind::Semi) ++iv;
                    }
                }
                i = close + 1;
                break;
            }
            if (k == TokKind::LParen) {
                std::size_t close = find_matching(i);
                if (close >= limit) {
                    fail(i, "unmatched '(' in " + std::string(kind) + " header");
                    return limit;
                }
                i = close + 1;
                continue;
            }
            if (k == TokKind::LT) {
                std::size_t gt = find_matching_angle(i);
                if (gt < limit) {
                    if (!cls_name.empty() && (kind == "@interface" || kind == "@protocol")) {
                        for (std::size_t pt = i + 1; pt < gt; ++pt) {
                            if (toks[pt].kind == TokKind::Ident) {
                                class_protocols[cls_name].push_back(std::string(text(pt)));
                            }
                        }
                    }
                    i = gt + 1;
                    continue;
                }
            }
            // Stop header if we hit a newline-separated declaration like `typedef`, `enum`, `struct`, `extern`, `#`, `;`
            if (k == TokKind::Preproc || k == TokKind::Semi) break;
            if (k == TokKind::Ident) {
                std::string_view ht = text(i);
                if (ht == "typedef" || ht == "enum" || ht == "struct" || ht == "union" ||
                    ht == "extern" || ht == "static" || ht == "const" ||
                    ht == "FOUNDATION_EXPORT" || ht == "APPKIT_EXTERN" || ht == "NS_INLINE") break;
                if (i > start + 2 && trivia(i).contains('\n') && i + 2 < limit &&
                    toks[i + 1].kind == TokKind::Ident && toks[i + 2].kind == TokKind::LParen) break;
            }
            ++i;
        }

        if (!parse_only && !swift_c_decls && (kind == "@interface" || kind == "@protocol") && !cls_name.empty()) {
            const bool in_sdk = (sdk_classes_ptr && sdk_classes_ptr->contains(cls_name));
            if (!in_sdk && emitted_class_aliases.insert(cls_name).second) {
                out += "\n#ifndef FTLC_SWIFT_OBJC_CLASSES\nusing ";
                out += cls_name;
                out += " = void;\n#endif\n";
            }
        }

        if (!parse_only && kind == "@interface" && !cls_name.empty() && !iface_block_ivars.empty()) {
            // Emit cross-TU shared associated-object ivar struct for `@interface Cls { ... }` / `@interface Cls (Ext) { ... }`
            std::string sig_key = cls_name;
            for (const auto& ivf : iface_block_ivars) { sig_key += '|'; sig_key += ivf.name; }
            std::string tag = cls_name + "_" + std::to_string(std::hash<std::string>{}(sig_key) & 0xffffffffULL);
            std::string acc = "__ftlc_get_iv_" + tag;
            for (const auto& ivf : iface_block_ivars) {
                class_ivar_accessor[cls_name][ivf.name] = acc;
            }
            if (emitted_ivar_tags.insert(tag).second) {
                needs_runtime = true;
                out += "\n#ifndef __FTLC_IVG_" + tag + "\n#define __FTLC_IVG_" + tag + "\nstruct __ftlc_iv_" + tag + " {\n";
                for (const auto& ivf : iface_block_ivars) {
                    if (ivf.pp_endifs > 0) out += ivf.pp_guard;
                    const std::string fty = (ivf.type == "::ftlc_objc::id" && ivf.dims.empty()) ? "::ftlc_objc::StrongId" : ivf.type;
                    out += "    " + fty + " " + ivf.name + ivf.dims + "{};\n";
                    for (int ei = 0; ei < ivf.pp_endifs; ++ei) out += "#endif\n";
                }
                out += "};\ninline const char __ftlc_ivk_" + tag + " = 0;\n"
                    "inline __ftlc_iv_" + tag + "& " + acc + "(const void* self) {\n"
                    "    auto* p = reinterpret_cast<__ftlc_iv_" + tag + "*>(::ftlc_objc::get_associated_object(const_cast<void*>(self), &__ftlc_ivk_" + tag + "));\n"
                    "    if (!p) { p = new __ftlc_iv_" + tag + "{}; ::ftlc_objc::set_associated_object(const_cast<void*>(self), &__ftlc_ivk_" + tag + ", p, 0); }\n"
                    "    return *p;\n}\n#endif\n";
            }
        }
        if (!parse_only && iv_outer_endifs > 0) {
            for (int e = 0; e < iv_outer_endifs; ++e) out += "#endif\n";
        }

        const std::string saved_impl_class = current_impl_class;
        std::string impl_body_buf;
        std::string impl_hoist_buf;
        int impl_pp_depth = 0;
        std::size_t hoisted_fn_until = 0;
        std::string& body_out = (!parse_only && kind == "@implementation" && !cls_name.empty())
                                    ? impl_body_buf : out;
        std::string reg_id;
        std::size_t impl_method_idx = 0;
        std::unordered_set<std::string> saved_impl_sels;
        std::unordered_set<std::string> impl_dynamic_props;
        std::unordered_map<std::string, std::string> impl_synth_map;
        if (kind == "@implementation" && !cls_name.empty()) {
            saved_impl_sels = std::move(impl_defined_instance_sels);
            impl_defined_instance_sels.clear();
            current_impl_class = cls_name;
            reg_id = cls_name + (is_category ? ("_" + cat_name) : "") + "_" + std::to_string(++impl_serial);
            // Auto-synthesize `_prop` ivars for properties declared on this class (or its class extensions)
            if (!parse_only && !is_category) {
                if (header_index_ptr) {
                    if (auto nit = header_index_ptr->find(cls_name + "+Nullability.h"); nit != header_index_ptr->end()) {
                        std::string dummy_nh;
                        inline_objc_header(nit->second, dummy_nh);
                    }
                }
                if (auto pit = class_prop_ivars.find(cls_name); pit != class_prop_ivars.end()) {
                    for (const auto& [ivn, ivt] : pit->second) {
                        if (!class_ivars[cls_name].contains(ivn)) {
                            class_ivars[cls_name].emplace(ivn, ivt);
                            if (auto oit = class_prop_ivar_objc_class[cls_name].find(ivn);
                                oit != class_prop_ivar_objc_class[cls_name].end()) {
                                class_ivar_objc_class[cls_name][ivn] = oit->second;
                            }
                        }
                    }
                }
            }
            if (!parse_only && external_mlist_name.empty()) {
                needs_runtime = true;
                body_out += "\nstatic ::ftlc_objc::MethodRegNode* __ftlc_mlist_" + reg_id + " = nullptr;\n";
            }
        }

        // Parse body until `@end`
        std::vector<DirectMethodReg> impl_direct_methods;
        int impl_direct_pp_depth = 0;
        bool found_end = false;
        while (i < limit && !has_err) {
            TokKind k = toks[i].kind;
            if (k == TokKind::AtIdent && text(i) == "@end") {
                found_end = true;
                ++i;
                break;
            }
            if (k == TokKind::Preproc) {
                std::string_view pt = text(i);
                std::size_t q = 0;
                while (q < pt.size() && (pt[q] == ' ' || pt[q] == '\t' || pt[q] == '#')) ++q;
                std::string_view dir = pt.substr(q);
                if (dir.starts_with("if")) ++impl_direct_pp_depth;
                else if (dir.starts_with("endif") && impl_direct_pp_depth > 0) --impl_direct_pp_depth;
                if (!parse_only) {
                    body_out += trivia(i);
                    emit_preproc(i, body_out);
                }
                ++i;
                continue;
            }
            if (k == TokKind::AtIdent) {
                std::string_view directive = text(i);
                if (directive == kind && (kind == "@interface" || kind == "@protocol")) {
                    // Alternate `#if ... @interface Foo ... #else @interface Foo ... #endif` header sharing one `@end`
                    const std::uint32_t hdr_line = toks[i].line;
                    ++i;
                    while (i < limit && toks[i].line == hdr_line && toks[i].kind != TokKind::LBrace) ++i;
                    continue;
                }
                if (directive == "@property") {
                    ++i;
                    bool p_readonly = false;
                    bool p_class = false;
                    bool p_weak_or_assign = false;
                    bool p_copy = false;
                    std::string p_custom_getter;
                    std::string p_custom_setter;
                    if (i < limit && toks[i].kind == TokKind::LParen) {
                        std::size_t close = find_matching(i);
                        if (close >= limit) { fail(i, "unmatched '(' in @property"); return limit; }
                        for (std::size_t a = i + 1; a < close; ++a) {
                            if (toks[a].kind == TokKind::Ident) {
                                std::string_view aw = text(a);
                                if (aw == "readonly") p_readonly = true;
                                else if (aw == "readwrite") p_readonly = false;
                                else if (aw == "class") p_class = true;
                                else if (aw == "weak" || aw == "assign" || aw == "unsafe_unretained") p_weak_or_assign = true;
                                else if (aw == "copy") p_copy = true;
                                else if (aw == "getter" && a + 2 < close && toks[a + 1].kind == TokKind::Assign && toks[a + 2].kind == TokKind::Ident) {
                                    p_custom_getter = std::string(text(a + 2));
                                    a += 2;
                                } else if (aw == "setter" && a + 2 < close && toks[a + 1].kind == TokKind::Assign && toks[a + 2].kind == TokKind::Ident) {
                                    p_custom_setter = std::string(text(a + 2));
                                    if (a + 3 < close && toks[a + 3].kind == TokKind::Colon) { p_custom_setter += ':'; ++a; }
                                    a += 2;
                                }
                            }
                        }
                        i = close + 1;
                    }
                    auto record_prop_info = [&](const std::string& pname, const std::string& norm_pt) {
                        std::string gname = p_custom_getter.empty() ? pname : p_custom_getter;
                        std::string sname = p_custom_setter.empty()
                            ? ("set" + std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(pname[0])))) + pname.substr(1) + ":")
                            : p_custom_setter;
                        if (!p_custom_getter.empty()) {
                            record_sel_ret(gname, norm_pt);
                            record_class_sel(cls_name, gname, norm_pt);
                        }
                        auto& vec = class_props[cls_name];
                        for (auto& existing : vec) {
                            if (existing.name == pname) {
                                existing.type = norm_pt;
                                existing.getter = gname;
                                existing.setter = sname;
                                existing.is_readonly = p_readonly;
                                existing.is_class_prop = p_class;
                                existing.is_strong_obj = (!p_weak_or_assign && norm_pt == "::ftlc_objc::id");
                                existing.is_copy = p_copy;
                                return;
                            }
                        }
                        vec.push_back(PropInfo{pname, norm_pt, gname, sname, p_readonly, p_class,
                                               !p_weak_or_assign && norm_pt == "::ftlc_objc::id", p_copy});
                    };
                    std::size_t pstart = i;
                    while (i < limit && toks[i].kind != TokKind::Semi) {
                        if (toks[i].kind == TokKind::LParen || toks[i].kind == TokKind::LBracket || toks[i].kind == TokKind::LBrace) {
                            std::size_t close = find_matching(i);
                            if (close >= limit) { fail(i, "unmatched delimiter in @property"); return limit; }
                            i = close + 1;
                        } else {
                            ++i;
                        }
                    }
                    if (!parse_only && !cls_name.empty() && i > pstart + 1) {
                        // Check for top-level (angle-depth 0) block property: `Ret (^name)(Args)`
                        std::size_t lp_caret = i;
                        int ang_d = 0;
                        for (std::size_t t = pstart; t + 1 < i; ++t) {
                            if (toks[t].kind == TokKind::LT) ++ang_d;
                            else if (toks[t].kind == TokKind::GT && ang_d > 0) --ang_d;
                            else if (toks[t].kind == TokKind::Op && text(t) == ">>" && ang_d > 0) ang_d = std::max(0, ang_d - 2);
                            else if (ang_d == 0 && toks[t].kind == TokKind::LParen && toks[t + 1].kind == TokKind::Caret) {
                                lp_caret = t;
                                break;
                            }
                        }
                        if (lp_caret < i) {
                            std::size_t rp_caret = find_matching(lp_caret);
                            if (rp_caret + 1 < i && toks[rp_caret + 1].kind == TokKind::LParen) {
                                std::size_t ac = find_matching(rp_caret + 1);
                                if (ac < i) {
                                    std::string rpart;
                                    for (std::size_t t = pstart; t < lp_caret; ++t) {
                                        if (!rpart.empty()) rpart += ' ';
                                        rpart += text(t);
                                    }
                                    std::string bname;
                                    for (std::size_t t = lp_caret + 2; t < rp_caret; ++t) {
                                        if (toks[t].kind == TokKind::Ident && !is_objc_qualifier(text(t)) && text(t) != "NS_NOESCAPE") {
                                            bname = std::string(text(t));
                                        }
                                    }
                                    std::string apart;
                                    lower_range(rp_caret + 2, ac, apart, false);
                                    while (!apart.empty() && apart.front() == ' ') apart.erase(apart.begin());
                                    while (!apart.empty() && apart.back() == ' ') apart.pop_back();
                                    if (apart == "void") apart.clear();
                                    if (!bname.empty()) {
                                        std::string norm_pt = "::ftlc_objc::Block<" + normalize_objc_type(rpart) + "(" + apart + ")>";
                                        record_sel_ret(bname, norm_pt);
                                        record_class_sel(cls_name, bname, norm_pt);
                                        std::string setter = "set" + std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(bname[0])))) + bname.substr(1) + ":";
                                        record_sel_ret(setter, "void");
                                    if (norm_pt == "double" || norm_pt == "float") record_sel_float_params(setter, {norm_pt});
                                        record_class_sel(cls_name, setter, "void");
                                        record_prop_info(bname, norm_pt);
                                        if (kind == "@interface" && !p_class) {
                                            class_prop_ivars[cls_name].try_emplace("_" + bname, norm_pt);
                                        }
                                    }
                                }
                            }
                        } else {
                            // Peel trailing availability/attribute macros (e.g. `API_AVAILABLE(macos(11))`, `NS_SWIFT_NAME(...)`, `__attribute__((...))`)
                            std::size_t pend = i;
                            while (pend > pstart + 1) {
                                if (toks[pend - 1].kind == TokKind::RParen) {
                                    int pd = 1;
                                    std::size_t lp2 = pend - 2;
                                    while (lp2 > pstart && pd > 0) {
                                        if (toks[lp2].kind == TokKind::RParen) ++pd;
                                        else if (toks[lp2].kind == TokKind::LParen) --pd;
                                        if (pd > 0) --lp2;
                                    }
                                    if (pd == 0 && lp2 > pstart && toks[lp2 - 1].kind == TokKind::Ident) {
                                        pend = lp2 - 1;
                                        continue;
                                    }
                                } else if (toks[pend - 1].kind == TokKind::Ident) {
                                    std::string_view tw = text(pend - 1);
                                    if (tw == "NS_SWIFT_SENDABLE" || tw == "NS_SWIFT_NONISOLATED" ||
                                        tw == "NS_SWIFT_UI_ACTOR" || tw == "DEPRECATED_ATTRIBUTE" ||
                                        tw == "NS_RETURNS_NOT_RETAINED" || tw == "NS_RETURNS_RETAINED" ||
                                        tw == "NS_RETURNS_INNER_POINTER") {
                                        --pend;
                                        continue;
                                    }
                                }
                                break;
                            }
                            if (pend > pstart + 1 && toks[pend - 1].kind == TokKind::Ident) {
                                std::string pname(text(pend - 1));
                                std::string ptype;
                                std::string prev_id;
                                for (std::size_t t = pstart; t < pend - 1; ++t) {
                                    if (toks[t].kind == TokKind::LT && (prev_id == "id" || is_known_objc_class(prev_id))) {
                                        std::size_t gt = find_matching_angle(t);
                                        if (gt < pend - 1) { t = gt; continue; }
                                    }
                                    std::string_view tt = text(t);
                                    if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                                    if (toks[t].kind == TokKind::Ident) prev_id = std::string(tt);
                                    if (!ptype.empty()) ptype += ' ';
                                    ptype += tt;
                                }
                                if (!ptype.empty()) {
                                    std::string norm_pt = normalize_objc_type(ptype);
                                    std::string ocls = extract_objc_class_from_type(ptype);
                                    record_sel_ret(pname, norm_pt);
                                    record_class_sel(cls_name, pname, norm_pt, ocls);
                                    if (!ocls.empty()) selector_ret_class[pname] = ocls;
                                    std::string setter = "set" + std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(pname[0])))) + pname.substr(1) + ":";
                                    record_sel_ret(setter, "void");
                                    if (norm_pt == "double" || norm_pt == "float") record_sel_float_params(setter, {norm_pt});
                                    record_class_sel(cls_name, setter, "void");
                                    record_prop_info(pname, norm_pt);
                                    if (kind == "@interface" && !p_class &&
                                        norm_pt != "void" && !norm_pt.contains("ibaction")) {
                                        std::string syn_iv = "_" + pname;
                                        class_prop_ivars[cls_name].try_emplace(syn_iv, norm_pt);
                                        if (!ocls.empty()) class_prop_ivar_objc_class[cls_name].try_emplace(syn_iv, ocls);
                                    }
                                }
                            }
                        }
                    }
                    if (i < limit && toks[i].kind == TokKind::Semi) ++i;
                    continue;
                }
                if (directive == "@synthesize") {
                    ++i;
                    while (i < limit && toks[i].kind != TokKind::Semi) {
                        if (toks[i].kind == TokKind::Ident && !parse_only && !cls_name.empty()) {
                            std::string prop_n(text(i));
                            std::string iv_n = prop_n;
                            ++i;
                            if (i + 1 < limit && toks[i].kind == TokKind::Assign && toks[i + 1].kind == TokKind::Ident) {
                                iv_n = std::string(text(i + 1));
                                i += 2;
                            }
                            std::string pty;
                            std::string cur_c = cls_name;
                            int depth_s = 0;
                            while (!cur_c.empty() && pty.empty() && depth_s++ < 10) {
                                if (auto pit = class_props.find(cur_c); pit != class_props.end()) {
                                    for (const auto& pi : pit->second) {
                                        if (pi.name == prop_n) { pty = pi.type; break; }
                                    }
                                }
                                auto sit = class_super.find(cur_c);
                                cur_c = (sit != class_super.end()) ? sit->second : "";
                            }
                            if (pty.empty()) {
                                if (auto it = class_ivars[cls_name].find("_" + prop_n); it != class_ivars[cls_name].end()) {
                                    pty = it->second;
                                }
                            }
                            if (pty.empty()) {
                                std::string r = lookup_sel_ret_for(cls_name, prop_n);
                                if (!r.empty() && r != "void") pty = std::move(r);
                            }
                            if (pty.empty()) pty = "::ftlc_objc::id";
                            class_ivars[cls_name][iv_n] = pty;
                            impl_synth_map[prop_n] = iv_n;
                        } else {
                            ++i;
                        }
                    }
                    if (i < limit) ++i;
                    continue;
                }
                if (directive == "@dynamic") {
                    ++i;
                    while (i < limit && toks[i].kind != TokKind::Semi) {
                        if (toks[i].kind == TokKind::Ident) impl_dynamic_props.insert(std::string(text(i)));
                        ++i;
                    }
                    if (i < limit) ++i;
                    continue;
                }
                if (directive == "@optional" || directive == "@required" ||
                    directive == "@public" || directive == "@private" ||
                    directive == "@protected" || directive == "@package") {
                    ++i;
                    continue;
                }
            }

            // Objective-C method declaration or definition: `- (Ret)sel...` or `+ (Ret)sel...`
            if ((k == TokKind::Minus || k == TokKind::Plus) &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                const bool is_class_method = (k == TokKind::Plus);
                std::size_t ret_open = i + 1;
                std::size_t ret_close = find_matching(ret_open);
                if (ret_close >= limit) {
                    fail(ret_open, "unmatched '(' in method return type");
                    return limit;
                }
                std::string ret_type;
                bool ret_is_instancetype = false;
                for (std::size_t t = ret_open + 1; t < ret_close; ++t) {
                    std::string_view tt = text(t);
                    if (toks[t].kind == TokKind::Ident && (is_objc_qualifier(tt) || tt == "oneway" || tt == "IBAction")) continue;
                    if (tt == "instancetype") { ret_is_instancetype = true; tt = "::ftlc_objc::id"; }
                    if (!ret_type.empty()) ret_type += ' ';
                    ret_type += tt;
                }
                if (ret_type.empty()) ret_type = "void";
                std::string ret_objc_cls = ret_is_instancetype ? std::string("__INSTANCETYPE__") : extract_objc_class_from_type(ret_type);
                ret_type = normalize_objc_type(ret_type);

                std::size_t m = ret_close + 1;
                std::string m_sel;
                std::string m_sel_real;
                bool is_variadic_method = false;
                struct MParam { std::string type; std::string name; std::string objc_cls; };
                std::vector<MParam> m_params;
                bool close_hdr_endif = false;
                while (m < limit && toks[m].kind != TokKind::Semi && toks[m].kind != TokKind::LBrace) {
                    if (toks[m].kind == TokKind::Preproc) {
                        std::string_view pr = text(m);
                        if (pr.starts_with("#else") || pr.starts_with("#elif")) {
                            // `#ifdef X - (void)foo #else - (void)bar #endif { ... }`: keep the first branch and skip to `#endif`
                            int pp_d = 1;
                            ++m;
                            while (m < limit && pp_d > 0) {
                                if (toks[m].kind == TokKind::Preproc) {
                                    std::string_view p2 = text(m);
                                    if (p2.starts_with("#if")) ++pp_d;
                                    else if (p2.starts_with("#endif")) --pp_d;
                                }
                                ++m;
                            }
                            close_hdr_endif = true;
                            continue;
                        }
                        ++m;
                        continue;
                    }
                    if (toks[m].kind == TokKind::Ellipsis) {
                        is_variadic_method = true;
                        ++m;
                        continue;
                    }
                    if (toks[m].kind == TokKind::Ident) {
                        // Support macro-wrapped selector parts: e.g. `RKL_METHOD_PREPEND(isMatchedByRegex):` or `MACRO(foo)`
                        std::string_view part = text(m);
                        std::size_t part_next = m + 1;
                        if (m + 3 < limit && toks[m + 1].kind == TokKind::LParen &&
                            toks[m + 2].kind == TokKind::Ident && toks[m + 3].kind == TokKind::RParen &&
                            (m_sel.empty() || (m + 4 < limit && toks[m + 4].kind == TokKind::Colon))) {
                            part = text(m + 2);
                            part_next = m + 4;
                        }
                        if (part_next < limit && toks[part_next].kind == TokKind::Colon) {
                            m_sel += part;
                            m_sel += '_';
                            m_sel_real += part;
                            m_sel_real += ':';
                            m = part_next + 1;
                            std::string ptype = "::ftlc_objc::id";
                            std::string pcls;
                            if (m < limit && toks[m].kind == TokKind::LParen) {
                                std::size_t pc = find_matching(m);
                                if (pc >= limit) { current_generic_params = std::move(saved_generic_params); fail(m, "unmatched '(' in method parameter"); return limit; }
                                ptype.clear();
                                for (std::size_t t = m + 1; t < pc; ++t) {
                                    std::string_view tt = text(t);
                                    if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                                    if (tt == "instancetype") tt = "::ftlc_objc::id";
                                    if (!ptype.empty()) ptype += ' ';
                                    ptype += tt;
                                }
                                pcls = extract_objc_class_from_type(ptype);
                                ptype = normalize_objc_type(ptype);
                                m = pc + 1;
                            }
                            std::string pname = "_arg";
                            if (m < limit && toks[m].kind == TokKind::Ident) {
                                pname = std::string(text(m));
                                ++m;
                            }
                            m_params.push_back(MParam{std::move(ptype), std::move(pname), std::move(pcls)});
                        } else if (m_sel.empty()) {
                            m_sel = std::string(part);
                            m_sel_real = std::string(part);
                            m = part_next;
                        } else {
                            // Attributes like NS_AVAILABLE(...) or __attribute__((...))
                            ++m;
                        }
                    } else if (toks[m].kind == TokKind::LParen) {
                        std::size_t pc = find_matching(m);
                        if (pc >= limit) { fail(m, "unmatched '(' in method signature"); return limit; }
                        m = pc + 1;
                    } else if (toks[m].kind == TokKind::Colon) {
                        m_sel += '_';
                        m_sel_real += ':';
                        ++m;
                        std::string ptype = "::ftlc_objc::id";
                        std::string pcls;
                        if (m < limit && toks[m].kind == TokKind::LParen) {
                            std::size_t pc = find_matching(m);
                            if (pc >= limit) { current_generic_params = std::move(saved_generic_params); fail(m, "unmatched '(' in unnamed method parameter"); return limit; }
                            ptype.clear();
                            for (std::size_t t = m + 1; t < pc; ++t) {
                                std::string_view tt = text(t);
                                if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                                if (tt == "instancetype") tt = "::ftlc_objc::id";
                                if (!ptype.empty()) ptype += ' ';
                                ptype += tt;
                            }
                            pcls = extract_objc_class_from_type(ptype);
                            ptype = normalize_objc_type(ptype);
                            m = pc + 1;
                        }
                        std::string pname = "_arg" + std::to_string(m_params.size());
                        if (m < limit && toks[m].kind == TokKind::Ident) {
                            pname = std::string(text(m));
                            ++m;
                        }
                        m_params.push_back(MParam{std::move(ptype), std::move(pname), std::move(pcls)});
                    } else {
                        ++m;
                    }
                }

                if (!m_sel_real.empty()) {
                    record_sel_ret(m_sel_real, ret_type);
                    record_class_sel(cls_name, m_sel_real, ret_type, ret_objc_cls);
                    if (!ret_objc_cls.empty()) selector_ret_class[m_sel_real] = ret_objc_cls;
                    if (!m_params.empty()) {
                        std::vector<std::string> pts;
                        pts.reserve(m_params.size());
                        for (const auto& mp : m_params) {
                            pts.push_back((mp.type == "double" || mp.type == "float") ? mp.type : std::string());
                        }
                        record_sel_float_params(m_sel_real, pts);
                    }
                }

                // Support old-style Obj-C `;` between method signature and `{` (e.g. `+ (id)foo:(id)x; { ... }`)
                if (m + 1 < limit && toks[m].kind == TokKind::Semi && toks[m + 1].kind == TokKind::LBrace) {
                    ++m;
                }

                if (m < limit && toks[m].kind == TokKind::LBrace) {
                    std::size_t body_close = find_matching(m);
                    if (body_close >= limit) {
                        fail(m, "unmatched '{' in method body");
                        return limit;
                    }
                    std::string prefix = cls_name.empty() ? std::string("ObjC") : cls_name;
                    if (is_category && !cat_name.empty()) prefix += "_" + cat_name;
                    std::string fn_name = prefix + (is_class_method ? "_c_" : "_i_") + (m_sel.empty() ? std::string("method") : m_sel);
                    auto saved_id_vars = objc_var_class;
                    auto saved_var_structs = var_struct_type;
                    auto saved_ret_blks = objc_ret_blocks;
                    auto saved_shadows = local_shadow_vars;
                    auto saved_ptr_ptrs = objc_ptr_ptr_vars;
                    auto saved_cvp = c_void_ptr_vars;
                    const bool saved_in_mb = in_method_body;
                    const bool saved_in_im = in_instance_method;
                    const bool saved_goto = in_goto_func;
                    in_method_body = true;
                    in_instance_method = !is_class_method;
                    local_shadow_vars.clear();
                    in_goto_func = false;
                    if (!parse_only && !is_objcxx) {
                        for (std::size_t g = m + 1; g < body_close; ++g) {
                            if (toks[g].kind == TokKind::Ident && text(g) == "goto") { in_goto_func = true; break; }
                        }
                    }
                    const bool is_vp_ret = (ret_type == "::ftlc_objc::AnyVoidPtr");
                    const bool is_blk_ret = is_block_val_type(ret_type);
                    if (!parse_only) {
                        needs_runtime = true;
                        body_out += "\nstatic __attribute__((noinline)) ";
                        body_out += is_vp_ret ? std::string("void*") : (is_blk_ret ? std::string("::ftlc_objc::id") : ret_type);
                        body_out += ' ';
                        body_out += fn_name;
                        body_out += "(::ftlc_objc::id self, ::ftlc_objc::SEL _cmd";
                        objc_var_class["self"] = cls_name;
                        ++brace_depth;
                        for (const auto& mp : m_params) {
                            std::string mpn = mangle_c_ident(mp.name);
                            local_shadow_vars.insert(mpn);
                            body_out += ", ";
                            if (mp.type.ends_with("]")) {
                                std::size_t lb = mp.type.find('[');
                                if (lb != std::string::npos) {
                                    body_out += mp.type.substr(0, lb);
                                    body_out += ' ';
                                    body_out += mpn;
                                    body_out += mp.type.substr(lb);
                                } else {
                                    body_out += mp.type;
                                    body_out += ' ';
                                    body_out += mpn;
                                }
                            } else if (mp.type == "::ftlc_objc::AnyVoidPtr") {
                                body_out += "void* __ftlc_vp_" + mpn;
                            } else if (is_block_val_type(mp.type)) {
                                body_out += "::ftlc_objc::id __ftlc_bp_" + mpn;
                            } else {
                                body_out += mp.type;
                                body_out += ' ';
                                body_out += mpn;
                            }
                            if (is_block_val_type(mp.type)) {
                                if (mp.type.starts_with("::ftlc_objc::Block<::ftlc_objc::id(")) {
                                    objc_ret_blocks[mpn] = mp.objc_cls;
                                }
                                objc_var_class.erase(mpn);
                            } else if (mp.type == "::ftlc_objc::id*" || (mp.type.ends_with("**") && !mp.objc_cls.empty())) {
                                objc_ptr_ptr_vars[mpn] = mp.objc_cls;
                                objc_var_class.erase(mpn);
                            } else if (mp.type == "::ftlc_objc::id" || !mp.objc_cls.empty()) {
                                objc_var_class[mpn] = mp.objc_cls;
                                var_struct_type.erase(mpn);
                            } else if (struct_type_objc_fields.contains(mp.type)) {
                                var_struct_type[mpn] = mp.type;
                                objc_var_class.erase(mpn);
                            }
                        }
                        --brace_depth;
                        if (is_variadic_method) body_out += ", ...";
                        body_out += ") { try {";
                        for (const auto& mp : m_params) {
                            if (mp.type == "::ftlc_objc::AnyVoidPtr") {
                                std::string mpn = mangle_c_ident(mp.name);
                                body_out += "\n    ::ftlc_objc::AnyVoidPtr " + mpn + "{__ftlc_vp_" + mpn + "};";
                            } else if (is_block_val_type(mp.type)) {
                                std::string mpn = mangle_c_ident(mp.name);
                                body_out += "\n    " + mp.type + " " + mpn + " = ::ftlc_objc::block_from_abi<" + mp.type + ">(__ftlc_bp_" + mpn + ");";
                            }
                        }
                        // Bind any ivar referenced by a local `#define` macro in this file so macro expansion sees it
                        if (!is_class_method && !cls_name.empty() && !macro_used_idents.empty()) {
                            for (const auto& miv : macro_used_idents) {
                                if (local_shadow_vars.contains(miv)) continue;
                                IvarLookup info = lookup_ivar_info(cls_name, miv);
                                if (info.found) {
                                    body_out += "\n    auto& " + miv + " = " + info.accessor + "(self)." + miv + "; (void)" + miv + ";";
                                    local_shadow_vars.insert(miv);
                                }
                            }
                        }
                        if (is_vp_ret) body_out += "\n    return ([&]() -> ::ftlc_objc::AnyVoidPtr {";
                        else if (is_blk_ret) body_out += "\n    return ::ftlc_objc::block_to_abi(([&]() -> " + ret_type + " {";
                    }
                    ++brace_depth;
                    lower_range(m + 1, body_close, body_out, true);
                    --brace_depth;
                    in_method_body = saved_in_mb;
                    in_instance_method = saved_in_im;
                    in_goto_func = saved_goto;
                    objc_var_class = std::move(saved_id_vars);
                    var_struct_type = std::move(saved_var_structs);
                    objc_ret_blocks = std::move(saved_ret_blks);
                    local_shadow_vars = std::move(saved_shadows);
                    objc_ptr_ptr_vars = std::move(saved_ptr_ptrs);
                    c_void_ptr_vars = std::move(saved_cvp);
                    if (!parse_only) {
                        body_out += trivia(body_close);
                        if (ret_type == "void") {
                            body_out += "} catch (...) {} }\n";
                        } else if (is_vp_ret) {
                            body_out += "    })().ptr; } catch (...) { return nullptr; } }\n";
                        } else if (is_blk_ret) {
                            body_out += "    })()); } catch (...) { return nullptr; } }\n";
                        } else {
                            body_out += "} catch (...) { return std::type_identity_t<" + ret_type + ">{}; } }\n";
                        }
                        if (kind == "@implementation" && !cls_name.empty() && !m_sel_real.empty()) {
                            auto is_ptr_abi = [](std::string_view t) {
                                while (t.ends_with("const") || t.ends_with("volatile") || t.ends_with(" ")) {
                                    if (t.ends_with("const")) t.remove_suffix(5);
                                    else if (t.ends_with("volatile")) t.remove_suffix(8);
                                    else t.remove_suffix(1);
                                }
                                return t.ends_with("*");
                            };
                            auto is_scalar_abi = [&](const std::string& t) {
                                return t == "::ftlc_objc::id" || t == "::ftlc_objc::AnyVoidPtr" || is_ptr_abi(t) || t == "long" || t == "unsigned long" ||
                                       t == "int" || t == "unsigned int" || t == "short" || t == "unsigned short" ||
                                       t == "char" || t == "signed char" || t == "unsigned char" || t == "bool" ||
                                       t == "double" || t == "float" || t == "long long" || t == "unsigned long long" ||
                                       t == "int64_t" || t == "uint64_t" || t == "int32_t" || t == "uint32_t" ||
                                       t == "NSInteger" || t == "NSUInteger" || t == "BOOL" || t == "CGFloat" ||
                                       t == "size_t" || t == "ssize_t" || t == "unichar";
                            };
                            const std::size_t mi = ++impl_method_idx;
                            const std::string mtag = fn_name + "_" + std::to_string(mi);
                            const bool use_void_np = (ret_type == "void") || (!is_blk_ret && !is_scalar_abi(ret_type));
                            body_out += use_void_np ? "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "FTLC_NATIVE_PTR_CALL(__ftlc_np_";
                            body_out += mtag;
                            body_out += ", ";
                            if (use_void_np) body_out += "(void)";
                            body_out += fn_name;
                            body_out += "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
                            for (const auto& mp : m_params) {
                                if (mp.type.ends_with("]")) {
                                    body_out += ", nullptr";
                                } else if (mp.type == "::ftlc_objc::AnyVoidPtr") {
                                    body_out += ", reinterpret_cast<void*>(_v)";
                                } else if (is_block_val_type(mp.type)) {
                                    body_out += ", reinterpret_cast<::ftlc_objc::id>(_v)";
                                } else if (mp.type == "::ftlc_objc::id" || is_ptr_abi(mp.type)) {
                                    body_out += ", reinterpret_cast<" + mp.type + ">(_v)";
                                } else if (mp.type.ends_with("&")) {
                                    body_out += ", *reinterpret_cast<std::remove_reference_t<" + mp.type + ">*>(_v)";
                                } else if (is_scalar_abi(mp.type)) {
                                    body_out += ", static_cast<" + mp.type + ">(_v)";
                                } else {
                                    body_out += ", *reinterpret_cast<std::remove_reference_t<" + mp.type + ">*>(_v)";
                                }
                            }
                            body_out += "))\n";
                            bool may_have_struct = (ret_type != "void" && !is_blk_ret && !is_scalar_abi(ret_type));
                            if (!may_have_struct) {
                                for (const auto& mp : m_params) {
                                    if (!is_scalar_abi(mp.type) && mp.type != "::ftlc_objc::AnyVoidPtr" &&
                                        !mp.type.ends_with("]") &&
                                        !mp.type.ends_with("&") && !is_block_val_type(mp.type)) {
                                        may_have_struct = true;
                                        break;
                                    }
                                }
                            }
                            std::string reg_imp_fn = "__ftlc_np_" + mtag;
                            if (may_have_struct && m_params.size() <= 14) {
                                bool can_wrap = !ret_type.ends_with("]") && !ret_type.ends_with("&");
                                for (const auto& mp : m_params) {
                                    if (mp.type.ends_with("]") || mp.type.ends_with("&")) {
                                        can_wrap = false;
                                        break;
                                    }
                                }
                                if (can_wrap) {
                                    reg_imp_fn = "__ftlc_abi_" + mtag;
                                    body_out += "static void* " + reg_imp_fn + "() { return ::ftlc_objc::wrap_struct_imp<" +
                                                (is_vp_ret ? std::string("void*") : (is_blk_ret ? std::string("::ftlc_objc::id") : ret_type)) + ", ::ftlc_objc::id, ::ftlc_objc::SEL";
                                    for (const auto& mp : m_params) {
                                        body_out += ", " + (mp.type == "::ftlc_objc::AnyVoidPtr" ? std::string("void*") : (is_block_val_type(mp.type) ? std::string("::ftlc_objc::id") : mp.type));
                                    }
                                    body_out += ">(__ftlc_np_" + mtag + "()); }\n";
                                }
                            }
                            if (close_hdr_endif) {
                                body_out += "\n#endif\n";
                                if (impl_pp_depth > 0) --impl_pp_depth;
                            }
                            if (!is_class_method && !m_sel_real.empty()) {
                                impl_defined_instance_sels.insert(m_sel_real);
                            }
                            if (external_direct_methods && impl_direct_pp_depth == 0) {
                                external_direct_methods->push_back({is_class_method, m_sel_real, reg_imp_fn});
                            } else if (external_mlist_name.empty() && impl_direct_pp_depth == 0) {
                                impl_direct_methods.push_back({is_class_method, m_sel_real, reg_imp_fn});
                            } else {
                                body_out += "static ::ftlc_objc::MethodRegNode __ftlc_mn_" + mtag + "{" +
                                            (is_class_method ? "true" : "false") + ", \"" + m_sel_real +
                                            "\", " + reg_imp_fn + "(), nullptr};\n";
                                const std::string mlist_target = external_mlist_name.empty() ? ("__ftlc_mlist_" + reg_id) : external_mlist_name;
                                body_out += "static const int __ftlc_mr_" + mtag +
                                            " = ::ftlc_objc::register_method_node(" + mlist_target +
                                            ", __ftlc_mn_" + mtag + ");\n";
                            }
                        }
                    }
                    i = body_close + 1;
                    continue;
                }
                if (m < limit && toks[m].kind == TokKind::Semi) {
                    i = m + 1;
                    continue;
                }
                i = m;
                continue;
            }

            // Expand function-like Obj-C method macros inside `@implementation` (e.g. `FAST_BOOL_ACCESSOR(...)`, `DEFINE_BOOL(...)`)
            if (!parse_only && kind == "@implementation" && k == TokKind::Ident &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LParen &&
                objc_func_method_macros.contains(std::string(text(i)))) {
                std::size_t lp = i + 1;
                std::size_t rp = find_matching(lp);
                if (rp < limit) {
                    // Split macro invocation arguments at top-level commas
                    auto split_macro_args = [](std::string_view arg_text) -> std::vector<std::string> {
                        std::vector<std::string> args;
                        int dp = 0, db = 0, dc = 0;
                        bool in_str = false;
                        std::size_t s = 0;
                        for (std::size_t p = 0; p <= arg_text.size(); ++p) {
                            if (p < arg_text.size()) {
                                char c = arg_text[p];
                                if (in_str) {
                                    if (c == '\\' && p + 1 < arg_text.size()) { ++p; continue; }
                                    if (c == '"') in_str = false;
                                    continue;
                                }
                                if (c == '"') { in_str = true; continue; }
                                if (c == '(') ++dp;
                                else if (c == ')') --dp;
                                else if (c == '[') ++db;
                                else if (c == ']') --db;
                                else if (c == '{') ++dc;
                                else if (c == '}') --dc;
                            }
                            if (p == arg_text.size() || (dp == 0 && db == 0 && dc == 0 && arg_text[p] == ',')) {
                                std::string a(arg_text.substr(s, p - s));
                                while (!a.empty() && std::isspace(static_cast<unsigned char>(a.front()))) a.erase(a.begin());
                                while (!a.empty() && std::isspace(static_cast<unsigned char>(a.back()))) a.pop_back();
                                args.push_back(std::move(a));
                                s = p + 1;
                            }
                        }
                        return args;
                    };
                    auto expand_func_macro = [&](auto&& self_exp, const std::string& mname, const std::vector<std::string>& args, int depth) -> std::string {
                        if (depth > 8) return {};
                        auto it = objc_func_method_macros.find(mname);
                        if (it == objc_func_method_macros.end()) return {};
                        const FuncMacroDef& def = it->second;
                        std::unordered_map<std::string, std::string> subst;
                        for (std::size_t pi = 0; pi < def.params.size() && pi < args.size(); ++pi) {
                            subst[def.params[pi]] = args[pi];
                        }
                        // Substitute params, `#param`, and `##` token pasting in `def.body`
                        const std::string& bd = def.body;
                        std::string out_s;
                        out_s.reserve(bd.size() * 2);
                        bool in_str = false;
                        for (std::size_t p = 0; p < bd.size(); ) {
                            if (in_str) {
                                if (bd[p] == '\\' && p + 1 < bd.size()) { out_s += bd[p++]; out_s += bd[p++]; continue; }
                                if (bd[p] == '"') in_str = false;
                                out_s += bd[p++];
                                continue;
                            }
                            if (bd[p] == '"') { in_str = true; out_s += bd[p++]; continue; }
                            if (bd[p] == '#' && p + 1 < bd.size() && bd[p + 1] == '#') {
                                while (!out_s.empty() && out_s.back() == ' ') out_s.pop_back();
                                p += 2;
                                while (p < bd.size() && bd[p] == ' ') ++p;
                                continue;
                            }
                            if (bd[p] == '#') {
                                std::size_t q = p + 1;
                                while (q < bd.size() && bd[q] == ' ') ++q;
                                std::size_t qs = q;
                                while (q < bd.size() && is_ident_cont(static_cast<unsigned char>(bd[q]))) ++q;
                                std::string pn = bd.substr(qs, q - qs);
                                if (auto sit = subst.find(pn); sit != subst.end()) {
                                    out_s += '"';
                                    for (char ch : sit->second) {
                                        if (ch == '\\' || ch == '"') out_s += '\\';
                                        out_s += ch;
                                    }
                                    out_s += '"';
                                    p = q;
                                    continue;
                                }
                            }
                            if (is_ident_start(static_cast<unsigned char>(bd[p]))) {
                                std::size_t qs = p;
                                while (p < bd.size() && is_ident_cont(static_cast<unsigned char>(bd[p]))) ++p;
                                std::string idw = bd.substr(qs, p - qs);
                                if (auto sit = subst.find(idw); sit != subst.end()) {
                                    out_s += sit->second;
                                } else {
                                    out_s += idw;
                                }
                                continue;
                            }
                            out_s += bd[p++];
                        }
                        // Recursively expand any nested call to another recorded Obj-C method macro inside `out_s`
                        std::string final_s;
                        final_s.reserve(out_s.size());
                        in_str = false;
                        for (std::size_t p = 0; p < out_s.size(); ) {
                            if (in_str) {
                                if (out_s[p] == '\\' && p + 1 < out_s.size()) { final_s += out_s[p++]; final_s += out_s[p++]; continue; }
                                if (out_s[p] == '"') in_str = false;
                                final_s += out_s[p++];
                                continue;
                            }
                            if (out_s[p] == '"') { in_str = true; final_s += out_s[p++]; continue; }
                            if (is_ident_start(static_cast<unsigned char>(out_s[p]))) {
                                std::size_t qs = p;
                                while (p < out_s.size() && is_ident_cont(static_cast<unsigned char>(out_s[p]))) ++p;
                                std::string idw = out_s.substr(qs, p - qs);
                                if (p < out_s.size() && out_s[p] == '(' && objc_func_method_macros.contains(idw)) {
                                    int d = 1;
                                    std::size_t cp = p + 1;
                                    bool is2 = false;
                                    while (cp < out_s.size() && d > 0) {
                                        if (is2) {
                                            if (out_s[cp] == '\\' && cp + 1 < out_s.size()) { cp += 2; continue; }
                                            if (out_s[cp] == '"') is2 = false;
                                        } else {
                                            if (out_s[cp] == '"') is2 = true;
                                            else if (out_s[cp] == '(') ++d;
                                            else if (out_s[cp] == ')') --d;
                                        }
                                        ++cp;
                                    }
                                    if (d == 0) {
                                        auto sub_args = split_macro_args(std::string_view(out_s).substr(p + 1, (cp - 1) - (p + 1)));
                                        final_s += self_exp(self_exp, idw, sub_args, depth + 1);
                                        p = cp;
                                        continue;
                                    }
                                }
                                final_s += idw;
                                continue;
                            }
                            final_s += out_s[p++];
                        }
                        return final_s;
                    };

                    std::size_t arg_start_off = toks[lp].offset + toks[lp].length;
                    std::size_t arg_end_off = toks[rp].offset;
                    auto inv_args = split_macro_args(src.substr(arg_start_off, arg_end_off - arg_start_off));
                    std::string expanded = expand_func_macro(expand_func_macro, std::string(text(i)), inv_args, 0);
                    if (!expanded.empty()) {
                        // Wrap expanded text as a category `@implementation <cls> (__ftlc_mexp_...) ... @end`
                        // registering directly into the enclosing `@implementation`'s method list in source order.
                        std::string wrapped = "@implementation " + cls_name + " (__ftlc_mexp_" + std::to_string(++impl_serial) + ")\n" + expanded + "\n@end\n";
                        Lexer mlex{wrapped};
                        std::vector<Token> mtoks;
                        if (mlex.tokenize(mtoks)) {
                            Transpiler mtp{wrapped, mtoks};
                            mtp.sdk_classes_ptr = sdk_classes_ptr;
                            mtp.project_classes_ptr = project_classes_ptr;
                            mtp.project_enum_types_ptr = project_enum_types_ptr;
                            mtp.sdk_extern_ids_ptr = sdk_extern_ids_ptr;
                            mtp.sdk_selectors_ptr = sdk_selectors_ptr;
                            mtp.sdk_class_selectors_ptr = sdk_class_selectors_ptr;
                            mtp.sdk_class_ret_class_ptr = sdk_class_ret_class_ptr;
                            mtp.project_class_ret_elem_ptr = project_class_ret_elem_ptr;
                            mtp.sdk_ret_class_ptr = sdk_ret_class_ptr;
                            mtp.project_class_protocols_ptr = project_class_protocols_ptr;
                            mtp.sdk_super_ptr = sdk_super_ptr;
                            mtp.is_objcxx = is_objcxx;
                            mtp.declared_classes = declared_classes;
                            mtp.nsstring_macros = nsstring_macros;
                            mtp.selector_ret_types = selector_ret_types;
                            mtp.selector_ret_class = selector_ret_class;
                            mtp.selector_param_types = selector_param_types;
                            mtp.class_selector_ret = class_selector_ret;
                            mtp.class_selector_ret_class = class_selector_ret_class;
                            mtp.class_selector_ret_elem = class_selector_ret_elem;
                            mtp.class_super = class_super;
                            mtp.class_protocols = class_protocols;
                            mtp.class_ivars = class_ivars;
                            mtp.class_ivar_accessor = class_ivar_accessor;
                            mtp.class_ivar_objc_class = class_ivar_objc_class;
                            mtp.struct_objc_fields = struct_objc_fields;
                            mtp.objc_ret_funcs = objc_ret_funcs;
                            mtp.external_mlist_name = external_mlist_name.empty() ? ("__ftlc_mlist_" + reg_id) : external_mlist_name;
                            if (impl_direct_pp_depth == 0) {
                                mtp.external_direct_methods = external_direct_methods ? external_direct_methods : &impl_direct_methods;
                            }
                            mtp.impl_serial = ++impl_serial * 1000 + impl_method_idx;
                            std::string mout;
                            mtp.lower_range(0, mtoks.empty() ? 0 : mtoks.size() - 1, mout, false);
                            if (!mtp.has_err) {
                                needs_runtime = needs_runtime || mtp.needs_runtime;
                                for (const auto& s : mtp.impl_defined_instance_sels) impl_defined_instance_sels.insert(s);
                                body_out += "\n";
                                body_out += mout;
                                body_out += "\n";
                                i = rp + 1;
                                if (i < limit && toks[i].kind == TokKind::Semi) ++i;
                                continue;
                            }
                        }
                    }
                }
            }

            // Skip macro invocations inside `@protocol ... @end` or object-like Obj-C method macros inside `@implementation`
            if (kind == "@implementation" && k == TokKind::Ident && objc_method_macros.contains(std::string(text(i)))) {
                ++i;
                continue;
            }
            if (kind == "@protocol" && k == TokKind::Ident && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                std::size_t pc = find_matching(i + 1);
                if (pc < limit && (pc + 1 >= limit || (toks[pc + 1].kind != TokKind::LBrace && toks[pc + 1].kind != TokKind::Semi))) {
                    i = pc + 1;
                    continue;
                }
            }

            // Track preprocessor `#if` nesting inside `@implementation` so hoisted C typedefs/protos stay balanced
            if (kind == "@implementation" && k == TokKind::Preproc) {
                std::string_view pr = text(i);
                if (pr.starts_with("#if")) ++impl_pp_depth;
                else if (pr.starts_with("#endif") && impl_pp_depth > 0) --impl_pp_depth;
            }

            // Inside `@implementation` (at `#if` depth 0), hoist C `typedef` declarations and forward-declare C helper functions
            // before methods so Obj-C methods declared earlier in `@implementation` can use them (matching Apple Clang Obj-C).
            if (!parse_only && kind == "@implementation" && !cls_name.empty() && impl_pp_depth == 0 && i >= hoisted_fn_until && k == TokKind::Ident) {
                std::string_view sw = text(i);
                if (sw == "typedef") {
                    std::size_t end_td = i + 1;
                    while (end_td < limit && toks[end_td].kind != TokKind::Semi) {
                        if (toks[end_td].kind == TokKind::LBrace || toks[end_td].kind == TokKind::LParen ||
                            toks[end_td].kind == TokKind::LBracket) {
                            std::size_t mc = find_matching(end_td);
                            end_td = (mc < limit) ? (mc + 1) : limit;
                        } else {
                            ++end_td;
                        }
                    }
                    if (end_td < limit && toks[end_td].kind == TokKind::Semi) {
                        impl_hoist_buf += '\n';
                        lower_range(i, end_td + 1, impl_hoist_buf, false);
                        impl_hoist_buf += '\n';
                        i = end_td + 1;
                        continue;
                    }
                } else if (sw != "return" && sw != "if" && sw != "else" && sw != "while" && sw != "for" &&
                           sw != "switch" && sw != "do" && sw != "struct" && sw != "union" && sw != "enum" &&
                           sw != "extern") {
                    // Check for C function definition: `[static|NS_INLINE|inline|...] Ret [*] fnName(params) { ... }`
                    std::size_t q = i;
                    std::size_t fn_lp = limit;
                    bool bad = false;
                    while (q < limit) {
                        TokKind qk = toks[q].kind;
                        if (qk == TokKind::Semi || qk == TokKind::Assign || qk == TokKind::LBrace ||
                            qk == TokKind::AtIdent || qk == TokKind::Preproc) { bad = true; break; }
                        if (qk == TokKind::LT) {
                            std::size_t gt = find_matching_angle(q);
                            q = (gt < limit) ? (gt + 1) : limit;
                            continue;
                        }
                        if (qk == TokKind::LParen) {
                            std::size_t pc = find_matching(q);
                            if (pc >= limit) { bad = true; break; }
                            if (q >= i + 2 && toks[q - 1].kind == TokKind::Ident &&
                                text(q - 1) != "__attribute__" && text(q - 1) != "NS_AVAILABLE" &&
                                text(q - 1) != "API_AVAILABLE" && text(q - 1) != "_Atomic" &&
                                text(q - 1) != "typeof" && text(q - 1) != "__typeof" &&
                                pc + 1 < limit && toks[pc + 1].kind == TokKind::LBrace) {
                                fn_lp = q;
                                break;
                            }
                            q = pc + 1;
                            continue;
                        }
                        ++q;
                    }
                    if (!bad && fn_lp < limit) {
                        std::size_t fn_rp = find_matching(fn_lp);
                        if (fn_rp + 1 < limit && toks[fn_rp + 1].kind == TokKind::LBrace) {
                            std::string fdecl;
                            lower_range(i, fn_rp + 1, fdecl, false);
                            impl_hoist_buf += '\n';
                            impl_hoist_buf += fdecl;
                            impl_hoist_buf += ";\n";
                            std::size_t body_rb = find_matching(fn_rp + 1);
                            hoisted_fn_until = (body_rb < limit) ? (body_rb + 1) : (fn_rp + 1);
                        }
                    }
                }
            }

            // Any other C/C++ item inside @interface/@implementation (functions, typedefs, statics, etc.)
            i = lower_one(i, limit, body_out, true);
        }

        current_impl_class = saved_impl_class;
        current_generic_params = std::move(saved_generic_params);
        if (!found_end && !has_err) {
            fail(start, "missing @end for " + std::string(kind));
        }
        if (!parse_only && !has_err && kind == "@implementation" && !cls_name.empty()) {
            if (!is_category) {
                // Emit impl-private ivar struct for ivars not already emitted in an `@interface` shared struct
                std::vector<std::pair<std::string, std::string>> priv_ivars;
                for (const auto& [ivn, ivt] : class_ivars[cls_name]) {
                    if (!class_ivar_accessor[cls_name].contains(ivn)) {
                        priv_ivars.emplace_back(ivn, ivt);
                    }
                }
                if (!priv_ivars.empty()) {
                    needs_runtime = true;
                    for (const auto& he : hoisted_ivar_enums) out += he;
                    out += "\nstruct __ftlc_iv_" + cls_name + "_impl {\n";
                    for (const auto& [ivn, ivt] : priv_ivars) {
                        std::string dims;
                        if (auto dit = impl_ivar_dims.find(ivn); dit != impl_ivar_dims.end()) dims = dit->second;
                        auto git = impl_ivar_guards.find(ivn);
                        if (git != impl_ivar_guards.end() && git->second.second > 0) out += git->second.first;
                        const std::string fty = (ivt == "::ftlc_objc::id" && dims.empty()) ? "::ftlc_objc::StrongId" : ivt;
                        out += "    " + fty + " " + ivn + dims + "{};\n";
                        if (git != impl_ivar_guards.end()) {
                            for (int ei = 0; ei < git->second.second; ++ei) out += "#endif\n";
                        }
                    }
                    out += "};\nstatic inline __ftlc_iv_" + cls_name + "_impl& __ftlc_get_iv_" + cls_name + "_impl(const void* self) {\n"
                        "    static const char _k = 0;\n"
                        "    auto* p = reinterpret_cast<__ftlc_iv_" + cls_name + "_impl*>(::ftlc_objc::get_associated_object(const_cast<void*>(self), &_k));\n"
                        "    if (!p) { p = new __ftlc_iv_" + cls_name + "_impl{}; ::ftlc_objc::set_associated_object(const_cast<void*>(self), &_k, p, 0); }\n"
                        "    return *p;\n}\n";
                }
            }
            out += impl_hoist_buf;
            out += impl_body_buf;
            // Auto-synthesize getter/setter IMPs for declared instance @properties not manually implemented or @dynamic
            struct PendingSynthProp {
                std::string getter;
                std::string setter;
                std::string accessor;
                std::string iv_n;
                bool is_copy = false;
            };
            std::vector<PendingSynthProp> impl_synth_props;
            std::vector<std::string> impl_synth_accessors;
            auto intern_synth_acc = [&](const std::string& acc) -> std::size_t {
                for (std::size_t ai = 0; ai < impl_synth_accessors.size(); ++ai) {
                    if (impl_synth_accessors[ai] == acc) return ai;
                }
                impl_synth_accessors.push_back(acc);
                return impl_synth_accessors.size() - 1;
            };
            if (!is_category) {
                auto is_ptr_abi_p = [](std::string_view t) {
                    while (t.ends_with("const") || t.ends_with("volatile") || t.ends_with(" ")) {
                        if (t.ends_with("const")) t.remove_suffix(5);
                        else if (t.ends_with("volatile")) t.remove_suffix(8);
                        else t.remove_suffix(1);
                    }
                    return t.ends_with("*");
                };
                auto is_scalar_abi_p = [&](const std::string& t) {
                    return t == "::ftlc_objc::id" || is_ptr_abi_p(t) || t == "long" || t == "unsigned long" ||
                           t == "int" || t == "unsigned int" || t == "short" || t == "unsigned short" ||
                           t == "char" || t == "signed char" || t == "unsigned char" || t == "bool" ||
                           t == "double" || t == "float" || t == "long long" || t == "unsigned long long" ||
                           t == "int64_t" || t == "uint64_t" || t == "int32_t" || t == "uint32_t" ||
                           t == "NSInteger" || t == "NSUInteger" || t == "BOOL" || t == "CGFloat" ||
                           t == "size_t" || t == "ssize_t" || t == "unichar";
                };
                const bool use_table_synth = external_mlist_name.empty();
                if (auto pit = class_props.find(cls_name); pit != class_props.end()) {
                    for (const auto& pi : pit->second) {
                        if (pi.is_class_prop || impl_dynamic_props.contains(pi.name)) continue;
                        if (pi.type.empty() || pi.type == "void" || pi.type.contains("ibaction") || pi.type.ends_with("]")) continue;
                        std::string iv_n = "_" + pi.name;
                        if (auto sit = impl_synth_map.find(pi.name); sit != impl_synth_map.end()) iv_n = sit->second;
                        if (impl_ivar_guards.contains(iv_n) || impl_ivar_dims.contains(iv_n)) continue;
                        IvarLookup iv = lookup_ivar_info(cls_name, iv_n);
                        if (!iv.found || iv.type.empty() || iv.type == "void" || iv.type.ends_with("]")) continue;
                        const std::string& pty = iv.type;
                        const bool is_vp_pty = (pty == "::ftlc_objc::AnyVoidPtr");
                        const bool is_blk_pty = is_block_val_type(pty);
                        const bool assignable_ty = (!pty.starts_with("const ") || is_ptr_abi_p(pty) || is_vp_pty || is_blk_pty);
                        if (use_table_synth && !is_blk_pty) {
                            const bool want_get = !impl_defined_instance_sels.contains(pi.getter);
                            if (want_get) impl_defined_instance_sels.insert(pi.getter);
                            const bool want_set = !pi.is_readonly && assignable_ty && !impl_defined_instance_sels.contains(pi.setter);
                            if (want_set) impl_defined_instance_sels.insert(pi.setter);
                            if (want_get || want_set) {
                                intern_synth_acc(iv.accessor);
                                impl_synth_props.push_back({want_get ? pi.getter : "", want_set ? pi.setter : "",
                                                            iv.accessor, iv_n, pty == "::ftlc_objc::id" && pi.is_copy});
                            }
                            continue;
                        }
                        const std::string abi_pty = is_vp_pty ? std::string("void*") : (is_blk_pty ? std::string("::ftlc_objc::id") : pty);
                        if (!impl_defined_instance_sels.contains(pi.getter)) {
                            const std::size_t mi = ++impl_method_idx;
                            const std::string gfn = "__ftlc_syn_get_" + cls_name + "_" + std::to_string(mi);
                            const bool use_void_np = !is_vp_pty && !is_blk_pty && !is_scalar_abi_p(pty);
                            out += "\nstatic __attribute__((noinline)) " + abi_pty + " " + gfn + "(::ftlc_objc::id self, ::ftlc_objc::SEL) {\n";
                            if (is_blk_pty) {
                                out += "    return ::ftlc_objc::block_to_abi(" + iv.accessor + "(self)." + iv_n + ");\n}\n";
                            } else {
                                out += "    return " + iv.accessor + "(self)." + iv_n + (is_vp_pty ? ".ptr;\n}\n" : ";\n}\n");
                            }
                            out += use_void_np ? "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "FTLC_NATIVE_PTR_CALL(__ftlc_np_";
                            out += gfn + ", " + std::string(use_void_np ? "(void)" : "") + gfn +
                                   "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                            impl_direct_methods.push_back({false, pi.getter, "__ftlc_np_" + gfn});
                            impl_defined_instance_sels.insert(pi.getter);
                        }
                        if (!pi.is_readonly && assignable_ty && !impl_defined_instance_sels.contains(pi.setter)) {
                            const std::size_t mi = ++impl_method_idx;
                            const std::string sfn = "__ftlc_syn_set_" + cls_name + "_" + std::to_string(mi);
                            out += "\nstatic __attribute__((noinline)) void " + sfn + "(::ftlc_objc::id self, ::ftlc_objc::SEL, " + abi_pty + " _val) {\n";
                            if (is_blk_pty) {
                                out += "    " + iv.accessor + "(self)." + iv_n + " = ::ftlc_objc::block_from_abi<" + pty + ">(_val);\n}\n";
                            } else if (pty == "::ftlc_objc::id" && pi.is_copy) {
                                out += "    ::ftlc_objc::store_copy(&" + iv.accessor + "(self)." + iv_n + ", _val);\n}\n";
                            } else if (pty == "::ftlc_objc::id" && pi.is_strong_obj) {
                                out += "    ::ftlc_objc::store_strong(&" + iv.accessor + "(self)." + iv_n + ", _val);\n}\n";
                            } else {
                                out += "    " + iv.accessor + "(self)." + iv_n + " = _val;\n}\n";
                            }
                            std::string dummy_arg;
                            if (is_vp_pty || is_blk_pty || pty == "::ftlc_objc::id" || is_ptr_abi_p(pty)) dummy_arg = "reinterpret_cast<" + abi_pty + ">(_v)";
                            else if (is_scalar_abi_p(pty)) dummy_arg = "static_cast<" + pty + ">(_v)";
                            else dummy_arg = "*reinterpret_cast<std::remove_reference_t<" + pty + ">*>(_v)";
                            out += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + sfn + ", (void)" + sfn +
                                   "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + dummy_arg + "))\n";
                            impl_direct_methods.push_back({false, pi.setter, "__ftlc_np_" + sfn});
                            impl_defined_instance_sels.insert(pi.setter);
                        }
                    }
                }
                // Synthesize getters/setters for `@synthesize`d properties (including protocol-declared properties)
                for (const auto& [pname, iv_n] : impl_synth_map) {
                    if (pname.empty() || iv_n.empty() || impl_dynamic_props.contains(pname)) continue;
                    if (impl_ivar_guards.contains(iv_n) || impl_ivar_dims.contains(iv_n)) continue;
                    IvarLookup iv = lookup_ivar_info(cls_name, iv_n);
                    if (!iv.found || iv.type.empty() || iv.type == "void" || iv.type.ends_with("]")) continue;
                    const std::string& pty = iv.type;
                    const bool is_vp_pty = (pty == "::ftlc_objc::AnyVoidPtr");
                    const bool is_blk_pty = is_block_val_type(pty);
                    std::string sname = "set";
                    sname += static_cast<char>(std::toupper(static_cast<unsigned char>(pname[0])));
                    sname += pname.substr(1);
                    sname += ':';
                    const bool assignable_ty = (!pty.starts_with("const ") || is_ptr_abi_p(pty) || is_vp_pty || is_blk_pty);
                    if (use_table_synth && !is_blk_pty) {
                        const bool want_get = !impl_defined_instance_sels.contains(pname);
                        if (want_get) impl_defined_instance_sels.insert(pname);
                        const bool want_set = assignable_ty && !impl_defined_instance_sels.contains(sname);
                        if (want_set) impl_defined_instance_sels.insert(sname);
                        if (want_get || want_set) {
                            intern_synth_acc(iv.accessor);
                            impl_synth_props.push_back({want_get ? pname : "", want_set ? sname : "",
                                                        iv.accessor, iv_n, false});
                        }
                        continue;
                    }
                    const std::string abi_pty = is_vp_pty ? std::string("void*") : (is_blk_pty ? std::string("::ftlc_objc::id") : pty);
                    if (!impl_defined_instance_sels.contains(pname)) {
                        const std::size_t mi = ++impl_method_idx;
                        const std::string gfn = "__ftlc_syn_get_" + cls_name + "_" + std::to_string(mi);
                        const bool use_void_np = !is_vp_pty && !is_blk_pty && !is_scalar_abi_p(pty);
                        out += "\nstatic __attribute__((noinline)) " + abi_pty + " " + gfn + "(::ftlc_objc::id self, ::ftlc_objc::SEL) {\n";
                        if (is_blk_pty) {
                            out += "    return ::ftlc_objc::block_to_abi(" + iv.accessor + "(self)." + iv_n + ");\n}\n";
                        } else {
                            out += "    return " + iv.accessor + "(self)." + iv_n + (is_vp_pty ? ".ptr;\n}\n" : ";\n}\n");
                        }
                        out += use_void_np ? "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "FTLC_NATIVE_PTR_CALL(__ftlc_np_";
                        out += gfn + ", " + std::string(use_void_np ? "(void)" : "") + gfn +
                               "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                        impl_direct_methods.push_back({false, pname, "__ftlc_np_" + gfn});
                        impl_defined_instance_sels.insert(pname);
                    }
                    if (assignable_ty && !impl_defined_instance_sels.contains(sname)) {
                        const std::size_t mi = ++impl_method_idx;
                        const std::string sfn = "__ftlc_syn_set_" + cls_name + "_" + std::to_string(mi);
                        out += "\nstatic __attribute__((noinline)) void " + sfn + "(::ftlc_objc::id self, ::ftlc_objc::SEL, " + abi_pty + " _val) {\n";
                        if (is_blk_pty) {
                            out += "    " + iv.accessor + "(self)." + iv_n + " = ::ftlc_objc::block_from_abi<" + pty + ">(_val);\n}\n";
                        } else if (pty == "::ftlc_objc::id") {
                            out += "    ::ftlc_objc::store_strong(&" + iv.accessor + "(self)." + iv_n + ", _val);\n}\n";
                        } else {
                            out += "    " + iv.accessor + "(self)." + iv_n + " = _val;\n}\n";
                        }
                        std::string dummy_arg;
                        if (is_vp_pty || is_blk_pty || pty == "::ftlc_objc::id" || is_ptr_abi_p(pty)) dummy_arg = "reinterpret_cast<" + abi_pty + ">(_v)";
                        else if (is_scalar_abi_p(pty)) dummy_arg = "static_cast<" + pty + ">(_v)";
                        else dummy_arg = "*reinterpret_cast<std::remove_reference_t<" + pty + ">*>(_v)";
                        out += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + sfn + ", (void)" + sfn +
                               "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + dummy_arg + "))\n";
                        impl_direct_methods.push_back({false, sname, "__ftlc_np_" + sfn});
                        impl_defined_instance_sels.insert(sname);
                    }
                }
                // Synthesize KVC setters for declared object ivars (e.g. IBOutlets) so Nib loading connects outlets cleanly
                if (auto iit = class_ivars.find(cls_name); iit != class_ivars.end()) {
                    auto emit_ivar_setter = [&](const std::string& sel_name, const std::string& iv_n, const std::string& acc) {
                        if (impl_defined_instance_sels.contains(sel_name)) return;
                        if (use_table_synth) {
                            impl_defined_instance_sels.insert(sel_name);
                            intern_synth_acc(acc);
                            impl_synth_props.push_back({"", sel_name, acc, iv_n, false});
                            return;
                        }
                        const std::size_t mi = ++impl_method_idx;
                        const std::string sfn = "__ftlc_syn_ivset_" + cls_name + "_" + std::to_string(mi);
                        out += "\nstatic __attribute__((noinline)) void " + sfn + "(::ftlc_objc::id self, ::ftlc_objc::SEL, ::ftlc_objc::id _val) {\n";
                        out += "    ::ftlc_objc::store_strong(&" + acc + "(self)." + iv_n + ", _val);\n}\n";
                        out += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + sfn + ", (void)" + sfn +
                               "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), reinterpret_cast<::ftlc_objc::id>(_v)))\n";
                        impl_direct_methods.push_back({false, sel_name, "__ftlc_np_" + sfn});
                        impl_defined_instance_sels.insert(sel_name);
                    };
                    for (const auto& [iv_n, iv_ty] : iit->second) {
                        if (iv_ty != "::ftlc_objc::id" || iv_n.empty()) continue;
                        if (impl_ivar_guards.contains(iv_n) || impl_ivar_dims.contains(iv_n)) continue;
                        IvarLookup iv = lookup_ivar_info(cls_name, iv_n);
                        if (!iv.found || iv.type != "::ftlc_objc::id") continue;
                        std::string s1 = "set";
                        s1 += static_cast<char>(std::toupper(static_cast<unsigned char>(iv_n[0])));
                        s1 += iv_n.substr(1);
                        s1 += ':';
                        emit_ivar_setter(s1, iv_n, iv.accessor);
                        if (iv_n[0] == '_' && iv_n.size() > 1) {
                            std::string s2 = "set";
                            s2 += static_cast<char>(std::toupper(static_cast<unsigned char>(iv_n[1])));
                            s2 += iv_n.substr(2);
                            s2 += ':';
                            emit_ivar_setter(s2, iv_n, iv.accessor);
                        }
                    }
                }
                for (std::size_t ai = 0; ai < impl_synth_accessors.size(); ++ai) {
                    out += "\nstatic void* __ftlc_ivb_" + reg_id + "_" + std::to_string(ai) +
                           "(const void* s) { return &" + impl_synth_accessors[ai] + "(s); }\n";
                }
            }
            if (external_mlist_name.empty()) {
                impl_defined_instance_sels = std::move(saved_impl_sels);
                needs_runtime = true;
                out += "\nstatic __attribute__((noinline)) int __ftlc_objc_reg_" + reg_id + "_fn() {\n";
                if (is_category) {
                    out += "    ::ftlc_objc::Class _c = ::ftlc_objc::get_class(\"" + cls_name + "\");\n";
                    out += "    for (auto* _n = __ftlc_mlist_" + reg_id + "; _n; _n = _n->next) {\n";
                    out += "        if (_n->is_class) ::ftlc_objc::replace_class_method(_c, _n->sel, _n->imp);\n";
                    out += "        else ::ftlc_objc::replace_method(_c, _n->sel, _n->imp);\n";
                    out += "    }\n";
                    for (const auto& dm : impl_direct_methods) {
                        if (dm.is_class) out += "    ::ftlc_objc::replace_class_method(_c, \"" + dm.sel + "\", " + dm.np_fn + "());\n";
                        else out += "    ::ftlc_objc::replace_method(_c, \"" + dm.sel + "\", " + dm.np_fn + "());\n";
                    }
                    out += "    return 1;\n}\n#define __FTLC_HAS_REG_" + reg_id + " 1\n";
                    file_reg_entries.push_back(FileRegEntry{reg_id, cls_name, super_name, true});
                } else {
                    out += "    ::ftlc_objc::Class _c = ::ftlc_objc::allocate_class(\"" + cls_name + "\", \"" + super_name + "\");\n";
                    out += "    for (auto* _n = __ftlc_mlist_" + reg_id + "; _n; _n = _n->next) {\n";
                    out += "        if (_n->is_class) ::ftlc_objc::add_class_method(_c, _n->sel, _n->imp);\n";
                    out += "        else ::ftlc_objc::add_method(_c, _n->sel, _n->imp);\n";
                    out += "    }\n";
                    for (const auto& dm : impl_direct_methods) {
                        if (dm.is_class) out += "    ::ftlc_objc::add_class_method(_c, \"" + dm.sel + "\", " + dm.np_fn + "());\n";
                        else out += "    ::ftlc_objc::add_method(_c, \"" + dm.sel + "\", " + dm.np_fn + "());\n";
                    }
                    if (!impl_synth_props.empty()) {
                        for (std::size_t ai = 0; ai < impl_synth_accessors.size(); ++ai) {
                            out += "    using _IvT" + std::to_string(ai) +
                                   " = std::remove_reference_t<decltype(" +
                                   impl_synth_accessors[ai] + "(nullptr))>;\n";
                        }
                        out += "    static constexpr ::ftlc_objc::SynthPropEntry _sp[] = {\n";
                        for (const auto& sp : impl_synth_props) {
                            const std::size_t ai = intern_synth_acc(sp.accessor);
                            const std::string gs = sp.getter.empty() ? "nullptr" : ("\"" + sp.getter + "\"");
                            const std::string ss = sp.setter.empty() ? "nullptr" : ("\"" + sp.setter + "\"");
                            out += "        FTLC_SYNTH_PROP_CX(" + gs + ", " + ss + ", __ftlc_ivb_" + reg_id + "_" +
                                   std::to_string(ai) + ", _IvT" + std::to_string(ai) + ", " + sp.iv_n + ", " +
                                   (sp.is_copy ? "true" : "false") + "),\n";
                        }
                        out += "    };\n    ::ftlc_objc::register_synth_props(_c, _sp, " +
                               std::to_string(impl_synth_props.size()) + ");\n";
                    }
                    {
                        std::unordered_set<std::string> emitted_protos;
                        auto emit_plist = [&](const std::vector<std::string>& pl) {
                            for (const auto& pn : pl) {
                                if (!pn.empty() && emitted_protos.insert(pn).second) {
                                    out += "    ::ftlc_objc::add_protocol(_c, \"" + pn + "\");\n";
                                }
                            }
                        };
                        if (auto pit = class_protocols.find(cls_name); pit != class_protocols.end()) emit_plist(pit->second);
                        if (project_class_protocols_ptr) {
                            if (auto pit = project_class_protocols_ptr->find(cls_name); pit != project_class_protocols_ptr->end()) emit_plist(pit->second);
                        }
                    }
                    out += "    ::ftlc_objc::register_class(_c);\n    return 1;\n}\n#define __FTLC_HAS_REG_" + reg_id + " 1\n";
                    file_reg_entries.push_back(FileRegEntry{reg_id, cls_name, super_name, false});
                    out += "#ifdef GPBObjCClassDeclaration\n#ifndef __FTLC_GPB_CLS_DEF\n#define __FTLC_GPB_CLS_DEF\nstruct GPBObjcClass_t { void* isa; };\n#endif\nconst GPBObjcClass_t OBJC_CLASS_$_" + cls_name + " = {};\n#endif\n";
                }
            }
        }
        return i;
    }

    // Lower `@...` tokens
    std::size_t lower_at(std::size_t i, std::size_t limit, std::string& out) {
        TokKind k = toks[i].kind;
        if (k == TokKind::AtString) {
            needs_runtime = true;
            std::vector<std::string> parts;
            bool has_macro_part = false;
            std::string cur_lit(text(i).substr(1));
            std::size_t j = i + 1;
            // Handle adjacent string literal concatenation: @"a" @"b", @"a" "b", or @"a" MACRO_NSSTR @"b"
            while (j < limit) {
                if (toks[j].kind == TokKind::AtString) {
                    if (!cur_lit.empty()) cur_lit += ' ';
                    cur_lit += text(j).substr(1);
                    ++j;
                } else if (toks[j].kind == TokKind::String) {
                    if (!cur_lit.empty()) cur_lit += ' ';
                    cur_lit += text(j);
                    ++j;
                } else if (toks[j].kind == TokKind::Ident &&
                           (text(j).starts_with("PRI") || text(j).starts_with("SCN"))) {
                    if (!cur_lit.empty()) cur_lit += ' ';
                    cur_lit += text(j);
                    ++j;
                } else if (!active_macro_params.empty() && toks[j].kind == TokKind::Op && text(j) == "#" &&
                           j + 1 < limit && toks[j + 1].kind == TokKind::Ident &&
                           active_macro_params.contains(std::string(text(j + 1)))) {
                    if (!cur_lit.empty()) cur_lit += ' ';
                    cur_lit += '#';
                    cur_lit += text(j + 1);
                    j += 2;
                } else if (toks[j].kind == TokKind::Ident && nsstring_macros.contains(std::string(text(j)))) {
                    if (!cur_lit.empty()) {
                        parts.push_back(" ::ftlc_objc::ns_string(" + cur_lit + ")");
                        cur_lit.clear();
                    }
                    parts.push_back(std::string(text(j)));
                    has_macro_part = true;
                    ++j;
                } else {
                    break;
                }
            }
            if (!cur_lit.empty()) {
                parts.push_back(" ::ftlc_objc::ns_string(" + cur_lit + ")");
            }
            if (!parse_only) {
                std::string expr;
                if (has_macro_part && parts.size() > 1) {
                    expr = "::ftlc_objc::ns_string_concat(";
                    for (std::size_t pi = 0; pi < parts.size(); ++pi) {
                        if (pi > 0) expr += ", ";
                        expr += parts[pi];
                    }
                    expr += ')';
                } else {
                    expr = parts.empty() ? std::string(" ::ftlc_objc::ns_string(\"\")") : parts[0];
                }
                if (j < limit && ((toks[j].kind == TokKind::Dot && j + 1 < limit && toks[j + 1].kind == TokKind::Ident) ||
                                  toks[j].kind == TokKind::LBracket)) {
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSString", j, limit, out);
                }
                out += expr;
            }
            return j;
        }

        if (k == TokKind::AtNumber) {
            needs_runtime = true;
            if (!parse_only) {
                std::string expr = "::ftlc_objc::ns_number(" + std::string(text(i).substr(1)) + ")";
                if (i + 1 < limit && ((toks[i + 1].kind == TokKind::Dot && i + 2 < limit && toks[i + 2].kind == TokKind::Ident) ||
                                      toks[i + 1].kind == TokKind::LBracket)) {
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSNumber", i + 1, limit, out);
                }
                out += expr;
            }
            return i + 1;
        }

        if (k == TokKind::AtLParen) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '(' in @(...) boxed expression");
                return limit;
            }
            needs_runtime = true;
            std::string inner;
            lower_range(i + 1, close, inner, false);
            if (!parse_only) {
                std::string expr = "::ftlc_objc::ns_number(" + inner + ")";
                if (close + 1 < limit && ((toks[close + 1].kind == TokKind::Dot && close + 2 < limit && toks[close + 2].kind == TokKind::Ident) ||
                                          toks[close + 1].kind == TokKind::LBracket)) {
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSNumber", close + 1, limit, out);
                }
                out += expr;
            }
            return close + 1;
        }

        if (k == TokKind::AtLBracket) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '[' in @[...] array literal");
                return limit;
            }
            needs_runtime = true;
            // Split top-level comma-separated elements (allowing trailing comma)
            std::vector<std::string> elems;
            std::size_t cur = i + 1;
            while (cur < close && !has_err) {
                int p = 0, b = 0, c = 0;
                std::size_t end = close;
                for (std::size_t j = cur; j < close; ++j) {
                    TokKind tk = toks[j].kind;
                    if (tk == TokKind::LParen || tk == TokKind::AtLParen) ++p;
                    else if (tk == TokKind::RParen) --p;
                    else if (tk == TokKind::LBracket || tk == TokKind::AtLBracket) ++b;
                    else if (tk == TokKind::RBracket) --b;
                    else if (tk == TokKind::LBrace || tk == TokKind::AtLBrace) ++c;
                    else if (tk == TokKind::RBrace) --c;
                    else if (p == 0 && b == 0 && c == 0 && tk == TokKind::Comma) {
                        end = j;
                        break;
                    }
                }
                if (end > cur) {
                    std::string el;
                    lower_range(cur, end, el, false);
                    elems.push_back(std::move(el));
                }
                cur = (end < close) ? end + 1 : close;
            }
            if (!parse_only) {
                std::string expr = "::ftlc_objc::ns_array(";
                for (std::size_t idx = 0; idx < elems.size(); ++idx) {
                    if (idx > 0) expr += ", ";
                    expr += elems[idx];
                }
                expr += ')';
                if (close + 1 < limit && ((toks[close + 1].kind == TokKind::Dot && close + 2 < limit && toks[close + 2].kind == TokKind::Ident) ||
                                          toks[close + 1].kind == TokKind::LBracket)) {
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSArray", close + 1, limit, out);
                }
                out += expr;
            }
            return close + 1;
        }

        if (k == TokKind::AtLBrace) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '{' in @{...} dictionary literal");
                return limit;
            }
            needs_runtime = true;
            // Split top-level comma-separated `key : val` pairs (allowing trailing comma)
            std::vector<std::pair<std::string, std::string>> pairs;
            std::size_t cur = i + 1;
            while (cur < close && !has_err) {
                int p = 0, b = 0, c = 0;
                int ternary_depth = 0;
                std::size_t colon = close;
                std::size_t end = close;
                for (std::size_t j = cur; j < close; ++j) {
                    TokKind tk = toks[j].kind;
                    if (tk == TokKind::LParen || tk == TokKind::AtLParen) ++p;
                    else if (tk == TokKind::RParen) --p;
                    else if (tk == TokKind::LBracket || tk == TokKind::AtLBracket) ++b;
                    else if (tk == TokKind::RBracket) --b;
                    else if (tk == TokKind::LBrace || tk == TokKind::AtLBrace) ++c;
                    else if (tk == TokKind::RBrace) --c;
                    else if (p == 0 && b == 0 && c == 0) {
                        if (tk == TokKind::Question) ++ternary_depth;
                        else if (tk == TokKind::Colon) {
                            if (ternary_depth > 0) --ternary_depth;
                            else if (colon == close) colon = j;
                        } else if (tk == TokKind::Comma) {
                            end = j;
                            break;
                        }
                    }
                }
                if (end > cur) {
                    if (colon >= end) {
                        fail(cur, "expected ':' in @{...} dictionary literal");
                        return close + 1;
                    }
                    std::string kstr, vstr;
                    lower_range(cur, colon, kstr, false);
                    lower_range(colon + 1, end, vstr, false);
                    pairs.emplace_back(std::move(kstr), std::move(vstr));
                }
                cur = (end < close) ? end + 1 : close;
            }
            if (!parse_only) {
                std::string expr = "::ftlc_objc::ns_dict(";
                for (std::size_t idx = 0; idx < pairs.size(); ++idx) {
                    if (idx > 0) expr += ", ";
                    expr += pairs[idx].first;
                    expr += ", ";
                    expr += pairs[idx].second;
                }
                expr += ')';
                if (close + 1 < limit && ((toks[close + 1].kind == TokKind::Dot && close + 2 < limit && toks[close + 2].kind == TokKind::Ident) ||
                                          toks[close + 1].kind == TokKind::LBracket)) {
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSDictionary", close + 1, limit, out);
                }
                out += expr;
            }
            return close + 1;
        }

        if (k == TokKind::AtIdent) {
            std::string_view kw = text(i);
            if (kw == "@autoreleasepool") {
                if (i + 1 >= limit || toks[i + 1].kind != TokKind::LBrace) {
                    fail(i, "expected '{' after @autoreleasepool");
                    return i + 1;
                }
                std::size_t close = find_matching(i + 1);
                if (close >= limit) {
                    fail(i + 1, "unmatched '{' in @autoreleasepool");
                    return limit;
                }
                needs_runtime = true;
                if (!parse_only) out += "{ ::ftlc_objc::AutoreleasePool _ftlc_pool;";
                lower_range(i + 2, close, out, true);
                if (!parse_only) {
                    out += trivia(close);
                    out += '}';
                }
                return close + 1;
            }
            if (kw == "@YES" || kw == "@true") {
                needs_runtime = true;
                if (!parse_only) out += "::ftlc_objc::ns_number(true)";
                return i + 1;
            }
            if (kw == "@NO" || kw == "@false") {
                needs_runtime = true;
                if (!parse_only) out += "::ftlc_objc::ns_number(false)";
                return i + 1;
            }
            if (kw == "@selector") {
                if (i + 1 >= limit || toks[i + 1].kind != TokKind::LParen) {
                    fail(i, "expected '(' after @selector");
                    return i + 1;
                }
                std::size_t close = find_matching(i + 1);
                if (close >= limit) {
                    fail(i + 1, "unmatched '(' in @selector");
                    return limit;
                }
                needs_runtime = true;
                if (!parse_only) {
                    out += "FTLC_SEL(\"";
                    for (std::size_t t = i + 2; t < close; ++t) out += text(t);
                    out += "\")";
                }
                return close + 1;
            }
            if (kw == "@protocol") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                    std::size_t close = find_matching(i + 1);
                    if (close >= limit) {
                        fail(i + 1, "unmatched '(' in @protocol(...)");
                        return limit;
                    }
                    needs_runtime = true;
                    if (!parse_only) {
                        out += "::ftlc_objc::get_protocol(\"";
                        for (std::size_t t = i + 2; t < close; ++t) out += text(t);
                        out += "\")";
                    }
                    return close + 1;
                }
                return lower_objc_block_decl(i, limit, out);
            }
            if (kw == "@interface" || kw == "@implementation") {
                return lower_objc_block_decl(i, limit, out);
            }
            if (kw == "@class") {
                std::size_t j = i + 1;
                while (j < limit && toks[j].kind != TokKind::Semi) {
                    if (toks[j].kind == TokKind::Ident) {
                        std::string cname(text(j));
                        declared_classes.insert(cname);
                        if (!parse_only && !swift_c_decls) {
                            out += "\n#ifndef FTLC_SWIFT_OBJC_CLASSES\nusing ";
                            out += cname;
                            out += " = void;\n#endif\n";
                        }
                    }
                    ++j;
                }
                return (j < limit && toks[j].kind == TokKind::Semi) ? j + 1 : j;
            }
            if (kw == "@import") {
                std::size_t j = i + 1;
                std::string mod;
                while (j < limit && toks[j].kind != TokKind::Semi) {
                    mod += text(j);
                    ++j;
                }
                if (!parse_only && !mod.empty()) {
                    std::size_t dot = mod.find('.');
                    std::string_view fw = dot != std::string::npos ? std::string_view(mod).substr(0, dot) : std::string_view(mod);
                    if (const FrameworkInfo* info = lookup_framework(fw)) {
                        if (required_fw_set.insert(info->name).second) required_frameworks.push_back(info->name);
                        if (emitted_fw_headers.insert(info->header).second) {
                            out += "#include \"";
                            out += info->header;
                            out += "\"";
                        }
                    } else {
                        out += "/* @import ";
                        out += mod;
                        out += "; */";
                    }
                }
                return (j < limit && toks[j].kind == TokKind::Semi) ? j + 1 : j;
            }
            if (kw == "@encode" || kw == "@available" || kw == "@defs") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                    std::size_t close = find_matching(i + 1);
                    if (close >= limit) {
                        fail(i + 1, "unmatched '(' in " + std::string(kw));
                        return limit;
                    }
                    if (!parse_only) {
                        if (kw == "@available") out += "true";
                        else out += "\"?\"";
                    }
                    return close + 1;
                }
                return i + 1;
            }
            if (kw == "@try") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LBrace) {
                    std::size_t try_close = find_matching(i + 1);
                    if (try_close >= limit) { fail(i + 1, "unmatched '{' in @try"); return limit; }
                    // Scan following `@catch (...) { ... }` blocks and optional `@finally { ... }`
                    std::size_t cur = try_close + 1;
                    struct CatchBlk { std::size_t p_open, p_close, b_open, b_close; bool has_param; };
                    std::vector<CatchBlk> catches;
                    bool has_finally = false;
                    std::size_t fin_open = 0, fin_close = 0;
                    while (cur < limit && toks[cur].kind == TokKind::AtIdent && text(cur) == "@catch") {
                        ++cur;
                        CatchBlk cb{0, 0, 0, 0, false};
                        if (cur < limit && toks[cur].kind == TokKind::LParen) {
                            cb.p_open = cur;
                            cb.p_close = find_matching(cur);
                            if (cb.p_close >= limit) { fail(cur, "unmatched '(' in @catch"); return limit; }
                            cb.has_param = true;
                            cur = cb.p_close + 1;
                        }
                        if (cur >= limit || toks[cur].kind != TokKind::LBrace) { fail(cur, "expected '{' in @catch"); return limit; }
                        cb.b_open = cur;
                        cb.b_close = find_matching(cur);
                        if (cb.b_close >= limit) { fail(cur, "unmatched '{' in @catch"); return limit; }
                        catches.push_back(cb);
                        cur = cb.b_close + 1;
                    }
                    if (cur < limit && toks[cur].kind == TokKind::AtIdent && text(cur) == "@finally") {
                        ++cur;
                        if (cur < limit && toks[cur].kind == TokKind::LBrace) {
                            fin_open = cur;
                            fin_close = find_matching(cur);
                            if (fin_close >= limit) { fail(cur, "unmatched '{' in @finally"); return limit; }
                            has_finally = true;
                            cur = fin_close + 1;
                        }
                    }
                    if (!parse_only) {
                        out += "{ ";
                        if (has_finally) {
                            std::string fin_body;
                            ++brace_depth;
                            lower_range(fin_open + 1, fin_close, fin_body, true);
                            --brace_depth;
                            out += "auto _ftlc_fin_fn = [&]() {" + fin_body + "\n}; "
                                   "struct _ftlc_fin_t { decltype(_ftlc_fin_fn)& f; ~_ftlc_fin_t() { f(); } } _ftlc_fin_guard{_ftlc_fin_fn}; ";
                        }
                        if (!catches.empty()) out += "try ";
                        out += "{";
                        ++brace_depth;
                        lower_range(i + 2, try_close, out, true);
                        --brace_depth;
                        out += trivia(try_close);
                        out += "}";
                        for (const auto& cb : catches) {
                            out += " catch (";
                            if (cb.has_param) {
                                std::string cp;
                                lower_range(cb.p_open + 1, cb.p_close, cp, false);
                                out += cp;
                            } else {
                                out += "...";
                            }
                            out += ") {";
                            ++brace_depth;
                            lower_range(cb.b_open + 1, cb.b_close, out, true);
                            --brace_depth;
                            out += trivia(cb.b_close);
                            out += "}";
                        }
                        out += " }";
                    }
                    return cur;
                }
                if (!parse_only) out += "try";
                return i + 1;
            }
            if (kw == "@catch") {
                if (!parse_only) out += "catch";
                return i + 1;
            }
            if (kw == "@finally") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LBrace) {
                    std::size_t close = find_matching(i + 1);
                    if (close >= limit) {
                        fail(i + 1, "unmatched '{' in @finally");
                        return limit;
                    }
                    if (!parse_only) out += "/* @finally */";
                    return close + 1;
                }
                return i + 1;
            }
            if (kw == "@throw") {
                if (!parse_only) out += "throw";
                return i + 1;
            }
            if (kw == "@synchronized") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                    std::size_t close = find_matching(i + 1);
                    if (close >= limit) {
                        fail(i + 1, "unmatched '(' in @synchronized");
                        return limit;
                    }
                    if (!parse_only) {
                        out += "{ (void)(";
                        lower_range(i + 2, close, out, false);
                        out += "); }";
                    }
                    return close + 1;
                }
                return i + 1;
            }
            if (kw == "@compatibility_alias") {
                std::size_t j = i + 1;
                while (j < limit && toks[j].kind != TokKind::Semi) ++j;
                return (j < limit) ? j + 1 : j;
            }
            if (kw == "@end") {
                fail(i, "stray @end without matching @interface/@implementation/@protocol");
                return i + 1;
            }
            // `@MACRO` where MACRO expands to a C string literal (e.g. `@kIOPMACPowerKey`) -> `::ftlc_objc::ns_string(MACRO)`
            if (kw.size() > 1) {
                needs_runtime = true;
                if (!parse_only) {
                    std::string expr = "::ftlc_objc::ns_string(" + std::string(kw.substr(1)) + ")";
                    if (i + 1 < limit && ((toks[i + 1].kind == TokKind::Dot && i + 2 < limit && toks[i + 2].kind == TokKind::Ident) ||
                                          toks[i + 1].kind == TokKind::LBracket)) {
                        return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", "NSString", i + 1, limit, out);
                    }
                    out += expr;
                }
                return i + 1;
            }
        }

        if (!parse_only) out += text(i);
        return i + 1;
    }

    void emit_simple_token(std::size_t i, std::string& out) {
        TokKind k = toks[i].kind;
        if (k == TokKind::Ident) {
            std::string_view s = text(i);
            bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                           toks[i - 1].kind == TokKind::Arrow ||
                                           toks[i - 1].kind == TokKind::ColonColon);
            if (!prev_member) {
                if (s == "nil" || s == "Nil") { out += "nullptr"; return; }
                if (s == "YES") { out += "true"; return; }
                if (s == "NO") { out += "false"; return; }
                if (s == "instancetype") { out += "::ftlc_objc::id"; return; }
                if (is_objc_qualifier(s)) return;
                if (s == "operator" && i + 1 < toks.size()) {
                    TokKind nk = toks[i + 1].kind;
                    const bool prev_star = (i > 0 && toks[i - 1].kind == TokKind::Star);
                    const bool spaced_assign = (nk == TokKind::Assign && !trivia(i + 1).empty());
                    if (!prev_star && !spaced_assign &&
                        (nk == TokKind::LT || nk == TokKind::GT || nk == TokKind::Assign ||
                         nk == TokKind::Plus || nk == TokKind::Minus || nk == TokKind::Star ||
                         nk == TokKind::Slash || nk == TokKind::Percent || nk == TokKind::Bang ||
                         nk == TokKind::Amp || nk == TokKind::Pipe || nk == TokKind::Caret ||
                         nk == TokKind::Tilde || nk == TokKind::LParen || nk == TokKind::LBracket ||
                         nk == TokKind::Op)) {
                        out += s;
                        return;
                    }
                }
                out += mangle_c_ident(s);
                return;
            }
        }
        out += text(i);
    }

    std::size_t lower_one(std::size_t i, std::size_t limit, std::string& out, bool emit_trivia) {
        if (emit_trivia && !parse_only) out += trivia(i);
        TokKind k = toks[i].kind;

        if (k == TokKind::Preproc) {
            emit_preproc(i, out);
            if (!out.empty() && out.back() != '\n') out += '\n';
            return i + 1;
        }
        if (k == TokKind::AtString || k == TokKind::AtNumber || k == TokKind::AtLParen ||
            k == TokKind::AtLBracket || k == TokKind::AtLBrace || k == TokKind::AtIdent) {
            return lower_at(i, limit, out);
        }
        if (!parse_only && k == TokKind::Caret && !(i > 0 && toks[i - 1].kind == TokKind::Ident && text(i - 1) == "operator")) {
            auto is_dispatch_after_blk = [&]() -> bool {
                int depth = 0;
                for (std::size_t p = i; p > 0; --p) {
                    TokKind pk = toks[p - 1].kind;
                    if (pk == TokKind::RParen || pk == TokKind::RBracket || pk == TokKind::RBrace) {
                        ++depth;
                    } else if (pk == TokKind::LParen) {
                        if (depth == 0) {
                            return p >= 2 && toks[p - 2].kind == TokKind::Ident &&
                                   (text(p - 2) == "dispatch_after" || text(p - 2) == "dispatch_async" ||
                                    text(p - 2) == "dispatch_barrier_async" ||
                                    text(p - 2) == "dispatch_source_set_event_handler" ||
                                    text(p - 2) == "dispatch_source_set_cancel_handler");
                        }
                        --depth;
                    } else if (pk == TokKind::LBracket || pk == TokKind::LBrace) {
                        if (depth == 0) return false;
                        --depth;
                    } else if (pk == TokKind::Semi && depth == 0) {
                        return false;
                    }
                }
                return false;
            };
            auto is_escaping_sel_word = [](std::string_view sn) -> bool {
                return sn.contains("Completion") || sn.contains("completion") ||
                       sn.contains("Callback") || sn.contains("callback") ||
                       sn.contains("Handler") || sn.contains("handler") ||
                       sn.contains("Async") || sn.contains("async") ||
                       sn.contains("After") || sn.contains("after") ||
                       sn.contains("Reply") || sn.contains("reply") ||
                       sn.contains("Observe") || sn.contains("observe") ||
                       sn.contains("Listen") || sn.contains("listen") ||
                       sn.contains("Watch") || sn.contains("watch") ||
                       sn.contains("Subscribe") || sn.contains("subscribe") ||
                       sn.contains("Notification") || sn.contains("notification") ||
                       sn.contains("Schedule") || sn.contains("schedule") ||
                       sn.contains("Enqueue") || sn.contains("enqueue") ||
                       sn.contains("Factory") || sn.contains("factory") ||
                       sn.contains("RateLimited") || sn.contains("Delayed") ||
                       sn.contains("Deferred") || sn.contains("Timer") || sn.contains("timer") ||
                       sn.starts_with("when") || sn == "ready" || sn.contains("Ready") ||
                       sn == "then" || sn == "catchError" || sn == "onQueue";
            };
            auto is_escaping_completion_blk = [&]() -> bool {
                if (is_dispatch_after_blk()) return true;
                if (i >= 2 && toks[i - 1].kind == TokKind::Colon && toks[i - 2].kind == TokKind::Ident) {
                    if (is_escaping_sel_word(text(i - 2))) return true;
                    // Also check earlier selector keywords of the enclosing `[recv selPart1:... block:^{...}]`
                    int bd = 0, pd = 0, cd = 0;
                    for (std::size_t k = i; k > 1; ) {
                        --k;
                        TokKind kk = toks[k].kind;
                        if (kk == TokKind::RBracket) ++bd;
                        else if (kk == TokKind::LBracket) {
                            if (bd == 0) break;
                            --bd;
                        } else if (kk == TokKind::RParen) ++pd;
                        else if (kk == TokKind::LParen) { if (pd > 0) --pd; }
                        else if (kk == TokKind::RBrace) ++cd;
                        else if (kk == TokKind::LBrace) {
                            if (cd == 0) break;
                            --cd;
                        } else if (bd == 0 && pd == 0 && cd == 0 &&
                                   kk == TokKind::Colon && toks[k - 1].kind == TokKind::Ident) {
                            if (is_escaping_sel_word(text(k - 1))) return true;
                        }
                    }
                }
                return false;
            };
            auto collect_by_val_caps = [&](std::size_t bstart, std::size_t bend,
                                           const std::unordered_set<std::string>& extra_locals,
                                           std::vector<std::string>& retain_caps) -> bool {
                std::unordered_set<std::string> block_locals = extra_locals;
                for (std::size_t t = bstart; t < bend; ++t) {
                    if (toks[t].kind == TokKind::Ident) {
                        TokKind pk = (t > bstart) ? toks[t - 1].kind : TokKind::Eof;
                        if (pk == TokKind::Star || pk == TokKind::Ident || pk == TokKind::RParen) {
                            if (t + 1 < bend && (text(t + 1) == "=" || toks[t + 1].kind == TokKind::Semi)) {
                                block_locals.insert(mangle_c_ident(text(t)));
                            }
                        }
                    }
                }
                std::unordered_set<std::string> seen_caps;
                int pp_depth = 0;
                for (std::size_t t = bstart; t < bend; ++t) {
                    if (toks[t].kind == TokKind::Preproc) {
                        std::string_view pr = text(t);
                        if (pr.starts_with("#if")) ++pp_depth;
                        else if (pr.starts_with("#endif") && pp_depth > 0) --pp_depth;
                        continue;
                    }
                    if (pp_depth > 0) continue;
                    if (toks[t].kind == TokKind::Ident) {
                        std::string_view idw = text(t);
                        if (idw == "test_and_set" || idw.starts_with("atomic_")) return false;
                        TokKind prev_k = (t > bstart) ? toks[t - 1].kind : TokKind::Eof;
                        TokKind next_k = (t + 1 < bend) ? toks[t + 1].kind : TokKind::Eof;
                        if (prev_k != TokKind::Dot && prev_k != TokKind::Arrow &&
                            next_k != TokKind::Colon && next_k != TokKind::LParen) {
                            std::string m = mangle_c_ident(idw);
                            if (!block_locals.contains(m)) {
                                if (((in_method_body && m == "self") || objc_var_class.contains(m)) &&
                                    seen_caps.insert(m).second) {
                                    retain_caps.push_back(m);
                                } else if (auto sit = var_struct_type.find(m); sit != var_struct_type.end()) {
                                    if (auto fit = struct_type_objc_fields.find(sit->second); fit != struct_type_objc_fields.end()) {
                                        for (const auto& fld : fit->second) {
                                            std::string mf = m + "." + fld;
                                            if (seen_caps.insert(mf).second) retain_caps.push_back(mf);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                return true;
            };
            // `^{ ... }`
            if (i + 1 < limit && toks[i + 1].kind == TokKind::LBrace) {
                std::size_t close = find_matching(i + 1);
                if (close < limit) {
                    bool by_val = is_escaping_completion_blk();
                    std::vector<std::string> retain_caps;
                    if (by_val) by_val = collect_by_val_caps(i + 2, close, {}, retain_caps);
                    if (by_val) {
                        out += "[=";
                        for (std::size_t ci = 0; ci < retain_caps.size(); ++ci) {
                            out += ", _ftlc_rc" + std::to_string(ci) + " = ::ftlc_objc::retain_capture(" + retain_caps[ci] + ")";
                        }
                        out += "]() mutable {";
                    } else {
                        out += "[&]() {";
                    }
                    lower_range(i + 2, close, out, true);
                    out += trivia(close);
                    out += '}';
                    return close + 1;
                }
            }
            // `^(Args) { ... }`
            if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                std::size_t pc = find_matching(i + 1);
                if (pc + 1 < limit && toks[pc + 1].kind == TokKind::LBrace) {
                    std::size_t close = find_matching(pc + 1);
                    if (close < limit) {
                        auto saved_blk_vars = objc_var_class;
                        auto saved_blk_sh = local_shadow_vars;
                        bool saved_bp = in_block_params;
                        // Record block parameter names as shadows (and Obj-C object vars)
                        std::unordered_set<std::string> param_names;
                        for (std::size_t p = i + 2; p < pc; ++p) {
                            if (toks[p].kind == TokKind::Ident &&
                                (p + 1 == pc || toks[p + 1].kind == TokKind::Comma)) {
                                std::string pm = mangle_c_ident(text(p));
                                local_shadow_vars.insert(pm);
                                param_names.insert(pm);
                                if (p > i + 2 && (toks[p - 1].kind == TokKind::GT ||
                                                  (toks[p - 1].kind == TokKind::Ident && text(p - 1) == "id") ||
                                                  (toks[p - 1].kind == TokKind::Star && p >= i + 4 && toks[p - 2].kind == TokKind::Ident && is_known_objc_class(text(p - 2))))) {
                                    objc_var_class[pm] = "id";
                                }
                            }
                        }
                        const bool is_nil_colon_ternary =
                            (i >= 3 && toks[i - 1].kind == TokKind::Colon &&
                             toks[i - 2].kind == TokKind::Ident &&
                             (text(i - 2) == "nil" || text(i - 2) == "NULL" || text(i - 2) == "nullptr") &&
                             toks[i - 3].kind == TokKind::Question);
                        const bool is_ternary_nil =
                            (i > 0 && toks[i - 1].kind == TokKind::Question &&
                             close + 2 < limit && toks[close + 1].kind == TokKind::Colon &&
                             toks[close + 2].kind == TokKind::Ident &&
                             (text(close + 2) == "nil" || text(close + 2) == "NULL" || text(close + 2) == "nullptr"));
                        if (is_nil_colon_ternary) {
                            needs_runtime = true;
                            if (auto np = out.rfind("nullptr"); np != std::string::npos && np + 16 >= out.size()) {
                                out.replace(np, 7, "static_cast<::ftlc_objc::id>(nullptr)");
                            }
                            out += "::ftlc_objc::to_id(";
                        } else if (is_ternary_nil) {
                            needs_runtime = true;
                            out += "::ftlc_objc::to_id(";
                        }
                        bool by_val_p = is_escaping_completion_blk();
                        std::vector<std::string> retain_caps_p;
                        if (by_val_p) by_val_p = collect_by_val_caps(pc + 2, close, param_names, retain_caps_p);
                        if (by_val_p) {
                            out += "[=";
                            for (std::size_t ci = 0; ci < retain_caps_p.size(); ++ci) {
                                out += ", _ftlc_rc" + std::to_string(ci) + " = ::ftlc_objc::retain_capture(" + retain_caps_p[ci] + ")";
                            }
                            out += "](";
                        } else {
                            out += "[&](";
                        }
                        in_block_params = true;
                        lower_range(i + 2, pc, out, false);
                        in_block_params = saved_bp;
                        out += by_val_p ? ") mutable {" : ") {";
                        ++brace_depth;
                        lower_range(pc + 2, close, out, true);
                        --brace_depth;
                        objc_var_class = std::move(saved_blk_vars);
                        local_shadow_vars = std::move(saved_blk_sh);
                        out += trivia(close);
                        out += '}';
                        if (is_nil_colon_ternary) {
                            out += ')';
                            return close + 1;
                        }
                        if (is_ternary_nil) {
                            out += ") : static_cast<::ftlc_objc::id>(nullptr)";
                            return close + 3;
                        }
                        return close + 1;
                    }
                }
            }
            // `^RetType (Args) { ... }` or `^RetType { ... }`
            if (i + 1 < limit && toks[i + 1].kind == TokKind::Ident) {
                std::size_t scan = i + 2;
                while (scan < limit && (toks[scan].kind == TokKind::Star || toks[scan].kind == TokKind::Ident ||
                                        toks[scan].kind == TokKind::LT)) {
                    if (toks[scan].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(scan);
                        if (gt < limit) { scan = gt + 1; continue; }
                        break;
                    }
                    ++scan;
                }
                std::string raw_ret;
                for (std::size_t r = i + 1; r < scan; ++r) {
                    if (!raw_ret.empty()) raw_ret += ' ';
                    raw_ret += text(r);
                }
                std::string norm_ret = normalize_objc_type(raw_ret);
                if (scan < limit && toks[scan].kind == TokKind::LParen) {
                    std::size_t pc = find_matching(scan);
                    if (pc + 1 < limit && toks[pc + 1].kind == TokKind::LBrace) {
                        std::size_t close = find_matching(pc + 1);
                        if (close < limit) {
                            auto saved_blk_vars = objc_var_class;
                            auto saved_blk_sh = local_shadow_vars;
                            bool saved_bp = in_block_params;
                            for (std::size_t p = scan + 1; p < pc; ++p) {
                                if (toks[p].kind == TokKind::Ident &&
                                    (p + 1 == pc || toks[p + 1].kind == TokKind::Comma)) {
                                    local_shadow_vars.insert(mangle_c_ident(text(p)));
                                }
                            }
                            const bool is_ternary_nil =
                                (i > 0 && toks[i - 1].kind == TokKind::Question &&
                                 close + 2 < limit && toks[close + 1].kind == TokKind::Colon &&
                                 toks[close + 2].kind == TokKind::Ident &&
                                 (text(close + 2) == "nil" || text(close + 2) == "NULL" || text(close + 2) == "nullptr"));
                            if (is_ternary_nil) {
                                needs_runtime = true;
                                out += "::ftlc_objc::to_id(";
                            }
                            out += "[&](";
                            in_block_params = true;
                            lower_range(scan + 1, pc, out, false);
                            in_block_params = saved_bp;
                            out += ") -> " + norm_ret + " {";
                            ++brace_depth;
                            lower_range(pc + 2, close, out, true);
                            --brace_depth;
                            objc_var_class = std::move(saved_blk_vars);
                            local_shadow_vars = std::move(saved_blk_sh);
                            out += trivia(close);
                            out += '}';
                            if (is_ternary_nil) {
                                out += ") : static_cast<::ftlc_objc::id>(nullptr)";
                                return close + 3;
                            }
                            return close + 1;
                        }
                    }
                } else if (scan < limit && toks[scan].kind == TokKind::LBrace) {
                    std::size_t close = find_matching(scan);
                    if (close < limit) {
                        auto saved_blk_vars = objc_var_class;
                        out += "[&]() -> " + norm_ret + " {";
                        ++brace_depth;
                        lower_range(scan + 1, close, out, true);
                        --brace_depth;
                        objc_var_class = std::move(saved_blk_vars);
                        out += trivia(close);
                        out += '}';
                        return close + 1;
                    }
                }
            }
        }
        if (k == TokKind::Semi) {
            if (brace_depth == 0) pending_param_var_class.clear();
            if (!parse_only) out += ';';
            return i + 1;
        }
        if (k == TokKind::Ident) {
            std::string_view s = text(i);
            // In `--swift-c-decls` mode, skip `typedef ObjCClass [<...>] Alias;` (Swift emits real Obj-C proxy structs instead)
            if (!parse_only && swift_c_decls && s == "typedef" && i + 2 < limit &&
                toks[i + 1].kind == TokKind::Ident && is_known_objc_class(text(i + 1))) {
                std::size_t q = i + 2;
                if (q < limit && toks[q].kind == TokKind::LT) {
                    std::size_t gt = find_matching_angle(q);
                    if (gt < limit) q = gt + 1;
                }
                if (q + 1 < limit && toks[q].kind == TokKind::Ident && toks[q + 1].kind == TokKind::Semi) {
                    declared_classes.insert(std::string(text(q)));
                    return q + 2;
                }
            }
            // In `--swift-c-decls` mode, lower `ObjCClass [<...>] *` (not block ptrs `T *(^...)`) to `::ftlc_objc::id`
            if (!parse_only && swift_c_decls && is_known_objc_class(s)) {
                std::size_t q = i + 1;
                if (q < limit && toks[q].kind == TokKind::LT) {
                    std::size_t gt = find_matching_angle(q);
                    if (gt < limit) q = gt + 1;
                }
                while (q < limit && toks[q].kind == TokKind::Ident && is_objc_qualifier(text(q))) ++q;
                if (q < limit && toks[q].kind == TokKind::Star) {
                    std::size_t after_s = q + 1;
                    while (after_s < limit && toks[after_s].kind == TokKind::Ident && is_objc_qualifier(text(after_s))) ++after_s;
                    const bool is_blk_decl = (after_s + 1 < limit && toks[after_s].kind == TokKind::LParen &&
                                              toks[after_s + 1].kind == TokKind::Caret);
                    if (!is_blk_decl) {
                        if (after_s < limit && toks[after_s].kind == TokKind::Ident) {
                            objc_var_class[mangle_c_ident(text(after_s))] = std::string(s);
                        }
                        out += "::ftlc_objc::id ";
                        return q + 1;
                    }
                }
            }
            // Strip C11 `_Atomic(T)` and `_Atomic T` cleanly in C++23
            if (!parse_only && s == "_Atomic") {
                if (i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                    std::size_t pc = find_matching(i + 1);
                    if (pc < limit) {
                        lower_range(i + 2, pc, out, false);
                        return pc + 1;
                    }
                }
                return i + 1;
            }
            // C tag-namespace collision in C++: `typedef int Foo; enum Foo { ... };` -> `enum { ... };`
            // and C elaborated `enum Foo x;` when `Foo` is an integer typedef (`NS_ENUM` / `GPB_ENUM`) -> `Foo x;`
            if (!parse_only && s == "enum" && i + 1 < limit && toks[i + 1].kind == TokKind::Ident) {
                std::string ename(text(i + 1));
                if (i + 2 < limit && toks[i + 2].kind == TokKind::LBrace && typedef_names.contains(ename)) {
                    out += "enum";
                    return i + 2;
                }
                if ((i + 2 >= limit || (toks[i + 2].kind != TokKind::LBrace && toks[i + 2].kind != TokKind::Colon)) &&
                    (typedef_names.contains(ename) || (project_enum_types_ptr && project_enum_types_ptr->contains(ename)))) {
                    return i + 1;
                }
            }
            // Track `__typeof(expr) var` / `typeof(expr) var` / `__typeof__(expr) var` for Obj-C vars (e.g. `weakSelf`/`strongSelf`)
            if (!parse_only && (s == "__typeof" || s == "__typeof__" || s == "typeof") &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                std::size_t rp = find_matching(i + 1);
                if (rp + 1 < limit) {
                    std::size_t vn_i = rp + 1;
                    while (vn_i < limit && toks[vn_i].kind == TokKind::Ident &&
                           (is_objc_qualifier(text(vn_i)) || text(vn_i) == "const")) ++vn_i;
                    if (vn_i < limit && toks[vn_i].kind == TokKind::Ident && rp == i + 3 && toks[i + 2].kind == TokKind::Ident) {
                        std::string src_v(text(i + 2));
                        if (src_v == "self") {
                            objc_var_class[std::string(text(vn_i))] = current_impl_class;
                        } else if (auto vit = objc_var_class.find(src_v); vit != objc_var_class.end()) {
                            objc_var_class[std::string(text(vn_i))] = vit->second;
                        }
                    }
                }
            }
            // Track C functions returning `void *` (e.g. custom allocators) so calls in `.m` files convert implicitly to `T*`
            if (!parse_only && brace_depth == 0 && s == "void" && i + 3 < limit &&
                toks[i + 1].kind == TokKind::Star && toks[i + 2].kind == TokKind::Ident &&
                toks[i + 3].kind == TokKind::LParen) {
                void_ret_funcs.insert(std::string(text(i + 2)));
            }
            // Wrap calls to C `void*`-returning allocator functions (`malloc`/`calloc`/`realloc`/`alloca`/etc.) in `.m` files
            if (!parse_only && !is_objcxx && brace_depth > 0 &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LParen &&
                (s == "malloc" || s == "calloc" || s == "realloc" || s == "reallocf" || s == "alloca" ||
                 void_ret_funcs.contains(std::string(s)))) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon ||
                                               toks[i - 1].kind == TokKind::Star);
                if (!prev_member) {
                    std::size_t rp = find_matching(i + 1);
                    if (rp < limit) {
                        needs_runtime = true;
                        out += "::ftlc_objc::AnyVoidPtr(";
                        out += s;
                        out += '(';
                        lower_range(i + 2, rp, out, false);
                        out += "))";
                        return rp + 1;
                    }
                }
            }
            // Track Obj-C object variable declarations everywhere (methods, NS_INLINE C functions, blocks, globals)
            if (!parse_only) {
                if (s == "id" && i + 1 < limit) {
                    std::size_t sc = i + 1;
                    std::string proto_cls;
                    if (toks[sc].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(sc);
                        if (gt < limit) {
                            if (sc + 1 < gt && toks[sc + 1].kind == TokKind::Ident) proto_cls = std::string(text(sc + 1));
                            sc = gt + 1;
                        }
                    }
                    while (sc < limit && toks[sc].kind == TokKind::Ident && is_objc_qualifier(text(sc))) ++sc;
                    if (sc < limit && toks[sc].kind == TokKind::Ident) {
                        std::string vn = mangle_c_ident(text(sc));
                        if (sc + 1 < limit && toks[sc + 1].kind == TokKind::LBracket) {
                            objc_var_class.erase(vn);
                            objc_ptr_array_vars[vn] = proto_cls;
                        } else {
                            objc_var_class[vn] = proto_cls;
                        }
                    }
                } else if (is_known_objc_class(s)) {
                    std::size_t sc = i + 1;
                    std::string gen_elem_cls;
                    if (sc < limit && toks[sc].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(sc);
                        if (gt < limit) {
                            std::string raw_gen(s);
                            for (std::size_t g = sc; g <= gt; ++g) {
                                raw_gen += ' ';
                                raw_gen += text(g);
                            }
                            gen_elem_cls = extract_objc_elem_class_from_type(raw_gen);
                            sc = gt + 1;
                        }
                    }
                    if (sc < limit && toks[sc].kind == TokKind::Star) {
                        ++sc;
                        if (sc < limit && toks[sc].kind == TokKind::Star) {
                            ++sc;
                            while (sc < limit && toks[sc].kind == TokKind::Ident &&
                                   (is_objc_qualifier(text(sc)) || text(sc) == "const")) ++sc;
                            if (sc < limit && toks[sc].kind == TokKind::Ident) {
                                std::string vn = mangle_c_ident(text(sc));
                                local_shadow_vars.insert(vn);
                                objc_ptr_ptr_vars[vn] = std::string(s);
                                objc_var_class.erase(vn);
                            }
                        } else {
                            while (sc < limit && toks[sc].kind == TokKind::Ident &&
                                   (is_objc_qualifier(text(sc)) || text(sc) == "const")) ++sc;
                            if (sc < limit && toks[sc].kind == TokKind::Ident) {
                                std::string vn = mangle_c_ident(text(sc));
                                local_shadow_vars.insert(vn);
                                if (sc + 1 < limit && toks[sc + 1].kind == TokKind::LBracket) {
                                    objc_var_class.erase(vn);
                                    objc_ptr_array_vars[vn] = std::string(s);
                                } else {
                                    objc_var_class[vn] = std::string(s);
                                    if (!gen_elem_cls.empty()) objc_elem_class[vn] = gen_elem_cls;
                                    // Obj-C ARC zero-initializes uninitialized local object pointers (`NSError *error;`) to nil
                                    const bool decl_pos = (i == 0 ||
                                                           toks[i - 1].kind == TokKind::Semi ||
                                                           toks[i - 1].kind == TokKind::LBrace ||
                                                           toks[i - 1].kind == TokKind::RBrace ||
                                                           toks[i - 1].kind == TokKind::Colon ||
                                                           text(i - 1) == "__block" ||
                                                           text(i - 1) == "static" ||
                                                           text(i - 1) == "__weak" ||
                                                           text(i - 1) == "__strong" ||
                                                           text(i - 1) == "__autoreleasing");
                                    if (in_method_body && brace_depth > 0 && decl_pos &&
                                        sc + 1 < limit && toks[sc + 1].kind == TokKind::Semi) {
                                        needs_runtime = true;
                                        const bool is_st = (i > 0 && text(i - 1) == "static");
                                        out += std::string(is_st ? "::ftlc_objc::StrongId " : "::ftlc_objc::id ") + vn + " = nullptr";
                                        return sc + 1;
                                    }
                                }
                            }
                        }
                    }
                } else if (i + 3 < limit && toks[i + 1].kind == TokKind::LParen &&
                           toks[i + 2].kind == TokKind::Ident && is_known_objc_class(text(i + 2))) {
                    std::size_t rp = find_matching(i + 1);
                    if (rp + 2 < limit && toks[rp + 1].kind == TokKind::Star && toks[rp + 2].kind == TokKind::Ident) {
                        objc_var_class[mangle_c_ident(text(rp + 2))] = std::string(text(i + 2));
                    }
                } else if (i + 1 < limit && toks[i + 1].kind == TokKind::Ident &&
                           struct_type_objc_fields.contains(std::string(s))) {
                    std::string vn = mangle_c_ident(text(i + 1));
                    objc_var_class.erase(vn);
                    var_struct_type[vn] = std::string(s);
                } else if (i + 1 < limit && toks[i + 1].kind == TokKind::Ident &&
                           (s == "NSRect" || s == "CGRect" || s == "NSPoint" || s == "CGPoint" ||
                            s == "NSSize" || s == "CGSize" || s == "NSRange" || s == "NSEdgeInsets" ||
                            s == "int" || s == "long" || s == "double" || s == "float" || s == "bool" ||
                            s == "BOOL" || s == "NSInteger" || s == "NSUInteger" || s == "CGFloat" ||
                            s == "size_t" || s == "char" || s == "unichar")) {
                    std::string vn = mangle_c_ident(text(i + 1));
                    objc_var_class.erase(vn);
                    var_struct_type.erase(vn);
                }
            }
            // In `.m` files, track `const void *p` and `void *p` variables/params so implicit C `void *` -> `T*` / `const T*` / `Class` works in C++
            if (!parse_only && !is_objcxx && s == "const" && i + 3 < limit &&
                toks[i + 1].kind == TokKind::Ident && text(i + 1) == "void" &&
                toks[i + 2].kind == TokKind::Star && toks[i + 3].kind == TokKind::Ident) {
                c_void_ptr_vars.insert(mangle_c_ident(text(i + 3)));
            } else if (!parse_only && !is_objcxx && s == "void" && i + 2 < limit &&
                       toks[i + 1].kind == TokKind::Star && toks[i + 2].kind == TokKind::Ident &&
                       (i + 3 >= limit || toks[i + 3].kind != TokKind::LParen)) {
                c_void_ptr_vars.insert(mangle_c_ident(text(i + 2)));
            }
            if (!parse_only && !is_objcxx && brace_depth > 0 && i > 0 &&
                toks[i - 1].kind == TokKind::Assign && c_void_ptr_vars.contains(mangle_c_ident(s)) &&
                (i + 1 >= limit || toks[i + 1].kind == TokKind::Semi || toks[i + 1].kind == TokKind::Comma)) {
                needs_runtime = true;
                out += "::ftlc_objc::AnyVoidPtr(const_cast<void*>(" + mangle_c_ident(s) + "))";
                return i + 1;
            }
            // Inside `#define` bodies, rewrite `expr.MACRO_PARAM` where `MACRO_PARAM` is an active macro param
            if (!parse_only && !active_macro_params.empty() && i + 2 < limit &&
                toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident &&
                active_macro_params.contains(std::string(text(i + 2)))) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                if (!prev_member) {
                    needs_runtime = true;
                    std::string expr = "::ftlc_objc::msg_send_dyn(" + mangle_c_ident(s) +
                                       ", ::ftlc_objc::register_sel(#" + std::string(text(i + 2)) + "))";
                    return lower_objc_postfix(std::move(expr), "::ftlc_objc::id", {}, i + 3, limit, out);
                }
            }
            // In `.m` files inside functions containing `goto`, split non-const/non-static local var init `T v = expr;` -> `T v; v = expr;`
            // (plus `const T *v = expr;` pointer-to-const locals!) so C-valid `goto` jumps crossing initializations compile in C++23.
            if (!parse_only && !is_objcxx && in_goto_func && brace_depth > 0 &&
                s != "static" && s != "extern" && s != "typedef" && s != "return" &&
                s != "if" && s != "else" && s != "while" && s != "for" && s != "switch" &&
                s != "case" && s != "default" && s != "goto" && s != "do" && s != "struct" &&
                s != "union" && s != "enum") {
                bool at_stmt_start = (i == 0) ||
                    toks[i - 1].kind == TokKind::Semi || toks[i - 1].kind == TokKind::LBrace ||
                    toks[i - 1].kind == TokKind::RBrace || toks[i - 1].kind == TokKind::Colon ||
                    toks[i - 1].kind == TokKind::Preproc;
                if (at_stmt_start) {
                    const bool starts_const = (s == "const");
                    std::size_t q = i + 1;
                    if (starts_const && q < limit && toks[q].kind == TokKind::Ident) ++q;
                    // Optional Obj-C generics `<...>`
                    if (q < limit && toks[q].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(q);
                        if (gt < limit) q = gt + 1;
                    }
                    bool saw_star = false;
                    while (q < limit && (toks[q].kind == TokKind::Star ||
                                         (toks[q].kind == TokKind::Ident &&
                                          (is_objc_qualifier(text(q)) || text(q) == "int" || text(q) == "long" ||
                                           text(q) == "short" || text(q) == "char" || text(q) == "unsigned" ||
                                           text(q) == "signed")))) {
                        if (toks[q].kind == TokKind::Star) saw_star = true;
                        ++q;
                    }
                    // Look for `var = expr;` (not `const T v` scalar, only `const T *v` pointer-to-const; not `[`, not `{`)
                    if ((!starts_const || saw_star) && q + 2 < limit && toks[q].kind == TokKind::Ident &&
                        toks[q + 1].kind == TokKind::Assign && toks[q + 2].kind != TokKind::LBrace) {
                        // Make sure we're not mistaking a function call or assignment to existing var: `q > i + 1` or `s` is a type
                        auto is_camel_type = [](std::string_view w) {
                            if (w.size() < 2 || !std::isupper(static_cast<unsigned char>(w[0]))) return false;
                            for (char ch : w) if (std::islower(static_cast<unsigned char>(ch))) return true;
                            return false;
                        };
                        bool looks_type = (q > i + 1) || is_known_objc_class(s) || typedef_names.contains(std::string(s)) ||
                                          is_camel_type(s) ||
                                          s == "id" || s == "BOOL" || s == "bool" || s == "int" || s == "long" ||
                                          s == "double" || s == "float" || s == "char" || s == "short" ||
                                          s == "unsigned" || s == "signed" || s == "NSInteger" || s == "NSUInteger" ||
                                          s == "CGFloat" || s == "OSStatus" || s == "UInt32" || s == "SInt32" ||
                                          s == "CFDataRef" || s == "CFStringRef" || s == "CFArrayRef" || s == "CFDictionaryRef" ||
                                          s == "CFTypeRef" || s == "CFIndex" || s == "CFHashCode" || s == "CFTypeID" ||
                                          s == "Boolean" || s == "UniChar" || s == "UniCharCount" || s == "UInt8" ||
                                          s == "UInt16" || s == "UInt64" || s == "SInt64" || s == "pid_t" ||
                                          s == "uid_t" || s == "gid_t" || s == "dev_t" || s == "off_t" ||
                                          s == "time_t" || s == "uintptr_t" || s == "intptr_t" || s == "ptrdiff_t" ||
                                          s == "size_t" || s == "ssize_t" || s == "int32_t" ||
                                          s == "uint32_t" || s == "int64_t" || s == "uint64_t" || s == "unichar";
                        if (looks_type) {
                            std::size_t semi = q + 2;
                            std::vector<std::size_t> top_commas;
                            while (semi < limit && toks[semi].kind != TokKind::Semi) {
                                if (toks[semi].kind == TokKind::LParen || toks[semi].kind == TokKind::LBracket ||
                                    toks[semi].kind == TokKind::LBrace || toks[semi].kind == TokKind::AtLParen ||
                                    toks[semi].kind == TokKind::AtLBracket || toks[semi].kind == TokKind::AtLBrace) {
                                    std::size_t mc = find_matching(semi);
                                    semi = (mc < limit) ? (mc + 1) : limit;
                                } else {
                                    if (toks[semi].kind == TokKind::Comma) top_commas.push_back(semi);
                                    ++semi;
                                }
                            }
                            if (top_commas.empty() && semi < limit && toks[semi].kind == TokKind::Semi) {
                                std::string vname = mangle_c_ident(text(q));
                                // Emit `Type var; var = expr;` while preserving var class tracking via lower_range
                                lower_range(i, q + 1, out, false);
                                out += "; " + vname + " =";
                                lower_range(q + 2, semi + 1, out, true);
                                return semi + 1;
                            }
                            if (!top_commas.empty() && semi < limit && toks[semi].kind == TokKind::Semi) {
                                // Comma-separated scalar or pointer multi-decl: `T *a = e1, **b = e2;` -> `T *a, **b; a = e1; b = e2;`
                                bool all_simple = true;
                                struct MultiVar { std::string stars; std::string name; std::size_t init_s; std::size_t init_e; };
                                std::vector<MultiVar> mvs;
                                mvs.push_back({"", mangle_c_ident(text(q)), q + 2, top_commas[0]});
                                for (std::size_t ci = 0; ci < top_commas.size(); ++ci) {
                                    std::size_t vs = top_commas[ci] + 1;
                                    std::size_t ve = (ci + 1 < top_commas.size()) ? top_commas[ci + 1] : semi;
                                    std::string stars;
                                    while (vs < ve && toks[vs].kind == TokKind::Star) { stars += '*'; ++vs; }
                                    if (vs < ve && toks[vs].kind == TokKind::Ident) {
                                        if (vs + 1 == ve) {
                                            mvs.push_back({std::move(stars), mangle_c_ident(text(vs)), ve, ve});
                                        } else if (vs + 2 < ve && toks[vs + 1].kind == TokKind::Assign && toks[vs + 2].kind != TokKind::LBrace) {
                                            mvs.push_back({std::move(stars), mangle_c_ident(text(vs)), vs + 2, ve});
                                        } else { all_simple = false; break; }
                                    } else { all_simple = false; break; }
                                }
                                if (all_simple) {
                                    lower_range(i, q, out, false);
                                    for (std::size_t mi = 0; mi < mvs.size(); ++mi) {
                                        out += (mi == 0 ? " " : ", ");
                                        out += mvs[mi].stars;
                                        out += mvs[mi].name;
                                    }
                                    out += ";";
                                    for (const auto& mv : mvs) {
                                        if (mv.init_s < mv.init_e) {
                                            out += " " + mv.name + " =";
                                            lower_range(mv.init_s, mv.init_e, out, true);
                                            out += ";";
                                        }
                                    }
                                    return semi + 1;
                                }
                            }
                        }
                    }
                }
            }
            // In `.mm` files, adapt libc++ `std::begin(x) + doubleExpr` for raw-pointer `std::vector::iterator`
            if (!parse_only && is_objcxx && s == "std" && i + 6 < limit &&
                toks[i + 1].kind == TokKind::ColonColon && toks[i + 2].kind == TokKind::Ident &&
                (text(i + 2) == "begin" || text(i + 2) == "end") && toks[i + 3].kind == TokKind::LParen) {
                std::size_t rp = find_matching(i + 3);
                if (rp + 2 < limit && (toks[rp + 1].kind == TokKind::Plus || toks[rp + 1].kind == TokKind::Minus) &&
                    toks[rp + 2].kind == TokKind::Ident &&
                    (rp + 3 >= limit || toks[rp + 3].kind == TokKind::Comma || toks[rp + 3].kind == TokKind::RParen || toks[rp + 3].kind == TokKind::Semi)) {
                    out += "std::";
                    out += text(i + 2);
                    out += '(';
                    lower_range(i + 4, rp, out, false);
                    out += ") ";
                    out += text(rp + 1);
                    out += " static_cast<std::ptrdiff_t>(";
                    out += text(rp + 2);
                    out += ')';
                    return rp + 3;
                }
            }
            // Rewrite Obj-C variable postfix: `var->ivar`, `var.prop`, `var[idx]`
            if (!parse_only) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                if (!prev_member) {
                    std::string ms = mangle_c_ident(s);
                    if (auto vit = objc_var_class.find(ms); vit != objc_var_class.end()) {
                        if (i + 2 < limit && toks[i + 1].kind == TokKind::Arrow && toks[i + 2].kind == TokKind::Ident) {
                            std::string cls_hint = !vit->second.empty() ? vit->second : current_impl_class;
                            if (!cls_hint.empty()) {
                                std::string iv(text(i + 2));
                                IvarLookup info = lookup_ivar_info(cls_hint, iv);
                                if (info.found) {
                                    needs_runtime = true;
                                    std::string iv_expr = info.accessor + "(" + ms + ")." + iv;
                                    return lower_objc_postfix(std::move(iv_expr), info.type, info.objc_class, i + 3, limit, out);
                                }
                            }
                        }
                        if (i + 1 < limit &&
                            ((toks[i + 1].kind == TokKind::LBracket) ||
                             (toks[i + 1].kind == TokKind::Dot && i + 2 < limit && toks[i + 2].kind == TokKind::Ident))) {
                            std::string ec;
                            if (auto eit = objc_elem_class.find(ms); eit != objc_elem_class.end()) ec = eit->second;
                            return lower_objc_postfix(ms, "::ftlc_objc::id", vit->second, i + 1, limit, out, std::move(ec));
                        }
                    } else if (auto ait = objc_ptr_array_vars.find(ms); ait != objc_ptr_array_vars.end() &&
                               i + 1 < limit && toks[i + 1].kind == TokKind::LBracket) {
                        std::size_t rb1 = find_matching(i + 1);
                        if (rb1 + 1 < limit &&
                            (toks[rb1 + 1].kind == TokKind::LBracket ||
                             (toks[rb1 + 1].kind == TokKind::Dot && rb1 + 2 < limit && toks[rb1 + 2].kind == TokKind::Ident))) {
                            std::string arr_elem = ms + "[";
                            lower_range(i + 2, rb1, arr_elem, false);
                            arr_elem += ']';
                            return lower_objc_postfix(std::move(arr_elem), "::ftlc_objc::id", ait->second, rb1 + 1, limit, out);
                        }
                    } else if (auto bit = objc_ret_blocks.find(ms); bit != objc_ret_blocks.end() &&
                               i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                        std::size_t rp1 = find_matching(i + 1);
                        if (rp1 + 1 < limit &&
                            (toks[rp1 + 1].kind == TokKind::LBracket ||
                             (toks[rp1 + 1].kind == TokKind::Dot && rp1 + 2 < limit && toks[rp1 + 2].kind == TokKind::Ident))) {
                            std::string call_e = ms + "(";
                            lower_range(i + 2, rp1, call_e, false);
                            call_e += ')';
                            return lower_objc_postfix(std::move(call_e), "::ftlc_objc::id", bit->second, rp1 + 1, limit, out);
                        }
                    } else if (sdk_extern_ids_ptr && sdk_extern_ids_ptr->contains(std::string(s)) &&
                               i + 2 < limit && toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident) {
                        return lower_objc_postfix(std::string(s), "::ftlc_objc::id", {}, i + 1, limit, out);
                    } else if (is_objcxx && brace_depth > 0 &&
                               ((i + 2 < limit && toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident) ||
                                (i + 1 < limit && toks[i + 1].kind == TokKind::LBracket))) {
                        // Inside C++ class methods in `.mm`, bare Obj-C pointer member fields (e.g. `_textureArray.atlasSize`)
                        if (auto fit = struct_objc_fields.find(ms); fit != struct_objc_fields.end()) {
                            return lower_objc_postfix(ms, "::ftlc_objc::id", fit->second, i + 1, limit, out);
                        }
                    }
                }
            }
            // Rewrite `super.prop` / `super.prop = val` inside @implementation methods
            if (!parse_only && s == "super" && in_method_body &&
                i + 2 < limit && toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident) {
                needs_runtime = true;
                return lower_objc_postfix("self", "::ftlc_objc::id", {}, i + 1, limit, out);
            }
            // Rewrite class dot-property syntax: `NSWorkspace.sharedWorkspace`, `NSUserDefaults.standardUserDefaults`
            if (!parse_only && is_known_objc_class(s) &&
                i + 2 < limit && toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                if (!prev_member) {
                    needs_runtime = true;
                    return lower_objc_postfix("FTLC_CLASS(\"" + std::string(s) + "\")", "::ftlc_objc::id", std::string(s), i + 1, limit, out);
                }
            }
            // Rewrite bare ivar references inside @implementation instance methods (with full postfix chaining including `->`!)
            if (!parse_only && in_method_body && in_instance_method && !in_block_params && !current_impl_class.empty()) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                bool in_token_paste_macro = false;
                if (i >= 2 && toks[i - 1].kind == TokKind::LParen && toks[i - 2].kind == TokKind::Ident) {
                    std::string_view mn = text(i - 2);
                    if (mn.size() >= 4 && mn.contains("SYNCHRONIZED")) in_token_paste_macro = true;
                }
                std::string ms_iv = mangle_c_ident(s);
                if (!prev_member && !in_token_paste_macro && !local_shadow_vars.contains(ms_iv)) {
                    IvarLookup info = lookup_ivar_info(current_impl_class, std::string(s));
                    if (info.found) {
                        std::string iv_expr = info.accessor + "(self)." + std::string(s);
                        std::string ec;
                        if (auto eit = objc_elem_class.find(std::string(s)); eit != objc_elem_class.end()) ec = eit->second;
                        return lower_objc_postfix(std::move(iv_expr), info.type, info.objc_class, i + 1, limit, out, std::move(ec));
                    }
                }
            }
            if (s == "CFSTR" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                return lower_cfstr(i, limit, out);
            }
            if (s == "for" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                return lower_for(i, limit, out);
            }
            if (s == "typedef" && !parse_only) {
                // Guard `typedef NS_ENUM(T, Name) { ... };` / `typedef NS_OPTIONS(T, Name) { ... };` against redefinition across `*-Swift.h` re-exports
                if (i + 5 < limit && toks[i + 1].kind == TokKind::Ident &&
                    (text(i + 1) == "NS_ENUM" || text(i + 1) == "NS_OPTIONS" || text(i + 1) == "NS_CLOSED_ENUM") &&
                    toks[i + 2].kind == TokKind::LParen) {
                    std::size_t rp = find_matching(i + 2);
                    if (rp + 1 < limit && toks[rp + 1].kind == TokKind::LBrace) {
                        std::size_t rb = find_matching(rp + 1);
                        if (rb + 1 < limit && toks[rb + 1].kind == TokKind::Semi) {
                            std::string ename;
                            for (std::size_t t = i + 3; t < rp; ++t) {
                                if (toks[t].kind == TokKind::Comma && t + 1 < rp && toks[t + 1].kind == TokKind::Ident) {
                                    ename = std::string(text(t + 1));
                                    break;
                                }
                            }
                            if (!ename.empty()) {
                                typedef_names.insert(ename);
                                out += "\n#ifndef __FTLC_ENUM_" + ename + "\n#define __FTLC_ENUM_" + ename + "\ntypedef";
                                lower_range(i + 1, rb + 2, out, true);
                                out += "\n#endif\n";
                                return rb + 2;
                            }
                        }
                    }
                }
                // Record simple `typedef T Name;` so subsequent `enum Name {` avoids C++ tag collision
                {
                    std::size_t ts = i + 1;
                    while (ts < limit && toks[ts].kind != TokKind::Semi && toks[ts].kind != TokKind::LBrace && toks[ts].kind != TokKind::LParen) ++ts;
                    if (ts < limit && toks[ts].kind == TokKind::Semi && ts > i + 2 && toks[ts - 1].kind == TokKind::Ident) {
                        typedef_names.insert(std::string(text(ts - 1)));
                    }
                }
                // Track `typedef KnownObjCClass NewAlias;`
                if (i + 2 < limit && toks[i + 1].kind == TokKind::Ident && is_known_objc_class(text(i + 1))) {
                    std::size_t ts = i + 2;
                    if (ts < limit && toks[ts].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(ts);
                        if (gt < limit) ts = gt + 1;
                    }
                    if (ts + 1 < limit && toks[ts].kind == TokKind::Ident && toks[ts + 1].kind == TokKind::Semi) {
                        declared_classes.insert(std::string(text(ts)));
                    }
                }
                // Detect Obj-C block typedef: `typedef Ret (^Name)(Args);`
                std::size_t scan = i + 1;
                std::size_t lp_caret = limit;
                while (scan < limit && toks[scan].kind != TokKind::Semi && toks[scan].kind != TokKind::LBrace) {
                    if (toks[scan].kind == TokKind::LParen && scan + 1 < limit && toks[scan + 1].kind == TokKind::Caret) {
                        lp_caret = scan;
                        break;
                    }
                    ++scan;
                }
                if (lp_caret < limit) {
                    std::size_t rp_caret = find_matching(lp_caret);
                    if (rp_caret + 1 < limit && toks[rp_caret + 1].kind == TokKind::LParen) {
                        std::size_t args_close = find_matching(rp_caret + 1);
                        if (args_close < limit) {
                            std::string ret_s;
                            lower_range(i + 1, lp_caret, ret_s, false);
                            std::string bname;
                            for (std::size_t t = lp_caret + 2; t < rp_caret; ++t) {
                                if (toks[t].kind == TokKind::Ident && !is_objc_qualifier(text(t)) && text(t) != "NS_NOESCAPE") {
                                    bname = std::string(text(t));
                                }
                            }
                            std::string args_s;
                            lower_range(rp_caret + 2, args_close, args_s, false);
                            if (args_s == "void" || args_s == " void") args_s.clear();
                            if (!bname.empty()) {
                                block_typedefs.insert(bname);
                                out += "using " + bname + " = ::ftlc_objc::Block<" + normalize_objc_type(ret_s) + "(" + args_s + ")>";
                                return args_close + 1;
                            }
                        }
                    }
                }
            }
            // Detect inline Obj-C block parameter/variable type BEFORE stripping `<...>`: `Ret<T> *(^name)(Args)`
            if (!parse_only && i + 2 < limit) {
                std::size_t sc = i + 1;
                while (sc < limit) {
                    if (toks[sc].kind == TokKind::LT && (s == "id" || is_known_objc_class(s))) {
                        std::size_t gt = find_matching_angle(sc);
                        if (gt < limit) { sc = gt + 1; continue; }
                    }
                    if (toks[sc].kind == TokKind::Star ||
                        (toks[sc].kind == TokKind::Ident &&
                         (is_objc_qualifier(text(sc)) || text(sc) == "const" ||
                          text(sc) == "unsigned" || text(sc) == "signed" || text(sc) == "long" ||
                          text(sc) == "short" || text(sc) == "char" || text(sc) == "int" ||
                          text(sc) == "double" || text(sc) == "struct"))) {
                        ++sc;
                        continue;
                    }
                    break;
                }
                std::size_t caret_i = sc + 1;
                while (caret_i < limit && toks[caret_i].kind == TokKind::Ident && is_objc_qualifier(text(caret_i))) ++caret_i;
                if (sc + 1 < limit && toks[sc].kind == TokKind::LParen && caret_i < limit && toks[caret_i].kind == TokKind::Caret) {
                    std::size_t rp_c = find_matching(sc);
                    if (rp_c + 1 < limit && toks[rp_c + 1].kind == TokKind::LParen) {
                        std::size_t ac = find_matching(rp_c + 1);
                        if (ac < limit) {
                            std::string ret_s;
                            lower_range(i, sc, ret_s, false);
                            std::string bname;
                            for (std::size_t t = caret_i + 1; t < rp_c; ++t) {
                                if (toks[t].kind == TokKind::Ident && !is_objc_qualifier(text(t)) && text(t) != "NS_NOESCAPE") {
                                    bname = std::string(text(t));
                                }
                            }
                            std::string args_s;
                            lower_range(rp_c + 2, ac, args_s, false);
                            if (args_s == "void" || args_s == " void") args_s.clear();
                            std::string norm_ret_b = normalize_objc_type(ret_s);
                            out += "::ftlc_objc::Block<" + norm_ret_b + "(" + args_s + ")>";
                            if (!bname.empty()) {
                                out += ' ';
                                out += bname;
                                if (norm_ret_b == "::ftlc_objc::id") {
                                    objc_ret_blocks[bname] = extract_objc_class_from_type(ret_s);
                                }
                            }
                            return ac + 1;
                        }
                    }
                }
            }
            // Strip ObjC lightweight generic / protocol angle brackets on ObjC types: `NSArray<NSString*>*`, `id<Proto>`, `Class<Proto>`, `MyClass<T>*`
            if (!parse_only && (s == "id" || s == "Class" || is_known_objc_class(s)) &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LT) {
                std::size_t gt = find_matching_angle(i + 1);
                if (gt < limit) {
                    if (s == "id") out += "::ftlc_objc::id";
                    else if (s == "Class") out += "::ftlc_objc::Class";
                    else out += s;
                    if (gt + 1 < limit && trivia(gt + 1).empty() && toks[gt + 1].kind == TokKind::Ident) {
                        out += ' ';
                    }
                    return gt + 1;
                }
            }
            // Concatenate adjacent `#define K @"..."` NSString macros (e.g. `KEY_A KEY_B`, `KEY_A @"suffix"`, `KEY_A "lit"`)
            if (!parse_only && nsstring_macros.contains(std::string(s)) && i + 1 < limit &&
                ((toks[i + 1].kind == TokKind::Ident && nsstring_macros.contains(std::string(text(i + 1)))) ||
                 toks[i + 1].kind == TokKind::AtString || toks[i + 1].kind == TokKind::String)) {
                needs_runtime = true;
                std::vector<std::string> parts;
                parts.push_back(std::string(s));
                std::size_t j = i + 1;
                while (j < limit) {
                    if (toks[j].kind == TokKind::Ident && nsstring_macros.contains(std::string(text(j)))) {
                        parts.push_back(std::string(text(j)));
                        ++j;
                    } else if (toks[j].kind == TokKind::AtString) {
                        std::string lit(text(j).substr(1));
                        ++j;
                        while (j < limit && (toks[j].kind == TokKind::String || toks[j].kind == TokKind::AtString)) {
                            lit += ' ';
                            lit += (toks[j].kind == TokKind::AtString) ? text(j).substr(1) : text(j);
                            ++j;
                        }
                        parts.push_back(" ::ftlc_objc::ns_string(" + lit + ")");
                    } else if (toks[j].kind == TokKind::String) {
                        std::string lit(text(j));
                        ++j;
                        while (j < limit && toks[j].kind == TokKind::String) { lit += ' '; lit += text(j); ++j; }
                        parts.push_back(" ::ftlc_objc::ns_string(" + lit + ")");
                    } else break;
                }
                out += "::ftlc_objc::ns_string_concat(";
                for (std::size_t pi = 0; pi < parts.size(); ++pi) {
                    if (pi > 0) out += ", ";
                    out += parts[pi];
                }
                out += ')';
                return j;
            }
            // In `.m` files, handle C99 non-null-terminated `char arr[N] = "lit";` where strlen("lit") == N
            if (!parse_only && !is_objcxx && s == "char" && i + 6 < limit &&
                toks[i + 1].kind == TokKind::Ident && toks[i + 2].kind == TokKind::LBracket &&
                toks[i + 3].kind == TokKind::Number && toks[i + 4].kind == TokKind::RBracket &&
                toks[i + 5].kind == TokKind::Assign && toks[i + 6].kind == TokKind::String) {
                std::size_t arr_n = static_cast<std::size_t>(std::strtoull(std::string(text(i + 3)).c_str(), nullptr, 0));
                std::string_view sl = text(i + 6);
                if (arr_n > 0 && arr_n <= 32 && sl.size() >= 2 && sl.front() == '"' && sl.back() == '"') {
                    std::vector<unsigned char> bytes;
                    for (std::size_t p = 1; p + 1 < sl.size(); ++p) {
                        if (sl[p] == '\\' && p + 2 < sl.size()) {
                            ++p;
                            if (sl[p] == 'x') {
                                unsigned v = 0;
                                while (p + 1 < sl.size() - 1 && std::isxdigit(static_cast<unsigned char>(sl[p + 1]))) {
                                    ++p;
                                    char c = sl[p];
                                    v = v * 16 + (c <= '9' ? c - '0' : (std::tolower(c) - 'a' + 10));
                                }
                                bytes.push_back(static_cast<unsigned char>(v));
                            } else if (sl[p] == 'n') bytes.push_back('\n');
                            else if (sl[p] == 'r') bytes.push_back('\r');
                            else if (sl[p] == 't') bytes.push_back('\t');
                            else if (sl[p] == '0') bytes.push_back(0);
                            else bytes.push_back(static_cast<unsigned char>(sl[p]));
                        } else {
                            bytes.push_back(static_cast<unsigned char>(sl[p]));
                        }
                    }
                    if (bytes.size() == arr_n) {
                        out += "char " + std::string(text(i + 1)) + "[" + std::string(text(i + 3)) + "] = {";
                        for (std::size_t bi = 0; bi < bytes.size(); ++bi) {
                            if (bi > 0) out += ", ";
                            out += std::to_string(static_cast<int>(static_cast<signed char>(bytes[bi])));
                        }
                        out += "}";
                        return i + 7;
                    }
                }
            }
            // Rewrite C function/macro calls returning Obj-C object pointers followed by `[idx]` or `.prop`: e.g. `CachedDict()[k]`, `UIColorRGBA(...).CGColor`
            if (!parse_only && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                std::size_t rp = find_matching(i + 1);
                const bool is_objc_dot_call =
                    (rp + 2 < limit && toks[rp + 1].kind == TokKind::Dot && toks[rp + 2].kind == TokKind::Ident &&
                     (text(rp + 2) == "CGColor" || text(rp + 2) == "CGImage" || text(rp + 2) == "UTF8String"));
                if (is_objc_dot_call ||
                    (objc_ret_funcs.contains(std::string(s)) && rp + 1 < limit &&
                     (toks[rp + 1].kind == TokKind::LBracket ||
                      (toks[rp + 1].kind == TokKind::Dot && rp + 2 < limit && toks[rp + 2].kind == TokKind::Ident)))) {
                    std::string call_str = std::string(s) + "(";
                    lower_range(i + 2, rp, call_str, false);
                    call_str += ')';
                    return lower_objc_postfix(std::move(call_str), "::ftlc_objc::id", {}, rp + 1, limit, out);
                }
            }
            // In `.m` files, allow C-style `Ret [*] (*fn)(Args) = (void *)expr;` by wrapping `(void *)` in `AnyVoidPtr`
            if (!parse_only && !is_objcxx && brace_depth > 0) {
                std::size_t rp_st = i + 1;
                while (rp_st < limit && rp_st <= i + 3 &&
                       (toks[rp_st].kind == TokKind::Star ||
                        (toks[rp_st].kind == TokKind::Ident &&
                         (text(rp_st) == "const" || text(rp_st) == "unsigned" || text(rp_st) == "signed" ||
                          text(rp_st) == "long" || text(rp_st) == "int" || text(rp_st) == "char")))) {
                    ++rp_st;
                }
                if (rp_st + 4 < limit && toks[rp_st].kind == TokKind::LParen &&
                    toks[rp_st + 1].kind == TokKind::Star && toks[rp_st + 2].kind == TokKind::Ident &&
                    toks[rp_st + 3].kind == TokKind::RParen && toks[rp_st + 4].kind == TokKind::LParen) {
                    std::size_t ac = find_matching(rp_st + 4);
                    if (ac + 5 < limit && toks[ac + 1].kind == TokKind::Assign &&
                        toks[ac + 2].kind == TokKind::LParen && toks[ac + 3].kind == TokKind::Ident &&
                        text(ac + 3) == "void" && toks[ac + 4].kind == TokKind::Star &&
                        toks[ac + 5].kind == TokKind::RParen) {
                        needs_runtime = true;
                        lower_range(i, rp_st, out, false);
                        out += " (*";
                        out += text(rp_st + 2);
                        out += ")(";
                        lower_range(rp_st + 5, ac, out, false);
                        out += ") = ::ftlc_objc::AnyVoidPtr(";
                        std::size_t end_init = ac + 6;
                        while (end_init < limit && toks[end_init].kind != TokKind::Semi) ++end_init;
                        lower_range(ac + 6, end_init, out, false);
                        out += ")";
                        return end_init;
                    }
                }
            }
            // In C/Obj-C, file-scope non-static `NSString *const X = ...;` and `const int X = ...;` have external linkage;
            // in C++ they default to internal linkage unless marked `extern`.
            if (!parse_only && !in_method_body && brace_depth == 0) {
                const bool has_sc = (i > 0 && (text(i - 1) == "static" || text(i - 1) == "extern" || text(i - 1) == "typedef" || text(i - 1) == "inline"));
                if (!has_sc && s == "NSString" && i + 4 < limit &&
                    toks[i + 1].kind == TokKind::Star && text(i + 2) == "const" &&
                    toks[i + 3].kind == TokKind::Ident && toks[i + 4].kind == TokKind::Assign) {
                    out += "extern ";
                } else if (!has_sc && s == "const" && i + 3 < limit &&
                           (text(i + 1) == "int" || text(i + 1) == "NSInteger" || text(i + 1) == "NSUInteger" || text(i + 1) == "CGFloat" || text(i + 1) == "double") &&
                           toks[i + 2].kind == TokKind::Ident && toks[i + 3].kind == TokKind::Assign) {
                    out += "extern ";
                }
            }
            // In `.m` files, decay C99 VLA function parameters `Type param[sizeParam]` -> `Type *param` for C++23
            if (!parse_only && !is_objcxx && brace_depth == 0 && i + 3 < limit &&
                toks[i + 1].kind == TokKind::LBracket && toks[i + 2].kind == TokKind::Ident &&
                toks[i + 3].kind == TokKind::RBracket &&
                (i + 4 >= limit || toks[i + 4].kind == TokKind::Comma || toks[i + 4].kind == TokKind::RParen)) {
                // Only rewrite when inside a function parameter list (next `)` precedes `;` or `{`) and dim is camelCase/lowercase (not ALL_CAPS macro)
                std::string_view dim = text(i + 2);
                bool has_lower = false;
                for (char ch : dim) { if (std::islower(static_cast<unsigned char>(ch))) { has_lower = true; break; } }
                if (has_lower && i > 0 && (toks[i - 1].kind == TokKind::Ident || toks[i - 1].kind == TokKind::Star)) {
                    out += "*" + mangle_c_ident(s);
                    return i + 4;
                }
            }
            // In `.m` files, lower GNU C array range designated initializer: `arr[N] = { [0 ... END] = INIT };`
            if (!parse_only && !is_objcxx && i + 5 < limit &&
                toks[i + 1].kind == TokKind::LBracket) {
                std::size_t rb_sz = find_matching(i + 1);
                if (rb_sz + 3 < limit && toks[rb_sz + 1].kind == TokKind::Assign &&
                    toks[rb_sz + 2].kind == TokKind::LBrace && toks[rb_sz + 3].kind == TokKind::LBracket) {
                    std::size_t init_rb = find_matching(rb_sz + 2);
                    std::size_t rng_rb = find_matching(rb_sz + 3);
                    if (init_rb < limit && rng_rb < init_rb && rng_rb + 2 < init_rb &&
                        toks[rng_rb + 1].kind == TokKind::Assign) {
                        bool has_ellipsis = false;
                        for (std::size_t q = rb_sz + 4; q < rng_rb; ++q) {
                            if (toks[q].kind == TokKind::Ellipsis) { has_ellipsis = true; break; }
                        }
                        if (has_ellipsis && init_rb + 1 < limit && toks[init_rb + 1].kind == TokKind::Semi) {
                            std::string arr_name = mangle_c_ident(s);
                            out += arr_name;
                            out += '[';
                            lower_range(i + 2, rb_sz, out, false);
                            out += "] = {};\nstatic const int __ftlc_arr_init_" + std::to_string(++arr_init_serial) +
                                   " = []() { for (auto& _e : " + arr_name + ") _e = ";
                            lower_range(rng_rb + 2, init_rb, out, false);
                            out += "; return 0; }();";
                            return init_rb + 2;
                        }
                    }
                }
            }
            // Rewrite C/C++ member function call returning Obj-C object followed by `.prop` or `[idx]`: `obj->get_texture().label`
            if (!parse_only && i + 4 < limit &&
                (toks[i + 1].kind == TokKind::Arrow || toks[i + 1].kind == TokKind::Dot) &&
                toks[i + 2].kind == TokKind::Ident && toks[i + 3].kind == TokKind::LParen &&
                objc_ret_funcs.contains(std::string(text(i + 2)))) {
                std::size_t rp = find_matching(i + 3);
                if (rp + 1 < limit &&
                    (toks[rp + 1].kind == TokKind::LBracket ||
                     (toks[rp + 1].kind == TokKind::Dot && rp + 2 < limit && toks[rp + 2].kind == TokKind::Ident))) {
                    std::string base_e = mangle_c_ident(s) + std::string(text(i + 1)) + std::string(text(i + 2)) + "(";
                    lower_range(i + 4, rp, base_e, false);
                    base_e += ')';
                    return lower_objc_postfix(std::move(base_e), "::ftlc_objc::id", {}, rp + 1, limit, out);
                }
            }
            // Rewrite C struct Obj-C pointer field postfix: `structPtr->objcField.prop` or `structPtr->objcField[idx]`
            if (!parse_only && i + 3 < limit &&
                (toks[i + 1].kind == TokKind::Arrow || toks[i + 1].kind == TokKind::Dot) &&
                toks[i + 2].kind == TokKind::Ident &&
                ((toks[i + 3].kind == TokKind::Dot && i + 4 < limit && toks[i + 4].kind == TokKind::Ident) ||
                 toks[i + 3].kind == TokKind::LBracket)) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                if (!prev_member) {
                    std::string fn_f(text(i + 2));
                    if (auto fit = struct_objc_fields.find(fn_f); fit != struct_objc_fields.end()) {
                        std::string base_e = mangle_c_ident(s) + std::string(text(i + 1)) + fn_f;
                        return lower_objc_postfix(std::move(base_e), "::ftlc_objc::id", fit->second, i + 3, limit, out);
                    }
                }
            }
            // In `.m` files, preserve C99 `<string.h>` return type (`char*`) for `strchr`/`strrchr`/`strstr`/`memchr`
            if (!parse_only && !is_objcxx && brace_depth > 0 &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LParen &&
                (s == "strchr" || s == "strrchr" || s == "strstr" || s == "memchr")) {
                bool prev_member = (i > 0) && (toks[i - 1].kind == TokKind::Dot ||
                                               toks[i - 1].kind == TokKind::Arrow ||
                                               toks[i - 1].kind == TokKind::ColonColon);
                if (!prev_member) {
                    std::size_t rp = find_matching(i + 1);
                    if (rp < limit) {
                        if (s == "memchr") {
                            needs_runtime = true;
                            out += "::ftlc_objc::AnyVoidPtr(memchr(";
                            lower_range(i + 2, rp, out, false);
                            out += "))";
                        } else {
                            out += "const_cast<char*>(";
                            out += s;
                            out += '(';
                            lower_range(i + 2, rp, out, false);
                            out += "))";
                        }
                        return rp + 1;
                    }
                }
            }
            // In `.m` files, allow C-style `void *key = "literal";` by adding `const` (C++ rejects string literal -> void*)
            if (!parse_only && !is_objcxx && s == "void" && i + 4 < limit &&
                toks[i + 1].kind == TokKind::Star && toks[i + 2].kind == TokKind::Ident &&
                toks[i + 3].kind == TokKind::Assign && toks[i + 4].kind == TokKind::String) {
                out += "const void";
                return i + 1;
            }
            // In `.m` files, wrap `case X:` bodies that declare an initialized local variable in `{ ... }` to satisfy C++ switch-jump rules
            if (!parse_only && !is_objcxx && s == "case" && brace_depth > 0) {
                std::size_t col = i + 1;
                int cp = 0;
                while (col < limit && !(cp == 0 && toks[col].kind == TokKind::Colon)) {
                    if (toks[col].kind == TokKind::LParen) ++cp;
                    else if (toks[col].kind == TokKind::RParen) --cp;
                    else if (toks[col].kind == TokKind::Semi || toks[col].kind == TokKind::LBrace) { col = limit; break; }
                    ++col;
                }
                if (col + 1 < limit && toks[col + 1].kind != TokKind::LBrace) {
                    // Scan statements in this case up to next `case`/`default` at depth 0
                    std::size_t scan = col + 1;
                    bool has_decl_init = false;
                    bool ends_with_term = false;
                    std::size_t last_stmt_kw = limit;
                    while (scan < limit) {
                        TokKind sk = toks[scan].kind;
                        if (sk == TokKind::Ident && (text(scan) == "case" || text(scan) == "default")) break;
                        if (sk == TokKind::LBrace || sk == TokKind::LParen || sk == TokKind::LBracket ||
                            sk == TokKind::AtLBrace || sk == TokKind::AtLParen || sk == TokKind::AtLBracket) {
                            std::size_t mc = find_matching(scan);
                            scan = (mc < limit) ? (mc + 1) : limit;
                            continue;
                        }
                        if (sk == TokKind::Ident && (text(scan) == "break" || text(scan) == "return" || text(scan) == "continue")) {
                            last_stmt_kw = scan;
                        }
                        if (sk == TokKind::Assign && scan >= 2 && toks[scan - 1].kind == TokKind::Ident) {
                            TokKind pk = toks[scan - 2].kind;
                            if (pk == TokKind::Star || pk == TokKind::Ident) has_decl_init = true;
                        }
                        ++scan;
                    }
                    if (last_stmt_kw < scan && scan > col + 1) ends_with_term = true;
                    if (has_decl_init && ends_with_term) {
                        out += "case";
                        lower_range(i + 1, col + 1, out, true);
                        out += " {";
                        auto saved_cv = objc_var_class;
                        ++brace_depth;
                        lower_range(col + 1, scan, out, true);
                        --brace_depth;
                        objc_var_class = std::move(saved_cv);
                        out += " }";
                        return scan;
                    }
                }
            }
            if (!parse_only) emit_simple_token(i, out);
            return i + 1;
        }
        if (k == TokKind::LParen) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '('");
                return limit;
            }
            return lower_paren(i, close, out);
        }
        if (k == TokKind::LBracket) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '['");
                return limit;
            }
            return lower_bracket(i, close, limit, out);
        }
        if (k == TokKind::LBrace) {
            std::size_t close = find_matching(i);
            if (close == limit) {
                if (!parse_only) out += '{';
                return i + 1;
            }
            if (close > limit) {
                fail(i, "unmatched '{'");
                return limit;
            }
            auto saved_vars = objc_var_class;
            auto saved_vstructs = var_struct_type;
            auto saved_cvp = c_void_ptr_vars;
            const bool saved_goto = in_goto_func;
            if (brace_depth == 0) {
                if (!pending_param_var_class.empty()) {
                    for (const auto& [v, vc] : pending_param_var_class) objc_var_class[v] = vc;
                    pending_param_var_class.clear();
                }
                if (!parse_only && !is_objcxx) {
                    in_goto_func = false;
                    for (std::size_t g = i + 1; g < close; ++g) {
                        if (toks[g].kind == TokKind::Ident && text(g) == "goto") { in_goto_func = true; break; }
                    }
                }
            } else if (!parse_only && !is_objcxx && !in_goto_func) {
                // Also handle C switch-block Duff's-device / nested `case` label inside a `{ ... }` block (e.g. `case A: { T x = y; ... case B:`)
                for (std::size_t g = i + 1; g < close; ++g) {
                    TokKind gk = toks[g].kind;
                    if (gk == TokKind::LBrace) {
                        std::size_t mc = find_matching(g);
                        g = (mc < close) ? mc : close;
                        continue;
                    }
                    if (gk == TokKind::Ident && (text(g) == "case" || text(g) == "default")) {
                        in_goto_func = true;
                        break;
                    }
                }
            }
            if (!parse_only) out += '{';
            ++brace_depth;
            lower_range(i + 1, close, out, true);
            --brace_depth;
            objc_var_class = std::move(saved_vars);
            var_struct_type = std::move(saved_vstructs);
            c_void_ptr_vars = std::move(saved_cvp);
            in_goto_func = saved_goto;
            if (!parse_only) {
                out += trivia(close);
                out += '}';
            }
            return close + 1;
        }
        if (k == TokKind::RParen || k == TokKind::RBracket || k == TokKind::RBrace) {
            fail(i, std::string("unexpected closing '") + std::string(text(i)) + "'");
            return i + 1;
        }

        if (!parse_only) out += text(i);
        return i + 1;
    }

    void lower_range(std::size_t start, std::size_t end, std::string& out, bool keep_first_trivia) {
        std::size_t i = start;
        while (i < end && !has_err) {
            bool emit_t = (i > start) || keep_first_trivia;
            i = lower_one(i, end, out, emit_t);
        }
    }

    void prescan_local_selectors() {
        // Fast pass over this file's tokens to collect selector return types from both methods AND `@property`
        const std::size_t n = toks.empty() ? 0 : toks.size() - 1;
        auto saved_gp = current_generic_params;
        std::string cur_cls;
        for (std::size_t i = 0; i + 2 < n; ++i) {
            TokKind k = toks[i].kind;
            if (k == TokKind::AtIdent && (text(i) == "@interface" || text(i) == "@protocol" || text(i) == "@implementation")) {
                std::string_view atw = text(i);
                // Ignore `@protocol(Name)` expression inside method bodies and forward `@protocol A, B;`
                if (atw == "@protocol" && i + 1 < n && toks[i + 1].kind == TokKind::LParen) continue;
                if (atw == "@protocol" && i + 2 < n && (toks[i + 2].kind == TokKind::Semi || toks[i + 2].kind == TokKind::Comma)) continue;
                current_generic_params.clear();
                cur_cls.clear();
                if (i + 1 < n && toks[i + 1].kind == TokKind::Ident) {
                    cur_cls = std::string(text(i + 1));
                    std::size_t p = i + 2;
                    if (p < n && toks[p].kind == TokKind::LT && (atw == "@interface" || atw == "@protocol")) {
                        // Distinguish `<GenericParam>` vs `<Protocol>` (for `@interface`, followed by `:` or `(` means generic params!)
                        std::size_t gt = find_matching_angle(p);
                        if (gt < n) {
                            bool is_gen = (atw == "@interface" && gt + 1 < n &&
                                           (toks[gt + 1].kind == TokKind::Colon || toks[gt + 1].kind == TokKind::LParen));
                            if (is_gen) {
                                std::size_t gp = p + 1;
                                while (gp < gt) {
                                    while (gp < gt && toks[gp].kind == TokKind::Ident &&
                                           (text(gp) == "__covariant" || text(gp) == "__contravariant")) ++gp;
                                    if (gp < gt && toks[gp].kind == TokKind::Ident) {
                                        current_generic_params.insert(std::string(text(gp)));
                                    }
                                    while (gp < gt && toks[gp].kind != TokKind::Comma) ++gp;
                                    if (gp < gt && toks[gp].kind == TokKind::Comma) ++gp;
                                }
                            } else {
                                for (std::size_t pt = p + 1; pt < gt; ++pt) {
                                    if (toks[pt].kind == TokKind::Ident) class_protocols[cur_cls].push_back(std::string(text(pt)));
                                }
                            }
                            p = gt + 1;
                        }
                    }
                    if (p + 1 < n && toks[p].kind == TokKind::Colon && toks[p + 1].kind == TokKind::Ident) {
                        class_super.try_emplace(cur_cls, std::string(text(p + 1)));
                        p += 2;
                    } else if (p < n && toks[p].kind == TokKind::LParen) {
                        std::size_t pc = find_matching(p);
                        if (pc < n) p = pc + 1;
                    }
                    if (p < n && toks[p].kind == TokKind::LT) {
                        std::size_t gt = find_matching_angle(p);
                        if (gt < n) {
                            for (std::size_t pt = p + 1; pt < gt; ++pt) {
                                if (toks[pt].kind == TokKind::Ident) class_protocols[cur_cls].push_back(std::string(text(pt)));
                            }
                        }
                    }
                }
                continue;
            }
            if (k == TokKind::AtIdent && text(i) == "@end") {
                current_generic_params.clear();
                cur_cls.clear();
                continue;
            }
            if (k == TokKind::AtIdent && text(i) == "@property") {
                std::size_t p = i + 1;
                std::string getter_override;
                if (p < n && toks[p].kind == TokKind::LParen) {
                    std::size_t pc = find_matching(p);
                    if (pc >= n) continue;
                    for (std::size_t a = p + 1; a + 2 < pc; ++a) {
                        if (toks[a].kind == TokKind::Ident && text(a) == "getter" &&
                            toks[a + 1].kind == TokKind::Assign && toks[a + 2].kind == TokKind::Ident) {
                            getter_override = std::string(text(a + 2));
                        }
                    }
                    p = pc + 1;
                }
                std::size_t pstart = p;
                while (p < n && toks[p].kind != TokKind::Semi) {
                    if (toks[p].kind == TokKind::LParen || toks[p].kind == TokKind::LBracket || toks[p].kind == TokKind::LBrace) {
                        std::size_t mc = find_matching(p);
                        p = (mc < n) ? (mc + 1) : n;
                    } else ++p;
                }
                if (p > pstart + 1 && p < n && toks[p - 1].kind == TokKind::Ident) {
                    std::string pname(text(p - 1));
                    std::string ptype;
                    std::string ptype_with_angles;
                    bool has_top_paren = false;
                    int ang_d = 0;
                    for (std::size_t t = pstart; t < p - 1; ++t) {
                        if (!ptype_with_angles.empty()) ptype_with_angles += ' ';
                        ptype_with_angles += text(t);
                        if (toks[t].kind == TokKind::LT) { ++ang_d; continue; }
                        if (toks[t].kind == TokKind::GT && ang_d > 0) { --ang_d; continue; }
                        if (toks[t].kind == TokKind::Op && text(t) == ">>" && ang_d > 0) { ang_d = std::max(0, ang_d - 2); continue; }
                        if (ang_d > 0) continue;
                        if (toks[t].kind == TokKind::LParen) { has_top_paren = true; break; }
                        std::string_view tt = text(t);
                        if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                        if (!ptype.empty()) ptype += ' ';
                        ptype += tt;
                    }
                    if (!has_top_paren && !ptype.empty()) {
                        std::string rty = normalize_objc_type(ptype);
                        std::string rcls = extract_objc_class_from_type(ptype_with_angles);
                        std::string relem = extract_objc_elem_class_from_type(ptype_with_angles);
                        if (project_enum_types_ptr && project_enum_types_ptr->contains(rty)) rty = "long";
                        std::string gsel = getter_override.empty() ? pname : getter_override;
                        record_sel_ret(gsel, rty);
                        if (!cur_cls.empty()) record_class_sel(cur_cls, gsel, rty, rcls, relem, false);
                        if (!rcls.empty()) selector_ret_class[gsel] = rcls;
                    }
                }
                i = p;
                continue;
            }
            if ((k == TokKind::Minus || k == TokKind::Plus) && toks[i + 1].kind == TokKind::LParen) {
                // Verify we are at statement/decl boundary (prev token is `;`, `}`, `)`, `>`, `@end`, `Preproc`, or start)
                if (i > 0) {
                    TokKind pk = toks[i - 1].kind;
                    if (pk != TokKind::Semi && pk != TokKind::RBrace && pk != TokKind::RParen &&
                        pk != TokKind::GT && pk != TokKind::Preproc && pk != TokKind::AtIdent && pk != TokKind::Ident) continue;
                }
                std::size_t rc = find_matching(i + 1);
                if (rc >= n) continue;
                std::string rraw;
                bool r_is_instancetype = false;
                for (std::size_t t = i + 2; t < rc; ++t) {
                    std::string_view tt = text(t);
                    if (toks[t].kind == TokKind::Ident && (is_objc_qualifier(tt) || tt == "oneway" || tt == "IBAction")) continue;
                    if (tt == "instancetype") { r_is_instancetype = true; tt = "::ftlc_objc::id"; }
                    if (!rraw.empty()) rraw += ' ';
                    rraw += tt;
                }
                if (rraw.empty()) rraw = "void";
                std::string rcls = r_is_instancetype ? std::string("__INSTANCETYPE__") : extract_objc_class_from_type(rraw);
                std::string relem = extract_objc_elem_class_from_type(rraw);
                std::string rty = normalize_objc_type(rraw);
                const bool is_cls_m = (k == TokKind::Plus);
                if (project_enum_types_ptr && project_enum_types_ptr->contains(rty)) rty = "long";
                std::size_t m = rc + 1;
                std::string sel;
                while (m < n && toks[m].kind != TokKind::Semi && toks[m].kind != TokKind::LBrace) {
                    if (toks[m].kind == TokKind::Ident) {
                        // Support macro-wrapped selector parts: e.g. `RKL_METHOD_PREPEND(isMatchedByRegex):` or `MACRO(foo);`
                        if (m + 3 < n && toks[m + 1].kind == TokKind::LParen &&
                            toks[m + 2].kind == TokKind::Ident && toks[m + 3].kind == TokKind::RParen) {
                            std::string_view inner_sel = text(m + 2);
                            if (m + 4 < n && toks[m + 4].kind == TokKind::Colon) {
                                sel += inner_sel;
                                sel += ':';
                                m += 5;
                                if (m < n && toks[m].kind == TokKind::LParen) {
                                    std::size_t pc = find_matching(m);
                                    m = (pc < n) ? (pc + 1) : n;
                                }
                                if (m < n && toks[m].kind == TokKind::Ident) ++m;
                                continue;
                            } else if (sel.empty()) {
                                sel = std::string(inner_sel);
                                m += 4;
                                break;
                            }
                        }
                        if (m + 1 < n && toks[m + 1].kind == TokKind::Colon) {
                            sel += text(m);
                            sel += ':';
                            m += 2;
                            if (m < n && toks[m].kind == TokKind::LParen) {
                                std::size_t pc = find_matching(m);
                                m = (pc < n) ? (pc + 1) : n;
                            }
                            if (m < n && toks[m].kind == TokKind::Ident) ++m;
                        } else if (sel.empty()) {
                            sel = std::string(text(m));
                            ++m;
                            break;
                        } else {
                            break;
                        }
                    } else if (toks[m].kind == TokKind::LParen) {
                        std::size_t pc = find_matching(m);
                        m = (pc < n) ? (pc + 1) : n;
                    } else if (toks[m].kind == TokKind::Ellipsis || toks[m].kind == TokKind::Comma) {
                        ++m;
                    } else {
                        break;
                    }
                }
                if (!sel.empty() && m < n && (toks[m].kind == TokKind::Semi || toks[m].kind == TokKind::LBrace)) {
                    record_sel_ret(sel, rty);
                    if (!cur_cls.empty()) record_class_sel(cur_cls, sel, rty, rcls, relem, is_cls_m);
                    if (!rcls.empty()) selector_ret_class[sel] = rcls;
                }
            }
            // Also detect C/C++ struct/union/class Obj-C pointer / `id<Proto>` fields: `class Foo { ... NSString *_haystack; id<Del> delegate; ... };`
            if (k == TokKind::Ident && (text(i) == "struct" || text(i) == "union" || text(i) == "class")) {
                const bool is_c_struct = (text(i) == "struct");
                std::string tag_name;
                std::size_t lb = i + 1;
                if (lb < n && toks[lb].kind == TokKind::Ident) {
                    tag_name = std::string(text(lb));
                    ++lb;
                }
                // Skip optional C++ inheritance `: public Base` before `{`
                if (lb < n && toks[lb].kind == TokKind::Colon) {
                    while (lb < n && toks[lb].kind != TokKind::LBrace && toks[lb].kind != TokKind::Semi) ++lb;
                }
                if (lb < n && toks[lb].kind == TokKind::LBrace) {
                    std::size_t rb = find_matching(lb);
                    if (rb < n) {
                        std::vector<std::string> own_objc_fields;
                        std::size_t f = lb + 1;
                        while (f < rb) {
                            std::size_t fs = f;
                            while (f < rb && toks[f].kind != TokKind::Semi) {
                                if (toks[f].kind == TokKind::LBrace || toks[f].kind == TokKind::LParen) {
                                    std::size_t mc = find_matching(f);
                                    f = (mc < rb) ? (mc + 1) : rb;
                                } else ++f;
                            }
                            if (f > fs + 1 && toks[f - 1].kind == TokKind::Ident) {
                                std::string fname(text(f - 1));
                                std::string fcls;
                                int star_cnt = 0;
                                bool has_id = false;
                                bool unretained = false;
                                for (std::size_t q = fs; q < f - 1; ++q) {
                                    if (toks[q].kind == TokKind::Star) ++star_cnt;
                                    else if (toks[q].kind == TokKind::Ident) {
                                        std::string_view qt = text(q);
                                        if (qt == "id") has_id = true;
                                        else if (qt == "__unsafe_unretained" || qt == "__weak") unretained = true;
                                        else if (is_known_objc_class(qt) || (has_id && q > fs && toks[q - 1].kind == TokKind::LT)) {
                                            fcls = std::string(qt);
                                        }
                                    }
                                }
                                if ((star_cnt > 0 && !fcls.empty()) || has_id) {
                                    struct_objc_fields.try_emplace(fname, fcls);
                                    if (is_c_struct && !unretained && ((star_cnt == 1 && !fcls.empty()) || (has_id && star_cnt == 0))) {
                                        own_objc_fields.push_back(fname);
                                    }
                                }
                            }
                            if (f < rb && toks[f].kind == TokKind::Semi) ++f;
                        }
                        if (is_c_struct && !own_objc_fields.empty()) {
                            if (!tag_name.empty()) {
                                struct_type_objc_fields[tag_name] = own_objc_fields;
                                struct_type_objc_fields["struct " + tag_name] = own_objc_fields;
                            }
                            if (i > 0 && text(i - 1) == "typedef" && rb + 1 < n && toks[rb + 1].kind == TokKind::Ident) {
                                struct_type_objc_fields[std::string(text(rb + 1))] = std::move(own_objc_fields);
                            }
                        }
                    }
                }
            }
            // Also detect C helper functions returning Obj-C object pointers: `[static] KnownCls [<...>] *fnName(`
            if (k == TokKind::Ident && (text(i) == "id" || is_known_objc_class(text(i)))) {
                std::size_t q = i + 1;
                if (q < n && toks[q].kind == TokKind::LT) {
                    std::size_t gt = find_matching_angle(q);
                    if (gt < n) q = gt + 1;
                }
                bool saw_star = (text(i) == "id");
                while (q < n && (toks[q].kind == TokKind::Star ||
                                 (toks[q].kind == TokKind::Ident && is_objc_qualifier(text(q))))) {
                    if (toks[q].kind == TokKind::Star) saw_star = true;
                    ++q;
                }
                if (saw_star && q + 1 < n && toks[q].kind == TokKind::Ident && toks[q + 1].kind == TokKind::LParen) {
                    std::size_t rp = find_matching(q + 1);
                    std::size_t after_rp = rp + 1;
                    while (after_rp < n && toks[after_rp].kind == TokKind::Ident &&
                           (text(after_rp) == "const" || text(after_rp) == "noexcept" ||
                            text(after_rp) == "override" || text(after_rp) == "final")) {
                        ++after_rp;
                    }
                    if (after_rp < n && (toks[after_rp].kind == TokKind::LBrace || toks[after_rp].kind == TokKind::Semi)) {
                        objc_ret_funcs.insert(std::string(text(q)));
                    }
                }
            }
        }
        current_generic_params = std::move(saved_gp);
    }

    bool run(std::string& final_out) {
        std::string body;
        if (!parse_only) {
            body.reserve(src.size() + 256);
            prescan_local_selectors();
        }

        std::size_t end = toks.empty() ? 0 : toks.size() - 1;  // exclude Eof
        lower_range(0, end, body, true);
        if (!parse_only && !toks.empty()) {
            body += trivia(end);
        }
        if (has_err) return false;

        if (!parse_only) {
            name_anon_typedefs(body, !swift_c_decls);

            if (is_c_source) {
                // Normalize `extern const char **environ` -> `extern char **environ` to match <unistd.h>
                for (const char* pat : {"extern const char **environ", "extern const char** environ", "extern const char * *environ"}) {
                    std::size_t p = 0;
                    const std::size_t plen = std::strlen(pat);
                    while ((p = body.find(pat, p)) != std::string::npos) {
                        body.replace(p, plen, "extern char **environ");
                        p += 21;
                    }
                }
                // Normalize `environ[idx] = expr;` -> `environ[idx] = const_cast<char*>(expr);`
                {
                    std::size_t p = 0;
                    while ((p = body.find("environ[", p)) != std::string::npos) {
                        std::size_t rb = body.find(']', p + 8);
                        if (rb == std::string::npos || rb - p > 64) { p += 8; continue; }
                        std::size_t q = rb + 1;
                        while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) ++q;
                        if (q < body.size() && body[q] == '=' && (q + 1 >= body.size() || body[q + 1] != '=')) {
                            std::size_t rhs = q + 1;
                            while (rhs < body.size() && (body[rhs] == ' ' || body[rhs] == '\t')) ++rhs;
                            std::size_t semi = body.find(';', rhs);
                            if (semi != std::string::npos && semi - rhs < 256 &&
                                body.compare(rhs, 17, "const_cast<char*>") != 0) {
                                std::string val = body.substr(rhs, semi - rhs);
                                std::string rep = "const_cast<char*>(" + val + ")";
                                body.replace(rhs, semi - rhs, rep);
                                p = rhs + rep.size();
                                continue;
                            }
                        }
                        p = rb + 1;
                    }
                }
                // POSIX struct iovec::iov_base is void*, which converts implicitly to T* in C99 but not C++.
                {
                    std::size_t p = 0;
                    while ((p = body.find("iov_base", p)) != std::string::npos) {
                        if (p > 0 && (body[p - 1] == '.' || (p > 1 && body[p - 2] == '-' && body[p - 1] == '>'))) {
                            std::size_t end_p = p + 8;
                            std::size_t q = end_p;
                            while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) ++q;
                            if (q < body.size() && (body[q] == ',' || body[q] == ')' || body[q] == ';')) {
                                // Walk backwards to start of postfix expression
                                std::size_t s = p - (body[p - 1] == '.' ? 1 : 2);
                                int bdepth = 0;
                                while (s > 0) {
                                    char c = body[s - 1];
                                    if (c == ']') { ++bdepth; --s; continue; }
                                    if (c == '[') { if (bdepth > 0) { --bdepth; --s; continue; } else break; }
                                    if (bdepth > 0 || std::isalnum(static_cast<unsigned char>(c)) ||
                                        c == '_' || c == '.' || c == '>' || c == '-') {
                                        --s;
                                    } else {
                                        break;
                                    }
                                }
                                std::string expr = body.substr(s, end_p - s);
                                std::string rep = "::ftlc_objc::AnyVoidPtr(" + expr + ")";
                                body.replace(s, end_p - s, rep);
                                p = s + rep.size();
                                continue;
                            }
                        }
                        p += 8;
                    }
                }
            }

            final_out.clear();
            final_out.reserve(body.size() + 256);
            final_out += "// Generated by objc2ftlc\n";
            if (is_c_source) {
                final_out += "#undef __OBJC__\n";
            }
            if (!required_frameworks.empty()) {
                final_out += "// ftlc-objc-frameworks:";
                for (const auto& fw : required_frameworks) {
                    final_out += ' ';
                    final_out += fw;
                }
                final_out += '\n';
            }
            if (!prepend_pch_include.empty()) {
                final_out += prepend_pch_include;
            }
            if ((is_c_source && body.contains("::ftlc_objc::")) ||
                ((needs_runtime || body.contains("::ftlc_objc::")) &&
                 !emitted_fw_headers.contains("fw/Foundation.hpp") &&
                 !emitted_fw_headers.contains("fw/Cocoa.hpp"))) {
                final_out += "#include \"ftlc_objc.hpp\"\n";
            }
            final_out += body;
            if (!file_reg_entries.empty()) {
                std::unordered_map<std::string, std::size_t> cls_def_idx;
                for (std::size_t idx = 0; idx < file_reg_entries.size(); ++idx) {
                    if (!file_reg_entries[idx].is_category) {
                        cls_def_idx.emplace(file_reg_entries[idx].cls_name, idx);
                    }
                }
                std::vector<std::uint8_t> state(file_reg_entries.size(), 0);
                std::vector<std::size_t> order;
                order.reserve(file_reg_entries.size());
                auto visit = [&](auto&& self_v, std::size_t idx) -> void {
                    if (state[idx] != 0) return;
                    state[idx] = 1;
                    const auto& e = file_reg_entries[idx];
                    if (e.is_category) {
                        if (auto it = cls_def_idx.find(e.cls_name); it != cls_def_idx.end()) {
                            self_v(self_v, it->second);
                        }
                    } else if (!e.super_name.empty()) {
                        if (auto it = cls_def_idx.find(e.super_name); it != cls_def_idx.end()) {
                            self_v(self_v, it->second);
                        }
                    }
                    state[idx] = 2;
                    order.push_back(idx);
                };
                for (std::size_t idx = 0; idx < file_reg_entries.size(); ++idx) visit(visit, idx);
                final_out += "\nstatic __attribute__((noinline)) int __ftlc_objc_file_reg_fn() {\n";
                for (std::size_t idx : order) {
                    const std::string& rid = file_reg_entries[idx].reg_id;
                    final_out += "#ifdef __FTLC_HAS_REG_" + rid + "\n    __ftlc_objc_reg_" + rid + "_fn();\n#endif\n";
                }
                final_out += "    return 1;\n}\nstatic const int __ftlc_objc_file_reg_init = __ftlc_objc_file_reg_fn();\n";
            }
        }
        return true;
    }
};

bool read_file_all(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    struct stat st {};
    if (fstat(fileno(f), &st) == 0 && st.st_size >= 0) {
        out.resize(static_cast<std::size_t>(st.st_size));
        if (st.st_size > 0) {
            out.resize(std::fread(out.data(), 1, static_cast<std::size_t>(st.st_size), f));
        }
        std::fclose(f);
        return true;
    }
    char buf[8192];
    out.clear();
    while (const std::size_t n = std::fread(buf, 1, sizeof(buf), f)) out.append(buf, n);
    std::fclose(f);
    return true;
}

bool write_file_all(const std::string& path, const std::string& data) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const std::size_t put = data.empty() ? 0 : std::fwrite(data.data(), 1, data.size(), f);
    std::fclose(f);
    return put == data.size();
}

}  // namespace

int main(int argc, char** argv) {
    bool parse_only = false;
    bool quiet = false;
    bool swift_c_decls = false;
    std::string out_path;
    std::string sdk_dir;
    std::string batch_manifest;
    std::string out_dir;
    std::vector<std::string> prefix_headers;
    std::vector<std::string> include_dirs;
    std::vector<std::string> inputs;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--parse-only") {
            parse_only = true;
        } else if (arg == "--quiet" || arg == "-q") {
            quiet = true;
        } else if (arg == "--swift-c-decls") {
            swift_c_decls = true;
        } else if (arg == "-o" && i + 1 < argc) {
            out_path = argv[++i];
        } else if (arg == "--sdk-dir" && i + 1 < argc) {
            sdk_dir = argv[++i];
        } else if (arg == "--prefix-header" && i + 1 < argc) {
            prefix_headers.emplace_back(argv[++i]);
        } else if (arg == "--batch-manifest" && i + 1 < argc) {
            batch_manifest = argv[++i];
        } else if (arg == "--out-dir" && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (arg == "--inc-dirs-file" && i + 1 < argc) {
            std::string df;
            if (read_file_all(argv[++i], df)) {
                std::size_t p = 0;
                while (p < df.size()) {
                    std::size_t nl = df.find('\n', p);
                    std::string line = (nl == std::string::npos) ? df.substr(p) : df.substr(p, nl - p);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (!line.empty()) include_dirs.push_back(std::move(line));
                    if (nl == std::string::npos) break;
                    p = nl + 1;
                }
            }
        } else if (arg == "-I" && i + 1 < argc) {
            include_dirs.emplace_back(argv[++i]);
        } else if (arg.size() > 2 && arg.starts_with("-I")) {
            include_dirs.emplace_back(arg.substr(2));
        } else if (arg == "-h" || arg == "--help") {
            std::fprintf(stderr, "Usage: objc2ftlc [--parse-only] [-q] [--sdk-dir dir] [-I dir] [-o out.cpp | --batch-manifest list --out-dir dir] <input.m|.mm> ...\n");
            return 0;
        } else {
            inputs.emplace_back(arg);
        }
    }

    // Load optional SDK class & selector return-type tables once
    std::unordered_set<std::string> sdk_classes;
    std::unordered_set<std::string> sdk_extern_ids;
    std::unordered_map<std::string, std::string> sdk_selectors;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> sdk_class_selectors;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> sdk_class_ret_class;
    std::unordered_map<std::string, std::string> sdk_ret_class;
    std::unordered_map<std::string, std::string> sdk_super;
    if (!sdk_dir.empty()) {
        auto for_each_line = [](std::string_view txt, auto&& fn) {
            const char* p = txt.data();
            const char* end = p + txt.size();
            while (p < end) {
                const char* nl = static_cast<const char*>(std::memchr(p, '\n', static_cast<std::size_t>(end - p)));
                const char* le = nl ? nl : end;
                if (le > p && le[-1] == '\r') --le;
                if (le > p) fn(std::string_view(p, static_cast<std::size_t>(le - p)));
                if (!nl) break;
                p = nl + 1;
            }
        };
        auto load_csel = [&]() {
            std::string csel_txt;
            if (!read_file_all(sdk_dir + "/sdk_class_selectors.txt", csel_txt)) return;
            sdk_class_selectors.reserve(4096);
            std::string_view last_cls;
            std::unordered_map<std::string, std::string>* last_map = nullptr;
            for_each_line(csel_txt, [&](std::string_view ln) {
                const auto t1 = ln.find('\t');
                if (t1 == std::string_view::npos) return;
                const auto t2 = ln.find('\t', t1 + 1);
                if (t2 == std::string_view::npos) return;
                const std::string_view cls = ln.substr(0, t1);
                if (!last_map || cls != last_cls) {
                    last_map = &sdk_class_selectors[std::string(cls)];
                    if (last_map->empty()) last_map->reserve(16);
                    last_cls = cls;
                }
                (*last_map)[std::string(ln.substr(t1 + 1, t2 - t1 - 1))] = std::string(ln.substr(t2 + 1));
            });
        };
        auto load_sel = [&]() {
            std::string sel_txt;
            if (!read_file_all(sdk_dir + "/sdk_selectors.txt", sel_txt)) return;
            sdk_selectors.reserve(32768);
            for_each_line(sel_txt, [&](std::string_view ln) {
                const auto tab = ln.find('\t');
                if (tab != std::string_view::npos) {
                    sdk_selectors.emplace(ln.substr(0, tab), ln.substr(tab + 1));
                }
            });
        };
        auto load_rc = [&]() {
            std::string rc_txt;
            if (!read_file_all(sdk_dir + "/sdk_ret_class.txt", rc_txt)) return;
            sdk_ret_class.reserve(8192);
            sdk_class_ret_class.reserve(2048);
            std::string_view last_cls;
            std::unordered_map<std::string, std::string>* last_map = nullptr;
            for_each_line(rc_txt, [&](std::string_view ln) {
                const auto t1 = ln.find('\t');
                if (t1 == std::string_view::npos) return;
                const auto t2 = ln.find('\t', t1 + 1);
                if (t2 == std::string_view::npos) return;
                const std::string_view c = ln.substr(0, t1);
                const std::string_view s = ln.substr(t1 + 1, t2 - t1 - 1);
                const std::string_view r = ln.substr(t2 + 1);
                if (c == "*") {
                    sdk_ret_class.try_emplace(std::string(s), r);
                } else {
                    if (!last_map || c != last_cls) {
                        last_map = &sdk_class_ret_class[std::string(c)];
                        if (last_map->empty()) last_map->reserve(8);
                        last_cls = c;
                    }
                    (*last_map)[std::string(s)] = std::string(r);
                }
            });
        };
        auto load_small = [&]() {
            std::string cls_txt, ext_txt, sup_txt;
            if (read_file_all(sdk_dir + "/sdk_classes.txt", cls_txt)) {
                sdk_classes.reserve(4096);
                for_each_line(cls_txt, [&](std::string_view ln) { sdk_classes.emplace(ln); });
            }
            if (read_file_all(sdk_dir + "/sdk_extern_ids.txt", ext_txt)) {
                sdk_extern_ids.reserve(4096);
                for_each_line(ext_txt, [&](std::string_view ln) { sdk_extern_ids.emplace(ln); });
            }
            if (read_file_all(sdk_dir + "/sdk_super.txt", sup_txt)) {
                sdk_super.reserve(4096);
                for_each_line(sup_txt, [&](std::string_view ln) {
                    const auto tab = ln.find('\t');
                    if (tab != std::string_view::npos) sdk_super.emplace(ln.substr(0, tab), ln.substr(tab + 1));
                });
            }
        };
        std::thread t0(load_csel);
        std::thread t1(load_sel);
        std::thread t2(load_rc);
        load_small();
        t0.join();
        t1.join();
        t2.join();
    }

    if (!batch_manifest.empty() && !out_dir.empty()) {
        std::string mf;
        if (!read_file_all(batch_manifest, mf)) {
            std::fprintf(stderr, "objc2ftlc: cannot read manifest '%s'\n", batch_manifest.c_str());
            return 1;
        }
        std::vector<std::string> files;
        std::istringstream iss(mf);
        std::string ln;
        while (std::getline(iss, ln)) if (!ln.empty()) files.push_back(ln);
        std::filesystem::create_directories(out_dir);

        // Pre-index all headers (.h/.m/.mm) in include_dirs and preload+pre-tokenize .h contents in parallel
        unsigned hw_nt = std::thread::hardware_concurrency();
        if (hw_nt == 0) hw_nt = 8;
        std::unordered_map<std::string, std::string> header_index;
        std::vector<std::string> hdr_paths;
        std::unordered_set<std::string> seen_hdr_paths;
        {
            struct DirRec { std::string bn; std::string full; bool is_h; };
            std::vector<std::vector<DirRec>> dir_recs(include_dirs.size());
            auto scan_dir = [&](std::size_t di) {
                std::error_code ec;
                auto& dst = dir_recs[di];
                for (const auto& ent : std::filesystem::directory_iterator(include_dirs[di], ec)) {
                    if (!ent.is_regular_file(ec)) continue;
                    auto ext = ent.path().extension();
                    if (ext == ".h" || ext == ".m" || ext == ".mm") {
                        std::string full = ent.path().string();
                        if (full.contains("/.")) full = ent.path().lexically_normal().string();
                        dst.push_back(DirRec{ent.path().filename().string(), std::move(full), ext == ".h"});
                    }
                }
            };
            if (include_dirs.size() < 16) {
                for (std::size_t di = 0; di < include_dirs.size(); ++di) scan_dir(di);
            } else {
                const unsigned dnt = std::min<unsigned>(hw_nt, static_cast<unsigned>(include_dirs.size()));
                std::atomic<std::size_t> dnext{0};
                std::vector<std::thread> dpool;
                dpool.reserve(dnt);
                for (unsigned t = 0; t < dnt; ++t) {
                    dpool.emplace_back([&]() {
                        while (true) {
                            const std::size_t di = dnext.fetch_add(1, std::memory_order_relaxed);
                            if (di >= include_dirs.size()) break;
                            scan_dir(di);
                        }
                    });
                }
                for (auto& th : dpool) th.join();
            }
            header_index.reserve(2048);
            seen_hdr_paths.reserve(2048);
            hdr_paths.reserve(2048);
            for (auto& vec : dir_recs) {
                for (auto& r : vec) {
                    auto it_h = header_index.find(r.bn);
                    if (it_h == header_index.end()) {
                        header_index.emplace(std::move(r.bn), r.full);
                    } else if (it_h->second.contains("/ThirdParty/") && !r.full.contains("/ThirdParty/")) {
                        it_h->second = r.full;
                    }
                    if (r.is_h && seen_hdr_paths.insert(r.full).second) {
                        hdr_paths.push_back(std::move(r.full));
                    }
                }
            }
        }
        struct PreHdrSlot {
            std::string src;
            std::vector<Token> toks;
            bool has_toks = false;
            bool has_iface_proto = false;
            std::vector<std::string> classes;
            std::vector<std::string> enums;
        };
        std::vector<PreHdrSlot> pre_slots(hdr_paths.size());
        if (!hdr_paths.empty()) {
            const unsigned pnt = (hdr_paths.size() < 64) ? 1u : std::min<unsigned>(hw_nt, static_cast<unsigned>(hdr_paths.size()));
            std::atomic<std::size_t> hnext{0};
            auto h_fn = [&]() {
                while (true) {
                    const std::size_t hi = hnext.fetch_add(1, std::memory_order_relaxed);
                    if (hi >= hdr_paths.size()) break;
                    auto& sl = pre_slots[hi];
                    if (!read_file_all(hdr_paths[hi], sl.src)) continue;
                    const bool has_ip = sl.src.contains("@interface") || sl.src.contains("@protocol");
                    const bool need_tok = has_ip || sl.src.contains("@property") || sl.src.contains("@class") ||
                                          sl.src.contains("#import") || sl.src.contains("#include \"") ||
                                          sl.src.contains("@\"") || sl.src.contains("NS_INLINE") ||
                                          sl.src.contains("NS_ENUM") || sl.src.contains("NS_OPTIONS") ||
                                          sl.src.contains("NS_CLOSED_ENUM");
                    if (!need_tok) continue;
                    Lexer hlex{sl.src};
                    if (!hlex.tokenize(sl.toks)) { sl.toks.clear(); continue; }
                    sl.has_toks = true;
                    sl.has_iface_proto = has_ip;
                    if (!has_ip && !sl.src.contains("@class") && !sl.src.contains("NS_ENUM") &&
                        !sl.src.contains("NS_OPTIONS") && !sl.src.contains("NS_CLOSED_ENUM")) {
                        continue;
                    }
                    for (std::size_t ti = 0; ti + 1 < sl.toks.size(); ++ti) {
                        if (sl.toks[ti].kind == TokKind::AtIdent) {
                            std::string_view atw(sl.src.data() + sl.toks[ti].offset, sl.toks[ti].length);
                            if (atw == "@interface" && sl.toks[ti + 1].kind == TokKind::Ident) {
                                sl.classes.emplace_back(sl.src.substr(sl.toks[ti + 1].offset, sl.toks[ti + 1].length));
                            } else if (atw == "@class") {
                                std::size_t tj = ti + 1;
                                while (tj < sl.toks.size() && sl.toks[tj].kind != TokKind::Semi) {
                                    if (sl.toks[tj].kind == TokKind::Ident) {
                                        sl.classes.emplace_back(sl.src.substr(sl.toks[tj].offset, sl.toks[tj].length));
                                    }
                                    ++tj;
                                }
                            }
                        } else if (sl.toks[ti].kind == TokKind::Ident && ti + 5 < sl.toks.size()) {
                            std::string_view iw(sl.src.data() + sl.toks[ti].offset, sl.toks[ti].length);
                            if ((iw == "NS_ENUM" || iw == "NS_OPTIONS" || iw == "NS_CLOSED_ENUM") &&
                                sl.toks[ti + 1].kind == TokKind::LParen) {
                                std::size_t tj = ti + 2;
                                while (tj < sl.toks.size() && sl.toks[tj].kind != TokKind::Comma && sl.toks[tj].kind != TokKind::RParen) ++tj;
                                if (tj + 1 < sl.toks.size() && sl.toks[tj].kind == TokKind::Comma && sl.toks[tj + 1].kind == TokKind::Ident) {
                                    sl.enums.emplace_back(sl.src.substr(sl.toks[tj + 1].offset, sl.toks[tj + 1].length));
                                }
                            }
                        }
                    }
                }
            };
            if (pnt == 1) {
                h_fn();
            } else {
                std::vector<std::thread> hpool;
                hpool.reserve(pnt);
                for (unsigned t = 0; t < pnt; ++t) hpool.emplace_back(h_fn);
                for (auto& th : hpool) th.join();
            }
        }
        const auto _oc_t0 = std::chrono::steady_clock::now();
        auto _oc_s = [&]() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - _oc_t0).count(); };
        const bool _oc_tm = (std::getenv("STLC_OC_TIME") != nullptr);
        std::unordered_map<std::string, std::string> header_cache;
        std::unordered_map<std::string, std::vector<Token>> header_tok_cache;
        header_cache.reserve(hdr_paths.size());
        header_tok_cache.reserve(hdr_paths.size());
        std::unordered_set<std::string> project_classes;
        std::unordered_set<std::string> project_enum_types;
        std::vector<std::string> pass2_hdrs;
        pass2_hdrs.reserve(hdr_paths.size());
        for (std::size_t hi = 0; hi < hdr_paths.size(); ++hi) {
            auto& sl = pre_slots[hi];
            if (sl.src.empty()) continue;
            for (auto& cn : sl.classes) project_classes.insert(std::move(cn));
            for (auto& en : sl.enums) project_enum_types.insert(std::move(en));
            if (sl.has_iface_proto && sl.has_toks) pass2_hdrs.push_back(hdr_paths[hi]);
            if (sl.has_toks) header_tok_cache.emplace(hdr_paths[hi], std::move(sl.toks));
            header_cache.emplace(hdr_paths[hi], std::move(sl.src));
        }
        pre_slots.clear();
        pre_slots.shrink_to_fit();

        // Project-wide pre-scan of cached headers to populate universal C/Cocoa scalar/struct selector return types
        // (avoids void* mismatches when a selector is declared in a category/Swift/unimported header).
        auto is_universal_c_type = [](const std::string& t) {
            return t == "signed char" || t == "int" || t == "unsigned int" || t == "long" ||
                   t == "unsigned long" || t == "long long" || t == "unsigned long long" ||
                   t == "double" || t == "float" || t == "const char*" || t == "const char *" ||
                   t == "NSRect" || t == "NSSize" || t == "NSPoint" || t == "NSRange" ||
                   t == "CGRect" || t == "CGSize" || t == "CGPoint";
        };
        // Pass 2 (parallel): collect universal C/Cocoa scalar/struct/enum selector return types AND class-scoped selectors
        std::unordered_map<std::string, std::vector<std::string>> project_class_protocols;
        std::unordered_map<std::string, std::unordered_map<std::string, std::string>> project_class_ret_elem;
        if (!pass2_hdrs.empty()) {
            struct Pass2Slot {
                std::vector<std::pair<std::string, std::string>> univ_sels;
                std::unordered_map<std::string, std::unordered_map<std::string, std::string>> cls_ret;
                std::unordered_map<std::string, std::unordered_map<std::string, std::string>> cls_ret_cls;
                std::unordered_map<std::string, std::unordered_map<std::string, std::string>> cls_ret_elem;
                std::unordered_map<std::string, std::string> sup;
                std::unordered_map<std::string, std::vector<std::string>> protos;
            };
            std::vector<Pass2Slot> p2_slots(pass2_hdrs.size());
            const unsigned pnt = (pass2_hdrs.size() < 64) ? 1u : std::min<unsigned>(hw_nt, static_cast<unsigned>(pass2_hdrs.size()));
            std::atomic<std::size_t> p2_next{0};
            auto p2_fn = [&]() {
                while (true) {
                    const std::size_t pi = p2_next.fetch_add(1, std::memory_order_relaxed);
                    if (pi >= pass2_hdrs.size()) break;
                    const std::string& hpath = pass2_hdrs[pi];
                    const std::string& hsrc = header_cache.at(hpath);
                    const std::vector<Token>& htoks = header_tok_cache.at(hpath);
                    Transpiler htp{hsrc, htoks};
                    htp.sdk_classes_ptr = &sdk_classes;
                    htp.project_classes_ptr = &project_classes;
                    htp.project_enum_types_ptr = &project_enum_types;
                    htp.sdk_selectors_ptr = &sdk_selectors;
                    htp.prescan_local_selectors();
                    auto& dst = p2_slots[pi];
                    for (const auto& [sel, rty] : htp.selector_ret_types) {
                        if (is_universal_c_type(rty) && !sdk_selectors.contains(sel)) {
                            dst.univ_sels.emplace_back(sel, rty);
                        }
                    }
                    dst.cls_ret = std::move(htp.class_selector_ret);
                    dst.cls_ret_cls = std::move(htp.class_selector_ret_class);
                    dst.cls_ret_elem = std::move(htp.class_selector_ret_elem);
                    dst.sup = std::move(htp.class_super);
                    dst.protos = std::move(htp.class_protocols);
                }
            };
            if (pnt == 1) {
                p2_fn();
            } else {
                std::vector<std::thread> p2_pool;
                p2_pool.reserve(pnt);
                for (unsigned t = 0; t < pnt; ++t) p2_pool.emplace_back(p2_fn);
                for (auto& th : p2_pool) th.join();
            }
            for (auto& sl : p2_slots) {
                for (auto& [sel, rty] : sl.univ_sels) {
                    if (!sdk_selectors.contains(sel)) sdk_selectors.emplace(std::move(sel), std::move(rty));
                }
                for (auto& [cls, smap] : sl.cls_ret) {
                    for (auto& [sel, rty] : smap) {
                        if (!rty.empty() && !rty.contains('^') && !rty.contains('{')) {
                            if (rty.ends_with("*") && rty != "const char*" && rty != "const char *" &&
                                rty != "char*" && rty != "char *" && rty != "const double*" && rty != "const double *" &&
                                rty != "const float*" && rty != "const float *" && rty != "unsigned char*" &&
                                rty != "unsigned char *" && rty != "const unsigned char*" && rty != "const unsigned char *" &&
                                rty != "::ftlc_objc::id*") {
                                sdk_class_selectors[cls][sel] = "::ftlc_objc::AnyVoidPtr";
                            } else {
                                sdk_class_selectors[cls][sel] = std::move(rty);
                            }
                        }
                    }
                }
                for (auto& [cls, smap] : sl.cls_ret_cls) {
                    for (auto& [sel, rc] : smap) sdk_class_ret_class[cls][sel] = std::move(rc);
                }
                for (auto& [cls, smap] : sl.cls_ret_elem) {
                    for (auto& [sel, ec] : smap) project_class_ret_elem[cls][sel] = std::move(ec);
                }
                for (auto& [sub, sup] : sl.sup) sdk_super.try_emplace(sub, std::move(sup));
                for (auto& [cls, plist] : sl.protos) {
                    auto& dst = project_class_protocols[cls];
                    for (auto& pr : plist) dst.push_back(std::move(pr));
                }
            }
        }
        if (_oc_tm) std::fprintf(stderr, "[oc_t] pass1+pass2: %.3fs\n", _oc_s());
        std::string prefix_prepend;
        for (const auto& ph : prefix_headers) {
            prefix_prepend += "#import \"" + ph + "\"\n";
        }

        // Pre-transpile prefix header(s) ONCE into _stlc_pch.hpp and initialize cross-thread header memoizer
        Transpiler::HdrState base_pch_state;
        std::unordered_set<std::string> base_pch_imported;
        std::string shared_pch_header;
        std::string shared_pch_inline;
        {
            std::string empty_s;
            std::vector<Token> empty_t;
            Transpiler tp0{empty_s, empty_t};
            tp0.save_hdr_state(base_pch_state);
        }
        if (!prefix_prepend.empty() && !sdk_dir.empty()) {
            Lexer plex{prefix_prepend};
            std::vector<Token> ptoks;
            if (plex.tokenize(ptoks)) {
                Transpiler ptp{prefix_prepend, ptoks};
                ptp.sdk_classes_ptr = &sdk_classes;
                ptp.sdk_dir_str = sdk_dir;
                ptp.project_classes_ptr = &project_classes;
                ptp.project_enum_types_ptr = &project_enum_types;
                ptp.sdk_extern_ids_ptr = &sdk_extern_ids;
                ptp.sdk_selectors_ptr = &sdk_selectors;
                ptp.sdk_class_selectors_ptr = &sdk_class_selectors;
                ptp.sdk_class_ret_class_ptr = &sdk_class_ret_class;
                ptp.project_class_ret_elem_ptr = &project_class_ret_elem;
                ptp.sdk_ret_class_ptr = &sdk_ret_class;
                ptp.project_class_protocols_ptr = &project_class_protocols;
                ptp.sdk_super_ptr = &sdk_super;
                ptp.header_index_ptr = &header_index;
                ptp.header_cache_ptr = &header_cache;
                ptp.header_tok_cache_ptr = &header_tok_cache;
                ptp.include_dirs = include_dirs;
                ptp.imported_headers = &base_pch_imported;
                ptp.prescan_local_selectors();
                std::string pbody;
                ptp.lower_range(0, ptoks.empty() ? 0 : ptoks.size() - 1, pbody, true);
                if (!ptp.has_err && ptp.file_reg_entries.empty()) {
                    name_anon_typedefs(pbody);
                    if (!pbody.empty()) {
                        std::string pch_txt = "#pragma once\n";
                        if ((ptp.needs_runtime || pbody.contains("::ftlc_objc::")) &&
                            !ptp.emitted_fw_headers.contains("fw/Foundation.hpp") &&
                            !ptp.emitted_fw_headers.contains("fw/Cocoa.hpp")) {
                            pch_txt += "#include \"ftlc_objc.hpp\"\n";
                        }
                        pch_txt += pbody;
                        pch_txt += "\n";
                        if (Transpiler::write_shared_hdr_atomic(sdk_dir + "/_stlc_pch.hpp", pch_txt)) {
                            ptp.save_hdr_state(base_pch_state);
                            shared_pch_header = "_stlc_pch.hpp";
                        } else {
                            base_pch_imported.clear();
                        }
                    } else {
                        ptp.save_hdr_state(base_pch_state);
                        shared_pch_inline = pbody + "\n";
                    }
                } else {
                    base_pch_imported.clear();
                }
            }
        }
        Transpiler::MemoHdrTable memo_table;
        memo_table.base_state = &base_pch_state;
        memo_table.base_imported = &base_pch_imported;
        memo_table.pch_include = shared_pch_header;
        memo_table.pch_inline = shared_pch_inline;

        if (_oc_tm) std::fprintf(stderr, "[oc_t] pch: %.3fs\n", _oc_s());
        std::atomic<std::size_t> next{0};
        std::atomic<int> ok_cnt{0};
        std::atomic<int> err_cnt{0};
        unsigned nt = hw_nt;
        if (nt > files.size()) nt = static_cast<unsigned>(files.size());

        auto worker = [&]() {
            while (true) {
                std::size_t idx = next.fetch_add(1, std::memory_order_relaxed);
                if (idx >= files.size()) break;
                const std::string& path = files[idx];
                std::string raw_src;
                if (!read_file_all(path, raw_src)) { ++err_cnt; continue; }
                const bool is_c_file = path.ends_with(".c");
                const bool is_objcxx = path.ends_with(".mm");
                const bool no_arc = (raw_src.contains("#if __has_feature(objc_arc)\n#error") ||
                                     raw_src.contains("#if __has_feature(objc_arc)\r\n#error"));
                const bool has_shared_pch = (!shared_pch_header.empty() || !shared_pch_inline.empty()) && !is_c_file && !no_arc;
                std::string src = (has_shared_pch || prefix_prepend.empty() || is_c_file)
                                      ? std::move(raw_src)
                                      : (prefix_prepend + raw_src);
                Lexer lex{src};
                std::vector<Token> toks;
                if (!lex.tokenize(toks)) { ++err_cnt; continue; }
                std::vector<std::string> dirs;
                const std::size_t sl = path.find_last_of('/');
                dirs.push_back(sl == std::string::npos ? std::string(".") : path.substr(0, sl));
                for (const auto& d : include_dirs) dirs.push_back(d);
                std::unordered_set<std::string> imported = has_shared_pch ? base_pch_imported : std::unordered_set<std::string>{};
                Transpiler tp{src, toks};
                tp.sdk_classes_ptr = &sdk_classes;
                tp.sdk_dir_str = sdk_dir;
                tp.project_classes_ptr = &project_classes;
                tp.project_enum_types_ptr = &project_enum_types;
                tp.sdk_extern_ids_ptr = &sdk_extern_ids;
                tp.sdk_selectors_ptr = &sdk_selectors;
                tp.sdk_class_selectors_ptr = &sdk_class_selectors;
                tp.sdk_class_ret_class_ptr = &sdk_class_ret_class;
                tp.project_class_ret_elem_ptr = &project_class_ret_elem;
                tp.sdk_ret_class_ptr = &sdk_ret_class;
                tp.project_class_protocols_ptr = &project_class_protocols;
                tp.sdk_super_ptr = &sdk_super;
                tp.is_objcxx = is_objcxx;
                tp.is_c_source = is_c_file;
                tp.no_arc = no_arc;
                tp.header_index_ptr = &header_index;
                tp.header_cache_ptr = &header_cache;
                tp.header_tok_cache_ptr = &header_tok_cache;
                tp.memo_table_ptr = (!sdk_dir.empty() && !is_c_file && !no_arc && (has_shared_pch || prefix_prepend.empty()))
                                        ? &memo_table
                                        : nullptr;
                if (has_shared_pch) {
                    tp.load_hdr_state(base_pch_state);
                    if (!shared_pch_header.empty()) {
                        tp.prepend_pch_include = "#include \"" + shared_pch_header + "\"\n";
                    } else {
                        tp.prepend_pch_include = shared_pch_inline;
                    }
                }
                tp.include_dirs = std::move(dirs);
                tp.imported_headers = &imported;
                std::string out;
                if (!tp.run(out)) {
                    if (!quiet) std::fprintf(stderr, "%s:%u:%u: error: %s\n", path.c_str(), tp.err.line, tp.err.col, tp.err.msg.c_str());
                    ++err_cnt;
                    continue;
                }
                std::string stem = std::filesystem::path(path).stem().string();
                std::string dest = out_dir + "/" + std::to_string(idx) + "_" + stem + ".cpp";
                if (write_file_all(dest, out)) ++ok_cnt;
                else ++err_cnt;
            }
        };
        // macOS std::thread defaults to 512 KB stack; use 8 MB pthreads for deep Obj-C++/header recursion.
        pthread_attr_t pattr;
        pthread_attr_init(&pattr);
        pthread_attr_setstacksize(&pattr, 8u * 1024u * 1024u);
        std::vector<pthread_t> pool(nt);
        auto tramp = [](void* arg) -> void* {
            (*static_cast<decltype(worker)*>(arg))();
            return nullptr;
        };
        for (unsigned t = 0; t < nt; ++t) pthread_create(&pool[t], &pattr, tramp, &worker);
        for (unsigned t = 0; t < nt; ++t) pthread_join(pool[t], nullptr);
        pthread_attr_destroy(&pattr);
        if (_oc_tm) std::fprintf(stderr, "[oc_t] workers(%zu): %.3fs (memo_entries=%zu)\n", files.size(), _oc_s(), memo_table.entries.size());
        std::printf("objc2ftlc batch: %d/%zu transpiled (%d errors)\n", ok_cnt.load(), files.size(), err_cnt.load());
        std::fflush(nullptr);
        ::_exit(err_cnt.load() == 0 ? 0 : 1);
    }

    if (inputs.empty()) {
        std::fprintf(stderr, "objc2ftlc: no input files\n");
        return 2;
    }

    if (parse_only) {
        int failed = 0;
        for (const auto& path : inputs) {
            std::string src;
            if (!read_file_all(path, src)) {
                std::fprintf(stderr, "%s:0:0: error: cannot open file\n", path.c_str());
                ++failed;
                continue;
            }
            Lexer lex{src};
            std::vector<Token> toks;
            if (!lex.tokenize(toks)) {
                if (!quiet) {
                    std::fprintf(stderr, "%s:%u:%u: error: %s\n",
                                 path.c_str(), lex.err.line, lex.err.col, lex.err.msg.c_str());
                }
                ++failed;
                continue;
            }
            Transpiler tp{src, toks};
            tp.parse_only = true;
            std::string dummy;
            if (!tp.run(dummy)) {
                if (!quiet) {
                    std::fprintf(stderr, "%s:%u:%u: error: %s\n",
                                 path.c_str(), tp.err.line, tp.err.col, tp.err.msg.c_str());
                }
                ++failed;
                continue;
            }
        }
        return failed == 0 ? 0 : 1;
    }

    if (inputs.size() != 1) {
        std::fprintf(stderr, "objc2ftlc: transpilation mode takes exactly one input file\n");
        return 2;
    }

    std::string src;
    if (!read_file_all(inputs[0], src)) {
        std::fprintf(stderr, "%s:0:0: error: cannot open file\n", inputs[0].c_str());
        return 1;
    }
    const bool single_is_c = inputs[0].ends_with(".c");
    if (!prefix_headers.empty() && !single_is_c) {
        std::string pp;
        for (const auto& ph : prefix_headers) pp += "#import \"" + ph + "\"\n";
        src = pp + src;
    }

    std::unordered_map<std::string, std::string> header_index;
    std::unordered_map<std::string, std::string> header_cache;
    std::unordered_set<std::string> project_classes;
    if (swift_c_decls && !include_dirs.empty()) {
        for (const auto& dir : include_dirs) {
            std::error_code ec;
            for (const auto& ent : std::filesystem::directory_iterator(dir, ec)) {
                if (!ent.is_regular_file()) continue;
                auto ext = ent.path().extension().string();
                if (ext != ".h") continue;
                std::string bn = ent.path().filename().string();
                std::string full = ent.path().string();
                header_index.try_emplace(bn, full);
                std::string hsrc;
                if (read_file_all(full, hsrc)) {
                    for (const char* kw : {"@interface", "@protocol", "@class"}) {
                        std::size_t q = 0;
                        const std::size_t kwlen = std::strlen(kw);
                        while ((q = hsrc.find(kw, q)) != std::string::npos) {
                            q += kwlen;
                            while (q < hsrc.size() && (hsrc[q] == ' ' || hsrc[q] == '\t')) ++q;
                            std::size_t ns = q;
                            while (q < hsrc.size() && (std::isalnum(static_cast<unsigned char>(hsrc[q])) || hsrc[q] == '_')) ++q;
                            if (q > ns) project_classes.insert(hsrc.substr(ns, q - ns));
                        }
                    }
                    header_cache.emplace(full, std::move(hsrc));
                }
            }
        }
    }

    Lexer lex{src};
    std::vector<Token> toks;
    if (!lex.tokenize(toks)) {
        std::fprintf(stderr, "%s:%u:%u: error: %s\n",
                     inputs[0].c_str(), lex.err.line, lex.err.col, lex.err.msg.c_str());
        return 1;
    }

    std::vector<std::string> dirs = include_dirs;
    const std::size_t slash = inputs[0].find_last_of('/');
    dirs.insert(dirs.begin(), slash == std::string::npos ? std::string(".") : inputs[0].substr(0, slash));
    std::unordered_set<std::string> imported;

    Transpiler tp{src, toks};
    tp.sdk_classes_ptr = &sdk_classes;
    tp.sdk_dir_str = sdk_dir;
    tp.project_classes_ptr = project_classes.empty() ? nullptr : &project_classes;
    tp.sdk_extern_ids_ptr = &sdk_extern_ids;
    tp.sdk_selectors_ptr = &sdk_selectors;
    tp.sdk_class_selectors_ptr = &sdk_class_selectors;
    tp.sdk_class_ret_class_ptr = &sdk_class_ret_class;
    tp.sdk_ret_class_ptr = &sdk_ret_class;
    tp.sdk_super_ptr = &sdk_super;
    tp.header_index_ptr = header_index.empty() ? nullptr : &header_index;
    tp.header_cache_ptr = header_cache.empty() ? nullptr : &header_cache;
    tp.swift_c_decls = swift_c_decls;
    tp.is_objcxx = inputs[0].ends_with(".mm");
    tp.is_c_source = single_is_c;
    tp.include_dirs = std::move(dirs);
    tp.imported_headers = &imported;
    std::string output;
    if (!tp.run(output)) {
        std::fprintf(stderr, "%s:%u:%u: error: %s\n",
                     inputs[0].c_str(), tp.err.line, tp.err.col, tp.err.msg.c_str());
        return 1;
    }

    if (out_path.empty()) {
        std::fwrite(output.data(), 1, output.size(), stdout);
    } else {
        if (!write_file_all(out_path, output)) {
            std::fprintf(stderr, "objc2ftlc: cannot write '%s'\n", out_path.c_str());
            return 1;
        }
    }
    return 0;
}
