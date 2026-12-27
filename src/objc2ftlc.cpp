// objc2ftlc — General-purpose Objective-C / Objective-C++ -> C++23 transpiler for FTLC.
// Supports --parse-only (fast corpus validation) and -o <out.cpp> (transpilation).

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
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

            // Objective-C @ constructs
            if (c == '@') {
                advance();
                char n = peek();
                if (n == '"') {
                    skip_quoted('"', tok_line, tok_col);
                    out.push_back({TokKind::AtString, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (n == '(') {
                    advance();
                    out.push_back({TokKind::AtLParen, trivia_start, tok_off, 2, tok_line, tok_col});
                } else if (n == '[') {
                    advance();
                    out.push_back({TokKind::AtLBracket, trivia_start, tok_off, 2, tok_line, tok_col});
                } else if (n == '{') {
                    advance();
                    out.push_back({TokKind::AtLBrace, trivia_start, tok_off, 2, tok_line, tok_col});
                } else if (n == '\'') {
                    skip_quoted('\'', tok_line, tok_col);
                    out.push_back({TokKind::AtNumber, trivia_start, tok_off, static_cast<std::uint32_t>(pos - tok_off), tok_line, tok_col});
                } else if (std::isdigit(static_cast<unsigned char>(n)) ||
                           ((n == '-' || n == '+') && std::isdigit(static_cast<unsigned char>(peek(1))))) {
                    if (n == '-' || n == '+') advance();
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
    {"CoreFoundation", "fw/CoreFoundation.hpp", "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"},
    {"Foundation", "fw/Foundation.hpp", "/System/Library/Frameworks/Foundation.framework/Foundation"},
    {"CoreGraphics", "fw/CoreGraphics.hpp", "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"},
    {"CoreText", "fw/CoreText.hpp", "/System/Library/Frameworks/CoreText.framework/CoreText"},
    {"ImageIO", "fw/ImageIO.hpp", "/System/Library/Frameworks/ImageIO.framework/ImageIO"},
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
           s == "__nullable" || s == "__null_unspecified";
}

bool is_non_receiver_keyword(std::string_view s) {
    return s == "return" || s == "throw" || s == "case" || s == "else" ||
           s == "do" || s == "new" || s == "delete" || s == "sizeof" ||
           s == "alignof" || s == "typeof" || s == "__typeof__" ||
           s == "const" || s == "volatile" || s == "restrict" || s == "static" ||
           s == "unsigned" || s == "signed" || s == "long" || s == "short" ||
           s == "struct" || s == "class" || s == "enum" || s == "union" ||
           s == "typename" || s == "and" || s == "or" || s == "not" ||
           s == "xor" || s == "bitand" || s == "bitor" || s == "compl" ||
           s == "not_eq" || s == "co_await" || s == "co_return" || s == "co_yield";
}

bool read_file_all(const std::string& path, std::string& out);

struct Transpiler {
    std::string_view src;
    const std::vector<Token>& toks;
    Error err;
    std::unordered_set<std::string> emitted_fw_headers;
    std::vector<std::string> required_frameworks;
    std::unordered_set<std::string> required_fw_set;
    std::unordered_set<std::string> declared_classes;
    bool parse_only = false;
    bool has_err = false;
    bool needs_runtime = false;
    std::unordered_map<std::string, std::string> selector_ret_types = {
        {"UTF8String", "const char*"},
        {"count", "unsigned long"},
        {"length", "unsigned long"},
        {"intValue", "int"},
        {"integerValue", "long"},
        {"doubleValue", "double"},
        {"boolValue", "signed char"},
    };
    std::vector<std::string> include_dirs;
    std::unordered_set<std::string>* imported_headers = nullptr;
    std::unordered_set<std::string> objc_id_vars;

    std::string normalize_objc_type(const std::string& raw) const {
        std::string s;
        for (char c : raw) {
            if (c != ' ' && c != '\t') s += c;
        }
        if (s.empty() || s == "void") return "void";
        if (s == "id" || s == "instancetype" || s == "::ftlc_objc::id") return "::ftlc_objc::id";
        if (s == "NSInteger") return "long";
        if (s == "NSUInteger") return "unsigned long";
        if (s == "BOOL") return "signed char";
        if (s == "CGFloat") return "double";
        if (s == "constchar*" || s == "char*") return raw;
        if (!s.empty() && s.back() == '*') {
            std::string base = s.substr(0, s.size() - 1);
            if (base.starts_with("NS") || base.starts_with("UI") || base.starts_with("VZ") ||
                declared_classes.contains(base)) {
                return "::ftlc_objc::id";
            }
        }
        return raw;
    }

    std::string lookup_sel_ret(const std::string& sel) const {
        auto it = selector_ret_types.find(sel);
        if (it != selector_ret_types.end()) return it->second;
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
        if (declared_classes.contains(std::string(name))) return true;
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
        for (std::size_t i = open_idx + 1; i < toks.size(); ++i) {
            TokKind k = toks[i].kind;
            if (k == TokKind::Eof) return toks.size();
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

        // Case A: keyword selector `[recv key:arg ...]`
        if (first_colon < close_idx) {
            // Check for token before colon
            if (first_colon == open_idx + 1) return res;  // `[:...]` no receiver
            if (toks[first_colon - 1].kind == TokKind::Ident) {
                // Must have at least 1 token before the keyword ident as receiver
                if (first_colon - 1 <= open_idx + 1) return res;
                res.is_msg = true;
                res.recv_end = first_colon - 1;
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
                can_end_recv = !is_non_receiver_keyword(text(close_idx - 2));
            } else if (prev_k == TokKind::RBracket || prev_k == TokKind::RParen ||
                       prev_k == TokKind::RBrace || prev_k == TokKind::AtString ||
                       prev_k == TokKind::AtNumber || prev_k == TokKind::String) {
                can_end_recv = true;
            } else if (prev_k == TokKind::AtIdent) {
                std::string_view at = text(close_idx - 2);
                can_end_recv = (at == "@YES" || at == "@NO");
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
        // Check for #import
        std::size_t p = 1;  // skip '#'
        while (p < raw.size() && (raw[p] == ' ' || raw[p] == '\t')) ++p;
        if (raw.substr(p, 6) == "import" && p + 6 < raw.size() &&
            (raw[p + 6] == ' ' || raw[p + 6] == '\t' || raw[p + 6] == '<' || raw[p + 6] == '"')) {
            p += 6;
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
                        std::string hdr_src;
                        std::string resolved;
                        for (const auto& dir : include_dirs) {
                            std::string cand = dir.empty() ? rel : (dir + "/" + rel);
                            if (read_file_all(cand, hdr_src)) {
                                resolved = cand;
                                break;
                            }
                        }
                        if (!resolved.empty() &&
                            (hdr_src.contains("@interface") ||
                             hdr_src.contains("@protocol") ||
                             hdr_src.contains("@property") ||
                             hdr_src.contains("@class"))) {
                            if (!imported_headers || imported_headers->insert(resolved).second) {
                                Lexer hlex{hdr_src};
                                std::vector<Token> htoks;
                                if (hlex.tokenize(htoks)) {
                                    Transpiler htp{hdr_src, htoks, {}, emitted_fw_headers, required_frameworks,
                                                   required_fw_set, declared_classes, false, false, needs_runtime,
                                                   selector_ret_types, include_dirs, imported_headers};
                                    std::string hbody;
                                    htp.lower_range(0, htoks.size(), hbody, false);
                                    if (!htp.has_err) {
                                        emitted_fw_headers = std::move(htp.emitted_fw_headers);
                                        required_frameworks = std::move(htp.required_frameworks);
                                        required_fw_set = std::move(htp.required_fw_set);
                                        declared_classes = std::move(htp.declared_classes);
                                        selector_ret_types = std::move(htp.selector_ret_types);
                                        needs_runtime = needs_runtime || htp.needs_runtime;
                                        out += hbody;
                                        return;
                                    }
                                }
                            } else {
                                return;
                            }
                        }
                    }
                    out += "#include ";
                    out += raw.substr(p);
                }
                return;
            }
        }
        if (!parse_only) out += raw;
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
            i = lower_bracket(i, close, out);
        } else if (k == TokKind::AtString || k == TokKind::AtNumber || k == TokKind::AtLParen ||
                   k == TokKind::AtLBracket || k == TokKind::AtLBrace || k == TokKind::AtIdent) {
            i = lower_at(i, limit, out);
        } else if (k == TokKind::Ident && text(i) == "CFSTR" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
            i = lower_cfstr(i, limit, out);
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

        if (!parse_only) out += '(';
        lower_range(open_idx + 1, close_idx, out, true);
        if (!parse_only) {
            out += trivia(close_idx);
            out += ')';
        }
        return close_idx + 1;
    }

    // Lower Objective-C message send or C/C++ `[...]`.
    std::size_t lower_bracket(std::size_t open_idx, std::size_t close_idx, std::string& out) {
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

        // Lower receiver
        std::string recv_str;
        if (ma.recv_end == open_idx + 2 && toks[open_idx + 1].kind == TokKind::Ident) {
            std::string_view rname = text(open_idx + 1);
            if (rname == "super") {
                recv_str = "self";
            } else if (is_class_receiver(rname)) {
                recv_str = "FTLC_CLASS(\"";
                recv_str += rname;
                recv_str += "\")";
            } else {
                recv_str = std::string(rname);
            }
        } else {
            lower_range(open_idx + 1, ma.recv_end, recv_str, false);
        }

        // Unary message send `[recv sel]`
        if (!ma.has_keywords) {
            std::string_view sel_name = text(ma.recv_end);
            if (!parse_only) {
                std::string ret_ty = lookup_sel_ret(std::string(sel_name));
                out += "::ftlc_objc::msg_send<";
                out += ret_ty;
                out += ">(";
                out += recv_str;
                out += ", FTLC_SEL(\"";
                out += sel_name;
                out += "\"))";
            }
            return close_idx + 1;
        }

        // Keyword message send `[recv k1:a1 k2:a2 ... (, varargs...)]`
        std::string selector;
        std::vector<std::string> args;

        std::size_t cur = ma.recv_end;
        while (cur < close_idx && !has_err) {
            if (toks[cur].kind == TokKind::Ident && cur + 1 < close_idx && toks[cur + 1].kind == TokKind::Colon) {
                selector += text(cur);
                selector += ':';
                cur += 2;
            } else if (toks[cur].kind == TokKind::Colon) {
                selector += ':';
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

                if (k == TokKind::Question) {
                    ++ternary_depth;
                } else if (k == TokKind::Colon) {
                    if (ternary_depth > 0) {
                        --ternary_depth;
                    } else {
                        if (j > cur && toks[j - 1].kind == TokKind::Ident) {
                            arg_end = j - 1;
                            next_kw = j - 1;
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
            std::string ret_ty = lookup_sel_ret(selector);
            const bool is_varargs = (selector == "stringWithFormat:" ||
                                     selector == "localizedStringWithFormat:" ||
                                     selector == "initWithFormat:" ||
                                     selector == "appendFormat:");
            out += is_varargs ? "::ftlc_objc::msg_send_varargs<" : "::ftlc_objc::msg_send<";
            out += ret_ty;
            out += ">(";
            out += recv_str;
            out += ", FTLC_SEL(\"";
            out += selector;
            out += "\")";
            for (const auto& a : args) {
                out += ", ";
                out += a;
            }
            out += ')';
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

        // Parse LHS: either `var` (existing variable) or `Type var`
        std::string lhs_decl;
        std::string lhs_var;
        bool is_decl = (in_idx - (lp + 1) > 1);
        if (is_decl) {
            for (std::size_t j = lp + 1; j < in_idx; ++j) {
                if (toks[j].kind == TokKind::Ident && is_objc_qualifier(text(j))) continue;
                if (toks[j].kind == TokKind::LT) {
                    std::size_t gt = find_matching_angle(j);
                    if (gt < in_idx) { j = gt; continue; }
                }
                if (!lhs_decl.empty()) lhs_decl += ' ';
                lhs_decl += text(j);
            }
            // Type is everything before last ident
            std::string lhs_type;
            std::size_t var_idx = in_idx - 1;
            for (std::size_t j = lp + 1; j < var_idx; ++j) {
                if (toks[j].kind == TokKind::Ident && is_objc_qualifier(text(j))) continue;
                if (toks[j].kind == TokKind::LT) {
                    std::size_t gt = find_matching_angle(j);
                    if (gt < var_idx) { j = gt; continue; }
                }
                if (!lhs_type.empty()) lhs_type += ' ';
                lhs_type += text(j);
            }
            lhs_var = std::string(text(var_idx));
            if (!parse_only) {
                out += "for (::ftlc_objc::id _ftlc_enum = ::ftlc_objc::msg_send<::ftlc_objc::id>(";
                out += rhs;
                out += ", FTLC_SEL(\"objectEnumerator\")), _ftlc_item = nullptr; "
                       "(_ftlc_item = ::ftlc_objc::msg_send<::ftlc_objc::id>(_ftlc_enum, FTLC_SEL(\"nextObject\"))) != nullptr; ) ";
            }
            // Emit body with injected variable binding
            std::size_t body_start = rp + 1;
            if (body_start < limit && toks[body_start].kind == TokKind::LBrace) {
                std::size_t body_end = find_matching(body_start);
                if (body_end >= limit) {
                    fail(body_start, "unmatched '{' in for-in loop");
                    return limit;
                }
                if (!parse_only) {
                    out += "{ ";
                    out += lhs_type;
                    out += ' ';
                    out += lhs_var;
                    out += " = static_cast<";
                    out += lhs_type;
                    out += ">(_ftlc_item);";
                }
                lower_range(body_start + 1, body_end, out, true);
                if (!parse_only) {
                    out += trivia(body_end);
                    out += '}';
                }
                return body_end + 1;
            }
            // Single-statement body
            if (!parse_only) {
                out += "{ ";
                out += lhs_type;
                out += ' ';
                out += lhs_var;
                out += " = static_cast<";
                out += lhs_type;
                out += ">(_ftlc_item); ";
            }
            std::size_t next = lower_single_stmt(body_start, limit, out);
            if (!parse_only) out += " }";
            return next;
        } else {
            lhs_var = std::string(text(lp + 1));
            if (!parse_only) {
                out += "for (::ftlc_objc::id _ftlc_enum = ::ftlc_objc::msg_send<::ftlc_objc::id>(";
                out += rhs;
                out += ", FTLC_SEL(\"objectEnumerator\")), _ftlc_item = nullptr; "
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
            if (close >= limit) {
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

        // Capture class/protocol name and optional superclass
        std::string cls_name;
        std::string super_name = "NSObject";
        if (i < limit && toks[i].kind == TokKind::Ident) {
            cls_name = std::string(text(i));
            if (kind == "@interface" || kind == "@implementation") {
                declared_classes.insert(cls_name);
            }
            ++i;
            if (i + 1 < limit && toks[i].kind == TokKind::Colon && toks[i + 1].kind == TokKind::Ident) {
                super_name = std::string(text(i + 1));
            }
        }

        // Skip header up to body (superclass, category, generics, protocol list, optional ivar `{ ... }`)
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
                // ivar block
                std::size_t close = find_matching(i);
                if (close >= limit) {
                    fail(i, "unmatched '{' in " + std::string(kind) + " ivar block");
                    return limit;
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
                if (gt < limit) { i = gt + 1; continue; }
            }
            // Stop header if we hit a newline-separated declaration like `typedef` or `#` or `;`
            if (k == TokKind::Preproc || k == TokKind::Semi) break;
            ++i;
        }

        if (!parse_only && (kind == "@interface" || kind == "@protocol") && !cls_name.empty()) {
            out += "using ";
            out += cls_name;
            out += " = void;\n";
        }

        struct ImplMethod {
            bool is_class = false;
            bool is_void = false;
            std::string sel;
            std::string fn_name;
            std::vector<std::string> param_types;
        };
        std::vector<ImplMethod> impl_methods;

        // Parse body until `@end`
        bool found_end = false;
        while (i < limit && !has_err) {
            TokKind k = toks[i].kind;
            if (k == TokKind::AtIdent && text(i) == "@end") {
                found_end = true;
                ++i;
                break;
            }
            if (k == TokKind::Preproc) {
                if (!parse_only) {
                    out += trivia(i);
                    emit_preproc(i, out);
                }
                ++i;
                continue;
            }
            if (k == TokKind::AtIdent) {
                std::string_view directive = text(i);
                if (directive == "@property") {
                    ++i;
                    if (i < limit && toks[i].kind == TokKind::LParen) {
                        std::size_t close = find_matching(i);
                        if (close >= limit) { fail(i, "unmatched '(' in @property"); return limit; }
                        i = close + 1;
                    }
                    // Consume until `;`
                    while (i < limit && toks[i].kind != TokKind::Semi) {
                        if (toks[i].kind == TokKind::LParen || toks[i].kind == TokKind::LBracket || toks[i].kind == TokKind::LBrace) {
                            std::size_t close = find_matching(i);
                            if (close >= limit) { fail(i, "unmatched delimiter in @property"); return limit; }
                            i = close + 1;
                        } else {
                            ++i;
                        }
                    }
                    if (i < limit && toks[i].kind == TokKind::Semi) ++i;
                    continue;
                }
                if (directive == "@synthesize" || directive == "@dynamic") {
                    ++i;
                    while (i < limit && toks[i].kind != TokKind::Semi) ++i;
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
                for (std::size_t t = ret_open + 1; t < ret_close; ++t) {
                    std::string_view tt = text(t);
                    if (toks[t].kind == TokKind::Ident && (is_objc_qualifier(tt) || tt == "oneway" || tt == "IBAction")) continue;
                    if (tt == "instancetype") tt = "::ftlc_objc::id";
                    if (!ret_type.empty()) ret_type += ' ';
                    ret_type += tt;
                }
                if (ret_type.empty()) ret_type = "void";
                ret_type = normalize_objc_type(ret_type);

                std::size_t m = ret_close + 1;
                std::string m_sel;
                std::string m_sel_real;
                std::vector<std::pair<std::string, std::string>> m_params;
                while (m < limit && toks[m].kind != TokKind::Semi && toks[m].kind != TokKind::LBrace) {
                    if (toks[m].kind == TokKind::Ident) {
                        std::string_view part = text(m);
                        if (m + 1 < limit && toks[m + 1].kind == TokKind::Colon) {
                            m_sel += part;
                            m_sel += '_';
                            m_sel_real += part;
                            m_sel_real += ':';
                            m += 2;
                            std::string ptype = "::ftlc_objc::id";
                            if (m < limit && toks[m].kind == TokKind::LParen) {
                                std::size_t pc = find_matching(m);
                                if (pc >= limit) { fail(m, "unmatched '(' in method parameter"); return limit; }
                                ptype.clear();
                                for (std::size_t t = m + 1; t < pc; ++t) {
                                    std::string_view tt = text(t);
                                    if (toks[t].kind == TokKind::Ident && is_objc_qualifier(tt)) continue;
                                    if (tt == "instancetype") tt = "::ftlc_objc::id";
                                    if (!ptype.empty()) ptype += ' ';
                                    ptype += tt;
                                }
                                ptype = normalize_objc_type(ptype);
                                m = pc + 1;
                            }
                            std::string pname = "_arg";
                            if (m < limit && toks[m].kind == TokKind::Ident) {
                                pname = std::string(text(m));
                                ++m;
                            }
                            m_params.emplace_back(std::move(ptype), std::move(pname));
                        } else if (m_sel.empty()) {
                            m_sel = std::string(part);
                            m_sel_real = std::string(part);
                            ++m;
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
                        if (m < limit && toks[m].kind == TokKind::LParen) {
                            std::size_t pc = find_matching(m);
                            if (pc >= limit) { fail(m, "unmatched '(' in unnamed method parameter"); return limit; }
                            m = pc + 1;
                        }
                        if (m < limit && toks[m].kind == TokKind::Ident) ++m;
                    } else {
                        ++m;
                    }
                }

                if (!m_sel_real.empty()) {
                    selector_ret_types[m_sel_real] = ret_type;
                }

                if (m < limit && toks[m].kind == TokKind::LBrace) {
                    std::size_t body_close = find_matching(m);
                    if (body_close >= limit) {
                        fail(m, "unmatched '{' in method body");
                        return limit;
                    }
                    std::string fn_name = (cls_name.empty() ? std::string("ObjC") : cls_name) + "_" +
                                          (m_sel.empty() ? std::string("method") : m_sel);
                    auto saved_id_vars = objc_id_vars;
                    if (!parse_only) {
                        needs_runtime = true;
                        out += "\nextern \"C\" __attribute__((noinline)) ";
                        out += ret_type;
                        out += ' ';
                        out += fn_name;
                        out += "(::ftlc_objc::id self, ::ftlc_objc::SEL _cmd";
                        for (const auto& [pt, pn] : m_params) {
                            out += ", ";
                            out += pt;
                            out += ' ';
                            out += pn;
                            if (pt == "::ftlc_objc::id") objc_id_vars.insert(pn);
                        }
                        out += ") {";
                    }
                    lower_range(m + 1, body_close, out, true);
                    objc_id_vars = std::move(saved_id_vars);
                    if (!parse_only) {
                        out += trivia(body_close);
                        out += "}\n";
                        if (kind == "@implementation" && !cls_name.empty() && !m_sel_real.empty()) {
                            std::vector<std::string> pts;
                            for (const auto& [pt, pn] : m_params) pts.push_back(pt);
                            impl_methods.push_back(ImplMethod{is_class_method, ret_type == "void", m_sel_real, fn_name, std::move(pts)});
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

            // Any other C/C++ item inside @interface/@implementation (functions, typedefs, statics, etc.)
            i = lower_one(i, limit, out, true);
        }

        if (!found_end && !has_err) {
            fail(start, "missing @end for " + std::string(kind));
        }
        if (!parse_only && !has_err && kind == "@implementation" && !cls_name.empty()) {
            needs_runtime = true;
            for (const auto& im : impl_methods) {
                out += im.is_void ? "\nFTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "\nFTLC_NATIVE_PTR_CALL(__ftlc_np_";
                out += im.fn_name;
                out += ", ";
                out += im.fn_name;
                out += "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
                for (const auto& pt : im.param_types) {
                    if (pt == "::ftlc_objc::id" || pt.ends_with("*")) {
                        out += ", reinterpret_cast<";
                        out += pt;
                        out += ">(_v)";
                    } else {
                        out += ", static_cast<";
                        out += pt;
                        out += ">(_v)";
                    }
                }
                out += "))\n";
            }
            out += "\nstatic const int __ftlc_objc_reg_";
            out += cls_name;
            out += "_init = []() -> int {\n    ::ftlc_objc::Class _c = ::ftlc_objc::allocate_class(\"";
            out += cls_name;
            out += "\", \"";
            out += super_name;
            out += "\");\n";
            for (const auto& im : impl_methods) {
                out += im.is_class ? "    ::ftlc_objc::add_class_method(_c, \""
                                   : "    ::ftlc_objc::add_method(_c, \"";
                out += im.sel;
                out += "\", __ftlc_np_";
                out += im.fn_name;
                out += "());\n";
            }
            out += "    ::ftlc_objc::register_class(_c);\n    return 1;\n}();\n";
        }
        return i;
    }

    // Lower `@...` tokens
    std::size_t lower_at(std::size_t i, std::size_t limit, std::string& out) {
        TokKind k = toks[i].kind;
        if (k == TokKind::AtString) {
            needs_runtime = true;
            std::string combined;
            // Strip leading '@'
            combined += text(i).substr(1);
            std::size_t j = i + 1;
            // Handle adjacent string literal concatenation: @"a" @"b" or @"a" "b"
            while (j < limit) {
                if (toks[j].kind == TokKind::AtString) {
                    combined += ' ';
                    combined += text(j).substr(1);
                    ++j;
                } else if (toks[j].kind == TokKind::String) {
                    combined += ' ';
                    combined += text(j);
                    ++j;
                } else {
                    break;
                }
            }
            if (!parse_only) {
                out += "::ftlc_objc::ns_string(";
                out += combined;
                out += ')';
            }
            return j;
        }

        if (k == TokKind::AtNumber) {
            needs_runtime = true;
            if (!parse_only) {
                out += "::ftlc_objc::ns_number(";
                out += text(i).substr(1);
                out += ')';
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
            if (!parse_only) out += "::ftlc_objc::ns_number(";
            lower_range(i + 1, close, out, false);
            if (!parse_only) out += ')';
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
                out += "::ftlc_objc::ns_array(";
                for (std::size_t idx = 0; idx < elems.size(); ++idx) {
                    if (idx > 0) out += ", ";
                    out += elems[idx];
                }
                out += ')';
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
                out += "::ftlc_objc::ns_dict(";
                for (std::size_t idx = 0; idx < pairs.size(); ++idx) {
                    if (idx > 0) out += ", ";
                    out += pairs[idx].first;
                    out += ", ";
                    out += pairs[idx].second;
                }
                out += ')';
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
            if (kw == "@YES") {
                needs_runtime = true;
                if (!parse_only) out += "::ftlc_objc::ns_number(true)";
                return i + 1;
            }
            if (kw == "@NO") {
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
                        if (!parse_only) {
                            out += "using ";
                            out += cname;
                            out += " = void; ";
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
            }
        }
        out += text(i);
    }

    std::size_t lower_one(std::size_t i, std::size_t limit, std::string& out, bool emit_trivia) {
        if (emit_trivia && !parse_only) out += trivia(i);
        TokKind k = toks[i].kind;

        if (k == TokKind::Preproc) {
            emit_preproc(i, out);
            return i + 1;
        }
        if (k == TokKind::AtString || k == TokKind::AtNumber || k == TokKind::AtLParen ||
            k == TokKind::AtLBracket || k == TokKind::AtLBrace || k == TokKind::AtIdent) {
            return lower_at(i, limit, out);
        }
        if (!parse_only && k == TokKind::Caret && i + 1 < limit && toks[i + 1].kind == TokKind::LBrace) {
            std::size_t close = find_matching(i + 1);
            if (close < limit) {
                out += "[&]() {";
                lower_range(i + 2, close, out, true);
                out += trivia(close);
                out += '}';
                return close + 1;
            }
        }
        if (k == TokKind::Ident) {
            std::string_view s = text(i);
            if (!parse_only && objc_id_vars.contains(std::string(s)) &&
                i + 2 < limit && toks[i + 1].kind == TokKind::Dot && toks[i + 2].kind == TokKind::Ident) {
                std::string prop(text(i + 2));
                needs_runtime = true;
                out += "::ftlc_objc::msg_send<";
                out += lookup_sel_ret(prop);
                out += ">(";
                out += s;
                out += ", FTLC_SEL(\"";
                out += prop;
                out += "\"))";
                return i + 3;
            }
            if (s == "CFSTR" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                return lower_cfstr(i, limit, out);
            }
            if (s == "for" && i + 1 < limit && toks[i + 1].kind == TokKind::LParen) {
                return lower_for(i, limit, out);
            }
            // Strip ObjC lightweight generic / protocol angle brackets on ObjC types: `NSArray<NSString*>*`, `id<Proto>`
            if (!parse_only && (s == "id" || is_known_apple_prefix(s)) &&
                i + 1 < limit && toks[i + 1].kind == TokKind::LT) {
                std::size_t gt = find_matching_angle(i + 1);
                if (gt < limit) {
                    out += (s == "id") ? "::ftlc_objc::id" : s;
                    return gt + 1;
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
            return lower_bracket(i, close, out);
        }
        if (k == TokKind::LBrace) {
            std::size_t close = find_matching(i);
            if (close >= limit) {
                fail(i, "unmatched '{'");
                return limit;
            }
            if (!parse_only) out += '{';
            lower_range(i + 1, close, out, true);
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

    bool run(std::string& final_out) {
        std::string body;
        if (!parse_only) body.reserve(src.size() + 256);

        std::size_t end = toks.empty() ? 0 : toks.size() - 1;  // exclude Eof
        lower_range(0, end, body, true);
        if (!parse_only && !toks.empty()) {
            body += trivia(end);
        }
        if (has_err) return false;

        if (!parse_only) {
            final_out.clear();
            final_out.reserve(body.size() + 256);
            final_out += "// Generated by objc2ftlc\n";
            if (!required_frameworks.empty()) {
                final_out += "// ftlc-objc-frameworks:";
                for (const auto& fw : required_frameworks) {
                    final_out += ' ';
                    final_out += fw;
                }
                final_out += '\n';
            }
            if (needs_runtime && !emitted_fw_headers.contains("fw/Foundation.hpp")) {
                final_out += "#include \"ftlc_objc.hpp\"\n";
            }
            final_out += body;
        }
        return true;
    }
};

bool read_file_all(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool write_file_all(const std::string& path, const std::string& data) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    return out.good();
}

}  // namespace

int main(int argc, char** argv) {
    bool parse_only = false;
    bool quiet = false;
    std::string out_path;
    std::vector<std::string> include_dirs;
    std::vector<std::string> inputs;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--parse-only") {
            parse_only = true;
        } else if (arg == "--quiet" || arg == "-q") {
            quiet = true;
        } else if (arg == "-o" && i + 1 < argc) {
            out_path = argv[++i];
        } else if (arg == "-I" && i + 1 < argc) {
            include_dirs.emplace_back(argv[++i]);
        } else if (arg.size() > 2 && arg.starts_with("-I")) {
            include_dirs.emplace_back(arg.substr(2));
        } else if (arg == "-h" || arg == "--help") {
            std::fprintf(stderr, "Usage: objc2ftlc [--parse-only] [-q] [-I dir] [-o out.cpp] <input.m|.mm> ...\n");
            return 0;
        } else {
            inputs.emplace_back(arg);
        }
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
            Transpiler tp{src, toks, {}, {}, {}, {}, {}, true, false, false};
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

    Transpiler tp{src, toks, {}, {}, {}, {}, {}, false, false, false};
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
