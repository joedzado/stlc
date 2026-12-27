#include "lexer.hpp"

#include <array>
#include <cctype>

namespace swift2ftlc {
namespace {

constexpr std::uint8_t kCharIdentStart = 1;
constexpr std::uint8_t kCharIdentCont = 2;
constexpr std::uint8_t kCharHex = 4;
constexpr std::uint8_t kCharOp = 8;

constexpr std::array<std::uint8_t, 256> make_char_table() {
    std::array<std::uint8_t, 256> t{};
    for (int c = 'a'; c <= 'z'; ++c) t[c] |= kCharIdentStart | kCharIdentCont;
    for (int c = 'A'; c <= 'Z'; ++c) t[c] |= kCharIdentStart | kCharIdentCont;
    for (int c = '0'; c <= '9'; ++c) t[c] |= kCharIdentCont | kCharHex;
    for (int c = 'a'; c <= 'f'; ++c) t[c] |= kCharHex;
    for (int c = 'A'; c <= 'F'; ++c) t[c] |= kCharHex;
    t['_'] |= kCharIdentStart | kCharIdentCont;
    for (int c = 0x80; c < 256; ++c) t[c] |= kCharIdentStart | kCharIdentCont;
    for (unsigned char c : {'/', '=', '-', '+', '*', '%', '!', '<', '>', '&', '|', '^', '~', '.', '?'}) {
        t[c] |= kCharOp;
    }
    return t;
}

inline constexpr auto kCharTable = make_char_table();

inline bool is_ident_start(unsigned char c) { return (kCharTable[c] & kCharIdentStart) != 0; }
inline bool is_ident_cont(unsigned char c) { return (kCharTable[c] & kCharIdentCont) != 0; }
inline bool is_op_char(char c) { return (kCharTable[static_cast<unsigned char>(c)] & kCharOp) != 0; }
inline bool is_hex(char c) { return (kCharTable[static_cast<unsigned char>(c)] & kCharHex) != 0; }

struct InterpFrame {
    int paren_depth = 0;
    bool multiline = false;
    int raw_hashes = 0;
};

struct Lexer {
    const std::string& src;
    std::size_t pos = 0;
    std::uint32_t line = 1;
    std::uint32_t col = 1;
    std::vector<Token> tokens;
    std::vector<std::unique_ptr<std::string>> arena;
    std::vector<InterpFrame> interp_stack;
    std::string error;
    std::uint32_t error_line = 0;

    bool at_end() const { return pos >= src.size(); }
    char peek(std::size_t off = 0) const {
        return (pos + off < src.size()) ? src[pos + off] : '\0';
    }

    char advance() {
        char c = src[pos++];
        if (c == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
        return c;
    }

    void fail(const std::string& msg) {
        if (error.empty()) {
            error = msg;
            error_line = line;
        }
    }

    bool skip_ws_and_comments(bool& saw_newline, bool& saw_space) {
        saw_newline = false;
        saw_space = false;
        while (!at_end()) {
            char c = peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f') {
                saw_space = true;
                advance();
            } else if (c == '\n') {
                saw_newline = true;
                saw_space = true;
                advance();
            } else if (c == '/' && peek(1) == '/') {
                saw_space = true;
                while (!at_end() && peek() != '\n') advance();
            } else if (c == '/' && peek(1) == '*') {
                saw_space = true;
                advance();
                advance();
                int depth = 1;
                while (!at_end() && depth > 0) {
                    if (peek() == '/' && peek(1) == '*') {
                        advance();
                        advance();
                        ++depth;
                    } else if (peek() == '*' && peek(1) == '/') {
                        advance();
                        advance();
                        --depth;
                    } else {
                        if (peek() == '\n') saw_newline = true;
                        advance();
                    }
                }
                if (depth != 0) {
                    fail("unterminated block comment");
                    return false;
                }
            } else {
                break;
            }
        }
        return true;
    }

    bool next_is_space() const {
        if (at_end()) return true;
        char c = peek();
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
               (c == '/' && (peek(1) == '/' || peek(1) == '*'));
    }

    std::string_view intern(std::string s) {
        arena.push_back(std::make_unique<std::string>(std::move(s)));
        return *arena.back();
    }

    void emit(TokenKind k, std::string_view text, std::uint32_t l, std::uint32_t c,
              bool nl, bool sb) {
        Token t;
        t.kind = k;
        t.text = text;
        t.line = l;
        t.col = c;
        t.newline_before = nl;
        t.space_before = sb;
        t.space_after = next_is_space();
        tokens.push_back(t);
    }

    bool match_hashes(int n) const {
        for (int i = 0; i < n; ++i) {
            if (peek(static_cast<std::size_t>(i)) != '#') return false;
        }
        return true;
    }

    void lex_string_body(bool multiline, int raw_hashes) {
        std::uint32_t seg_line = line;
        std::uint32_t seg_col = col;
        std::string seg;

        auto flush_seg = [&]() {
            if (!seg.empty()) {
                emit(TokenKind::StringSegment, intern(std::move(seg)), seg_line, seg_col, false, false);
                seg.clear();
            }
            seg_line = line;
            seg_col = col;
        };

        while (!at_end()) {
            // Check closing delimiter
            if (multiline) {
                if (peek() == '"' && peek(1) == '"' && peek(2) == '"') {
                    bool ok = true;
                    for (int i = 0; i < raw_hashes; ++i) {
                        if (peek(static_cast<std::size_t>(3 + i)) != '#') {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) {
                        flush_seg();
                        std::uint32_t el = line, ec = col;
                        advance();
                        advance();
                        advance();
                        for (int i = 0; i < raw_hashes; ++i) advance();
                        emit(TokenKind::StringEnd, "\"\"\"", el, ec, false, false);
                        return;
                    }
                }
            } else {
                if (peek() == '"') {
                    bool ok = true;
                    for (int i = 0; i < raw_hashes; ++i) {
                        if (peek(static_cast<std::size_t>(1 + i)) != '#') {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) {
                        flush_seg();
                        std::uint32_t el = line, ec = col;
                        advance();
                        for (int i = 0; i < raw_hashes; ++i) advance();
                        emit(TokenKind::StringEnd, "\"", el, ec, false, false);
                        return;
                    }
                }
                if (peek() == '\n') {
                    fail("unterminated string literal");
                    return;
                }
            }

            // Check escape or interpolation: \ followed by raw_hashes '#'s
            if (peek() == '\\') {
                bool hashes_match = true;
                for (int i = 0; i < raw_hashes; ++i) {
                    if (peek(static_cast<std::size_t>(1 + i)) != '#') {
                        hashes_match = false;
                        break;
                    }
                }
                if (hashes_match) {
                    char after = peek(static_cast<std::size_t>(1 + raw_hashes));
                    if (after == '(') {
                        flush_seg();
                        std::uint32_t il = line, ic = col;
                        advance();
                        for (int i = 0; i < raw_hashes; ++i) advance();
                        advance();  // '('
                        emit(TokenKind::InterpStart, "\\(", il, ic, false, false);
                        interp_stack.push_back(InterpFrame{0, multiline, raw_hashes});
                        return;
                    }
                    // Consume escape sequence
                    advance();
                    for (int i = 0; i < raw_hashes; ++i) advance();
                    if (at_end()) break;
                    char esc = advance();
                    switch (esc) {
                        case 'n': seg.push_back('\n'); break;
                        case 'r': seg.push_back('\r'); break;
                        case 't': seg.push_back('\t'); break;
                        case '0': seg.push_back('\0'); break;
                        case '\\': seg.push_back('\\'); break;
                        case '"': seg.push_back('"'); break;
                        case '\'': seg.push_back('\''); break;
                        case 'u': {
                            if (peek() == '{') {
                                advance();
                                std::uint32_t cp = 0;
                                while (!at_end() && peek() != '}') {
                                    char hc = advance();
                                    cp <<= 4;
                                    if (hc >= '0' && hc <= '9') cp |= static_cast<std::uint32_t>(hc - '0');
                                    else if (hc >= 'a' && hc <= 'f') cp |= static_cast<std::uint32_t>(hc - 'a' + 10);
                                    else if (hc >= 'A' && hc <= 'F') cp |= static_cast<std::uint32_t>(hc - 'A' + 10);
                                }
                                if (peek() == '}') advance();
                                if (cp < 0x80) {
                                    seg.push_back(static_cast<char>(cp));
                                } else if (cp < 0x800) {
                                    seg.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                                    seg.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                                } else if (cp < 0x10000) {
                                    seg.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                                    seg.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                                    seg.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                                } else {
                                    seg.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                                    seg.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                                    seg.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                                    seg.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                                }
                            } else {
                                seg.push_back('u');
                            }
                            break;
                        }
                        case '\n':
                            // Multiline line continuation
                            break;
                        case '\r':
                            if (peek() == '\n') advance();
                            break;
                        default:
                            seg.push_back(esc);
                            break;
                    }
                    continue;
                }
            }

            seg.push_back(advance());
        }

        fail("unterminated string literal");
    }

    void lex_number(std::uint32_t tl, std::uint32_t tc, bool nl, bool sb) {
        const std::size_t start = pos;
        bool is_float = false;

        if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
            advance();
            advance();
            while (!at_end() && (is_hex(peek()) || peek() == '_')) advance();
            if (peek() == '.' && is_hex(peek(1))) {
                is_float = true;
                advance();
                while (!at_end() && (is_hex(peek()) || peek() == '_')) advance();
            }
            if (peek() == 'p' || peek() == 'P') {
                is_float = true;
                advance();
                if (peek() == '+' || peek() == '-') advance();
                while (!at_end() && ((peek() >= '0' && peek() <= '9') || peek() == '_')) {
                    advance();
                }
            }
        } else if (peek() == '0' && (peek(1) == 'b' || peek(1) == 'B')) {
            advance();
            advance();
            while (!at_end() && (peek() == '0' || peek() == '1' || peek() == '_')) {
                advance();
            }
        } else if (peek() == '0' && (peek(1) == 'o' || peek(1) == 'O')) {
            advance();
            advance();
            while (!at_end() && ((peek() >= '0' && peek() <= '7') || peek() == '_')) {
                advance();
            }
        } else {
            while (!at_end() && ((peek() >= '0' && peek() <= '9') || peek() == '_')) {
                advance();
            }
            if (peek() == '.' && (peek(1) >= '0' && peek(1) <= '9')) {
                is_float = true;
                advance();
                while (!at_end() && ((peek() >= '0' && peek() <= '9') || peek() == '_')) {
                    advance();
                }
            }
            if (peek() == 'e' || peek() == 'E') {
                is_float = true;
                advance();
                if (peek() == '+' || peek() == '-') advance();
                while (!at_end() && ((peek() >= '0' && peek() <= '9') || peek() == '_')) {
                    advance();
                }
            }
        }

        emit(is_float ? TokenKind::FloatLit : TokenKind::IntLit,
             std::string_view(src.data() + start, pos - start), tl, tc, nl, sb);
    }

    void run() {
        while (!at_end() && error.empty()) {
            bool nl = false;
            bool sb = false;
            if (!skip_ws_and_comments(nl, sb)) break;
            if (at_end()) break;

            const std::uint32_t tl = line;
            const std::uint32_t tc = col;
            const char c = peek();

            // Inside string interpolation: track parens
            if (!interp_stack.empty()) {
                if (c == '(') {
                    ++interp_stack.back().paren_depth;
                    advance();
                    emit(TokenKind::LParen, "(", tl, tc, nl, sb);
                    continue;
                }
                if (c == ')') {
                    if (interp_stack.back().paren_depth == 0) {
                        const auto frame = interp_stack.back();
                        interp_stack.pop_back();
                        advance();
                        emit(TokenKind::InterpEnd, ")", tl, tc, nl, sb);
                        lex_string_body(frame.multiline, frame.raw_hashes);
                        continue;
                    }
                    --interp_stack.back().paren_depth;
                    advance();
                    emit(TokenKind::RParen, ")", tl, tc, nl, sb);
                    continue;
                }
            }

            // Raw string or extended regex literal: #"..."#, #"""..."""#, #/.../#
            if (c == '#') {
                std::size_t h = 0;
                while (peek(h) == '#') ++h;
                if (peek(h) == '"') {
                    const bool multi = (peek(h + 1) == '"' && peek(h + 2) == '"');
                    for (std::size_t i = 0; i < h; ++i) advance();
                    advance();
                    if (multi) {
                        advance();
                        advance();
                        if (peek() == '\r') advance();
                        if (peek() == '\n') advance();
                    }
                    emit(TokenKind::StringStart, multi ? "\"\"\"" : "\"", tl, tc, nl, sb);
                    lex_string_body(multi, static_cast<int>(h));
                    continue;
                }
                if (peek(h) == '/') {
                    for (std::size_t i = 0; i < h; ++i) advance();
                    advance();  // '/'
                    const std::size_t body_start = pos;
                    std::size_t body_end = pos;
                    bool closed = false;
                    while (!at_end()) {
                        if (peek() == '/') {
                            bool ok = true;
                            for (std::size_t i = 0; i < h; ++i) {
                                if (peek(1 + i) != '#') {
                                    ok = false;
                                    break;
                                }
                            }
                            if (ok) {
                                body_end = pos;
                                advance();
                                for (std::size_t i = 0; i < h; ++i) advance();
                                closed = true;
                                break;
                            }
                        }
                        advance();
                    }
                    if (!closed) {
                        fail("unterminated regex literal");
                        break;
                    }
                    emit(TokenKind::RegexLit, std::string_view(src.data() + body_start, body_end - body_start), tl, tc, nl, sb);
                    continue;
                }
                if (h == 1 && is_ident_start(static_cast<unsigned char>(peek(1)))) {
                    const std::size_t start = pos;
                    advance();  // '#'
                    while (!at_end() && is_ident_cont(static_cast<unsigned char>(peek()))) {
                        advance();
                    }
                    emit(TokenKind::PoundIdent, std::string_view(src.data() + start, pos - start), tl, tc, nl, sb);
                    continue;
                }
                advance();
                emit(TokenKind::Operator, "#", tl, tc, nl, sb);
                continue;
            }

            // Regular or multiline string literal
            if (c == '"') {
                const bool multi = (peek(1) == '"' && peek(2) == '"');
                advance();
                if (multi) {
                    advance();
                    advance();
                    if (peek() == '\r') advance();
                    if (peek() == '\n') advance();
                }
                emit(TokenKind::StringStart, multi ? "\"\"\"" : "\"", tl, tc, nl, sb);
                lex_string_body(multi, 0);
                continue;
            }

            // Backticked identifier
            if (c == '`') {
                advance();
                const std::size_t start = pos;
                while (!at_end() && peek() != '`' && peek() != '\n') {
                    advance();
                }
                const std::size_t end = pos;
                if (peek() == '`') advance();
                emit(TokenKind::BacktickIdent, std::string_view(src.data() + start, end - start), tl, tc, nl, sb);
                continue;
            }

            // Dollar identifier ($0, $1, $state)
            if (c == '$') {
                const std::size_t start = pos;
                advance();
                while (!at_end() && is_ident_cont(static_cast<unsigned char>(peek()))) {
                    advance();
                }
                emit(TokenKind::DollarIdent, std::string_view(src.data() + start, pos - start), tl, tc, nl, sb);
                continue;
            }

            // Numbers
            if (c >= '0' && c <= '9') {
                lex_number(tl, tc, nl, sb);
                continue;
            }

            // Identifiers & keywords
            if (is_ident_start(static_cast<unsigned char>(c))) {
                const std::size_t start = pos;
                while (!at_end() && is_ident_cont(static_cast<unsigned char>(peek()))) {
                    advance();
                }
                const std::string_view id(src.data() + start, pos - start);
                if (id == "_") {
                    emit(TokenKind::Underscore, "_", tl, tc, nl, sb);
                } else {
                    emit(TokenKind::Ident, id, tl, tc, nl, sb);
                }
                continue;
            }

            // Single-char delimiters
            switch (c) {
                case '(': advance(); emit(TokenKind::LParen, "(", tl, tc, nl, sb); continue;
                case ')': advance(); emit(TokenKind::RParen, ")", tl, tc, nl, sb); continue;
                case '{': advance(); emit(TokenKind::LBrace, "{", tl, tc, nl, sb); continue;
                case '}': advance(); emit(TokenKind::RBrace, "}", tl, tc, nl, sb); continue;
                case '[': advance(); emit(TokenKind::LBracket, "[", tl, tc, nl, sb); continue;
                case ']': advance(); emit(TokenKind::RBracket, "]", tl, tc, nl, sb); continue;
                case ',': advance(); emit(TokenKind::Comma, ",", tl, tc, nl, sb); continue;
                case ':': advance(); emit(TokenKind::Colon, ":", tl, tc, nl, sb); continue;
                case ';': advance(); emit(TokenKind::Semicolon, ";", tl, tc, nl, sb); continue;
                case '@': advance(); emit(TokenKind::At, "@", tl, tc, nl, sb); continue;
                case '\\': advance(); emit(TokenKind::Backslash, "\\", tl, tc, nl, sb); continue;
                default: break;
            }

            // Dots and range operators
            if (c == '.') {
                if (peek(1) == '.' && peek(2) == '.') {
                    advance(); advance(); advance();
                    emit(TokenKind::Ellipsis, "...", tl, tc, nl, sb);
                } else if (peek(1) == '.' && peek(2) == '<') {
                    advance(); advance(); advance();
                    emit(TokenKind::HalfOpen, "..<", tl, tc, nl, sb);
                } else {
                    advance();
                    emit(TokenKind::Dot, ".", tl, tc, nl, sb);
                }
                continue;
            }

            // Keep ?, !, <, > clean for optionals and generics
            if (c == '?') {
                advance();
                emit(TokenKind::Question, "?", tl, tc, nl, sb);
                continue;
            }
            if (c == '!') {
                if (peek(1) == '=' && peek(2) == '=') {
                    advance(); advance(); advance();
                    emit(TokenKind::Operator, "!==", tl, tc, nl, sb);
                } else if (peek(1) == '=') {
                    advance(); advance();
                    emit(TokenKind::Operator, "!=", tl, tc, nl, sb);
                } else {
                    advance();
                    emit(TokenKind::Bang, "!", tl, tc, nl, sb);
                }
                continue;
            }
            if (c == '<') {
                if (peek(1) == '<' && peek(2) == '=') {
                    advance(); advance(); advance();
                    emit(TokenKind::Operator, "<<=", tl, tc, nl, sb);
                } else if (peek(1) == '=') {
                    advance(); advance();
                    emit(TokenKind::Operator, "<=", tl, tc, nl, sb);
                } else {
                    advance();
                    emit(TokenKind::LAngle, "<", tl, tc, nl, sb);
                }
                continue;
            }
            if (c == '>') {
                if (peek(1) == '>' && peek(2) == '=') {
                    advance(); advance(); advance();
                    emit(TokenKind::Operator, ">>=", tl, tc, nl, sb);
                } else if (peek(1) == '=') {
                    advance(); advance();
                    emit(TokenKind::Operator, ">=", tl, tc, nl, sb);
                } else {
                    advance();
                    emit(TokenKind::RAngle, ">", tl, tc, nl, sb);
                }
                continue;
            }
            if (c == '-' && peek(1) == '>') {
                advance(); advance();
                emit(TokenKind::Arrow, "->", tl, tc, nl, sb);
                continue;
            }
            if (c == '=' && !is_op_char(peek(1))) {
                advance();
                emit(TokenKind::Equal, "=", tl, tc, nl, sb);
                continue;
            }
            if (c == '&' && !is_op_char(peek(1))) {
                advance();
                emit(TokenKind::Amp, "&", tl, tc, nl, sb);
                continue;
            }
            if (c == '|' && !is_op_char(peek(1))) {
                advance();
                emit(TokenKind::Pipe, "|", tl, tc, nl, sb);
                continue;
            }

            // Bare Swift 5.7 regex literal `/pattern/` when in prefix position
            if (c == '/' && peek(1) != '/' && peek(1) != '*' && peek(1) != ' ' &&
                peek(1) != '\t' && peek(1) != '\n' && peek(1) != '=') {
                bool can_be_regex = tokens.empty();
                if (!can_be_regex) {
                    const TokenKind pk = tokens.back().kind;
                    can_be_regex = (pk == TokenKind::Equal || pk == TokenKind::LParen ||
                                    pk == TokenKind::LBracket || pk == TokenKind::LBrace ||
                                    pk == TokenKind::Comma || pk == TokenKind::Colon ||
                                    pk == TokenKind::Semicolon || pk == TokenKind::Arrow ||
                                    pk == TokenKind::Operator || pk == TokenKind::Question ||
                                    pk == TokenKind::Bang || pk == TokenKind::InterpStart ||
                                    (pk == TokenKind::Ident &&
                                     (tokens.back().text == "return" || tokens.back().text == "case" ||
                                      tokens.back().text == "in" || tokens.back().text == "if" ||
                                      tokens.back().text == "guard" || tokens.back().text == "while")));
                }
                if (can_be_regex) {
                    // Check for closing '/' on same line
                    std::size_t k = 1;
                    bool found_end = false;
                    while (pos + k < src.size() && src[pos + k] != '\n') {
                        if (src[pos + k] == '\\' && pos + k + 1 < src.size()) {
                            k += 2;
                            continue;
                        }
                        if (src[pos + k] == '/') {
                            found_end = true;
                            break;
                        }
                        ++k;
                    }
                    if (found_end) {
                        advance();  // opening '/'
                        std::string body;
                        while (!at_end() && peek() != '/') {
                            if (peek() == '\\' && peek(1) != '\0') {
                                body.push_back(advance());
                            }
                            body.push_back(advance());
                        }
                        if (peek() == '/') advance();
                        emit(TokenKind::RegexLit, intern(std::move(body)), tl, tc, nl, sb);
                        continue;
                    }
                }
            }

            // General operator sequence
            if (is_op_char(c)) {
                const std::size_t start = pos;
                while (!at_end() && is_op_char(peek())) {
                    // Don't swallow comment start
                    if (peek() == '/' && (peek(1) == '/' || peek(1) == '*')) break;
                    // Don't swallow ? or ! or . into unrelated operator after initial char
                    if (pos > start && (peek() == '?' || peek() == '!' || peek() == '.')) break;
                    // Don't swallow trailing - into -> or unary -
                    const std::string_view cur_op(src.data() + start, pos - start);
                    if (pos > start && peek() == '-' && cur_op != "&" && cur_op != "-") break;
                    advance();
                }
                emit(TokenKind::Operator, std::string_view(src.data() + start, pos - start), tl, tc, nl, sb);
                continue;
            }

            // Fallback: skip unexpected byte with error
            fail(std::string("unexpected character '") + c + "'");
            break;
        }

        emit(TokenKind::Eof, "", line, col, true, true);
    }
};

}  // namespace

LexResult lex_swift(const std::string& src) {
    Lexer lex{src};
    lex.tokens.reserve(src.size() / 4 + 16);
    lex.run();
    LexResult res;
    res.tokens = std::move(lex.tokens);
    res.arena = std::move(lex.arena);
    res.error = std::move(lex.error);
    res.error_line = lex.error_line;
    return res;
}

}  // namespace swift2ftlc
