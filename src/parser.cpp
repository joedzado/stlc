#include "parser.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace swift2ftlc {
namespace {

bool is_decl_modifier(std::string_view s) {
    static const std::unordered_set<std::string_view> kMods = {
        "open", "public", "package", "internal", "fileprivate", "private",
        "static", "class", "final", "override", "mutating", "nonmutating",
        "convenience", "required", "lazy", "weak", "unowned", "nonisolated",
        "isolated", "indirect", "prefix", "infix", "postfix", "optional",
        "dynamic", "distributed", "consuming", "borrowing", "sending", "async",
        "__consuming", "__owned", "__shared", "nonobjc", "objc", "rethrows",
    };
    return kMods.contains(s);
}

bool is_decl_keyword(std::string_view s) {
    static const std::unordered_set<std::string_view> kKw = {
        "import", "struct", "class", "actor", "enum", "protocol", "extension",
        "func", "init", "deinit", "subscript", "var", "let", "typealias",
        "associatedtype", "operator", "precedencegroup", "macro", "case",
    };
    return kKw.contains(s);
}

bool is_stmt_keyword(std::string_view s) {
    static const std::unordered_set<std::string_view> kKw = {
        "if", "guard", "for", "while", "repeat", "switch", "do", "defer",
        "return", "throw", "break", "continue", "fallthrough",
    };
    return kKw.contains(s);
}

struct Parser {
    const std::vector<Token>& toks;
    std::size_t pos = 0;
    std::vector<ParseError> errors;

    const Token& peek(std::size_t off = 0) const {
        const std::size_t idx = pos + off;
        if (idx >= toks.size()) return toks.back();
        return toks[idx];
    }

    const Token& prev() const {
        return pos > 0 ? toks[pos - 1] : toks[0];
    }

    bool at_end() const { return peek().kind == TokenKind::Eof; }

    const Token& advance() {
        const Token& t = peek();
        if (pos + 1 < toks.size()) ++pos;
        return t;
    }

    bool match(TokenKind k) {
        if (peek().kind == k) {
            advance();
            return true;
        }
        return false;
    }

    bool match_kw(const char* kw) {
        if (peek().is_kw(kw)) {
            advance();
            return true;
        }
        return false;
    }

    void add_error(const std::string& cat, const std::string& msg) {
        if (errors.size() < 8) {
            errors.push_back(ParseError{peek().line, peek().col, msg, cat});
        }
    }

    bool expect(TokenKind k, const char* what) {
        if (match(k)) return true;
        add_error(std::string("expected ") + what,
                  std::string("expected ") + what + ", got '" + std::string(peek().text) + "'");
        return false;
    }

    void skip_semicolons() {
        while (match(TokenKind::Semicolon)) {}
    }

    // Consume a balanced (...) or [...] or {...}
    void skip_balanced(TokenKind open_k, TokenKind close_k) {
        if (!match(open_k)) return;
        int depth = 1;
        while (!at_end() && depth > 0) {
            if (peek().kind == open_k) ++depth;
            else if (peek().kind == close_k) --depth;
            advance();
        }
    }

    std::string parse_ident_name() {
        if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent ||
            peek().kind == TokenKind::Underscore) {
            return std::string(advance().text);
        }
        return "";
    }

    std::string parse_member_name() {
        const Token& t = peek();
        if (t.kind == TokenKind::Ident || t.kind == TokenKind::BacktickIdent ||
            t.kind == TokenKind::IntLit || t.kind == TokenKind::Underscore ||
            t.kind == TokenKind::DollarIdent) {
            return std::string(advance().text);
        }
        return "";
    }

    // Parse @attr or @attr(...)
    std::vector<Attribute> parse_attributes() {
        std::vector<Attribute> attrs;
        while (match(TokenKind::At)) {
            Attribute a;
            a.name = parse_ident_name();
            while (match(TokenKind::Dot)) {
                a.name += ".";
                a.name += parse_ident_name();
            }
            if (peek().kind == TokenKind::LParen && !peek().space_before &&
                a.name != "escaping" && a.name != "Sendable" && a.name != "autoclosure" &&
                a.name != "MainActor" && a.name != "noescape" && a.name != "unchecked") {
                std::size_t start = pos;
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
                for (std::size_t i = start; i < pos; ++i) a.raw_args += toks[i].text;
            }
            attrs.push_back(std::move(a));
        }
        return attrs;
    }

    // Parse declaration modifiers (public, private(set), static, nonisolated(unsafe), etc.)
    std::vector<std::string> parse_modifiers() {
        std::vector<std::string> mods;
        while (peek().kind == TokenKind::Ident && is_decl_modifier(peek().text)) {
            // Disambiguate `class Foo` (type decl) vs `class func` / `class var`
            if (peek().text == "class") {
                const Token& nxt = peek(1);
                if (!nxt.is_kw("func") && !nxt.is_kw("var") && !nxt.is_kw("let") &&
                    !nxt.is_kw("subscript") && !is_decl_modifier(nxt.text)) {
                    break;
                }
            }
            if (peek().text == "actor") break;
            // Disambiguate `optional` only when followed by another modifier or decl kw
            if (peek().text == "optional") {
                const Token& nxt = peek(1);
                if (!is_decl_modifier(nxt.text) && !is_decl_keyword(nxt.text)) break;
            }
            std::string m(advance().text);
            if ((m == "private" || m == "fileprivate" || m == "internal" ||
                 m == "public" || m == "package" || m == "open" ||
                 m == "unowned" || m == "nonisolated") &&
                peek().kind == TokenKind::LParen && !peek().space_before) {
                m += "(";
                advance();
                while (!at_end() && peek().kind != TokenKind::RParen) {
                    m += advance().text;
                }
                if (match(TokenKind::RParen)) m += ")";
            }
            mods.push_back(std::move(m));
        }
        return mods;
    }

    // ======================== TYPES ========================

    TypeRefPtr parse_type() {
        // Attributes on type: @Sendable, @escaping, @autoclosure, @MainActor
        auto type_attrs = parse_attributes();
        bool is_escaping = false;
        for (const auto& a : type_attrs) {
            if (a.name == "escaping") is_escaping = true;
        }

        bool is_inout = false;
        if (match_kw("inout")) is_inout = true;
        while (match_kw("isolated") || match_kw("sending") || match_kw("consuming") ||
               match_kw("borrowing") || match_kw("repeat") || match_kw("each") ||
               match_kw("nonisolated") || match_kw("__owned") || match_kw("__shared") ||
               match_kw("__consuming")) {
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
            }
        }

        TypeRefPtr t = parse_type_composition();
        if (!t) return nullptr;
        if (is_inout) t->is_inout = true;

        // Function type: T [async] [throws[(E)]] -> R
        bool fn_async = false;
        bool fn_throws = false;
        std::size_t save = pos;
        if (match_kw("async")) fn_async = true;
        if (match_kw("throws") || match_kw("rethrows")) {
            fn_throws = true;
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
            }
        }
        if (match(TokenKind::Arrow)) {
            auto fn = std::make_unique<TypeRef>();
            fn->kind = TypeRef::Kind::Function;
            fn->is_async = fn_async;
            fn->is_throws = fn_throws;
            fn->is_escaping = is_escaping;
            if (t->kind == TypeRef::Kind::Tuple) {
                fn->args = std::move(t->args);
            } else {
                fn->args.push_back(std::move(t));
            }
            fn->value_type = parse_type();
            return fn;
        }
        pos = save;
        if (is_escaping) t->is_escaping = true;
        return t;
    }

    TypeRefPtr parse_type_composition() {
        auto first = parse_type_postfix();
        if (!first) return nullptr;
        if (peek().kind != TokenKind::Amp) return first;
        auto comp = std::make_unique<TypeRef>();
        comp->kind = TypeRef::Kind::Composition;
        comp->args.push_back(std::move(first));
        while (match(TokenKind::Amp)) {
            auto next = parse_type_postfix();
            if (next) comp->args.push_back(std::move(next));
        }
        return comp;
    }

    TypeRefPtr parse_type_postfix() {
        auto t = parse_type_primary();
        if (!t) return nullptr;
        while (!at_end()) {
            if (peek().kind == TokenKind::Question && !peek().space_before) {
                advance();
                auto opt = std::make_unique<TypeRef>();
                opt->kind = TypeRef::Kind::Optional;
                opt->inner = std::move(t);
                t = std::move(opt);
            } else if (peek().kind == TokenKind::Bang && !peek().space_before) {
                advance();
                auto iuo = std::make_unique<TypeRef>();
                iuo->kind = TypeRef::Kind::ImplicitOpt;
                iuo->inner = std::move(t);
                t = std::move(iuo);
            } else if (peek().kind == TokenKind::Dot &&
                       (peek(1).is_kw("Type") || peek(1).is_kw("Protocol"))) {
                advance();
                auto meta = std::make_unique<TypeRef>();
                meta->kind = TypeRef::Kind::Metatype;
                meta->name = advance().text;
                meta->inner = std::move(t);
                t = std::move(meta);
            } else if (peek().kind == TokenKind::Dot && peek(1).kind == TokenKind::Ident) {
                advance();
                auto nested = std::make_unique<TypeRef>();
                nested->kind = TypeRef::Kind::Named;
                nested->name = t->name + "." + std::string(advance().text);
                nested->args = std::move(t->args);
                if (peek().kind == TokenKind::LAngle && !peek().space_before) {
                    parse_generic_arg_list(nested->args);
                }
                t = std::move(nested);
            } else {
                break;
            }
        }
        return t;
    }

    void parse_generic_arg_list(std::vector<TypeRefPtr>& out) {
        if (!match(TokenKind::LAngle)) return;
        while (!at_end() && peek().kind != TokenKind::RAngle) {
            const std::size_t before = pos;
            auto arg = parse_type();
            if (arg) out.push_back(std::move(arg));
            if (!match(TokenKind::Comma)) {
                if (pos == before) advance();
                break;
            }
        }
        match(TokenKind::RAngle);
    }

    TypeRefPtr parse_type_primary() {
        // any P / some P
        if (peek().is_kw("any") || peek().is_kw("some")) {
            auto ex = std::make_unique<TypeRef>();
            ex->kind = TypeRef::Kind::Existential;
            ex->name = advance().text;
            ex->inner = parse_type_composition();
            return ex;
        }

        // ~Copyable / ~Escapable
        if (peek().is_op("~")) {
            advance();
            auto inner = parse_type_primary();
            if (inner) inner->name = "~" + inner->name;
            return inner;
        }

        // [T] or [K: V]
        if (match(TokenKind::LBracket)) {
            auto first = parse_type();
            if (match(TokenKind::Colon)) {
                auto dict = std::make_unique<TypeRef>();
                dict->kind = TypeRef::Kind::Dict;
                dict->inner = std::move(first);
                dict->value_type = parse_type();
                expect(TokenKind::RBracket, "']'");
                return dict;
            }
            auto arr = std::make_unique<TypeRef>();
            arr->kind = TypeRef::Kind::Array;
            arr->inner = std::move(first);
            expect(TokenKind::RBracket, "']'");
            return arr;
        }

        // Tuple or parenthesized type
        if (match(TokenKind::LParen)) {
            auto tup = std::make_unique<TypeRef>();
            tup->kind = TypeRef::Kind::Tuple;
            if (!match(TokenKind::RParen)) {
                while (!at_end() && peek().kind != TokenKind::RParen) {
                    const std::size_t before = pos;
                    std::string label;
                    if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::Underscore) &&
                        peek(1).kind == TokenKind::Colon) {
                        label = advance().text;
                        advance();  // ':'
                    } else if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::Underscore) &&
                               (peek(1).kind == TokenKind::Ident || peek(1).kind == TokenKind::Underscore) &&
                               peek(2).kind == TokenKind::Colon) {
                        label = advance().text;
                        advance();  // internal name
                        advance();  // ':'
                    }
                    auto elem = parse_type();
                    if (elem) {
                        if (match(TokenKind::Ellipsis)) elem->is_variadic = true;
                        tup->args.push_back(std::move(elem));
                        tup->labels.push_back(std::move(label));
                    }
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        break;
                    }
                }
                expect(TokenKind::RParen, "')'");
            }
            return tup;
        }

        // Named type (including qualified A.B<T>)
        if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent ||
            peek().kind == TokenKind::Underscore) {
            auto named = std::make_unique<TypeRef>();
            named->kind = TypeRef::Kind::Named;
            named->name = advance().text;
            if (peek().kind == TokenKind::LAngle && !peek().newline_before) {
                parse_generic_arg_list(named->args);
            }
            while (peek().kind == TokenKind::Dot &&
                   peek(1).kind == TokenKind::Ident &&
                   !peek(1).is_kw("Type") && !peek(1).is_kw("Protocol")) {
                advance();
                named->name += ".";
                named->name += advance().text;
                if (peek().kind == TokenKind::LAngle && !peek().space_before) {
                    parse_generic_arg_list(named->args);
                }
            }
            return named;
        }

        add_error("type", "expected type, got '" + std::string(peek().text) + "'");
        return nullptr;
    }

    // ======================== GENERICS & WHERE ========================

    std::vector<GenericParam> parse_generic_params() {
        std::vector<GenericParam> params;
        if (!match(TokenKind::LAngle)) return params;
        while (!at_end() && peek().kind != TokenKind::RAngle) {
            const std::size_t before = pos;
            if (match_kw("each")) {}
            GenericParam gp;
            gp.name = parse_ident_name();
            if (match(TokenKind::Colon)) {
                gp.constraint = parse_type();
            }
            params.push_back(std::move(gp));
            if (!match(TokenKind::Comma)) {
                if (pos == before) advance();
                break;
            }
        }
        expect(TokenKind::RAngle, "'>'");
        return params;
    }

    void parse_where_clause(std::vector<std::pair<std::string, TypeRefPtr>>* out_eq = nullptr) {
        if (!match_kw("where")) return;
        while (!at_end()) {
            auto lhs = parse_type();
            if (match(TokenKind::Colon)) {
                parse_type();
            } else if (peek().is_op("==")) {
                advance();
                auto rhs = parse_type();
                if (out_eq && lhs && rhs && !lhs->name.empty()) {
                    out_eq->emplace_back(lhs->name, std::move(rhs));
                }
            }
            if (!match(TokenKind::Comma)) break;
        }
    }

    // ======================== PARAMETERS ========================

    std::vector<Param> parse_param_list() {
        std::vector<Param> params;
        expect(TokenKind::LParen, "'('");
        while (!at_end() && peek().kind != TokenKind::RParen) {
            const std::size_t before = pos;
            parse_attributes();
            Param p;
            // Label + optional internal name before ':'
            std::string first = parse_ident_name();
            if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent ||
                peek().kind == TokenKind::Underscore) {
                p.label = std::move(first);
                p.name = parse_ident_name();
            } else {
                p.label = first;
                p.name = first;
            }
            if (match(TokenKind::Colon)) {
                p.type = parse_type();
                if (p.type && p.type->is_inout) p.is_inout = true;
                if (match(TokenKind::Ellipsis)) p.is_variadic = true;
            }
            if (match(TokenKind::Equal)) {
                p.default_val = parse_expr(true);
            }
            params.push_back(std::move(p));
            if (!match(TokenKind::Comma)) {
                if (pos == before) advance();
                break;
            }
        }
        expect(TokenKind::RParen, "')'");
        return params;
    }

    // ======================== DECLARATIONS ========================

    DeclPtr parse_decl() {
        skip_semicolons();
        if (at_end()) return nullptr;

        if (peek().is_pound("#if")) {
            return parse_if_config_decl();
        }
        if (peek().kind == TokenKind::PoundIdent) {
            return parse_macro_expansion_decl();
        }

        const std::uint32_t start_line = peek().line;
        auto attrs = parse_attributes();
        if (!attrs.empty() && (peek().is_pound("#endif") || peek().is_pound("#else") || peek().is_pound("#elseif"))) {
            return nullptr;
        }
        auto mods = parse_modifiers();

        if (peek().is_kw("import")) return parse_import_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("struct") || peek().is_kw("class") || peek().is_kw("actor") ||
            peek().is_kw("enum") || peek().is_kw("protocol") || peek().is_kw("extension")) {
            return parse_type_decl(std::move(attrs), std::move(mods));
        }
        if (peek().is_kw("func")) return parse_func_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("init")) return parse_init_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("deinit")) return parse_deinit_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("subscript")) return parse_subscript_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("var") || peek().is_kw("let")) {
            return parse_var_decl(std::move(attrs), std::move(mods));
        }
        if (peek().is_kw("case")) return parse_enum_case_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("typealias")) return parse_typealias_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("associatedtype")) return parse_associatedtype_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("operator")) return parse_operator_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("precedencegroup")) return parse_precedencegroup_decl(std::move(attrs), std::move(mods));
        if (peek().is_kw("macro")) return parse_macro_decl(std::move(attrs), std::move(mods));

        // If we had attributes/modifiers but no decl keyword, report error
        if (!attrs.empty() || !mods.empty()) {
            add_error("decl", "unexpected token '" + std::string(peek().text) + "' after attributes/modifiers");
            auto d = std::make_unique<Decl>();
            d->line = start_line;
            return d;
        }
        return nullptr;
    }

    DeclPtr parse_import_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Import;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'import'
        // Optional import kind: struct, class, func, var, let, enum, protocol, typealias
        if (peek().is_kw("struct") || peek().is_kw("class") || peek().is_kw("func") ||
            peek().is_kw("var") || peek().is_kw("let") || peek().is_kw("enum") ||
            peek().is_kw("protocol") || peek().is_kw("typealias")) {
            advance();
        }
        d->name = parse_ident_name();
        while (match(TokenKind::Dot)) {
            d->name += ".";
            d->name += parse_ident_name();
        }
        return d;
    }

    DeclPtr parse_type_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        for (const auto& m : d->modifiers) {
            if (m == "indirect") d->is_indirect = true;
        }
        const std::string_view kw = advance().text;
        if (kw == "struct") d->kind = Decl::Kind::Struct;
        else if (kw == "class") d->kind = Decl::Kind::Class;
        else if (kw == "actor") d->kind = Decl::Kind::Actor;
        else if (kw == "enum") d->kind = Decl::Kind::Enum;
        else if (kw == "protocol") d->kind = Decl::Kind::Protocol;
        else d->kind = Decl::Kind::Extension;

        if (d->kind == Decl::Kind::Extension) {
            auto ext_ty = parse_type();
            if (ext_ty) d->name = ext_ty->name;
        } else {
            d->name = parse_ident_name();
            if (peek().kind == TokenKind::LAngle) {
                d->generic_params = parse_generic_params();
            }
        }

        if (match(TokenKind::Colon)) {
            while (!at_end() && peek().kind != TokenKind::LBrace && !peek().is_kw("where")) {
                auto inh = parse_type();
                if (inh) {
                    if (inh->kind == TypeRef::Kind::Composition) {
                        for (auto& part : inh->args) {
                            if (part) d->inheritance.push_back(std::move(part));
                        }
                    } else {
                        d->inheritance.push_back(std::move(inh));
                    }
                }
                if (!match(TokenKind::Comma)) break;
            }
        }

        parse_where_clause(&d->where_eq);

        if (expect(TokenKind::LBrace, "'{'")) {
            while (!at_end() && peek().kind != TokenKind::RBrace) {
                skip_semicolons();
                if (peek().kind == TokenKind::RBrace) break;
                const std::size_t before = pos;
                auto mem = parse_decl();
                if (mem) {
                    d->members.push_back(std::move(mem));
                } else {
                    add_error("member", "unexpected token '" + std::string(peek().text) + "' in type body");
                    if (pos == before) advance();
                }
            }
            expect(TokenKind::RBrace, "'}'");
        }
        return d;
    }

    void apply_member_modifiers(Decl& d) {
        for (const auto& m : d.modifiers) {
            if (m == "static") d.is_static = true;
            else if (m == "class") { d.is_static = true; d.is_class_member = true; }
            else if (m == "mutating") d.is_mutating = true;
            else if (m == "indirect") d.is_indirect = true;
        }
    }

    DeclPtr parse_func_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Func;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        apply_member_modifiers(*d);
        advance();  // 'func'

        // Function name can be identifier or operator
        bool opened_generic = false;
        if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) {
            d->name = advance().text;
        } else if (peek().kind == TokenKind::Operator || peek().kind == TokenKind::Equal ||
                   peek().kind == TokenKind::LAngle || peek().kind == TokenKind::RAngle ||
                   peek().kind == TokenKind::Amp || peek().kind == TokenKind::Pipe ||
                   peek().kind == TokenKind::Bang || peek().kind == TokenKind::Question ||
                   peek().kind == TokenKind::Ellipsis || peek().kind == TokenKind::HalfOpen) {
            d->name = advance().text;
            // Combine adjacent operator chars (e.g. <<, >>, ??)
            while (!at_end() && !peek().space_before &&
                   (peek().kind == TokenKind::LAngle || peek().kind == TokenKind::RAngle ||
                    peek().kind == TokenKind::Question || peek().kind == TokenKind::Equal ||
                    peek().kind == TokenKind::Operator)) {
                if (peek().kind == TokenKind::LAngle && peek(1).kind == TokenKind::Ident) break;
                d->name += advance().text;
            }
            if (d->name.size() > 1 && d->name.back() == '<' && peek().kind == TokenKind::Ident && !peek().space_before) {
                d->name.pop_back();
                opened_generic = true;
            }
        }

        if (opened_generic) {
            while (!at_end() && peek().kind != TokenKind::RAngle) {
                GenericParam gp;
                gp.name = parse_ident_name();
                if (match(TokenKind::Colon)) gp.constraint = parse_type();
                if (!gp.name.empty()) d->generic_params.push_back(std::move(gp));
                if (!match(TokenKind::Comma)) break;
            }
            expect(TokenKind::RAngle, "expected '>'");
        } else if (peek().kind == TokenKind::LAngle) {
            d->generic_params = parse_generic_params();
        }
        d->params = parse_param_list();

        if (match_kw("async")) d->is_async = true;
        if (match_kw("throws") || match_kw("rethrows")) {
            d->is_throws = true;
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
            }
        }
        if (match(TokenKind::Arrow)) {
            d->ret_type = parse_type();
        }
        parse_where_clause();

        if (peek().kind == TokenKind::LBrace) {
            d->has_body = true;
            d->body = parse_block_stmts();
        }
        return d;
    }

    DeclPtr parse_init_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Init;
        d->line = peek().line;
        d->name = "init";
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        apply_member_modifiers(*d);
        advance();  // 'init'
        if (match(TokenKind::Question)) d->failable = "?";
        else if (match(TokenKind::Bang)) d->failable = "!";
        if (peek().kind == TokenKind::LAngle) d->generic_params = parse_generic_params();
        d->params = parse_param_list();
        if (match_kw("async")) d->is_async = true;
        if (match_kw("throws") || match_kw("rethrows")) {
            d->is_throws = true;
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
            }
        }
        parse_where_clause();
        if (peek().kind == TokenKind::LBrace) {
            d->has_body = true;
            d->body = parse_block_stmts();
        }
        return d;
    }

    DeclPtr parse_deinit_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Deinit;
        d->line = peek().line;
        d->name = "deinit";
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'deinit'
        if (peek().kind == TokenKind::LBrace) {
            d->has_body = true;
            d->body = parse_block_stmts();
        }
        return d;
    }

    void parse_accessor_block(VarBinding& b) {
        if (!expect(TokenKind::LBrace, "'{'")) return;
        // Check if explicit accessors (get / set / willSet / didSet / _read / _modify / init)
        auto is_accessor_start = [&]() -> bool {
            std::size_t i = 0;
            while (peek(i).kind == TokenKind::At) {
                ++i;
                if (peek(i).kind == TokenKind::Ident) ++i;
                if (peek(i).kind == TokenKind::LParen) {
                    int dep = 1;
                    ++i;
                    while (peek(i).kind != TokenKind::Eof && dep > 0) {
                        if (peek(i).kind == TokenKind::LParen) ++dep;
                        else if (peek(i).kind == TokenKind::RParen) --dep;
                        ++i;
                    }
                }
            }
            while (peek(i).is_kw("mutating") || peek(i).is_kw("nonmutating") ||
                   peek(i).is_kw("borrowing") || peek(i).is_kw("consuming")) {
                ++i;
            }
            const Token& kw = peek(i);
            if (!(kw.is_kw("get") || kw.is_kw("set") || kw.is_kw("willSet") ||
                  kw.is_kw("didSet") || kw.is_kw("_read") || kw.is_kw("_modify") ||
                  kw.is_kw("read") || kw.is_kw("modify") || kw.is_kw("unsafeAddress") ||
                  kw.is_kw("unsafeMutableAddress") || kw.is_kw("init"))) {
                return false;
            }
            const Token& after = peek(i + 1);
            return after.kind == TokenKind::LBrace || after.kind == TokenKind::LParen ||
                   after.is_kw("async") || after.is_kw("throws") ||
                   after.is_kw("set") || after.kind == TokenKind::RBrace;
        };

        if (is_accessor_start()) {
            while (!at_end() && peek().kind != TokenKind::RBrace) {
                const std::size_t before = pos;
                parse_attributes();
                while (match_kw("mutating") || match_kw("nonmutating") ||
                       match_kw("borrowing") || match_kw("consuming")) {}
                std::string acc = parse_ident_name();
                std::string param_name;
                if (match(TokenKind::LParen)) {
                    param_name = parse_ident_name();
                    expect(TokenKind::RParen, "')'");
                }
                match_kw("async");
                if (match_kw("throws")) {
                    if (peek().kind == TokenKind::LParen && !peek().space_before) {
                        skip_balanced(TokenKind::LParen, TokenKind::RParen);
                    }
                }
                if (peek().kind == TokenKind::LBrace) {
                    auto body = parse_block_stmts();
                    if (acc == "get") {
                        b.has_getter = true;
                        b.getter_body = std::move(body);
                    } else if (acc == "set") {
                        b.has_setter = true;
                        b.setter_param = param_name.empty() ? "newValue" : param_name;
                        b.setter_body = std::move(body);
                    }
                } else {
                    if (acc == "get") b.has_getter = true;
                    else if (acc == "set") b.has_setter = true;
                }
                skip_semicolons();
                if (pos == before) {
                    add_error("accessor", "unexpected token '" + std::string(peek().text) + "' in accessor block");
                    advance();
                }
            }
            expect(TokenKind::RBrace, "'}'");
        } else {
            // Implicit getter block
            b.has_getter = true;
            while (!at_end() && peek().kind != TokenKind::RBrace) {
                skip_semicolons();
                if (peek().kind == TokenKind::RBrace) break;
                const std::size_t before = pos;
                auto s = parse_stmt();
                if (s) b.getter_body.push_back(std::move(s));
                if (pos == before) advance();
            }
            expect(TokenKind::RBrace, "'}'");
        }
    }

    DeclPtr parse_subscript_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Subscript;
        d->line = peek().line;
        d->name = "subscript";
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        apply_member_modifiers(*d);
        advance();  // 'subscript'
        if (peek().kind == TokenKind::LAngle) d->generic_params = parse_generic_params();
        d->params = parse_param_list();
        if (match(TokenKind::Arrow)) d->ret_type = parse_type();
        parse_where_clause();
        if (peek().kind == TokenKind::LBrace) {
            VarBinding b;
            parse_accessor_block(b);
            d->has_body = true;
            d->bindings.push_back(std::move(b));
        }
        return d;
    }

    std::string parse_pattern_name() {
        if (match(TokenKind::LParen)) {
            std::string s = "(";
            while (!at_end() && peek().kind != TokenKind::RParen) {
                const std::size_t before = pos;
                if (peek().is_kw("let") || peek().is_kw("var")) advance();
                std::string elem = parse_pattern_name();
                if (match(TokenKind::Colon)) {
                    elem = parse_pattern_name();
                }
                s += elem;
                if (match(TokenKind::Comma)) s += ", ";
                else if (pos == before) advance();
            }
            expect(TokenKind::RParen, "')'");
            s += ")";
            return s;
        }
        return parse_ident_name();
    }

    DeclPtr parse_var_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Var;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        apply_member_modifiers(*d);
        d->is_let = (advance().text == "let");

        while (!at_end()) {
            VarBinding b;
            b.name = parse_pattern_name();
            if (match(TokenKind::Colon)) {
                b.type = parse_type();
            }
            if (match(TokenKind::Equal)) {
                b.init = parse_expr(true);
            }
            if (peek().kind == TokenKind::LBrace) {
                parse_accessor_block(b);
            }
            d->bindings.push_back(std::move(b));
            if (!match(TokenKind::Comma)) break;
        }
        return d;
    }

    DeclPtr parse_enum_case_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::EnumCase;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        apply_member_modifiers(*d);
        advance();  // 'case'
        while (!at_end()) {
            EnumCaseItem item;
            item.name = parse_ident_name();
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                // Associated values: (Type, label: Type)
                advance();
                while (!at_end() && peek().kind != TokenKind::RParen) {
                    const std::size_t before = pos;
                    Param p;
                    if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::Underscore) &&
                        peek(1).kind == TokenKind::Colon) {
                        p.label = advance().text;
                        p.name = p.label;
                        advance();
                    } else if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::Underscore) &&
                               (peek(1).kind == TokenKind::Ident || peek(1).kind == TokenKind::Underscore) &&
                               peek(2).kind == TokenKind::Colon) {
                        p.label = advance().text;
                        p.name = advance().text;
                        advance();
                    }
                    p.type = parse_type();
                    if (match(TokenKind::Equal)) p.default_val = parse_expr(true);
                    item.associated.push_back(std::move(p));
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        break;
                    }
                }
                expect(TokenKind::RParen, "')'");
            }
            if (match(TokenKind::Equal)) {
                item.raw_value = parse_expr(true);
            }
            d->enum_cases.push_back(std::move(item));
            if (!match(TokenKind::Comma)) break;
        }
        return d;
    }

    DeclPtr parse_typealias_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::TypeAlias;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'typealias'
        d->name = parse_ident_name();
        if (peek().kind == TokenKind::LAngle) d->generic_params = parse_generic_params();
        if (match(TokenKind::Equal)) d->ret_type = parse_type();
        parse_where_clause();
        return d;
    }

    DeclPtr parse_associatedtype_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::AssociatedType;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'associatedtype'
        d->name = parse_ident_name();
        if (match(TokenKind::Colon)) d->inheritance.push_back(parse_type());
        if (match(TokenKind::Equal)) d->ret_type = parse_type();
        parse_where_clause();
        return d;
    }

    DeclPtr parse_operator_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Operator;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'operator'
        if (!at_end()) d->name = advance().text;
        if (match(TokenKind::Colon)) parse_ident_name();
        return d;
    }

    DeclPtr parse_precedencegroup_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::PrecedenceGroup;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'precedencegroup'
        d->name = parse_ident_name();
        if (peek().kind == TokenKind::LBrace) skip_balanced(TokenKind::LBrace, TokenKind::RBrace);
        return d;
    }

    DeclPtr parse_macro_decl(std::vector<Attribute> attrs, std::vector<std::string> mods) {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::Macro;
        d->line = peek().line;
        d->attrs = std::move(attrs);
        d->modifiers = std::move(mods);
        advance();  // 'macro'
        d->name = parse_ident_name();
        if (peek().kind == TokenKind::LAngle) d->generic_params = parse_generic_params();
        if (peek().kind == TokenKind::LParen) d->params = parse_param_list();
        if (match(TokenKind::Arrow)) d->ret_type = parse_type();
        if (match(TokenKind::Equal)) parse_expr(true);
        return d;
    }

    DeclPtr parse_macro_expansion_decl() {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::MacroExpansion;
        d->line = peek().line;
        d->name = advance().text;
        if (peek().kind == TokenKind::LParen) skip_balanced(TokenKind::LParen, TokenKind::RParen);
        if (peek().kind == TokenKind::LBrace) skip_balanced(TokenKind::LBrace, TokenKind::RBrace);
        return d;
    }

    std::string parse_line_condition() {
        std::string cond;
        const std::uint32_t ln = peek().line;
        while (!at_end() && peek().line == ln) {
            if (!cond.empty()) cond += " ";
            cond += advance().text;
        }
        return cond;
    }

    DeclPtr parse_if_config_decl() {
        auto d = std::make_unique<Decl>();
        d->kind = Decl::Kind::IfConfig;
        d->line = peek().line;
        advance();  // '#if'

        IfConfigBranch cur;
        cur.condition = parse_line_condition();
        while (!at_end()) {
            if (peek().is_pound("#elseif")) {
                d->if_config_branches.push_back(std::move(cur));
                cur = IfConfigBranch{};
                advance();
                cur.condition = parse_line_condition();
                continue;
            }
            if (peek().is_pound("#else")) {
                d->if_config_branches.push_back(std::move(cur));
                cur = IfConfigBranch{};
                advance();
                continue;
            }
            if (peek().is_pound("#endif")) {
                d->if_config_branches.push_back(std::move(cur));
                advance();
                return d;
            }
            skip_semicolons();
            if (peek().is_pound("#elseif") || peek().is_pound("#else") || peek().is_pound("#endif")) {
                continue;
            }
            const std::size_t before = pos;
            auto mem = parse_decl();
            if (mem) cur.decls.push_back(std::move(mem));
            else if (pos == before) {
                // Might be top-level stmt inside #if
                auto st = parse_stmt();
                if (st) cur.stmts.push_back(std::move(st));
                else if (pos == before) advance();
            }
        }
        d->if_config_branches.push_back(std::move(cur));
        return d;
    }

    // ======================== STATEMENTS ========================

    std::vector<StmtPtr> parse_block_stmts() {
        std::vector<StmtPtr> stmts;
        if (!expect(TokenKind::LBrace, "'{'")) return stmts;
        while (!at_end() && peek().kind != TokenKind::RBrace) {
            skip_semicolons();
            if (peek().kind == TokenKind::RBrace) break;
            const std::size_t before = pos;
            auto s = parse_stmt();
            if (s) {
                stmts.push_back(std::move(s));
            } else {
                add_error("stmt", "unexpected token '" + std::string(peek().text) + "' in block");
            }
            if (pos == before) advance();
        }
        expect(TokenKind::RBrace, "'}'");
        return stmts;
    }

    std::vector<ConditionItem> parse_condition_list() {
        std::vector<ConditionItem> items;
        while (!at_end()) {
            ConditionItem item;
            if (peek().is_kw("let") || peek().is_kw("var")) {
                item.kind = ConditionItem::Kind::OptionalBinding;
                item.is_let = (advance().text == "let");
                item.binding_name = parse_pattern_name();
                if (match(TokenKind::Colon)) item.binding_type = parse_type();
                if (match(TokenKind::Equal)) {
                    item.expr = parse_expr(false);
                } else {
                    // Swift 5.7 SE-0345 shorthand: `if let x` === `if let x = x`
                    auto id = std::make_unique<Expr>();
                    id->kind = Expr::Kind::Ident;
                    id->text = item.binding_name;
                    item.expr = std::move(id);
                }
            } else if (peek().is_kw("case")) {
                item.kind = ConditionItem::Kind::CaseBinding;
                advance();
                // Parse pattern expression up to '=', collecting bound variable names
                bool outer_bind = false;
                bool next_is_bind = false;
                int paren_depth = 0;
                bool after_dot = false;
                std::string inner_case;
                std::size_t inner_arg_idx = 0;
                while (!at_end() && peek().kind != TokenKind::Equal &&
                       peek().kind != TokenKind::LBrace && !peek().is_kw("else")) {
                    const Token& tk = peek();
                    if (tk.is_kw("let") || tk.is_kw("var")) {
                        if (paren_depth == 0) outer_bind = true;
                        else next_is_bind = true;
                        after_dot = false;
                    } else if (tk.kind == TokenKind::LParen) {
                        ++paren_depth;
                        if (paren_depth == 2) inner_arg_idx = 0;
                        after_dot = false;
                    } else if (tk.kind == TokenKind::RParen) {
                        if (paren_depth > 0) --paren_depth;
                        after_dot = false;
                    } else if (tk.kind == TokenKind::Comma) {
                        if (paren_depth == 2) ++inner_arg_idx;
                        after_dot = false;
                    } else if (tk.kind == TokenKind::Dot) {
                        after_dot = true;
                    } else if (tk.kind == TokenKind::Ident && after_dot) {
                        if (paren_depth == 0) item.case_name = std::string(tk.text);
                        else if (paren_depth == 1) inner_case = std::string(tk.text);
                        after_dot = false;
                    } else if (tk.kind == TokenKind::Underscore && !after_dot) {
                        if (paren_depth == 1 && peek(1).kind != TokenKind::Colon) {
                            item.case_bindings.push_back("_");
                        }
                        next_is_bind = false;
                    } else if (tk.kind == TokenKind::Ident && !after_dot) {
                        if (tk.text == "_") {
                            if (paren_depth == 1 && peek(1).kind != TokenKind::Colon) {
                                item.case_bindings.push_back("_");
                            }
                            next_is_bind = false;
                        } else if (next_is_bind || (outer_bind && paren_depth > 0) ||
                                   (outer_bind && paren_depth == 0 && peek(1).kind == TokenKind::Equal)) {
                            // Skip parameter label if followed by ':'
                            if (peek(1).kind != TokenKind::Colon) {
                                std::string bstr = std::string(tk.text);
                                if (peek(1).kind == TokenKind::Question) bstr += "?";
                                if (paren_depth >= 2 && !inner_case.empty()) {
                                    item.case_bindings.push_back("@" + inner_case + "@" + std::to_string(inner_arg_idx) + "@" + bstr);
                                } else {
                                    item.case_bindings.push_back(bstr);
                                }
                            }
                            next_is_bind = false;
                        }
                    } else {
                        after_dot = false;
                    }
                    advance();
                }
                if (match(TokenKind::Equal)) {
                    item.expr = parse_expr(false);
                }
            } else if (peek().is_pound("#available") || peek().is_pound("#unavailable")) {
                item.kind = ConditionItem::Kind::Availability;
                advance();
                if (peek().kind == TokenKind::LParen) skip_balanced(TokenKind::LParen, TokenKind::RParen);
            } else {
                item.kind = ConditionItem::Kind::Expr;
                item.expr = parse_expr(false);
            }
            items.push_back(std::move(item));
            if (!match(TokenKind::Comma)) break;
        }
        return items;
    }

    StmtPtr parse_stmt() {
        skip_semicolons();
        if (at_end() || peek().kind == TokenKind::RBrace) return nullptr;

        // #if inside statement block
        if (peek().is_pound("#if")) return parse_if_config_stmt();

        // Labeled statement: `outer: for ...` / `outer: while ...` / `outer: if ...` / `outer: switch ...` / `outer: do ...`
        if (peek().kind == TokenKind::Ident && peek(1).kind == TokenKind::Colon &&
            (peek(2).is_kw("for") || peek(2).is_kw("while") || peek(2).is_kw("repeat") ||
             peek(2).is_kw("if") || peek(2).is_kw("switch") || peek(2).is_kw("do"))) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Labeled;
            s->line = peek().line;
            s->label = advance().text;
            advance();  // ':'
            s->sub_stmt = parse_stmt();
            return s;
        }

        if (peek().is_kw("return")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Return;
            s->line = peek().line;
            advance();
            if (!at_end() && !peek().newline_before && peek().kind != TokenKind::RBrace &&
                peek().kind != TokenKind::Semicolon && !peek().is_pound("#else") &&
                !peek().is_pound("#elseif") && !peek().is_pound("#endif")) {
                s->expr = parse_expr(true);
            }
            return s;
        }

        if (peek().is_kw("throw")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Throw;
            s->line = peek().line;
            advance();
            s->expr = parse_expr(true);
            return s;
        }

        if (peek().is_kw("break")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Break;
            s->line = peek().line;
            advance();
            if (!at_end() && !peek().newline_before && peek().kind == TokenKind::Ident) {
                s->label = advance().text;
            }
            return s;
        }

        if (peek().is_kw("continue")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Continue;
            s->line = peek().line;
            advance();
            if (!at_end() && !peek().newline_before && peek().kind == TokenKind::Ident) {
                s->label = advance().text;
            }
            return s;
        }

        if (peek().is_kw("fallthrough")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Fallthrough;
            s->line = peek().line;
            advance();
            return s;
        }

        if (peek().is_kw("defer")) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Defer;
            s->line = peek().line;
            advance();
            s->stmts = parse_block_stmts();
            return s;
        }

        if (peek().is_kw("if")) return parse_if_stmt();
        if (peek().is_kw("guard")) return parse_guard_stmt();
        if (peek().is_kw("for")) return parse_for_stmt();
        if (peek().is_kw("while")) return parse_while_stmt();
        if (peek().is_kw("repeat")) return parse_repeat_stmt();
        if (peek().is_kw("switch")) return parse_switch_stmt();
        if (peek().is_kw("do")) return parse_do_stmt();

        // Local declaration (var, let, func, struct, enum, class, typealias, etc.)
        if (looks_like_local_decl()) {
            auto s = std::make_unique<Stmt>();
            s->kind = Stmt::Kind::Decl;
            s->line = peek().line;
            s->decl = parse_decl();
            return s;
        }

        if (peek().kind == TokenKind::At) {
            parse_attributes();
            if (peek().is_pound("#endif") || peek().is_pound("#else") || peek().is_pound("#elseif")) return nullptr;
        }

        // Expression statement
        auto e = parse_expr(true);
        if (!e) return nullptr;
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::Expr;
        s->line = e->line;
        s->expr = std::move(e);
        return s;
    }

    bool looks_like_local_decl() const {
        std::size_t i = 0;
        while (peek(i).kind == TokenKind::At) {
            ++i;
            if (peek(i).kind == TokenKind::Ident) ++i;
            if (peek(i).kind == TokenKind::LParen && !peek(i).space_before) {
                int dep = 1;
                ++i;
                while (peek(i).kind != TokenKind::Eof && dep > 0) {
                    if (peek(i).kind == TokenKind::LParen) ++dep;
                    else if (peek(i).kind == TokenKind::RParen) --dep;
                    ++i;
                }
            }
        }
        while (peek(i).kind == TokenKind::Ident && is_decl_modifier(peek(i).text)) {
            if (peek(i).text == "class" || peek(i).text == "actor") break;
            ++i;
            if (peek(i).kind == TokenKind::LParen && !peek(i).space_before) {
                int dep = 1;
                ++i;
                while (peek(i).kind != TokenKind::Eof && dep > 0) {
                    if (peek(i).kind == TokenKind::LParen) ++dep;
                    else if (peek(i).kind == TokenKind::RParen) --dep;
                    ++i;
                }
            }
        }
        if (peek(i).kind != TokenKind::Ident) return false;
        const std::string_view kw = peek(i).text;
        return kw == "let" || kw == "var" || kw == "func" || kw == "struct" ||
               kw == "class" || kw == "actor" || kw == "enum" || kw == "protocol" ||
               kw == "typealias" || kw == "import";
    }

    StmtPtr parse_if_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::If;
        s->line = peek().line;
        advance();  // 'if'
        s->conditions = parse_condition_list();
        s->stmts = parse_block_stmts();
        if (match_kw("else")) {
            if (peek().is_kw("if")) {
                s->sub_stmt = parse_if_stmt();
            } else {
                s->else_stmts = parse_block_stmts();
            }
        }
        return s;
    }

    StmtPtr parse_guard_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::Guard;
        s->line = peek().line;
        advance();  // 'guard'
        s->conditions = parse_condition_list();
        if (!match_kw("else")) {
            add_error("guard", "expected 'else' in guard statement");
        }
        s->else_stmts = parse_block_stmts();
        return s;
    }

    StmtPtr parse_for_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::ForIn;
        s->line = peek().line;
        advance();  // 'for'
        match_kw("try");
        match_kw("await");
        match_kw("case");
        if (peek().is_kw("let") || peek().is_kw("var")) advance();
        // Pattern up to 'in'
        if (peek().kind == TokenKind::Dot) {
            advance(); // '.'
            if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) {
                s->for_case_name = advance().text; // case name
            }
            if (peek().kind == TokenKind::LParen) {
                std::string p = parse_pattern_name();
                if (p.size() >= 2 && p.front() == '(' && p.back() == ')' && !p.contains(',')) {
                    p = p.substr(1, p.size() - 2);
                    if (p.starts_with("let ")) p = p.substr(4);
                    else if (p.starts_with("var ")) p = p.substr(4);
                }
                s->label = std::move(p);
            }
        } else if (peek().kind == TokenKind::LParen) {
            s->label = parse_pattern_name();
        } else if (peek().kind == TokenKind::Ident || peek().kind == TokenKind::Underscore ||
                   peek().kind == TokenKind::BacktickIdent) {
            s->label = advance().text;
        }
        if (peek().kind == TokenKind::Question && !peek().space_before) {
            advance();
            s->is_for_optional = true;
        }
        if (match_kw("as")) {
            s->cast_type = parse_type();
        }
        while (!at_end() && !peek().is_kw("in") && peek().kind != TokenKind::LBrace) {
            advance();
        }
        match_kw("in");
        s->expr = parse_expr(false);
        if (match_kw("where")) {
            s->where_expr = parse_expr(false);
        }
        s->stmts = parse_block_stmts();
        return s;
    }

    StmtPtr parse_while_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::While;
        s->line = peek().line;
        advance();  // 'while'
        s->conditions = parse_condition_list();
        s->stmts = parse_block_stmts();
        return s;
    }

    StmtPtr parse_repeat_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::RepeatWhile;
        s->line = peek().line;
        advance();  // 'repeat'
        s->stmts = parse_block_stmts();
        if (match_kw("while")) {
            s->expr = parse_expr(true);
        }
        return s;
    }

    std::vector<SwitchCase> parse_switch_cases() {
        std::vector<SwitchCase> cases;
        if (!expect(TokenKind::LBrace, "'{'")) return cases;
        while (!at_end() && peek().kind != TokenKind::RBrace) {
            skip_semicolons();
            if (peek().kind == TokenKind::RBrace) break;
            if (peek().is_pound("#if") || peek().is_pound("#elseif") ||
                peek().is_pound("#else") || peek().is_pound("#endif")) {
                bool is_if = peek().is_pound("#if");
                std::string cond = parse_line_condition();
                if (is_if) {
                    // Trim whitespace
                    std::size_t a = 0, b = cond.size();
                    while (a < b && std::isspace(static_cast<unsigned char>(cond[a]))) ++a;
                    while (b > a && std::isspace(static_cast<unsigned char>(cond[b - 1]))) --b;
                    std::string c = cond.substr(a, b - a);
                    if (c.starts_with("#if ")) c = c.substr(4);
                    if (c.ends_with("_DEBUG") || c == "DEBUG" || c == "false") {
                        int depth = 1;
                        while (!at_end() && depth > 0) {
                            if (peek().is_pound("#if")) { ++depth; parse_line_condition(); }
                            else if (peek().is_pound("#endif")) { --depth; parse_line_condition(); }
                            else if (depth == 1 && (peek().is_pound("#else") || peek().is_pound("#elseif"))) {
                                parse_line_condition();
                                break;
                            } else {
                                advance();
                            }
                        }
                    }
                }
                continue;
            }
            // @unknown default:
            if (peek().kind == TokenKind::At) parse_attributes();
            SwitchCase sc;
            if (match_kw("default")) {
                sc.is_default = true;
                expect(TokenKind::Colon, "':'");
            } else if (match_kw("case")) {
                while (!at_end() && peek().kind != TokenKind::Colon) {
                    const std::size_t before = pos;
                    if (match_kw("is")) {
                        auto ty = parse_type();
                        auto e = std::make_unique<Expr>();
                        e->kind = Expr::Kind::Cast;
                        e->text = "is";
                        e->type_ref = std::move(ty);
                        sc.patterns.push_back(std::move(e));
                    } else {
                        if (peek().is_kw("let") || peek().is_kw("var")) {
                            sc.has_let_binding = true;
                            advance();
                        }
                        auto pat = parse_expr(false);
                        if (pat) sc.patterns.push_back(std::move(pat));
                    }
                    if (match_kw("where")) {
                        sc.where_expr = parse_expr(true);
                    }
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        break;
                    }
                }
                expect(TokenKind::Colon, "':'");
            } else {
                add_error("switch", "expected 'case' or 'default', got '" + std::string(peek().text) + "'");
                advance();
                continue;
            }
            while (!at_end() && peek().kind != TokenKind::RBrace &&
                   !peek().is_kw("case") && !peek().is_kw("default") &&
                   !(peek().kind == TokenKind::At && peek(1).is_kw("unknown"))) {
                if (peek().is_pound("#if") || peek().is_pound("#else") ||
                    peek().is_pound("#elseif") || peek().is_pound("#endif")) {
                    bool is_if = peek().is_pound("#if");
                    std::string cond = parse_line_condition();
                    if (is_if) {
                        std::size_t a = 0, b = cond.size();
                        while (a < b && std::isspace(static_cast<unsigned char>(cond[a]))) ++a;
                        while (b > a && std::isspace(static_cast<unsigned char>(cond[b - 1]))) --b;
                        std::string c = cond.substr(a, b - a);
                        if (c.starts_with("#if ")) c = c.substr(4);
                        if (c.ends_with("_DEBUG") || c == "DEBUG" || c == "false") {
                            int depth = 1;
                            while (!at_end() && depth > 0) {
                                if (peek().is_pound("#if")) { ++depth; parse_line_condition(); }
                                else if (peek().is_pound("#endif")) { --depth; parse_line_condition(); }
                                else if (depth == 1 && (peek().is_pound("#else") || peek().is_pound("#elseif"))) {
                                    parse_line_condition();
                                    break;
                                } else {
                                    advance();
                                }
                            }
                        }
                    }
                    continue;
                }
                skip_semicolons();
                if (peek().kind == TokenKind::RBrace || peek().is_kw("case") ||
                    peek().is_kw("default")) break;
                const std::size_t before = pos;
                auto st = parse_stmt();
                if (st) sc.stmts.push_back(std::move(st));
                if (pos == before) advance();
            }
            cases.push_back(std::move(sc));
        }
        expect(TokenKind::RBrace, "'}'");
        return cases;
    }

    StmtPtr parse_switch_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::Switch;
        s->line = peek().line;
        advance();  // 'switch'
        s->expr = parse_expr(false);
        s->cases = parse_switch_cases();
        return s;
    }

    StmtPtr parse_do_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::DoCatch;
        s->line = peek().line;
        advance();  // 'do'
        if (match_kw("throws")) {
            if (peek().kind == TokenKind::LParen && !peek().space_before) {
                skip_balanced(TokenKind::LParen, TokenKind::RParen);
            }
        }
        s->stmts = parse_block_stmts();
        while (match_kw("catch")) {
            CatchClause cc;
            if (peek().kind != TokenKind::LBrace) {
                // Capture `let`/`var` bindings in catch patterns (`catch Foo.bar(let reason)`) while parsing up to '{'
                const std::size_t pat_start = pos;
                while (!at_end() && peek().kind != TokenKind::LBrace) {
                    const std::size_t before = pos;
                    if (peek().is_kw("where")) {
                        advance();
                        cc.where_expr = parse_expr(false);
                    } else if (peek().is_kw("let") || peek().is_kw("var")) {
                        advance();
                    } else {
                        cc.pattern = parse_expr(false);
                        match(TokenKind::Comma);
                    }
                    if (pos == before) advance();
                }
                const std::size_t pat_end = pos;
                for (std::size_t k = pat_start; k + 1 < pat_end; ++k) {
                    if (toks[k].is_kw("let") || toks[k].is_kw("var")) {
                        if (toks[k + 1].kind == TokenKind::Ident && toks[k + 1].text != "_" &&
                            toks[k + 1].text != "error" && toks[k + 1].text != "message") {
                            cc.bindings.push_back(std::string(toks[k + 1].text));
                        }
                    }
                }
            }
            cc.body = parse_block_stmts();
            s->catches.push_back(std::move(cc));
        }
        return s;
    }

    StmtPtr parse_if_config_stmt() {
        auto s = std::make_unique<Stmt>();
        s->kind = Stmt::Kind::IfConfig;
        s->line = peek().line;
        advance();  // '#if'

        IfConfigBranch cur;
        cur.condition = parse_line_condition();
        while (!at_end()) {
            if (peek().is_pound("#elseif")) {
                s->if_config_branches.push_back(std::move(cur));
                cur = IfConfigBranch{};
                advance();
                cur.condition = parse_line_condition();
                continue;
            }
            if (peek().is_pound("#else")) {
                s->if_config_branches.push_back(std::move(cur));
                cur = IfConfigBranch{};
                advance();
                continue;
            }
            if (peek().is_pound("#endif")) {
                s->if_config_branches.push_back(std::move(cur));
                advance();
                return s;
            }
            skip_semicolons();
            if (peek().is_pound("#elseif") || peek().is_pound("#else") || peek().is_pound("#endif")) {
                continue;
            }
            const std::size_t before = pos;
            auto st = parse_stmt();
            if (st) cur.stmts.push_back(std::move(st));
            else if (pos == before) advance();
        }
        s->if_config_branches.push_back(std::move(cur));
        return s;
    }

    // ======================== EXPRESSIONS ========================

    int binary_prec(const std::string& op) const {
        if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" ||
            op == "%=" || op == "&=" || op == "|=" || op == "^=" || op == "<<=" || op == ">>=") return 10;
        if (op == "?:") return 15;
        if (op == "||") return 20;
        if (op == "&&") return 25;
        if (op == "==" || op == "!=" || op == "===" || op == "!==" ||
            op == "<" || op == ">" || op == "<=" || op == ">=" || op == "~=") return 30;
        if (op == "??") return 35;
        if (op == "..." || op == "..<") return 40;
        if (op == "is" || op == "as" || op == "as?" || op == "as!") return 45;
        if (op == "+" || op == "-" || op == "|" || op == "^" || op == "&+" || op == "&-") return 50;
        if (op == "*" || op == "/" || op == "%" || op == "&" || op == "&*") return 60;
        if (op == "<<" || op == ">>") return 65;
        return 55;  // custom operator default
    }

    // Peek if current position starts a binary operator; returns op string + token count
    std::pair<std::string, int> peek_binary_op() const {
        const Token& t = peek();
        if (t.kind == TokenKind::Eof || t.kind == TokenKind::RBrace ||
            t.kind == TokenKind::RParen || t.kind == TokenKind::RBracket ||
            t.kind == TokenKind::Comma || t.kind == TokenKind::Colon ||
            t.kind == TokenKind::Semicolon) {
            return {"", 0};
        }
        // Newline terminates binary op EXCEPT if the operator itself is on the new line?
        // Actually in Swift, binary operators CAN start a continuation line (e.g. `\n ?? default` or `\n + b`)
        // UNLESS it's a prefix unary operator on a new line that begins a new statement (handled by checking space_after).
        if (t.kind == TokenKind::Question && peek(1).kind == TokenKind::Question && !peek(1).space_before &&
            !(!t.space_before && peek(2).kind == TokenKind::Dot && !peek(2).space_before)) {
            return {"??", 2};
        }
        if (t.kind == TokenKind::Question) {
            const Token& nxt = peek(1);
            // Not ternary when `?` is an optional pattern suffix before `where`, `,`, `:`, `)`, `]`, `}`
            if (nxt.is_kw("where") || nxt.kind == TokenKind::Comma || nxt.kind == TokenKind::Colon ||
                nxt.kind == TokenKind::RParen || nxt.kind == TokenKind::RBracket ||
                nxt.kind == TokenKind::RBrace || nxt.kind == TokenKind::Eof) {
                return {"", 0};
            }
            if (t.space_before || t.space_after) return {"?:", 1};
            return {"", 0};
        }
        if (t.is_kw("is")) return {"is", 1};
        if (t.is_kw("as")) {
            if (peek(1).kind == TokenKind::Question && !peek(1).space_before) return {"as?", 2};
            if (peek(1).kind == TokenKind::Bang && !peek(1).space_before) return {"as!", 2};
            return {"as", 1};
        }
        if (t.kind == TokenKind::Equal) return {"=", 1};
        if (t.kind == TokenKind::Ellipsis) return {"...", 1};
        if (t.kind == TokenKind::HalfOpen) return {"..<", 1};
        if (t.kind == TokenKind::LAngle) {
            if (peek(1).kind == TokenKind::LAngle && !peek(1).space_before) return {"<<", 2};
            return {"<", 1};
        }
        if (t.kind == TokenKind::RAngle) {
            if (peek(1).kind == TokenKind::RAngle && !peek(1).space_before) return {">>", 2};
            return {">", 1};
        }
        if (t.kind == TokenKind::Amp) {
            // If `&` is at start of a new line with no space after, it's unary `&x`
            if (t.newline_before && !t.space_after) return {"", 0};
            return {"&", 1};
        }
        if (t.kind == TokenKind::Pipe) return {"|", 1};
        if (t.kind == TokenKind::Operator) {
            // If unary prefix op (-, +, !, ~) at start of new line without space after, not binary
            if (t.newline_before && !t.space_after &&
                (t.text == "-" || t.text == "+" || t.text == "~")) {
                return {"", 0};
            }
            return {std::string(t.text), 1};
        }
        return {"", 0};
    }

    ExprPtr parse_expr(bool allow_trailing_closure) {
        return parse_binary_expr(1, allow_trailing_closure);
    }

    ExprPtr parse_binary_expr(int min_prec, bool allow_trailing_closure) {
        auto lhs = parse_prefix_expr(allow_trailing_closure);
        if (!lhs) return nullptr;

        while (!at_end()) {
            auto [op, cnt] = peek_binary_op();
            if (op.empty()) break;
            int prec = binary_prec(op);
            if (prec < min_prec) break;

            const std::uint32_t op_line = peek().line;
            for (int i = 0; i < cnt; ++i) advance();

            if (op == "?:") {
                auto tern = std::make_unique<Expr>();
                tern->kind = Expr::Kind::Ternary;
                tern->line = op_line;
                tern->lhs = std::move(lhs);
                tern->rhs = parse_expr(true);
                expect(TokenKind::Colon, "':' in ternary");
                tern->third = parse_binary_expr(prec, allow_trailing_closure);
                lhs = std::move(tern);
                continue;
            }

            if (op == "is" || op == "as" || op == "as?" || op == "as!") {
                auto cast = std::make_unique<Expr>();
                cast->kind = Expr::Kind::Cast;
                cast->line = op_line;
                cast->text = op;
                cast->lhs = std::move(lhs);
                cast->type_ref = parse_type();
                lhs = std::move(cast);
                continue;
            }

            // Right-associative for assignment & ??
            const bool right_assoc = (prec == 10 || prec == 35);
            const int next_prec = right_assoc ? prec : prec + 1;
            auto rhs = parse_binary_expr(next_prec, allow_trailing_closure);

            auto bin = std::make_unique<Expr>();
            bin->kind = Expr::Kind::Binary;
            bin->line = op_line;
            bin->text = op;
            bin->lhs = std::move(lhs);
            bin->rhs = std::move(rhs);
            lhs = std::move(bin);
        }
        return lhs;
    }

    ExprPtr parse_prefix_expr(bool allow_trailing_closure) {
        if (peek().is_kw("try")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Try;
            e->line = peek().line;
            e->text = advance().text;
            if (peek().kind == TokenKind::Question && !peek().space_before) {
                e->text += advance().text;
            } else if (peek().kind == TokenKind::Bang && !peek().space_before) {
                e->text += advance().text;
            }
            e->lhs = parse_prefix_expr(allow_trailing_closure);
            return e;
        }
        if (peek().is_kw("await")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Await;
            e->line = peek().line;
            advance();
            e->lhs = parse_prefix_expr(allow_trailing_closure);
            return e;
        }
        if (peek().is_kw("unsafe") || peek().is_kw("consume") || peek().is_kw("copy") ||
            peek().is_kw("each") || peek().is_kw("repeat") ||
            peek().is_kw("any") || peek().is_kw("some")) {
            // Only treat as prefix keyword if followed by a space-separated expr on the same line
            // (not `copy(_:)`, `any as? T`, `any is T`, etc.).
            const Token& nxt = peek(1);
            if (!nxt.newline_before && nxt.space_before &&
                !nxt.is_kw("as") && !nxt.is_kw("is") && !nxt.is_kw("in") && !nxt.is_kw("where") &&
                (nxt.kind == TokenKind::Ident || nxt.kind == TokenKind::LParen ||
                 nxt.kind == TokenKind::LBracket || nxt.kind == TokenKind::DollarIdent)) {
                advance();
                return parse_prefix_expr(allow_trailing_closure);
            }
        }
        if (peek().kind == TokenKind::Bang || peek().kind == TokenKind::Amp ||
            peek().kind == TokenKind::Ellipsis || peek().kind == TokenKind::HalfOpen ||
            peek().kind == TokenKind::LAngle || peek().kind == TokenKind::RAngle ||
            (peek().kind == TokenKind::Operator &&
             (peek().text == "-" || peek().text == "+" || peek().text == "~" ||
              peek().text == "!" || !peek().space_after ||
              peek(1).kind == TokenKind::RParen || peek(1).kind == TokenKind::Comma))) {
            // Operator as first-class function value, e.g. `.reduce(0, +)` or `.sorted(by: <)`
            if (peek(1).kind == TokenKind::RParen || peek(1).kind == TokenKind::Comma ||
                peek(1).kind == TokenKind::RBracket) {
                auto e = std::make_unique<Expr>();
                e->kind = Expr::Kind::Ident;
                e->line = peek().line;
                e->text = advance().text;
                return e;
            }
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Unary;
            e->line = peek().line;
            e->text = advance().text;
            e->is_postfix = false;
            e->lhs = parse_prefix_expr(allow_trailing_closure);
            return e;
        }
        return parse_postfix_expr(allow_trailing_closure);
    }

    bool looks_like_expr_generic_args() const {
        if (peek().kind != TokenKind::LAngle || peek().space_before) return false;
        int depth = 1;
        std::size_t i = 1;
        while (peek(i).kind != TokenKind::Eof && depth > 0 && i < 64) {
            const Token& t = peek(i);
            if (t.kind == TokenKind::LAngle) ++depth;
            else if (t.kind == TokenKind::RAngle) --depth;
            else if (t.kind == TokenKind::Semicolon || t.kind == TokenKind::LBrace ||
                     t.kind == TokenKind::RBrace || t.kind == TokenKind::Equal) {
                return false;
            }
            ++i;
        }
        if (depth != 0) return false;
        const Token& after = peek(i);
        return after.kind == TokenKind::LParen || after.kind == TokenKind::Dot ||
               after.kind == TokenKind::LBracket || after.kind == TokenKind::LBrace ||
               after.kind == TokenKind::Comma || after.kind == TokenKind::RParen ||
               after.kind == TokenKind::RBracket || after.kind == TokenKind::Question;
    }

    ExprPtr parse_postfix_expr(bool allow_trailing_closure) {
        auto expr = parse_primary_expr(allow_trailing_closure);
        if (!expr) return nullptr;

        while (!at_end()) {
            // Optional chaining / optional type / optional pattern `?` (when immediately attached)
            if (peek().kind == TokenKind::Question && !peek().space_before &&
                (peek(1).kind != TokenKind::Question ||
                 (!peek(1).space_before && peek(2).kind == TokenKind::Dot && !peek(2).space_before))) {
                const TokenKind nk = peek(1).kind;
                if (nk == TokenKind::Question || nk == TokenKind::Dot || nk == TokenKind::LBracket || nk == TokenKind::LParen ||
                    nk == TokenKind::RBracket || nk == TokenKind::RParen || nk == TokenKind::Colon ||
                    nk == TokenKind::Comma || nk == TokenKind::Equal) {
                    auto oc = std::make_unique<Expr>();
                    oc->kind = Expr::Kind::OptionalChain;
                    oc->line = peek().line;
                    advance();
                    oc->lhs = std::move(expr);
                    expr = std::move(oc);
                    continue;
                }
            }

            // Force unwrap `!` (when immediately attached)
            if (peek().kind == TokenKind::Bang && !peek().space_before) {
                auto fu = std::make_unique<Expr>();
                fu->kind = Expr::Kind::ForceUnwrap;
                fu->line = peek().line;
                advance();
                fu->lhs = std::move(expr);
                expr = std::move(fu);
                continue;
            }

            // Postfix range `x...` (including inside `arr[i...]`)
            if (peek().kind == TokenKind::Ellipsis && !peek().space_before &&
                (peek().space_after || peek(1).kind == TokenKind::RBracket ||
                 peek(1).kind == TokenKind::RParen || peek(1).kind == TokenKind::Comma ||
                 peek(1).kind == TokenKind::Colon)) {
                auto u = std::make_unique<Expr>();
                u->kind = Expr::Kind::Unary;
                u->line = peek().line;
                u->text = advance().text;
                u->is_postfix = true;
                u->lhs = std::move(expr);
                expr = std::move(u);
                continue;
            }

            // Postfix optional pattern `?` before `where`, `,`, `:`, `)`, `]`, `}`, `.`, `{`
            if (peek().kind == TokenKind::Question && !peek().space_before &&
                (peek(1).is_kw("where") || peek(1).kind == TokenKind::Comma ||
                 peek(1).kind == TokenKind::Colon || peek(1).kind == TokenKind::RParen ||
                 peek(1).kind == TokenKind::RBracket || peek(1).kind == TokenKind::RBrace ||
                 peek(1).kind == TokenKind::Dot ||
                 (allow_trailing_closure && peek(1).kind == TokenKind::LBrace))) {
                auto opt = std::make_unique<Expr>();
                opt->kind = Expr::Kind::OptionalChain;
                opt->line = peek().line;
                opt->lhs = std::move(expr);
                advance();
                expr = std::move(opt);
                continue;
            }

            // Member access `.foo` (can span newline, e.g. fluent builder chains!)
            if (peek().kind == TokenKind::Dot) {
                const std::uint32_t ln = peek().line;
                advance();
                if (peek().kind == TokenKind::FloatLit) {
                    std::string fl(advance().text);
                    auto dp = fl.find('.');
                    if (dp != std::string::npos) {
                        auto m1 = std::make_unique<Expr>();
                        m1->kind = Expr::Kind::Member;
                        m1->line = ln;
                        m1->lhs = std::move(expr);
                        m1->text = fl.substr(0, dp);
                        auto m2 = std::make_unique<Expr>();
                        m2->kind = Expr::Kind::Member;
                        m2->line = ln;
                        m2->lhs = std::move(m1);
                        m2->text = fl.substr(dp + 1);
                        expr = std::move(m2);
                        continue;
                    }
                }
                auto m = std::make_unique<Expr>();
                m->kind = Expr::Kind::Member;
                m->line = ln;
                m->lhs = std::move(expr);
                m->text = parse_member_name();
                expr = std::move(m);
                continue;
            }

            // Explicit generic specialization `Foo<Bar>(...)`
            if (looks_like_expr_generic_args()) {
                std::vector<TypeRefPtr> gargs;
                parse_generic_arg_list(gargs);
                if (!gargs.empty()) expr->type_args = std::move(gargs);
                continue;
            }

            // Function call `(...)` — must be on same line
            if (peek().kind == TokenKind::LParen && !peek().newline_before) {
                auto call = std::make_unique<Expr>();
                call->kind = Expr::Kind::Call;
                call->line = peek().line;
                call->lhs = std::move(expr);
                call->args = parse_call_args();
                // Trailing closure(s) right after `(...)` — never steal `{ willSet / didSet / get / set }` property observers
                auto is_prop_observer = [&]() -> bool {
                    if (peek().kind != TokenKind::LBrace) return false;
                    const Token& t1 = peek(1);
                    if (t1.is_kw("willSet") || t1.is_kw("didSet")) {
                        const Token& t2 = peek(2);
                        return t2.kind == TokenKind::LBrace || t2.kind == TokenKind::LParen;
                    }
                    return false;
                };
                if (allow_trailing_closure && peek().kind == TokenKind::LBrace && !is_prop_observer()) {
                    parse_trailing_closures(call->args);
                }
                expr = std::move(call);
                continue;
            }

            // Subscript `[...]` — must be on same line
            if (peek().kind == TokenKind::LBracket && !peek().newline_before) {
                auto sub = std::make_unique<Expr>();
                sub->kind = Expr::Kind::Subscript;
                sub->line = peek().line;
                sub->lhs = std::move(expr);
                advance();  // '['
                while (!at_end() && peek().kind != TokenKind::RBracket) {
                    const std::size_t before = pos;
                    CallArg arg;
                    if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) &&
                        peek(1).kind == TokenKind::Colon) {
                        arg.label = advance().text;
                        advance();
                    }
                    arg.value = parse_expr(true);
                    sub->args.push_back(std::move(arg));
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        break;
                    }
                }
                expect(TokenKind::RBracket, "']'");
                expr = std::move(sub);
                continue;
            }

            // Bare trailing closure `foo { ... }` (without parens) — never steal `{ willSet / didSet }` property observers
            if (allow_trailing_closure && peek().kind == TokenKind::LBrace && !peek().newline_before &&
                !((peek(1).is_kw("willSet") || peek(1).is_kw("didSet")) &&
                  (peek(2).kind == TokenKind::LBrace || peek(2).kind == TokenKind::LParen))) {
                auto call = std::make_unique<Expr>();
                call->kind = Expr::Kind::Call;
                call->line = peek().line;
                call->lhs = std::move(expr);
                parse_trailing_closures(call->args);
                expr = std::move(call);
                continue;
            }

            break;
        }
        return expr;
    }

    std::vector<CallArg> parse_call_args() {
        std::vector<CallArg> args;
        expect(TokenKind::LParen, "'('");
        while (!at_end() && peek().kind != TokenKind::RParen) {
            const std::size_t before = pos;
            CallArg arg;
            if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent ||
                 peek().kind == TokenKind::Underscore) &&
                peek(1).kind == TokenKind::Colon) {
                arg.label = advance().text;
                advance();  // ':'
                // Unapplied selector reference e.g. `Index.init(first:)` or `#selector(foo(_:bar:))`
                if (peek().kind == TokenKind::RParen || peek().kind == TokenKind::Comma ||
                    ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent ||
                      peek().kind == TokenKind::Underscore) &&
                     peek(1).kind == TokenKind::Colon)) {
                    args.push_back(std::move(arg));
                    match(TokenKind::Comma);
                    continue;
                }
            }
            // Allow `let x` / `var x` inside enum case patterns like `case .failure(let error):`
            if ((peek().is_kw("let") || peek().is_kw("var")) &&
                (peek(1).kind == TokenKind::Ident || peek(1).kind == TokenKind::Underscore ||
                 peek(1).kind == TokenKind::BacktickIdent)) {
                advance();
            }
            arg.value = parse_expr(true);
            args.push_back(std::move(arg));
            if (!match(TokenKind::Comma)) {
                if (pos == before) advance();
                break;
            }
        }
        expect(TokenKind::RParen, "')'");
        return args;
    }

    void parse_trailing_closures(std::vector<CallArg>& args) {
        if (peek().kind != TokenKind::LBrace) return;
        CallArg first;
        first.value = parse_closure_expr();
        args.push_back(std::move(first));

        // Multiple trailing closures: `label: { ... }`
        while ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) &&
               peek(1).kind == TokenKind::Colon && peek(2).kind == TokenKind::LBrace) {
            CallArg next;
            next.label = advance().text;
            advance();  // ':'
            next.value = parse_closure_expr();
            args.push_back(std::move(next));
        }
    }

    bool looks_like_closure_sig() const {
        // Already consumed '{'. Scan forward to see if `in` appears at depth 0 before `}` or `;` or stmt kw.
        int paren = 0, bracket = 0, brace = 0;
        for (std::size_t i = 0; i < 64; ++i) {
            const Token& t = peek(i);
            if (t.kind == TokenKind::Eof) return false;
            if (t.kind == TokenKind::LParen) ++paren;
            else if (t.kind == TokenKind::RParen) { if (--paren < 0) return false; }
            else if (t.kind == TokenKind::LBracket) ++bracket;
            else if (t.kind == TokenKind::RBracket) { if (--bracket < 0) return false; }
            else if (t.kind == TokenKind::LBrace) {
                if (paren == 0 && bracket == 0 && brace == 0) return false;
                ++brace;
            } else if (t.kind == TokenKind::RBrace) {
                if (brace == 0) return false;
                --brace;
            } else if (paren == 0 && bracket == 0 && brace == 0) {
                if (t.is_kw("in")) return true;
                if (t.kind == TokenKind::Semicolon || t.is_kw("return") ||
                    t.is_kw("let") || t.is_kw("var") || t.is_kw("if") ||
                    t.is_kw("guard") || t.is_kw("for") || t.is_kw("while") ||
                    t.is_kw("switch") || t.is_kw("do") || t.is_kw("defer")) {
                    return false;
                }
            }
        }
        return false;
    }

    ExprPtr parse_closure_expr() {
        auto c = std::make_unique<Expr>();
        c->kind = Expr::Kind::Closure;
        c->line = peek().line;
        expect(TokenKind::LBrace, "'{'");

        if (looks_like_closure_sig()) {
            // Optional attributes (@MainActor, @Sendable)
            parse_attributes();
            // Optional capture list `[weak self, x = y]`
            if (peek().kind == TokenKind::LBracket) {
                advance();
                while (!at_end() && peek().kind != TokenKind::RBracket) {
                    const std::size_t before = pos;
                    if (peek().is_kw("weak") || peek().is_kw("unowned")) {
                        advance();
                        if (peek().kind == TokenKind::LParen) skip_balanced(TokenKind::LParen, TokenKind::RParen);
                    }
                    std::string cap_name = parse_ident_name();
                    if (!cap_name.empty() && match(TokenKind::Equal)) {
                        ExprPtr cap_init = parse_expr(true);
                        if (cap_init && cap_name != "self") {
                            c->closure_captures.push_back({std::move(cap_name), std::move(cap_init)});
                        }
                    } else {
                        while (!at_end() && peek().kind != TokenKind::Comma && peek().kind != TokenKind::RBracket) {
                            if (peek().kind == TokenKind::LParen) skip_balanced(TokenKind::LParen, TokenKind::RParen);
                            else if (peek().kind == TokenKind::LBracket) skip_balanced(TokenKind::LBracket, TokenKind::RBracket);
                            else advance();
                        }
                    }
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        while (!at_end() && peek().kind != TokenKind::RBracket) advance();
                        break;
                    }
                }
                expect(TokenKind::RBracket, "']'");
            }
            // Optional parameter list
            if (peek().kind == TokenKind::LParen) {
                advance();
                while (!at_end() && peek().kind != TokenKind::RParen) {
                    const std::size_t before = pos;
                    ClosureParam cp;
                    cp.name = parse_ident_name();
                    if (cp.name == "_" && (peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent)) {
                        cp.name = parse_ident_name();
                    }
                    if (match(TokenKind::Colon)) cp.type = parse_type();
                    c->closure_params.push_back(std::move(cp));
                    if (!match(TokenKind::Comma)) {
                        if (pos == before) advance();
                        break;
                    }
                }
                expect(TokenKind::RParen, "')'");
            } else {
                while (!at_end() && !peek().is_kw("in") && !peek().is_kw("async") &&
                       !peek().is_kw("throws") && peek().kind != TokenKind::Arrow) {
                    ClosureParam cp;
                    cp.name = parse_ident_name();
                    if (!cp.name.empty()) c->closure_params.push_back(std::move(cp));
                    else advance();
                    if (!match(TokenKind::Comma)) break;
                }
            }
            match_kw("async");
            if (match_kw("throws")) {
                if (peek().kind == TokenKind::LParen && !peek().space_before) {
                    skip_balanced(TokenKind::LParen, TokenKind::RParen);
                }
            }
            if (match(TokenKind::Arrow)) {
                c->type_ref = parse_type();
            }
            match_kw("in");
        }

        while (!at_end() && peek().kind != TokenKind::RBrace) {
            skip_semicolons();
            if (peek().kind == TokenKind::RBrace) break;
            const std::size_t before = pos;
            auto s = parse_stmt();
            if (s) c->closure_stmts.push_back(std::move(s));
            if (pos == before) advance();
        }
        expect(TokenKind::RBrace, "'}'");
        return c;
    }

    ExprPtr parse_string_expr() {
        auto e = std::make_unique<Expr>();
        e->kind = Expr::Kind::StringLit;
        e->line = peek().line;
        advance();  // StringStart
        while (!at_end() && peek().kind != TokenKind::StringEnd) {
            const std::size_t before = pos;
            if (peek().kind == TokenKind::StringSegment) {
                StringPart p;
                p.is_expr = false;
                p.text = advance().text;
                e->string_parts.push_back(std::move(p));
            } else if (peek().kind == TokenKind::InterpStart) {
                advance();
                StringPart p;
                p.is_expr = true;
                // Allow labeled string interpolation e.g. `\(raw: expr)`
                if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) &&
                    peek(1).kind == TokenKind::Colon) {
                    advance();
                    advance();
                }
                p.expr = parse_expr(true);
                // Allow labeled extra args in Swift custom string interpolation, e.g. `\(msg, privacy: .public)`
                while (match(TokenKind::Comma)) {
                    if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) &&
                        peek(1).kind == TokenKind::Colon) {
                        advance();
                        advance();
                    }
                    parse_expr(true);
                }
                e->string_parts.push_back(std::move(p));
                expect(TokenKind::InterpEnd, "')' closing string interpolation");
            } else {
                break;
            }
            if (pos == before) advance();
        }
        expect(TokenKind::StringEnd, "closing string quote");
        return e;
    }

    ExprPtr parse_bracket_expr() {
        const std::uint32_t ln = peek().line;
        advance();  // '['
        // Empty array `[]`
        if (match(TokenKind::RBracket)) {
            auto arr = std::make_unique<Expr>();
            arr->kind = Expr::Kind::ArrayLit;
            arr->line = ln;
            return arr;
        }
        // Empty dict `[:]`
        if (peek().kind == TokenKind::Colon && peek(1).kind == TokenKind::RBracket) {
            advance();
            advance();
            auto dict = std::make_unique<Expr>();
            dict->kind = Expr::Kind::DictLit;
            dict->line = ln;
            return dict;
        }

        // Array of function type `[() throws -> Void]`
        if (peek().kind == TokenKind::LParen) {
            int dep = 1;
            std::size_t i = 1;
            while (peek(i).kind != TokenKind::Eof && dep > 0) {
                if (peek(i).kind == TokenKind::LParen) ++dep;
                else if (peek(i).kind == TokenKind::RParen) --dep;
                ++i;
            }
            if (peek(i).is_kw("async") || peek(i).is_kw("throws") || peek(i).kind == TokenKind::Arrow) {
                auto fn_ty = parse_type();
                expect(TokenKind::RBracket, "']'");
                auto arr = std::make_unique<Expr>();
                arr->kind = Expr::Kind::ArrayLit;
                arr->line = ln;
                return arr;
            }
        }

        auto first = parse_expr(true);
        if (match(TokenKind::Colon)) {
            auto dict = std::make_unique<Expr>();
            dict->kind = Expr::Kind::DictLit;
            dict->line = ln;
            auto val = parse_expr(true);
            dict->dict_entries.emplace_back(std::move(first), std::move(val));
            while (match(TokenKind::Comma)) {
                if (peek().kind == TokenKind::RBracket) break;
                auto k = parse_expr(true);
                expect(TokenKind::Colon, "':' in dictionary literal");
                auto v = parse_expr(true);
                dict->dict_entries.emplace_back(std::move(k), std::move(v));
            }
            expect(TokenKind::RBracket, "']'");
            return dict;
        }

        auto arr = std::make_unique<Expr>();
        arr->kind = Expr::Kind::ArrayLit;
        arr->line = ln;
        if (first) arr->elements.push_back(std::move(first));
        while (match(TokenKind::Comma)) {
            if (peek().kind == TokenKind::RBracket) break;
            auto el = parse_expr(true);
            if (el) arr->elements.push_back(std::move(el));
        }
        expect(TokenKind::RBracket, "']'");
        return arr;
    }

    ExprPtr parse_primary_expr(bool allow_trailing_closure) {
        const Token& t = peek();

        if (t.kind == TokenKind::IntLit) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::IntLit;
            e->line = t.line;
            e->text = advance().text;
            return e;
        }
        if (t.kind == TokenKind::FloatLit) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::FloatLit;
            e->line = t.line;
            e->text = advance().text;
            return e;
        }
        if (t.kind == TokenKind::RegexLit) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::RegexLit;
            e->line = t.line;
            e->text = advance().text;
            return e;
        }
        if (t.kind == TokenKind::StringStart) {
            return parse_string_expr();
        }
        if (t.is_kw("true") || t.is_kw("false")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::BoolLit;
            e->line = t.line;
            e->bool_val = (advance().text == "true");
            return e;
        }
        if (t.is_kw("nil")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::NilLit;
            e->line = t.line;
            advance();
            return e;
        }
        // Swift 5.9 if-expression
        if (t.is_kw("if")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::IfExpr;
            e->line = t.line;
            advance();
            e->conditions = parse_condition_list();
            e->then_stmts = parse_block_stmts();
            if (match_kw("else")) {
                if (peek().is_kw("if")) e->else_if = parse_primary_expr(allow_trailing_closure);
                else e->else_stmts = parse_block_stmts();
            }
            return e;
        }
        // Swift 5.9 switch-expression
        if (t.is_kw("switch")) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::SwitchExpr;
            e->line = t.line;
            advance();
            e->lhs = parse_expr(false);
            e->switch_cases = parse_switch_cases();
            return e;
        }
        // Implicit member expression `.foo`
        if (t.kind == TokenKind::Dot) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Member;
            e->line = t.line;
            advance();
            e->text = parse_member_name();
            return e;
        }
        // KeyPath `\Type.prop` or `\.prop`
        if (t.kind == TokenKind::Backslash) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::KeyPath;
            e->line = t.line;
            advance();
            while (!at_end() && !peek().space_before) {
                if (peek().kind == TokenKind::Dot || peek().kind == TokenKind::Ident ||
                    peek().kind == TokenKind::IntLit ||
                    peek().kind == TokenKind::Question || peek().kind == TokenKind::Bang) {
                    e->text += advance().text;
                } else if (peek().kind == TokenKind::LBracket) {
                    skip_balanced(TokenKind::LBracket, TokenKind::RBracket);
                    e->text += "[...]";
                } else {
                    break;
                }
            }
            return e;
        }
        // Closure `{ ... }`
        if (t.kind == TokenKind::LBrace) {
            return parse_closure_expr();
        }
        // Array or Dict literal `[...]`
        if (t.kind == TokenKind::LBracket) {
            return parse_bracket_expr();
        }
        // Tuple or parenthesized expr `(...)`
        if (t.kind == TokenKind::LParen) {
            const std::uint32_t ln = t.line;
            advance();
            if (peek().kind == TokenKind::At) {
                auto ty = parse_type();
                expect(TokenKind::RParen, "')'");
                auto e = std::make_unique<Expr>();
                e->kind = Expr::Kind::Ident;
                e->line = ln;
                e->text = "Any";
                e->type_ref = std::move(ty);
                return e;
            }
            if (match(TokenKind::RParen)) {
                if (peek().kind == TokenKind::Arrow ||
                    ((peek().is_kw("async") || peek().is_kw("throws")) &&
                     (peek(1).kind == TokenKind::Arrow || peek(1).is_kw("throws")))) {
                    if (peek().is_kw("async")) advance();
                    if (peek().is_kw("throws")) advance();
                    if (match(TokenKind::Arrow)) {
                        auto ret_ty = parse_type();
                        auto e = std::make_unique<Expr>();
                        e->kind = Expr::Kind::Ident;
                        e->text = "Function";
                        e->line = ln;
                        e->type_ref = std::move(ret_ty);
                        return e;
                    }
                }
                auto tup = std::make_unique<Expr>();
                tup->kind = Expr::Kind::Tuple;
                tup->line = ln;
                return tup;
            }
            std::vector<CallArg> elems;
            while (!at_end() && peek().kind != TokenKind::RParen) {
                const std::size_t before = pos;
                CallArg arg;
                if ((peek().kind == TokenKind::Ident || peek().kind == TokenKind::BacktickIdent) &&
                    peek(1).kind == TokenKind::Colon) {
                    arg.label = advance().text;
                    advance();
                }
                if ((peek().is_kw("let") || peek().is_kw("var")) &&
                    (peek(1).kind == TokenKind::Ident || peek(1).kind == TokenKind::Underscore ||
                     peek(1).kind == TokenKind::BacktickIdent)) {
                    advance();
                }
                arg.value = parse_expr(true);
                elems.push_back(std::move(arg));
                if (!match(TokenKind::Comma)) {
                    if (pos == before) advance();
                    break;
                }
            }
            expect(TokenKind::RParen, "')'");
            // Function-type expression inside `[Int: () -> Void]()` or `[(String, (T) -> ())]()`.
            if (peek().kind == TokenKind::Arrow ||
                ((peek().is_kw("async") || peek().is_kw("throws")) &&
                 (peek(1).kind == TokenKind::Arrow || peek(1).is_kw("throws")))) {
                if (peek().is_kw("async")) advance();
                if (peek().is_kw("throws")) advance();
                if (match(TokenKind::Arrow)) {
                    auto ret_ty = parse_type();
                    auto e = std::make_unique<Expr>();
                    e->kind = Expr::Kind::Ident;
                    e->text = "Function";
                    e->line = ln;
                    e->type_ref = std::move(ret_ty);
                    return e;
                }
            }
            if (elems.size() == 1 && elems[0].label.empty()) {
                return std::move(elems[0].value);
            }
            auto tup = std::make_unique<Expr>();
            tup->kind = Expr::Kind::Tuple;
            tup->line = ln;
            tup->args = std::move(elems);
            return tup;
        }
        // Macro expression `#file`, `#line`, `#expect(...)`, `#Predicate { ... }`
        if (t.kind == TokenKind::PoundIdent) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Macro;
            e->line = t.line;
            e->text = advance().text;
            if (peek().kind == TokenKind::LParen && !peek().newline_before) {
                e->args = parse_call_args();
            }
            if (allow_trailing_closure && peek().kind == TokenKind::LBrace && !peek().newline_before) {
                parse_trailing_closures(e->args);
            }
            return e;
        }
        // Identifier, backticked ident, $0, _
        if (t.kind == TokenKind::Ident || t.kind == TokenKind::BacktickIdent ||
            t.kind == TokenKind::DollarIdent || t.kind == TokenKind::Underscore) {
            auto e = std::make_unique<Expr>();
            e->kind = Expr::Kind::Ident;
            e->line = t.line;
            e->text = advance().text;
            return e;
        }

        add_error("expr", "unexpected token '" + std::string(t.text) + "' in expression");
        return nullptr;
    }

    SourceFile parse_file(const std::string& path) {
        SourceFile sf;
        sf.path = path;
        while (!at_end()) {
            skip_semicolons();
            if (at_end()) break;
            const std::size_t before = pos;
            if (peek().is_pound("#if") || peek().kind == TokenKind::PoundIdent ||
                peek().kind == TokenKind::At ||
                (peek().kind == TokenKind::Ident &&
                 (is_decl_modifier(peek().text) || is_decl_keyword(peek().text)))) {
                auto d = parse_decl();
                if (d) {
                    sf.decls.push_back(std::move(d));
                    continue;
                }
            }
            auto s = parse_stmt();
            if (s) {
                sf.top_level_stmts.push_back(std::move(s));
            } else if (pos == before) {
                add_error("top-level", "unexpected token '" + std::string(peek().text) + "'");
                advance();
            }
        }
        return sf;
    }
};

}  // namespace

ParseResult parse_swift(const std::string& path, const std::string& src) {
    ParseResult res;
    LexResult lex = lex_swift(src);
    if (!lex.error.empty()) {
        res.errors.push_back(ParseError{lex.error_line, 0, lex.error, "lex"});
        return res;
    }
    Parser p{lex.tokens};
    res.file = p.parse_file(path);
    res.errors = std::move(p.errors);
    return res;
}

}  // namespace swift2ftlc
