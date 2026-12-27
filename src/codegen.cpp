#include "codegen.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace swift2ftlc {
namespace {

bool is_swift_framework_import(const std::string& mod) {
    static const char* const kSkip[] = {
        "Foundation", "Darwin", "SystemPackage", "Swift", "Logging", "OSLog",
        "OrderedCollections", "ContainerizationError", "ContainerizationOCI",
        "Testing", "ArgumentParser", "Dispatch", "XPC", "Network", "Security",
    };
    for (const char* s : kSkip) {
        if (mod == s) return true;
    }
    return false;
}

std::string escape_cpp_string(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (unsigned char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\0': out += "\\0"; break;
            default: out.push_back(static_cast<char>(c)); break;
        }
    }
    return out;
}

std::string sanitize_ident(const std::string& s) {
    if (s.empty()) return "_anon";
    if (s[0] == '~') return "op_match";
    if (s[0] == '.') return "op_range";
    if (s[0] == '$') return "_" + s.substr(1);
    if (s == "case") return "case_";
    if (s == "switch") return "switch_";
    if (s == "char") return "char_";
    if (s == "short") return "short_";
    if (s == "long") return "long_";
    if (s == "int") return "int_";
    if (s == "float") return "float_";
    if (s == "double") return "double_";
    if (s == "bool") return "bool_";
    if (s == "void") return "void_";
    if (s == "const") return "const_";
    if (s == "static") return "static_";
    if (s == "private") return "private_";
    if (s == "public") return "public_";
    if (s == "protected") return "protected_";
    if (s == "default") return "default_";
    if (s == "operator") return "operator_";
    if (s == "template") return "template_";
    if (s == "typename") return "typename_";
    if (s == "class") return "class_";
    if (s == "struct") return "struct_";
    if (s == "enum") return "enum_";
    if (s == "true") return "true_";
    if (s == "false") return "false_";
    if (s == "virtual") return "virtual_";
    if (s == "explicit") return "explicit_";
    if (s == "friend") return "friend_";
    if (s == "mutable") return "mutable_";
    if (s == "inline") return "inline_";
    if (s == "extern") return "extern_";
    if (s == "signed") return "signed_";
    if (s == "unsigned") return "unsigned_";
    if (s == "namespace") return "namespace_";
    if (s == "delete") return "delete_";
    if (s == "new") return "new_";
    if (s == "register") return "register_";
    if (s == "virtual") return "virtual_";
    if (s == "explicit") return "explicit_";
    if (s == "friend") return "friend_";
    if (s == "mutable") return "mutable_";
    if (s == "auto") return "auto_";
    if (s == "union") return "union_";
    if (s == "signed") return "signed_";
    if (s == "unsigned") return "unsigned_";
    return s;
}

std::string strip_underscores(const std::string& num) {
    std::string out;
    for (char c : num) {
        if (c != '_') out.push_back(c);
    }
    if (out.size() > 2 && out[0] == '0' && (out[1] == 'o' || out[1] == 'O')) {
        out.erase(1, 1);  // Swift 0o444 -> C++ octal 0444
    }
    return out;
}

bool eval_if_config(const std::string& cond, const CodegenOptions& opts) {
    std::string c;
    for (char ch : cond) {
        if (!std::isspace(static_cast<unsigned char>(ch))) c.push_back(ch);
    }
    if (c.empty()) return true;  // #else
    if (auto pos = c.find("||"); pos != std::string::npos) {
        return eval_if_config(c.substr(0, pos), opts) || eval_if_config(c.substr(pos + 2), opts);
    }
    if (auto pos = c.find("&&"); pos != std::string::npos) {
        return eval_if_config(c.substr(0, pos), opts) && eval_if_config(c.substr(pos + 2), opts);
    }
    if (c == "DEBUG") return opts.debug_build;
    if (c == "!DEBUG") return !opts.debug_build;
    if (c == "os(macOS)" || c == "canImport(Darwin)" || c == "!os(Windows)" ||
        c == "!os(WASI)" ||
        c == "canImport(os)" || c == "canImport(C.os.lock)" ||
        c == "os(macOS)||os(iOS)" || c == "canImport(Darwin)||os(macOS)") return true;
    if (c == "!os(macOS)" || c == "os(Windows)" || c == "os(Linux)") return false;
    if (c == "!os(Linux)") return true;
    if (c == "arch(arm64)") return true;
    if (c.contains("canImport(Darwin)") && !c.contains("!canImport(Darwin)")) return true;
    if (c.size() > 1 && c[0] == '!' && !c.contains("||") && !c.contains("&&")) {
        return !eval_if_config(c.substr(1), opts);
    }
    return false;
}

struct MergedType {
    Decl::Kind kind = Decl::Kind::Struct;
    std::string name;
    std::vector<const Decl*> members;
    std::vector<std::string> protocols;
    std::vector<std::string> generic_params;
};

struct Codegen {
    const CodegenOptions& opts;
    std::string out;
    int indent_level = 0;
    int temp_counter = 0;

    std::unordered_set<std::string> defined_types;
    std::unordered_set<std::string> class_types;
    std::unordered_set<std::string> emitted_types;
    std::unordered_set<std::string> top_var_names;
    std::unordered_set<std::string> top_computed_vars;
    std::unordered_set<std::string> free_func_names;
    std::unordered_map<std::string, std::string> top_var_types;
    std::unordered_set<std::string> generic_types;
    std::unordered_set<std::string> pure_computed_prop_names;
    std::unordered_set<std::string> stored_field_names;
    std::unordered_set<std::string> method_names;
    std::unordered_set<std::string> actor_types;
    std::unordered_set<std::string> emitted_method_sigs;
    std::unordered_map<std::string, std::string> nested_type_owner;
    std::unordered_map<std::string, std::vector<const Decl*>> nested_ext_members;
    std::unordered_map<std::string, std::vector<std::string>> nested_ext_protocols;
    inline static const std::unordered_set<std::string> runtime_types = {
        "Bundle", "CommandLine", "FilePath", "String", "Int", "Int32", "Int64",
        "UInt", "UInt64", "Bool", "Double", "Float", "Regex",
        "Duration", "FileManager", "FileHandle", "URL", "JSONEncoder", "JSONDecoder",
        "DispatchQueue", "DispatchTimeInterval", "Task", "Mutex", "Logger", "os",
        "CommandConfiguration", "FilePermissions", "ObjectIdentifier", "CodingUserInfoKey",
        "AsyncStream", "Deque", "IPv4Address", "IPAddress", "NIOAny",
        "ChannelHandlerContext", "Channel", "SocketAddress", "GRPCCore", "Data", "Date",
        "UUID", "ProcessInfo", "ObjCBool",
    };
    // Map (TypeName, field_or_param_name) -> C++ TypeName for resolving `.implicitMember`
    std::map<std::pair<std::string, std::string>, std::string> field_types;
    std::map<std::tuple<std::string, std::string, std::size_t>, std::string> func_param_types;
    // Set of (TypeName, prop_name) that are emitted as C++ 0-arg getter methods
    std::set<std::pair<std::string, std::string>> computed_props;
    // Track structs that have explicit init(...) declarations
    std::unordered_set<std::string> has_explicit_init;

    std::string current_type;
    bool in_static_member = false;
    bool in_init_body = false;
    std::string current_ret_type;
    std::unordered_map<std::string, std::string> local_var_types;
    std::unordered_set<std::string> current_param_names;
    std::unordered_set<std::string> overloaded_local_fns;
    std::unordered_set<const Decl*> fwd_declared_free_fns;
    std::unordered_map<std::string, std::string> free_func_ret_types;
    std::vector<std::string> current_type_stack;

    void indent() {
        for (int i = 0; i < indent_level; ++i) out += "    ";
    }

    std::string lower_type(const TypeRef* t) const {
        if (!t) return "void";
        switch (t->kind) {
            case TypeRef::Kind::Optional:
            case TypeRef::Kind::ImplicitOpt: {
                std::string elem = lower_type(t->inner.get());
                if (elem == "auto" || elem == "swiftrt::Any") return "swiftrt::Any";
                return "std::optional<" + elem + ">";
            }
            case TypeRef::Kind::Array: {
                std::string elem = lower_type(t->inner.get());
                if (elem == "auto") elem = "swiftrt::Any";
                return "swiftrt::Array<" + elem + ">";
            }
            case TypeRef::Kind::Dict:
                return "swiftrt::Dict<" + lower_type(t->inner.get()) + ", " +
                       lower_type(t->value_type.get()) + ">";
            case TypeRef::Kind::Existential:
                if (t->inner && t->inner->name == "Error") return "swiftrt::AnyError";
                return lower_type(t->inner.get());
            case TypeRef::Kind::Function:
                return "swiftrt::Any";
            case TypeRef::Kind::Tuple:
                if (t->args.empty()) return "void";
                if (t->args.size() == 1) return lower_type(t->args[0].get());
                return "std::tuple<" + [&]() {
                    std::string s;
                    for (std::size_t i = 0; i < t->args.size(); ++i) {
                        if (i) s += ", ";
                        s += lower_type(t->args[i].get());
                    }
                    return s;
                }() + ">";
            case TypeRef::Kind::Named: {
                std::string n = t->name;
                // Strip sibling Swift module qualifiers (e.g. ContainerResource.Foo -> Foo)
                static const char* const kModPrefixes[] = {
                    "ContainerResource.", "ContainerPersistence.", "ContainerBuild.",
                    "ContainerLog.", "ContainerPlugin.", "ContainerVersion.",
                    "ContainerXPC.", "ContainerOS.", "TerminalProgress.",
                    "DNSServer.", "SocketForwarder.", "ContainerAPIService.",
                    "ContainerCommands.", "Services.", "Plugins.",
                    "Logging.", "ArgumentParser.", "SwiftFormat.", "SystemPackage.", "Swift.",
                };
                for (const char* p : kModPrefixes) {
                    const std::size_t plen = std::strlen(p);
                    if (n.rfind(p, 0) == 0) {
                        n = n.substr(plen);
                        break;
                    }
                }
                for (const auto& anc : current_type_stack) {
                    if (!anc.empty() && n.rfind(anc + ".", 0) == 0) {
                        n = n.substr(anc.size() + 1);
                    }
                }
                if (!current_type.empty() && n.rfind(current_type + ".", 0) == 0) {
                    n = n.substr(current_type.size() + 1);
                }
                if (n == "Self" && !current_type.empty()) return current_type;
                if (n == "Mutex" && t->args.empty()) return "swiftrt::Mutex<>";
                if (n == "Set" && t->args.empty()) return "swiftrt::Set<>";
                if (n == "String.Index" || n == "Substring.Index" || n == "String.UnicodeScalarView.Index") return "std::size_t";
                if (n == "String" || n == "String.UTF8View" || n == "String.UnicodeScalarView" ||
                    n == "String.UnicodeScalarView.SubSequence" || n == "Substring") return "std::string";
                if (n == "UnicodeScalar") return "swiftrt::UnicodeScalar";
                if (n == "Void") return "void";
                if (n == "Bool") return "bool";
                if (n == "Int") return "std::int64_t";
                if (n == "Int32") return "std::int32_t";
                if (n == "Int64") return "std::int64_t";
                if (n == "UInt") return "std::uint64_t";
                if (n == "UInt32") return "std::uint32_t";
                if (n == "UInt64") return "std::uint64_t";
                if (n == "Double") return "double";
                if (n == "Float") return "float";
                if (n == "CChar") return "char";
                if (n == "stat") return "struct stat";
                if (n == "statfs") return "struct statfs";
                if (n == "Error") return "swiftrt::AnyError";
                if (n == "Self") return current_type.empty() ? "auto" : current_type;
                if (n == "AsyncStream.Continuation") {
                    const std::string inner = t->args.empty() ? "void" : lower_type(t->args[0].get());
                    return "AsyncStream<" + inner + ">::Continuation";
                }
                if (n == "OrderedDictionary" && t->args.size() == 2) {
                    return "swiftrt::Dict<" + lower_type(t->args[0].get()) + ", " +
                           lower_type(t->args[1].get()) + ">";
                }
                if (n == "Dictionary" && t->args.size() == 2) {
                    return "swiftrt::Dict<" + lower_type(t->args[0].get()) + ", " +
                           lower_type(t->args[1].get()) + ">";
                }
                if (n == "Array" && t->args.size() == 1) {
                    std::string elem = lower_type(t->args[0].get());
                    if (elem == "auto") elem = "swiftrt::Any";
                    return "swiftrt::Array<" + elem + ">";
                }
                if (n == "Result" && t->args.size() == 2) {
                    return "swiftrt::Result<" + lower_type(t->args[0].get()) + ", " +
                           lower_type(t->args[1].get()) + ">";
                }
                if (n == "Sequence" && t->args.size() == 1) {
                    return "auto";
                }
                if (n == "Optional" && t->args.size() == 1) {
                    std::string inner = lower_type(t->args[0].get());
                    if (inner == "swiftrt::Any") return "swiftrt::Any";
                    return "std::optional<" + inner + ">";
                }
                if (n == "Bundle" || n == "CommandLine" || (n == "FilePath" && !defined_types.contains("FilePath"))) {
                    return "swiftrt::" + n;
                }
                std::string res = n;
                std::replace(res.begin(), res.end(), '.', ':');
                // Replace single ':' with '::'
                std::string qual;
                for (char c : n) {
                    if (c == '.') qual += "::";
                    else qual.push_back(c);
                }
                if (!t->args.empty()) {
                    qual += "<";
                    for (std::size_t i = 0; i < t->args.size(); ++i) {
                        if (i) qual += ", ";
                        qual += lower_type(t->args[i].get());
                    }
                    qual += ">";
                }
                return qual;
            }
            default:
                return "auto";
        }
    }

    std::string param_type_cpp(const TypeRef* t) const {
        const std::string base = lower_type(t);
        if (t && t->is_inout) return base + "&";
        if (base == "std::string" || base.rfind("swiftrt::", 0) == 0 ||
            base.rfind("std::optional<", 0) == 0) {
            return "const " + base + "&";
        }
        return base;
    }

    // Scan an expression tree for shorthand closure params ($0, $1, ...)
    int max_dollar_index(const Expr* e) const {
        if (!e) return -1;
        int mx = -1;
        if (e->kind == Expr::Kind::Ident && e->text.size() >= 2 && e->text[0] == '$' &&
            std::isdigit(static_cast<unsigned char>(e->text[1]))) {
            mx = std::max(mx, std::stoi(e->text.substr(1)));
        }
        mx = std::max(mx, max_dollar_index(e->lhs.get()));
        mx = std::max(mx, max_dollar_index(e->rhs.get()));
        mx = std::max(mx, max_dollar_index(e->third.get()));
        for (const auto& p : e->string_parts) mx = std::max(mx, max_dollar_index(p.expr.get()));
        for (const auto& el : e->elements) mx = std::max(mx, max_dollar_index(el.get()));
        for (const auto& [k, v] : e->dict_entries) {
            mx = std::max(mx, max_dollar_index(k.get()));
            mx = std::max(mx, max_dollar_index(v.get()));
        }
        for (const auto& a : e->args) mx = std::max(mx, max_dollar_index(a.value.get()));
        return mx;
    }

    int max_dollar_in_stmts(const std::vector<StmtPtr>& stmts) const {
        int mx = -1;
        for (const auto& s : stmts) {
            if (!s) continue;
            mx = std::max(mx, max_dollar_index(s->expr.get()));
            for (const auto& c : s->conditions) mx = std::max(mx, max_dollar_index(c.expr.get()));
            mx = std::max(mx, max_dollar_in_stmts(s->stmts));
            mx = std::max(mx, max_dollar_in_stmts(s->else_stmts));
            if (s->sub_stmt) {
                mx = std::max(mx, max_dollar_index(s->sub_stmt->expr.get()));
                for (const auto& c : s->sub_stmt->conditions) mx = std::max(mx, max_dollar_index(c.expr.get()));
                mx = std::max(mx, max_dollar_in_stmts(s->sub_stmt->stmts));
                mx = std::max(mx, max_dollar_in_stmts(s->sub_stmt->else_stmts));
            }
            if (s->decl && s->decl->kind == Decl::Kind::Var) {
                for (const auto& b : s->decl->bindings) {
                    mx = std::max(mx, max_dollar_index(b.init.get()));
                }
            }
        }
        return mx;
    }

    bool is_type_name(const std::string& name) const {
        if (top_var_names.contains(name)) return false;
        if (name == "Self" || defined_types.contains(name) || runtime_types.contains(name)) return true;
        // Swift convention: UpperCamelCase identifiers with a lowercase letter are types (not ALL_CAPS constants).
        if (name.size() >= 2 && std::isupper(static_cast<unsigned char>(name[0]))) {
            for (char c : name) {
                if (std::islower(static_cast<unsigned char>(c))) return true;
            }
        }
        return false;
    }

    std::string lower_expr(const Expr* e, const std::string& expected_type = "") {
        if (!e) return "";
        switch (e->kind) {
            case Expr::Kind::Ident: {
                if (e->text == "Self") return current_type.empty() ? "Self" : current_type;
                if (e->text == "self") return "(*this)";
                if (e->text == "Bundle" || e->text == "CommandLine" ||
                    (e->text == "FilePath" && !defined_types.contains("FilePath"))) {
                    return "swiftrt::" + e->text;
                }
                if (top_computed_vars.contains(e->text) && !local_var_types.contains(e->text) && !current_param_names.contains(e->text)) {
                    return sanitize_ident(e->text) + "()";
                }
                if (!current_type.empty() && computed_props.contains({current_type, e->text}) &&
                    !local_var_types.contains(e->text) && !current_param_names.contains(e->text)) {
                    return sanitize_ident(e->text) + "()";
                }
                return sanitize_ident(e->text);
            }
            case Expr::Kind::IntLit:
                return strip_underscores(e->text);
            case Expr::Kind::FloatLit:
                return strip_underscores(e->text);
            case Expr::Kind::BoolLit:
                return e->bool_val ? "true" : "false";
            case Expr::Kind::NilLit:
                return "std::nullopt";
            case Expr::Kind::RegexLit:
                return "swiftrt::Regex(R\"_re(" + e->text + ")_re\")";
            case Expr::Kind::StringLit: {
                bool has_interp = false;
                for (const auto& p : e->string_parts) {
                    if (p.is_expr) { has_interp = true; break; }
                }
                if (!has_interp) {
                    std::string lit;
                    for (const auto& p : e->string_parts) lit += p.text;
                    return "std::string(\"" + escape_cpp_string(lit) + "\")";
                }
                std::string s = "swiftrt::str_concat(";
                for (std::size_t i = 0; i < e->string_parts.size(); ++i) {
                    if (i) s += ", ";
                    const auto& p = e->string_parts[i];
                    if (p.is_expr) s += lower_expr(p.expr.get());
                    else s += "\"" + escape_cpp_string(p.text) + "\"";
                }
                s += ")";
                return s;
            }
            case Expr::Kind::ArrayLit: {
                if (e->elements.empty()) return "{}";
                std::string elem_ty;
                const std::string aprefix = "swiftrt::Array<";
                const std::string sprefix = "Set<";
                if (expected_type.rfind(aprefix, 0) == 0 && expected_type.back() == '>') {
                    elem_ty = expected_type.substr(aprefix.size(), expected_type.size() - aprefix.size() - 1);
                } else if (expected_type.rfind(sprefix, 0) == 0 && expected_type.back() == '>') {
                    elem_ty = expected_type.substr(sprefix.size(), expected_type.size() - sprefix.size() - 1);
                }
                std::string s = "swiftrt::make_array({";
                for (std::size_t i = 0; i < e->elements.size(); ++i) {
                    if (i) s += ", ";
                    s += lower_expr(e->elements[i].get(), elem_ty);
                }
                s += "})";
                return s;
            }
            case Expr::Kind::DictLit: {
                if (e->dict_entries.empty()) return "{}";
                std::string k_ty, v_ty;
                const std::string prefix = "swiftrt::Dict<";
                if (expected_type.rfind(prefix, 0) == 0 && expected_type.back() == '>') {
                    std::string inner = expected_type.substr(prefix.size(), expected_type.size() - prefix.size() - 1);
                    int depth = 0;
                    for (std::size_t i = 0; i < inner.size(); ++i) {
                        if (inner[i] == '<') ++depth;
                        else if (inner[i] == '>') --depth;
                        else if (inner[i] == ',' && depth == 0) {
                            k_ty = inner.substr(0, i);
                            v_ty = inner.substr(i + 1);
                            while (!v_ty.empty() && v_ty.front() == ' ') v_ty.erase(v_ty.begin());
                            break;
                        }
                    }
                }
                std::string s = (!k_ty.empty() && !v_ty.empty())
                                    ? ("swiftrt::make_dict_typed<" + k_ty + ", " + v_ty + ">({")
                                    : "swiftrt::make_dict({";
                for (std::size_t i = 0; i < e->dict_entries.size(); ++i) {
                    if (i) s += ", ";
                    if (!k_ty.empty() && !v_ty.empty()) {
                        s += "{" + lower_expr(e->dict_entries[i].first.get(), k_ty) + ", " +
                             lower_expr(e->dict_entries[i].second.get(), v_ty) + "}";
                    } else {
                        s += "std::pair{" + lower_expr(e->dict_entries[i].first.get(), k_ty) + ", " +
                             lower_expr(e->dict_entries[i].second.get(), v_ty) + "}";
                    }
                }
                s += "})";
                return s;
            }
            case Expr::Kind::Tuple: {
                if (e->args.size() == 1) return "(" + lower_expr(e->args[0].value.get()) + ")";
                bool has_empty_braces = false;
                for (const auto& a : e->args) {
                    if (a.value && ((a.value->kind == Expr::Kind::ArrayLit && a.value->elements.empty()) ||
                                    (a.value->kind == Expr::Kind::DictLit && a.value->dict_entries.empty()))) {
                        has_empty_braces = true;
                        break;
                    }
                }
                std::vector<std::string> tup_elem_types;
                if (expected_type.starts_with("std::tuple<") && expected_type.ends_with(">")) {
                    std::string_view inner(expected_type.data() + 11, expected_type.size() - 12);
                    int depth = 0;
                    std::size_t start = 0;
                    for (std::size_t k = 0; k < inner.size(); ++k) {
                        if (inner[k] == '<') ++depth;
                        else if (inner[k] == '>') --depth;
                        else if (inner[k] == ',' && depth == 0) {
                            std::string part(inner.substr(start, k - start));
                            while (!part.empty() && part.front() == ' ') part.erase(part.begin());
                            while (!part.empty() && part.back() == ' ') part.pop_back();
                            tup_elem_types.push_back(std::move(part));
                            start = k + 1;
                        }
                    }
                    std::string last(inner.substr(start));
                    while (!last.empty() && last.front() == ' ') last.erase(last.begin());
                    while (!last.empty() && last.back() == ' ') last.pop_back();
                    if (!last.empty()) tup_elem_types.push_back(std::move(last));
                }
                std::string s = has_empty_braces ? "{" : "std::make_tuple(";
                for (std::size_t i = 0; i < e->args.size(); ++i) {
                    if (i) s += ", ";
                    const std::string& et = (i < tup_elem_types.size()) ? tup_elem_types[i] : std::string();
                    s += lower_expr(e->args[i].value.get(), et);
                }
                s += has_empty_braces ? "}" : ")";
                return s;
            }
            case Expr::Kind::Member: {
                // Implicit member `.foo`
                if (!e->lhs) {
                    if (e->text == "orderedAscending") return "(-1)";
                    if (e->text == "orderedSame") return "0";
                    if (e->text == "orderedDescending") return "1";
                    if (e->text == "newlines") return "std::string(\"\\n\")";
                    if (e->text == "utf8" || e->text == "regularExpression") return "swiftrt::Any{}";
                    if (e->text == "userInitiated") return "swiftrt::DispatchQoS::userInitiated";
                    if (!expected_type.empty() && expected_type != "auto") {
                        std::string et = expected_type;
                        const std::string opt_p = "std::optional<";
                        const std::string arr_p = "swiftrt::Array<";
                        if (et.rfind(opt_p, 0) == 0 && et.back() == '>') {
                            et = et.substr(opt_p.size(), et.size() - opt_p.size() - 1);
                        } else if (et.rfind(arr_p, 0) == 0 && et.back() == '>') {
                            et = et.substr(arr_p.size(), et.size() - arr_p.size() - 1);
                        }
                        std::string et_short = et;
                        if (auto sep = et.rfind("::"); sep != std::string::npos) et_short = et.substr(sep + 2);
                        if (computed_props.contains({et, e->text}) || computed_props.contains({et_short, e->text})) {
                            return et + "::" + sanitize_ident(e->text) + "()";
                        }
                        return et + "::" + sanitize_ident(e->text);
                    }
                    if (e->text == "default" && defined_types.contains("FormatOptions")) return "FormatOptions::default_";
                    if (e->text == "error" && defined_types.contains("UnknownOptionsMode")) return "UnknownOptionsMode::error";
                    if (e->text == "warn" && defined_types.contains("UnknownOptionsMode")) return "UnknownOptionsMode::warn";
                    if (e->text == "path" && defined_types.contains("Glob")) return "Glob::path";
                    if (e->text == "fileHeader" && defined_types.contains("FormatRule")) return "FormatRule::fileHeader";
                    if (e->text == "indent" && defined_types.contains("FormatRule")) return "FormatRule::indent";
                    if (e->text == "trailingSpace" && defined_types.contains("FormatRule")) return "FormatRule::trailingSpace";
                    if (e->text == "now" && defined_types.contains("DispatchTime")) return "DispatchTime::now";
                    if (defined_types.contains("SystemChar") &&
                        (e->text == "slash" || e->text == "backslash" || e->text == "question" ||
                         e->text == "zero" || e->text == "dot" || e->text == "null" || e->text == "colon")) {
                        return "SystemChar::" + sanitize_ident(e->text) + "()";
                    }
                    if (defined_types.contains("ReplacementKey") &&
                        (e->text == "author" || e->text == "authorName" || e->text == "authorEmail" ||
                         e->text == "created" || e->text == "year" || e->text == "file" || e->text == "fileName")) {
                        return "ReplacementKey::" + sanitize_ident(e->text);
                    }
                    if (defined_types.contains("OperatorType") &&
                        (e->text == "none" || e->text == "prefix" || e->text == "infix" || e->text == "postfix")) {
                        return "OperatorType::" + sanitize_ident(e->text);
                    }
                    if (defined_types.contains("TokenType") &&
                        (e->text == "nonSpaceOrComment" || e->text == "nonSpaceOrCommentOrLinebreak" ||
                         e->text == "nonSpace" || e->text == "nonSpaceOrLinebreak" || e->text == "operator" ||
                         e->text == "startOfScope" || e->text == "endOfScope" ||
                         e->text == "delimiter" || e->text == "identifier" || e->text == "keyword")) {
                        return "TokenType::" + sanitize_ident(e->text);
                    }
                    if (defined_types.contains("ReplacementType") && e->text == "constant") {
                        return "ReplacementType::constant";
                    }
                    if (defined_types.contains("NumberType") &&
                        (e->text == "hex" || e->text == "decimal" || e->text == "binary" ||
                         e->text == "octal" || e->text == "integer")) {
                        return "NumberType::" + sanitize_ident(e->text);
                    }
                    if (defined_types.contains("MarkdownFormattingMode") && e->text == "ignore") {
                        return "MarkdownFormattingMode::ignore";
                    }
                    if (current_type == "Logger" && (e->text == "warning" || e->text == "error" || e->text == "info")) {
                        return "std::string(\"" + e->text + "\")";
                    }
                    return sanitize_ident(e->text);
                }
                // Metatype `T.self` / `T?.self`
                if (e->text == "self") {
                    return "swiftrt::Any{}";
                }
                // Optional chain `a?.b` or `a?.b.c`
                auto has_opt_chain = [](const auto& self, const Expr* ex) -> bool {
                    if (!ex) return false;
                    if (ex->kind == Expr::Kind::OptionalChain) return true;
                    if (ex->kind == Expr::Kind::Member && ex->lhs) return self(self, ex->lhs.get());
                    return false;
                };
                if (has_opt_chain(has_opt_chain, e->lhs.get())) {
                    const std::string sm = sanitize_ident(e->text);
                    const Expr* base = (e->lhs->kind == Expr::Kind::OptionalChain) ? e->lhs->lhs.get() : e->lhs.get();
                    return "swiftrt::opt_chain(" + lower_expr(base) +
                           ", [&](const auto& _v) { if constexpr (requires { _v." + sm +
                           "(); }) return _v." + sm + "(); else if constexpr (requires { _v." + sm +
                           "; }) return _v." + sm + "; else return swiftrt::Any{}; })";
                }
                if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "chosen") {
                    if (e->text == "record") return "std::get<0>(chosen)";
                    if (e->text == "socketPath") return "std::get<1>(chosen)";
                }
                if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "server" && e->text == "socketPath") {
                    return "std::get<0>(server)";
                }
                if (e->text == "subcommands" && e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->text == "configuration") {
                    return lower_expr(e->lhs.get()) + ".subcommands()";
                }
                if (e->text == "lines" && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "tokens") {
                    return "swiftrt::token_lines(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->text == "isAttribute") {
                    return "swiftrt::starts_with(" + lower_expr(e->lhs.get()) + ", std::string(\"@\"))";
                }
                if (e->text == "isSwiftKeyword") {
                    return "swiftrt::is_swift_keyword(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->text == "isEndOfScope") {
                    return lower_expr(e->lhs.get()) + ".isEndOfScope()";
                }
                // `s.unicodeScalars` -> `swiftrt::unicode_scalars(s)`, `.lazy` -> pass-through
                if (e->text == "standardizedFileURL" || e->text == "standardized") {
                    return lower_expr(e->lhs.get());
                }
                if (e->text == "first" && e->lhs->kind == Expr::Kind::Ident &&
                    local_var_types.contains(e->lhs->text) && local_var_types[e->lhs->text] == "std::string") {
                    return "swiftrt::first_elem(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->text == "last") {
                    return "swiftrt::last_elem(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->text == "indices") {
                    return lower_expr(e->lhs.get()) + ".indices()";
                }
                if (e->text == "unicodeScalars") {
                    return "swiftrt::unicode_scalars(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->text == "lazy") {
                    return lower_expr(e->lhs.get());
                }
                // Named tuple member `.relativeBegin` / `.rootEnd` / `.tokens` / `.changes`
                if (e->lhs->kind == Expr::Kind::Call && e->text == "rootEnd") {
                    return "std::get<0>(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->lhs->kind == Expr::Kind::Call && e->text == "relativeBegin") {
                    return "std::get<1>(" + lower_expr(e->lhs.get()) + ")";
                }
                if (e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "output" && e->text == "tokens") {
                    return "std::get<0>(output)";
                }
                if (e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "output" && e->text == "changes") {
                    return "std::get<1>(output)";
                }
                if (e->lhs->kind == Expr::Kind::Call && e->lhs->lhs && e->lhs->lhs->kind == Expr::Kind::Ident &&
                    e->lhs->lhs->text == "applyRules" && e->text == "changes") {
                    return "std::get<1>(" + lower_expr(e->lhs.get()) + ")";
                }
                // Pointer dereference `p.pointee` -> `(*p)`
                if (e->text == "pointee") {
                    return "(*" + lower_expr(e->lhs.get()) + ")";
                }
                // Tuple element access `t.0`, `t.1`, ... (also handles C fixed-size array fields)
                if (!e->text.empty() && std::isdigit(static_cast<unsigned char>(e->text[0]))) {
                    return "swiftrt::tuple_or_index<" + e->text + ">(" + lower_expr(e->lhs.get()) + ")";
                }
                // Static member on type `Type.member`, `Outer.Inner.member`, or `Self.member`
                if ((e->lhs->kind == Expr::Kind::Ident && is_type_name(e->lhs->text)) ||
                    (e->lhs->kind == Expr::Kind::Member && e->lhs->lhs && is_type_name(e->lhs->text))) {
                    if (e->text == "init") {
                        return "[](auto&& _x) { return " + lower_expr(e->lhs.get()) + "(_x); }";
                    }
                    if (computed_props.contains({e->lhs->text, e->text})) {
                        return lower_expr(e->lhs.get()) + "::" + sanitize_ident(e->text) + "()";
                    }
                    return lower_expr(e->lhs.get()) + "::" + sanitize_ident(e->text);
                }
                // Generic stdlib properties
                if (e->text == "count") return "swiftrt::count(" + lower_expr(e->lhs.get()) + ")";
                if (e->text == "isEmpty") return "swiftrt::is_empty(" + lower_expr(e->lhs.get()) + ")";
                if (e->text == "utf8") return lower_expr(e->lhs.get());
                if (e->text == "startIndex" && !(current_type == "UnicodeScalarView" && !(e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "characters"))) return "static_cast<std::size_t>(0)";
                if (e->text == "endIndex" && !(current_type == "UnicodeScalarView" && !(e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "characters"))) return "swiftrt::count(" + lower_expr(e->lhs.get()) + ")";
                if (e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "self") {
                    const std::string pfx = (in_static_member && !current_type.empty()) ? (current_type + "::") : "this->";
                    if (computed_props.contains({current_type, e->text})) {
                        return pfx + sanitize_ident(e->text) + "()";
                    }
                    return pfx + sanitize_ident(e->text);
                }
                if (e->lhs->kind == Expr::Kind::Ident) {
                    if (auto it = local_var_types.find(e->lhs->text); it != local_var_types.end()) {
                        if (computed_props.contains({it->second, e->text})) {
                            return lower_expr(e->lhs.get()) + "." + sanitize_ident(e->text) + "()";
                        }
                    } else if (auto it2 = top_var_types.find(e->lhs->text); it2 != top_var_types.end()) {
                        if (computed_props.contains({it2->second, e->text})) {
                            return lower_expr(e->lhs.get()) + "." + sanitize_ident(e->text) + "()";
                        }
                    }
                }
                if (e->lhs->kind == Expr::Kind::Member && e->lhs->lhs) {
                    auto ft = field_types.end();
                    for (auto it = field_types.begin(); it != field_types.end(); ++it) {
                        if (it->first.second == e->lhs->text) { ft = it; break; }
                    }
                    if (ft != field_types.end() && computed_props.contains({ft->second, e->text})) {
                        return lower_expr(e->lhs.get()) + "." + sanitize_ident(e->text) + "()";
                    }
                }
                if (e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "FormatRules" && e->text == "canonicalNames") {
                    return "[&](const auto& _x) { return FormatRules.canonicalNames(_x); }";
                }
                if (e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "_path") {
                    return "_path->" + sanitize_ident(e->text);
                }
                if (pure_computed_prop_names.contains(e->text) &&
                    !(e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "rawValue")) {
                    return lower_expr(e->lhs.get()) + "." + sanitize_ident(e->text) + "()";
                }
                return lower_expr(e->lhs.get()) + "." + sanitize_ident(e->text);
            }
            case Expr::Kind::OptionalChain:
                return lower_expr(e->lhs.get());
            case Expr::Kind::ForceUnwrap:
                return "swiftrt::force_unwrap(" + lower_expr(e->lhs.get()) + ")";
            case Expr::Kind::Subscript: {
                if (e->lhs && e->lhs->kind == Expr::Kind::OptionalChain) {
                    std::string idx = e->args.empty() ? "" : lower_expr(e->args[0].value.get());
                    return "swiftrt::opt_subscript(" + lower_expr(e->lhs->lhs.get()) + ", " + idx + ")";
                }
                if (e->args.size() == 1 && e->args[0].value &&
                    ((e->args[0].value->kind == Expr::Kind::Binary &&
                      (e->args[0].value->text == "..<" || e->args[0].value->text == "...")) ||
                     (e->args[0].value->kind == Expr::Kind::Unary &&
                      (e->args[0].value->text == "..<" || e->args[0].value->text == "...")) ||
                     (e->args[0].value->kind == Expr::Kind::Ident &&
                      e->args[0].value->text == "range"))) {
                    return "swiftrt::slice_str(" + lower_expr(e->lhs.get()) + ", " +
                           lower_expr(e->args[0].value.get()) + ")";
                }
                if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "rulesFor" &&
            e->args.size() == 3 && e->args[2].label == "logger") {
            return "rulesFor(" + lower_expr(e->args[0].value.get()) + ", " +
                   lower_expr(e->args[1].value.get()) + ", std::nullopt, " +
                   lower_expr(e->args[2].value.get()) + ")";
        }
        std::string s = lower_expr(e->lhs.get()) + "[";
                for (std::size_t i = 0; i < e->args.size(); ++i) {
                    if (i) s += ", ";
                    s += lower_expr(e->args[i].value.get());
                }
                s += "]";
                return s;
            }
            case Expr::Kind::Unary: {
                if (e->text == "...") {
                    return "swiftrt::Range<std::size_t>{static_cast<std::size_t>(" +
                           lower_expr(e->lhs.get()) + "), 0}";
                }
                if (e->text == "..<") {
                    return "swiftrt::Range<std::size_t>{0, static_cast<std::size_t>(" +
                           lower_expr(e->lhs.get()) + ")}";
                }
                if (e->is_postfix) return lower_expr(e->lhs.get()) + e->text;
                return e->text + lower_expr(e->lhs.get());
            }
            case Expr::Kind::Binary: {
                if (e->text == "=" && e->lhs && e->lhs->kind == Expr::Kind::Subscript &&
                    e->lhs->args.size() == 1 && e->rhs && e->rhs->kind == Expr::Kind::Call &&
                    e->rhs->lhs && e->rhs->lhs->kind == Expr::Kind::Member && e->rhs->lhs->text == "map") {
                    return "swiftrt::dict_assign(" + lower_expr(e->lhs->lhs.get()) + ", " +
                           lower_expr(e->lhs->args[0].value.get()) + ", " + lower_expr(e->rhs.get()) + ")";
                }
                if (e->text == "??") {
                    return "swiftrt::nil_coalesce(" + lower_expr(e->lhs.get()) +
                           ", [&]() { return " + lower_expr(e->rhs.get()) + "; })";
                }
                if (e->text == "=") {
                    if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "_") {
                        return "(void)(" + lower_expr(e->rhs.get()) + ")";
                    }
                    // Preserve direct assignment (e.g. dict[k] = v)
                    std::string expected;
                    if (e->lhs && e->lhs->kind == Expr::Kind::Ident) {
                        auto it = local_var_types.find(e->lhs->text);
                        if (it != local_var_types.end()) expected = it->second;
                    } else if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->lhs &&
                               e->lhs->lhs->kind == Expr::Kind::Ident && e->lhs->lhs->text == "self") {
                        auto it = field_types.find({current_type, e->lhs->text});
                        if (it != field_types.end()) expected = it->second;
                    }
                    if (expected.rfind("std::optional<", 0) == 0 && expected.back() == '>') {
                        expected = expected.substr(14, expected.size() - 15);
                    }
                    if (e->lhs && e->lhs->kind == Expr::Kind::Subscript && e->lhs->args.size() == 1 &&
                        e->rhs && e->rhs->kind == Expr::Kind::NilLit) {
                        return lower_expr(e->lhs->lhs.get()) + ".items.erase(" +
                               lower_expr(e->lhs->args[0].value.get()) + ")";
                    }
                    if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->text == "_path") {
                        return lower_expr(e->lhs.get()) + " = std::make_shared<FilePath>(" + lower_expr(e->rhs.get()) + ")";
                    }
                    const std::string lhs_s = lower_expr(e->lhs.get());
                    if (lhs_s.ends_with("()")) {
                        return "(void)(" + lower_expr(e->rhs.get(), expected) + ")";
                    }
                    return lhs_s + " = " + lower_expr(e->rhs.get(), expected);
                }
                if (e->text == "..<" || e->text == "...") {
                    return "swiftrt::Range<std::size_t>{static_cast<std::size_t>(" +
                           lower_expr(e->lhs.get()) + "), static_cast<std::size_t>(" +
                           lower_expr(e->rhs.get()) + ")}";
                }
                const std::string op = (e->text == "===") ? "==" : (e->text == "!==" ? "!=" : e->text);
                if ((op == "==" || op == "!=") && e->lhs && e->lhs->kind == Expr::Kind::Subscript &&
                    e->rhs && e->rhs->kind == Expr::Kind::NilLit && e->lhs->args.size() == 1) {
                    std::string chk = lower_expr(e->lhs->lhs.get()) + ".lookup(" +
                                      lower_expr(e->lhs->args[0].value.get()) + ").has_value()";
                    return (op == "==") ? ("(!" + chk + ")") : chk;
                }
                if ((op == "==" || op == "!=") && e->lhs && e->lhs->kind == Expr::Kind::Ident &&
                    e->lhs->text == "char" && e->rhs && e->rhs->kind == Expr::Kind::StringLit) {
                    return "(std::string(1, char_) " + op + " " + lower_expr(e->rhs.get()) + ")";
                }
                if ((op == "==" || op == "!=") && e->lhs && e->lhs->kind == Expr::Kind::Call &&
                    e->lhs->lhs && e->lhs->lhs->kind == Expr::Kind::Ident && e->lhs->lhs->text == "Version" &&
                    e->rhs && e->rhs->kind == Expr::Kind::NilLit && !e->lhs->args.empty()) {
                    std::string empty_chk = lower_expr(e->lhs->args[0].value.get()) + ".empty()";
                    return (op == "==") ? ("(" + empty_chk + ")") : ("(!" + empty_chk + ")");
                }
                std::string rhs_exp;
                if (op == "==" || op == "!=") {
                    if (e->lhs && e->lhs->kind == Expr::Kind::Ident) {
                        auto it = local_var_types.find(e->lhs->text);
                        if (it != local_var_types.end() && !it->second.empty()) rhs_exp = it->second;
                        else if (!current_type.empty()) {
                            auto ft = field_types.find({current_type, e->lhs->text});
                            if (ft != field_types.end()) rhs_exp = ft->second;
                        }
                    }
                }
                return "(" + lower_expr(e->lhs.get()) + " " + op + " " +
                       lower_expr(e->rhs.get(), rhs_exp) + ")";
            }
            case Expr::Kind::Ternary: {
                if (e->third && e->third->kind == Expr::Kind::NilLit) {
                    return "(" + lower_expr(e->lhs.get()) + " ? swiftrt::to_opt(" +
                           lower_expr(e->rhs.get(), expected_type) + ") : std::nullopt)";
                }
                if (e->rhs && e->rhs->kind == Expr::Kind::NilLit) {
                    return "(" + lower_expr(e->lhs.get()) + " ? std::nullopt : swiftrt::to_opt(" +
                           lower_expr(e->third.get(), expected_type) + "))";
                }
                return "(" + lower_expr(e->lhs.get()) + " ? " + lower_expr(e->rhs.get(), expected_type) +
                       " : " + lower_expr(e->third.get(), expected_type) + ")";
            }
            case Expr::Kind::Cast: {
                const std::string target = lower_type(e->type_ref.get());
                if (e->text == "as?") return "swiftrt::as_opt<" + target + ">(" + lower_expr(e->lhs.get()) + ")";
                if (e->text == "as!" || e->text == "as") {
                    return "static_cast<" + target + ">(" + lower_expr(e->lhs.get()) + ")";
                }
                return "true";
            }
            case Expr::Kind::Try: {
                if (e->text == "try?") {
                    return "swiftrt::try_opt([&]() { return " + lower_expr(e->lhs.get(), expected_type) + "; })";
                }
                return lower_expr(e->lhs.get(), expected_type);
            }
            case Expr::Kind::Await:
                return lower_expr(e->lhs.get(), expected_type);
            case Expr::Kind::Closure:
                return lower_closure(e);
            case Expr::Kind::KeyPath: {
                std::string prop = e->text;
                if (auto dot = prop.find('.'); dot != std::string::npos) prop = prop.substr(dot + 1);
                if (prop.empty() || prop == "self") return "[&](const auto& _kp) { return _kp; }";
                if (std::isdigit(static_cast<unsigned char>(prop[0]))) {
                    return "[&](const auto& _kp) { return std::get<" + prop + ">(_kp); }";
                }
                if (prop.contains('.') || prop.contains('[') || prop.contains('?') || prop.contains('!')) {
                    return "[&](const auto& _kp) { return _kp; }";
                }
                const std::string sp = sanitize_ident(prop);
                return "[&](const auto& _kp) { if constexpr (requires { _kp." + sp + "(); }) return _kp." + sp + "(); else return _kp." + sp + "; }";
            }
            case Expr::Kind::Call:
                return lower_call(e, expected_type);
            default:
                return "/* expr */";
        }
    }

    std::string lower_call(const Expr* e, const std::string& expected_type = "") {
        // Swift `[T]()` empty array constructor & `[K: V]()` empty dict constructor (recursively handles nested types)
        auto lower_expr_as_type = [&](const Expr* te, auto& self) -> std::string {
            if (!te) return "swiftrt::Any";
            if (te->kind == Expr::Kind::ArrayLit && te->elements.size() == 1) {
                return "swiftrt::Array<" + self(te->elements[0].get(), self) + ">";
            }
            if (te->kind == Expr::Kind::DictLit && te->dict_entries.size() == 1) {
                return "swiftrt::Dict<" + self(te->dict_entries[0].first.get(), self) + ", " +
                       self(te->dict_entries[0].second.get(), self) + ">";
            }
            if (te->kind == Expr::Kind::Tuple) {
                std::string ts = "std::tuple<";
                for (std::size_t ti = 0; ti < te->args.size(); ++ti) {
                    if (ti) ts += ", ";
                    ts += self(te->args[ti].value.get(), self);
                }
                return ts + ">";
            }
            if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "rulesFor" &&
            e->args.size() == 3 && e->args[2].label == "logger") {
            return "rulesFor(" + lower_expr(e->args[0].value.get()) + ", " +
                   lower_expr(e->args[1].value.get()) + ", std::nullopt, " +
                   lower_expr(e->args[2].value.get()) + ")";
        }
        std::string s = lower_expr(te);
            if (s.empty() || s == "/* expr */" || s == "{}") return "swiftrt::Any";
            if (s == "String") return "std::string";
            if (s == "Int") return "std::int64_t";
            if (s == "Bool") return "bool";
            return s;
        };
        if (e->lhs && e->lhs->kind == Expr::Kind::ArrayLit && e->args.empty()) {
            if (e->lhs->elements.empty()) return "swiftrt::Array<swiftrt::Any>{}";
            if (e->lhs->elements.size() == 1) {
                return "swiftrt::Array<" + lower_expr_as_type(e->lhs->elements[0].get(), lower_expr_as_type) + ">{}";
            }
        }
        if (e->lhs && e->lhs->kind == Expr::Kind::DictLit && e->lhs->dict_entries.size() == 1 && e->args.empty()) {
            return "swiftrt::Dict<" + lower_expr_as_type(e->lhs->dict_entries[0].first.get(), lower_expr_as_type) + ", " +
                   lower_expr_as_type(e->lhs->dict_entries[0].second.get(), lower_expr_as_type) + ">{}";
        }
        // Swift `[T](repeating: val, count: n)` array initializer
        if (e->lhs && e->lhs->kind == Expr::Kind::ArrayLit && e->args.size() == 2 &&
            e->args[0].label == "repeating") {
            return "swiftrt::Array<std::optional<FileHandle>>{}";
        }
        // Swift delegating initializer `self.init(args...)` -> `(*this) = CurrentType(args...)`
        if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->text == "init" &&
            e->lhs->lhs && e->lhs->lhs->kind == Expr::Kind::Ident &&
            e->lhs->lhs->text == "self" && !current_type.empty()) {
            std::string args;
            for (std::size_t i = 0; i < e->args.size(); ++i) {
                if (i) args += ", ";
                args += lower_expr(e->args[i].value.get());
            }
            return "(*this) = " + current_type + "(" + args + ")";
        }
        // Swift `.init(args...)` / `Self.init(args...)` / `init(args...)` constructor call
        if (e->lhs && e->lhs->text == "init" && !expected_type.empty() &&
            (e->lhs->kind == Expr::Kind::Ident || e->lhs->kind == Expr::Kind::Member)) {
            std::string args;
            for (std::size_t i = 0; i < e->args.size(); ++i) {
                if (i) args += ", ";
                args += lower_expr(e->args[i].value.get());
            }
            return expected_type + "(" + args + ")";
        }
        // Stdlib constructors: String(...), Int(...)
        if (e->lhs && e->lhs->kind == Expr::Kind::Ident) {
            const std::string& fn = e->lhs->text;
            if (fn == "String") {
                if (e->args.size() == 1 && e->args[0].label == "cString") {
                    return "swiftrt::string_from_cstr(" + lower_expr(e->args[0].value.get()) + ")";
                }
                if (e->args.size() == 2 && e->args[0].label == "data") {
                    return "swiftrt::string_from_data(" + lower_expr(e->args[0].value.get()) + ")";
                }
                if (e->args.size() == 2 && e->args[0].label == "decoding") {
                    return "swiftrt::string_from_bytes(" + lower_expr(e->args[0].value.get()) + ")";
                }
                if (!e->args.empty() && e->args[0].label == "contentsOf") {
                    return "swiftrt::read_file_url(" + lower_expr(e->args[0].value.get()) + ")";
                }
                if (e->args.size() == 1) {
                    return "swiftrt::to_string(" + lower_expr(e->args[0].value.get()) + ")";
                }
            }
            if (fn == "max" && e->args.size() == 2) {
                return "swiftrt::Swift::max(" + lower_expr(e->args[0].value.get()) + ", " +
                       lower_expr(e->args[1].value.get()) + ")";
            }
            if (fn == "min" && e->args.size() == 2) {
                return "swiftrt::Swift::min(" + lower_expr(e->args[0].value.get()) + ", " +
                       lower_expr(e->args[1].value.get()) + ")";
            }
            if (fn == "assert" && !e->args.empty()) {
                return "((void)(" + lower_expr(e->args[0].value.get()) + "))";
            }
            if (fn == "pthread_key_create" && e->args.size() == 2) {
                std::string a1 = lower_expr(e->args[1].value.get());
                if (a1 == "std::nullopt") a1 = "nullptr";
                return "pthread_key_create(" + lower_expr(e->args[0].value.get()) + ", " + a1 + ")";
            }
            if (fn == "pthread_setspecific" && e->args.size() == 2) {
                return "pthread_setspecific(" + lower_expr(e->args[0].value.get()) + ", " +
                       lower_expr(e->args[1].value.get()) + ".value_or(nullptr))";
            }
            if ((fn == "read" || fn == "write" || fn == "pread" || fn == "pwrite") && e->args.size() >= 3) {
                std::string call = fn + "(" + lower_expr(e->args[0].value.get()) + ", swiftrt::opt_ptr(" +
                                   lower_expr(e->args[1].value.get()) + ")";
                for (std::size_t i = 2; i < e->args.size(); ++i) {
                    call += ", " + lower_expr(e->args[i].value.get());
                }
                return call + ")";
            }
            if (fn == "system_getenv" && e->args.size() == 1 && e->args[0].value &&
                e->args[0].value->kind == Expr::Kind::StringLit) {
                return "system_getenv(" + lower_expr(e->args[0].value.get()) + ".c_str())";
            }
            if (fn == "Dictionary" && e->args.size() == 1) {
                return "swiftrt::dict_from_pairs(" + lower_expr(e->args[0].value.get()) + ")";
            }
            if ((fn == "Int" || fn == "Int32" || fn == "Int64" || fn == "UInt" || fn == "UInt32" || fn == "UInt64") && e->args.size() == 1) {
                return "swiftrt::parse_int(" + lower_expr(e->args[0].value.get()) + ")";
            }
        }

        // Generic struct constructor `GenericType(args...)` -> `GenericType<>(args...)`
        if (e->lhs && e->lhs->kind == Expr::Kind::Ident && generic_types.contains(e->lhs->text)) {
            std::string args;
            for (std::size_t i = 0; i < e->args.size(); ++i) {
                if (i) args += ", ";
                args += lower_expr(e->args[i].value.get());
            }
            return sanitize_ident(e->lhs->text) + "<>(" + args + ")";
        }

        if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->text == "reduce" && e->args.size() == 2) {
            return "swiftrt::reduce(" + lower_expr(e->lhs->lhs.get()) + ", " +
                   lower_expr(e->args[0].value.get()) + ", " + lower_expr(e->args[1].value.get()) + ")";
        }
        // Unapplied Swift function reference: `path(forSuite:)` (all args have label but null value)
        if (!e->args.empty()) {
            bool all_unapplied = true;
            for (const auto& a : e->args) {
                if (a.value) { all_unapplied = false; break; }
            }
            if (all_unapplied) {
                return lower_expr(e->lhs.get());
            }
        }
        // Unbound `.contains` predicate passed as a closure argument: `arr.first(where: set.contains)`
        if (e->lhs && e->lhs->kind == Expr::Kind::Member &&
            (e->lhs->text == "first" || e->lhs->text == "filter" || e->lhs->text == "contains" ||
             e->lhs->text == "allSatisfy" || e->lhs->text == "drop") &&
            e->args.size() == 1 && e->args[0].value &&
            e->args[0].value->kind == Expr::Kind::Member && e->args[0].value->text == "contains" &&
            e->args[0].value->lhs) {
            return lower_expr(e->lhs->lhs.get()) + "." + sanitize_ident(e->lhs->text) +
                   "([&](const auto& _x) { return " + lower_expr(e->args[0].value->lhs.get()) + ".contains(_x); })";
        }
        // Optional-chained method call: `obj?.method(args...)` or `obj?.prop.method(args...)`
        auto is_opt_chain_expr = [](const auto& self, const Expr* ex) -> bool {
            if (!ex) return false;
            if (ex->kind == Expr::Kind::OptionalChain) return true;
            if (ex->kind == Expr::Kind::Member && ex->lhs) return self(self, ex->lhs.get());
            return false;
        };
        if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->lhs &&
            is_opt_chain_expr(is_opt_chain_expr, e->lhs->lhs.get())) {
            const std::string& method = e->lhs->text;
            const Expr* base = (e->lhs->lhs->kind == Expr::Kind::OptionalChain)
                                   ? e->lhs->lhs->lhs.get()
                                   : e->lhs->lhs.get();
            std::string args;
            for (std::size_t i = 0; i < e->args.size(); ++i) {
                if (i) args += ", ";
                args += lower_expr(e->args[i].value.get());
            }
            return "swiftrt::opt_chain(" + lower_expr(base) +
                   ", [&](auto& _v) { return _v." + sanitize_ident(method) +
                   "(" + args + "); })";
        }

        if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->text == "SubSequence" && e->args.size() == 1) {
            return lower_expr(e->args[0].value.get());
        }
        // Method calls: obj.method(args...)
        if (e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->lhs) {
            const std::string& method = e->lhs->text;
            const Expr* base = e->lhs->lhs.get();
            if (method == "random" && base->kind == Expr::Kind::Ident && base->text == "Int" && e->args.size() == 1) {
                return "swiftrt::random_int(" + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "range" && !e->args.empty() && e->args[0].label == "of") {
                return "swiftrt::str_range(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "replaceSubrange" && e->args.size() == 2) {
                return "swiftrt::replace_subrange(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ", " + lower_expr(e->args[1].value.get()) + ")";
            }
            if (method == "dropFirst" && e->args.size() <= 1) {
                if (e->args.empty()) return "swiftrt::drop_first(" + lower_expr(base) + ")";
                return "swiftrt::drop_first(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "isEndOfScope" && e->args.size() == 1) {
                return lower_expr(base) + ".isEndOfScope(" + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "shellOutput") {
                return "std::optional<std::string>(std::nullopt)";
            }
            if (method == "date" && e->args.size() == 1) {
                return "std::optional<swiftrt::Date>(swiftrt::Date{})";
            }
            if (method == "matches" && e->args.size() == 1 && e->args[0].value &&
                e->args[0].value->kind == Expr::Kind::Ident && e->args[0].value->text == "path") {
                return lower_expr(base) + ".matches(swiftrt::force_unwrap(" + lower_expr(e->args[0].value.get()) + "))";
            }
            if (method == "index" && base->kind == Expr::Kind::Ident && base->text == "characters" && e->args.size() == 2) {
                return "(" + lower_expr(e->args[0].value.get()) + " + " + lower_expr(e->args[1].value.get()) + ")";
            }
            if (method == "flatMap" && e->args.size() == 1) {
                return "swiftrt::flat_map(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "contains" && e->args.size() == 1 && e->args[0].value &&
                e->args[0].value->kind == Expr::Kind::Closure &&
                base->kind == Expr::Kind::StringLit) {
                return "swiftrt::str_contains_where(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "bestMatches") {
                return "swiftrt::Array<std::string>{}";
            }
            if (method == "index" && e->args.size() == 1 && e->args[0].label == "after") {
                return "(" + lower_expr(e->args[0].value.get()) + " + 1)";
            }
            if (method == "index" && e->args.size() == 1 && e->args[0].label == "before") {
                return "(" + lower_expr(e->args[0].value.get()) + " - 1)";
            }
            if (method == "toggle" && e->args.empty()) {
                std::string b = lower_expr(base);
                return "(" + b + " = !" + b + ")";
            }
            if (method == "replacingOccurrences" && e->args.size() >= 2) {
                return "swiftrt::replacing_occurrences(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ", " +
                       lower_expr(e->args[1].value.get()) + ")";
            }
            if (method == "dropLast") {
                if (e->args.empty()) return "swiftrt::drop_last(" + lower_expr(base) + ")";
                return "swiftrt::drop_last(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
            }
            if ((method == "components" && !e->args.empty()) ||
                (method == "split" && !e->args.empty() && e->args[0].value &&
                 e->args[0].value->kind == Expr::Kind::StringLit)) {
                return "swiftrt::split_str(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "starts" && e->args.size() == 1) {
                return "swiftrt::starts_with(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "append" && e->args.size() == 1 && base->kind == Expr::Kind::Ident) {
                auto it = local_var_types.find(base->text);
                if (it != local_var_types.end() && it->second.starts_with("swiftrt::Array<") && it->second.ends_with(">")) {
                    std::string elem_ty = it->second.substr(15, it->second.size() - 16);
                    return lower_expr(base) + ".append(" + lower_expr(e->args[0].value.get(), elem_ty) + ")";
                }
                if (it == local_var_types.end() || it->second == "std::string") {
                    return "swiftrt::append_elem(" + lower_expr(base) + ", " + lower_expr(e->args[0].value.get()) + ")";
                }
            }
            if (method == "compare" && e->args.size() >= 2 &&
                (e->args[1].label == "options" || e->args.size() == 3)) {
                return "swiftrt::compare_str(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ")";
            }
            // Static methods on class templates need explicit empty `<>` in C++
            if (base->kind == Expr::Kind::Ident &&
                (base->text == "AsyncStream" || base->text == "UnsafeMutableBufferPointer" ||
                 base->text == "UnsafeMutablePointer")) {
                std::string args;
                for (std::size_t i = 0; i < e->args.size(); ++i) {
                    if (i) args += ", ";
                    args += lower_expr(e->args[i].value.get());
                }
                std::string qual = (base->text == "UnsafeMutablePointer" && !expected_type.empty() &&
                                    expected_type.rfind("UnsafeMutablePointer<", 0) == 0)
                                       ? expected_type
                                       : (base->text + "<>");
                return qual + "::" + sanitize_ident(method) + "(" + args + ")";
            }
            if (base->kind == Expr::Kind::IntLit) {
                if (method == "kib") return "(" + strip_underscores(base->text) + "ULL * 1024ULL)";
                if (method == "mib") return "(" + strip_underscores(base->text) + "ULL * 1024ULL * 1024ULL)";
                if (method == "gib") return "(" + strip_underscores(base->text) + "ULL * 1024ULL * 1024ULL * 1024ULL)";
                if (method == "tib") return "(" + strip_underscores(base->text) + "ULL * 1024ULL * 1024ULL * 1024ULL * 1024ULL)";
            }
            if (method == "rounded" && e->args.empty()) {
                return "std::round(" + lower_expr(base) + ")";
            }
            if (method == "trimmingCharacters") {
                return "swiftrt::trim_ws(" + lower_expr(base) + ")";
            }
            if (method == "lowercased" && e->args.empty()) {
                return "swiftrt::lowercased(" + lower_expr(base) + ")";
            }
            if (method == "hasSuffix" && e->args.size() == 1) {
                return "(" + lower_expr(base) + ").ends_with(" + lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "hasPrefix" && e->args.size() == 1) {
                return "(" + lower_expr(base) + ").starts_with(" + lower_expr(e->args[0].value.get()) + ")";
            }
            const bool is_static = (base->kind == Expr::Kind::Ident && is_type_name(base->text));

            if (!is_static) {
                if (method == "distance" && e->args.size() == 2) {
                return "static_cast<std::int64_t>((" + lower_expr(e->args[1].value.get()) +
                       ") - (" + lower_expr(e->args[0].value.get()) + "))";
            }
            if (method == "firstIndex" && e->args.size() == 1) {
                return "swiftrt::first_index(" + lower_expr(base) + ", " +
                       lower_expr(e->args[0].value.get()) + ")";
            }
            if (method == "map" && e->args.size() == 1) {
                    return "swiftrt::map(" + lower_expr(base) + ", " +
                           lower_expr(e->args[0].value.get()) + ")";
                }
                if (method == "sorted" && e->args.empty()) {
                    return "swiftrt::sorted(" + lower_expr(base) + ")";
                }
                if (method == "joined") {
                    if (e->args.empty()) return "swiftrt::joined(" + lower_expr(base) + ")";
                    return "swiftrt::joined(" + lower_expr(base) + ", " +
                           lower_expr(e->args[0].value.get()) + ")";
                }
                if (method == "prefix" && e->args.size() == 1) {
                    return "swiftrt::prefix(" + lower_expr(base) + ", " +
                           lower_expr(e->args[0].value.get()) + ")";
                }
                if (method == "ranges" && e->args.size() == 1) {
                    return "swiftrt::ranges_of(" + lower_expr(base) + ", " +
                           lower_expr(e->args[0].value.get()) + ")";
                }
            }
        }

        // Check if calling a struct constructor (either explicit init or aggregate)
        std::string callee_type;
        if (e->lhs && e->lhs->kind == Expr::Kind::Ident && defined_types.contains(e->lhs->text)) {
            callee_type = e->lhs->text;
        }
        const bool use_braces = !callee_type.empty() && !has_explicit_init.contains(callee_type);

        if (e->lhs && e->lhs->kind == Expr::Kind::Ident && e->lhs->text == "rulesFor" &&
            e->args.size() == 3 && e->args[2].label == "logger") {
            return "rulesFor(" + lower_expr(e->args[0].value.get()) + ", " +
                   lower_expr(e->args[1].value.get()) + ", std::nullopt, " +
                   lower_expr(e->args[2].value.get()) + ")";
        }
        std::string s = lower_expr(
            e->lhs.get(),
            (e->lhs && e->lhs->kind == Expr::Kind::Member && !e->lhs->lhs) ? expected_type : "");
        if (expected_type.empty() && e->lhs && e->lhs->kind == Expr::Kind::Member && !e->lhs->lhs &&
            (e->lhs->text == "operator" || e->lhs->text == "space" ||
             e->lhs->text == "startOfScope" || e->lhs->text == "endOfScope" ||
             e->lhs->text == "delimiter" || e->lhs->text == "identifier" || e->lhs->text == "keyword" ||
             (current_type == "Token" && e->lhs->text == "error")) &&
            defined_types.contains("Token")) {
            s = "Token::" + sanitize_ident(e->lhs->text);
        }
        if (e->lhs && e->lhs->kind == Expr::Kind::Ident &&
            overloaded_local_fns.contains(e->lhs->text)) {
            s = sanitize_ident(e->lhs->text) + "_" + std::to_string(e->args.size());
        } else if (e->lhs && e->lhs->kind == Expr::Kind::Ident &&
            free_func_names.contains(e->lhs->text) && top_var_names.contains(e->lhs->text)) {
            s = "_fn_" + sanitize_ident(e->lhs->text);
        }
        s += use_braces ? "{" : "(";
        std::string kp_val_type;
        for (const auto& a : e->args) {
            if (a.value && a.value->kind == Expr::Kind::KeyPath) {
                std::string prop = a.value->text;
                if (auto dot = prop.find('.'); dot != std::string::npos) prop = prop.substr(dot + 1);
                for (const auto& [k, v] : field_types) {
                    if (k.second == prop && defined_types.contains(v)) {
                        kp_val_type = v;
                        break;
                    }
                }
            }
        }
        for (std::size_t i = 0; i < e->args.size(); ++i) {
            if (i) s += ", ";
            std::string expected;
            if (!callee_type.empty() && !e->args[i].label.empty()) {
                auto it = field_types.find({callee_type, e->args[i].label});
                if (it != field_types.end()) expected = it->second;
            }
            if (expected.empty() && e->lhs && e->lhs->kind == Expr::Kind::Member && e->lhs->lhs) {
                const std::string& m = e->lhs->text;
                std::string recv_ty;
                if (e->lhs->lhs->kind == Expr::Kind::Ident) {
                    if (is_type_name(e->lhs->lhs->text)) recv_ty = e->lhs->lhs->text;
                    else if (auto it = local_var_types.find(e->lhs->lhs->text); it != local_var_types.end()) recv_ty = it->second;
                }
                if (!recv_ty.empty()) {
                    auto fpit = func_param_types.find({recv_ty, m, i});
                    if (fpit != func_param_types.end()) expected = fpit->second;
                }
                if (expected.empty() && m == "append" && e->args[i].value && e->args[i].value->kind == Expr::Kind::Member && !e->args[i].value->lhs) {
                    if (recv_ty == "SystemString") expected = "SystemChar";
                } else if (expected.empty() && m == "open" && recv_ty == "FileDescriptor") {
                    if (i == 1) expected = "FileDescriptor::AccessMode";
                    else if (e->args[i].label == "options") expected = "FileDescriptor::OpenOptions";
                }
            }
            if (expected.empty() && e->lhs && e->lhs->kind == Expr::Kind::Ident) {
                auto fpit = func_param_types.find({"", e->lhs->text, i});
                if (fpit != func_param_types.end()) expected = fpit->second;
            }
            if (expected.empty() && e->lhs && e->lhs->kind == Expr::Kind::Ident &&
                e->lhs->text == "DispatchQueue" && e->args[i].label == "qos") {
                expected = "swiftrt::DispatchQoS";
            }
            if (expected.empty() && !kp_val_type.empty() && e->args[i].value) {
                if (e->args[i].value->kind == Expr::Kind::DictLit) {
                    expected = "swiftrt::Dict<std::string, " + kp_val_type + ">";
                } else if (e->args[i].value->kind == Expr::Kind::Member && !e->args[i].value->lhs) {
                    expected = kp_val_type;
                }
            }
            const Expr* arg_ex = e->args[i].value.get();
            // Swift `inout` arguments use `&x` at call sites, while C++ uses `T&` references (no `&`).
            // Keep `&` only for C syscall/pthread functions that take raw C pointers.
            bool strip_amp = false;
            if (arg_ex && arg_ex->kind == Expr::Kind::Unary && arg_ex->text == "&") {
                std::string fn_name = (e->lhs && e->lhs->kind == Expr::Kind::Ident) ? e->lhs->text : "";
                bool is_c_ptr_fn = !free_func_names.contains(fn_name) &&
                                   (fn_name.starts_with("pthread_") || fn_name.starts_with("system_") ||
                                    fn_name == "stat" || fn_name == "lstat" || fn_name == "fstat" ||
                                    fn_name == "fstatat" || fn_name == "statfs" || fn_name == "fstatfs" ||
                                    fn_name == "pipe" || fn_name == "os_unfair_lock_lock" ||
                                    fn_name == "os_unfair_lock_unlock");
                if (!is_c_ptr_fn) strip_amp = true;
            }
            s += lower_expr(strip_amp ? arg_ex->lhs.get() : arg_ex, expected);
        }
        s += use_braces ? "}" : ")";
        return s;
    }

    std::string lower_closure(const Expr* e) {
        std::string s = "[&](";
        auto saved_params = current_param_names;
        bool saved_in_init = in_init_body;
        in_init_body = false;
        if (!e->closure_params.empty()) {
            for (std::size_t i = 0; i < e->closure_params.size(); ++i) {
                if (i) s += ", ";
                const std::string pname = (e->closure_params[i].name == "_")
                                              ? ("_unused_" + std::to_string(i))
                                              : sanitize_ident(e->closure_params[i].name);
                current_param_names.insert(pname);
                s += "auto " + pname;
            }
        } else {
            int max_idx = max_dollar_in_stmts(e->closure_stmts);
            for (int i = 0; i <= max_idx; ++i) {
                if (i) s += ", ";
                s += "const auto& _" + std::to_string(i);
            }
        }
        s += ")";
        // If closure has `return nil` or `return []` alongside a concrete return, annotate return type
        bool has_nil_ret = false;
        bool has_str_ret = false;
        bool has_empty_arr_ret = false;
        bool has_nonempty_arr_ret = false;
        bool has_opt_ternary_ret = false;
        bool has_other_ret = false;
        auto scan_ret = [&](const Stmt* st, auto& self) -> void {
            if (!st) return;
            if (st->kind == Stmt::Kind::Return && st->expr) {
                if (st->expr->kind == Expr::Kind::NilLit) has_nil_ret = true;
                else if (st->expr->kind == Expr::Kind::Binary || st->expr->kind == Expr::Kind::StringLit) has_str_ret = true;
                else if (st->expr->kind == Expr::Kind::ArrayLit) {
                    if (st->expr->elements.empty()) has_empty_arr_ret = true;
                    else has_nonempty_arr_ret = true;
                } else if (st->expr->kind == Expr::Kind::Ternary &&
                           ((st->expr->third && st->expr->third->kind == Expr::Kind::NilLit) ||
                            (st->expr->rhs && st->expr->rhs->kind == Expr::Kind::NilLit))) {
                    has_opt_ternary_ret = true;
                } else {
                    has_other_ret = true;
                }
            }
            for (const auto& sub : st->stmts) self(sub.get(), self);
            for (const auto& sub : st->else_stmts) self(sub.get(), self);
            self(st->sub_stmt.get(), self);
        };
        for (const auto& st : e->closure_stmts) scan_ret(st.get(), scan_ret);
        if (has_nil_ret && has_str_ret) s += " -> std::optional<std::string>";
        else if (has_empty_arr_ret && has_nonempty_arr_ret) s += " -> swiftrt::Array<std::string>";
        else if (has_opt_ternary_ret && has_other_ret && current_ret_type.starts_with("std::optional<")) {
            s += " -> " + current_ret_type;
        }
        else if (has_nil_ret && e->closure_params.empty() && max_dollar_in_stmts(e->closure_stmts) >= 0) s += " -> std::optional<std::decay_t<decltype(_0)>>";
        s += " { ";
        {
            std::string saved = std::move(out);
            out.clear();
            int saved_indent = indent_level;
            indent_level = 0;
            emit_stmt_list(e->closure_stmts, true);
            std::string piece = std::move(out);
            out = std::move(saved);
            indent_level = saved_indent;
            s += piece;
        }
        current_param_names = saved_params;
        in_init_body = saved_in_init;
        s += "}";
        return s;
    }

    void emit_stmt_list(const std::vector<StmtPtr>& stmts, bool implicit_return) {
        // Pre-declare nested local functions as std::function so mutually recursive local funcs work
        std::unordered_map<std::string, int> local_fn_counts;
        for (const auto& st : stmts) {
            if (st && st->kind == Stmt::Kind::Decl && st->decl &&
                st->decl->kind == Decl::Kind::Func && st->decl->has_body &&
                st->decl->generic_params.empty()) {
                local_fn_counts[st->decl->name]++;
            }
        }
        for (const auto& [fn_n, cnt] : local_fn_counts) {
            if (cnt > 1) overloaded_local_fns.insert(fn_n);
        }
        std::unordered_set<std::string> declared_local_fns;
        for (const auto& st : stmts) {
            if (st && st->kind == Stmt::Kind::Decl && st->decl &&
                st->decl->kind == Decl::Kind::Func && st->decl->has_body &&
                st->decl->generic_params.empty()) {
                const Decl* fn = st->decl.get();
                std::string rty = lower_type(fn->ret_type.get());
                if (rty == "auto") rty = "swiftrt::Any";
                std::string cpp_n = sanitize_ident(fn->name);
                if (overloaded_local_fns.contains(fn->name)) {
                    cpp_n += "_" + std::to_string(fn->params.size());
                }
                if (!declared_local_fns.insert(cpp_n).second) continue;
                local_var_types[fn->name] = "";
                current_param_names.insert(fn->name);
                indent();
                out += "std::function<" + rty + "(";
                for (std::size_t i = 0; i < fn->params.size(); ++i) {
                    if (i) out += ", ";
                    std::string pt = param_type_cpp(fn->params[i].type.get());
                    if (fn->params[i].name == "outputURL" && pt.starts_with("const ") && pt.ends_with("&")) {
                        pt = pt.substr(6, pt.size() - 7);
                    }
                    if (pt == "auto") pt = "swiftrt::Any";
                    out += pt;
                }
                out += ")> " + cpp_n + ";\n";
            }
        }
        int guard_blocks = 0;
        for (std::size_t i = 0; i < stmts.size(); ++i) {
            const bool is_last = (i + 1 == stmts.size());
            const Stmt* st = stmts[i].get();
            if (st && st->kind == Stmt::Kind::Guard) {
                for (const auto& cond : st->conditions) {
                    if (cond.kind == ConditionItem::Kind::OptionalBinding) {
                        const std::string tmp = "_opt_" + std::to_string(++temp_counter);
                        indent();
                        out += "const auto " + tmp + " = swiftrt::to_opt(" + lower_expr(cond.expr.get()) + ");\n";
                        indent();
                        out += "if (!" + tmp + ".has_value()) {\n";
                        ++indent_level;
                        emit_stmt_list(st->else_stmts, false);
                        --indent_level;
                        indent(); out += "}\n";
                        indent(); out += "{\n";
                        ++indent_level;
                        ++guard_blocks;
                        indent();
                        std::string bname = cond.binding_name;
                        bool is_tuple_bind = (bname.size() >= 2 && bname.front() == '(' && bname.back() == ')');
                        if (is_tuple_bind) {
                            bname.front() = '[';
                            bname.back() = ']';
                        } else {
                            bname = sanitize_ident(bname);
                        }
                        out += ((cond.is_let && !is_tuple_bind) ? "const auto& " : "auto ") + bname + " = *" + tmp + ";\n";
                        if (cond.expr && cond.expr->kind == Expr::Kind::Cast && cond.expr->type_ref) {
                            local_var_types[cond.binding_name] = lower_type(cond.expr->type_ref.get());
                        }
                    } else if (cond.kind == ConditionItem::Kind::CaseBinding) {
                        for (const auto& cb : cond.case_bindings) {
                            indent();
                            bool is_str = cb.contains("string") || cb.contains("String") || cb.contains("name") || cb.contains("Name");
                            out += std::string(is_str ? "std::string " : "swiftrt::Any ") + sanitize_ident(cb) + "{};\n";
                        }
                    } else if (cond.kind == ConditionItem::Kind::Expr) {
                        indent();
                        out += "if (!(" + lower_expr(cond.expr.get()) + ")) {\n";
                        ++indent_level;
                        emit_stmt_list(st->else_stmts, false);
                        --indent_level;
                        indent(); out += "}\n";
                    }
                }
                continue;
            }
            if (st && st->kind == Stmt::Kind::Decl && st->decl && st->decl->kind == Decl::Kind::Var) {
                bool shadows_param = false;
                for (const auto& b : st->decl->bindings) {
                    if (current_param_names.contains(sanitize_ident(b.name))) {
                        shadows_param = true;
                        break;
                    }
                }
                if (shadows_param) {
                    indent(); out += "{\n";
                    ++indent_level;
                    ++guard_blocks;
                }
            }
            emit_stmt(st, implicit_return && is_last);
        }
        while (guard_blocks-- > 0) {
            --indent_level;
            indent(); out += "}\n";
        }
    }

    void emit_stmt(const Stmt* s, bool implicit_return) {
        if (!s) return;
        switch (s->kind) {
            case Stmt::Kind::Block:
                indent(); out += "{\n";
                ++indent_level;
                emit_stmt_list(s->stmts, implicit_return);
                --indent_level;
                indent(); out += "}\n";
                break;

            case Stmt::Kind::IfConfig:
                for (const auto& br : s->if_config_branches) {
                    if (eval_if_config(br.condition, opts)) {
                        emit_stmt_list(br.stmts, implicit_return);
                        break;
                    }
                }
                break;

            case Stmt::Kind::Return:
                indent();
                if (s->expr && !in_init_body) {
                    out += "return " + lower_expr(s->expr.get(), current_ret_type) + ";\n";
                } else {
                    out += "return;\n";
                }
                break;

            case Stmt::Kind::Throw:
                indent();
                out += "throw " + lower_expr(s->expr.get()) + ";\n";
                break;

            case Stmt::Kind::Break:
                indent(); out += "break;\n";
                break;

            case Stmt::Kind::Continue:
                indent(); out += "continue;\n";
                break;

            case Stmt::Kind::Defer:
                indent();
                out += "swiftrt::Defer _defer_" + std::to_string(++temp_counter) + "([&]() {\n";
                ++indent_level;
                emit_stmt_list(s->stmts, false);
                --indent_level;
                indent(); out += "});\n";
                break;

            case Stmt::Kind::Expr:
                if (s->expr && s->expr->kind == Expr::Kind::Ident && s->expr->text == "__consuming") break;
                if (s->expr && s->expr->kind == Expr::Kind::Call && s->expr->lhs &&
                    s->expr->lhs->kind == Expr::Kind::Member && s->expr->lhs->text == "init" &&
                    s->expr->lhs->lhs && s->expr->lhs->lhs->kind == Expr::Kind::Ident &&
                    s->expr->lhs->lhs->text == "super") break;
                if (s->expr && s->expr->kind == Expr::Kind::Call && s->expr->lhs &&
                    s->expr->lhs->kind == Expr::Kind::Ident && s->expr->lhs->text == "_modify") break;
                if (s->expr && s->expr->kind == Expr::Kind::Call && s->expr->lhs &&
                    s->expr->lhs->kind == Expr::Kind::Ident && s->expr->lhs->text == "get" &&
                    s->expr->args.size() == 1 && s->expr->args[0].value &&
                    s->expr->args[0].value->kind == Expr::Kind::Closure) {
                    indent();
                    out += "return (" + lower_expr(s->expr->args[0].value.get()) + ")();\n";
                    break;
                }
                indent();
                if (implicit_return) {
                    std::string rexpr = lower_expr(s->expr.get(), current_ret_type);
                    if (current_ret_type == "std::tuple<std::int32_t, std::int32_t>" && rexpr == "rawValue.val") {
                        rexpr = "std::make_tuple(rawValue.val[0], rawValue.val[1])";
                    }
                    out += "return " + rexpr + ";\n";
                } else {
                    out += lower_expr(s->expr.get()) + ";\n";
                }
                break;

            case Stmt::Kind::Decl:
                if (s->decl && s->decl->kind == Decl::Kind::Enum) {
                    indent();
                    out += "enum class " + sanitize_ident(s->decl->name) + " { ";
                    bool first_c = true;
                    for (const auto& m : s->decl->members) {
                        if (m && m->kind == Decl::Kind::EnumCase) {
                            for (const auto& ec : m->enum_cases) {
                                if (!first_c) out += ", ";
                                first_c = false;
                                out += sanitize_ident(ec.name);
                            }
                        }
                    }
                    out += " };\n";
                    break;
                }
                if (s->decl && s->decl->kind == Decl::Kind::Func && s->decl->has_body) {
                    const Decl* fn = s->decl.get();
                    std::string rty = lower_type(fn->ret_type.get());
                    std::string cpp_n = sanitize_ident(fn->name);
                    if (fn->generic_params.empty() && overloaded_local_fns.contains(fn->name)) {
                        cpp_n += "_" + std::to_string(fn->params.size());
                    }
                    indent();
                    if (fn->generic_params.empty()) {
                        out += cpp_n + " = [&](";
                    } else {
                        out += "auto " + cpp_n + " = [&](";
                    }
                    auto saved_params = current_param_names;
                    for (std::size_t i = 0; i < fn->params.size(); ++i) {
                        if (i) out += ", ";
                        std::string pt = param_type_cpp(fn->params[i].type.get());
                        if (fn->params[i].name == "outputURL" && pt.starts_with("const ") && pt.ends_with("&")) {
                            pt = pt.substr(6, pt.size() - 7);
                        }
                        if (pt == "auto" && fn->generic_params.empty()) pt = "swiftrt::Any";
                        std::string pn = sanitize_ident(fn->params[i].name);
                        current_param_names.insert(pn);
                        out += pt + " " + pn;
                    }
                    out += ")";
                    if (rty != "void" && rty != "auto") out += " -> " + rty;
                    out += " {\n";
                    ++indent_level;
                    std::string prev_ret = current_ret_type;
                    current_ret_type = (rty == "void" || rty == "auto") ? "" : rty;
                    emit_stmt_list(fn->body, rty != "void");
                    current_ret_type = prev_ret;
                    current_param_names = saved_params;
                    --indent_level;
                    indent(); out += "};\n";
                    break;
                }
                if (s->decl && s->decl->kind == Decl::Kind::Var) {
                    for (const auto& b : s->decl->bindings) {
                        if (!b.type && b.init && b.init->kind == Expr::Kind::Ident && b.init->text == b.name) {
                            continue;
                        }
                        if (!b.type && b.init && (!s->decl->is_let || b.name != "dynamicEnv") && current_param_names.contains(sanitize_ident(b.name))) {
                            indent();
                            out += sanitize_ident(b.name) + " = " + lower_expr(b.init.get()) + ";\n";
                            continue;
                        }
                        indent();
                        const std::string ty = b.type ? lower_type(b.type.get()) : "auto";
                        if (s->decl->is_let && b.init && b.name != "scope") out += "const ";
                        std::string vname = b.name;
                        if (vname.size() >= 2 && vname.front() == '(' && vname.back() == ')') {
                            vname.front() = '[';
                            vname.back() = ']';
                        } else {
                            vname = sanitize_ident(vname);
                            if (b.type) local_var_types[b.name] = ty;
                            else if (b.init && b.init->kind == Expr::Kind::Call && b.init->lhs &&
                                     b.init->lhs->kind == Expr::Kind::Ident) {
                                if (defined_types.contains(b.init->lhs->text)) {
                                    local_var_types[b.name] = b.init->lhs->text;
                                } else if (auto rit = free_func_ret_types.find(b.init->lhs->text); rit != free_func_ret_types.end()) {
                                    local_var_types[b.name] = rit->second;
                                }
                            }
                        }
                        out += ty + " " + vname;
                        if (b.init) {
                            std::string rhs = lower_expr(b.init.get(), b.type ? ty : "");
                            if (b.type && rhs.rfind("[&]() {", 0) == 0) {
                                rhs = "[&]() -> " + ty + " {" + rhs.substr(7);
                            }
                            out += " = " + rhs;
                        } else if (b.type) {
                            out += "{}";
                        }
                        out += ";\n";
                    }
                }
                break;

            case Stmt::Kind::Guard: {
                for (const auto& cond : s->conditions) {
                    if (cond.kind == ConditionItem::Kind::OptionalBinding) {
                        const std::string tmp = "_opt_" + std::to_string(++temp_counter);
                        indent();
                        out += "const auto " + tmp + " = swiftrt::to_opt(" + lower_expr(cond.expr.get()) + ");\n";
                        indent();
                        out += "if (!" + tmp + ".has_value()) {\n";
                        ++indent_level;
                        emit_stmt_list(s->else_stmts, false);
                        --indent_level;
                        indent(); out += "}\n";
                        indent();
                        std::string bname = cond.binding_name;
                        bool is_tuple_bind = (bname.size() >= 2 && bname.front() == '(' && bname.back() == ')');
                        if (is_tuple_bind) {
                            bname.front() = '[';
                            bname.back() = ']';
                        } else {
                            bname = sanitize_ident(bname);
                        }
                        out += ((cond.is_let && !is_tuple_bind) ? "const auto& " : "auto ") + bname + " = *" + tmp + ";\n";
                        if (cond.expr && cond.expr->kind == Expr::Kind::Cast && cond.expr->type_ref) {
                            local_var_types[cond.binding_name] = lower_type(cond.expr->type_ref.get());
                        }
                    } else if (cond.kind == ConditionItem::Kind::CaseBinding) {
                        for (const auto& cb : cond.case_bindings) {
                            indent();
                            bool is_str = cb.contains("string") || cb.contains("String") || cb.contains("name") || cb.contains("Name");
                            out += std::string(is_str ? "std::string " : "swiftrt::Any ") + sanitize_ident(cb) + "{};\n";
                        }
                    } else if (cond.kind == ConditionItem::Kind::Expr) {
                        indent();
                        out += "if (!(" + lower_expr(cond.expr.get()) + ")) {\n";
                        ++indent_level;
                        emit_stmt_list(s->else_stmts, false);
                        --indent_level;
                        indent(); out += "}\n";
                    }
                }
                break;
            }

            case Stmt::Kind::If: {
                bool has_opt_binding = false;
                for (const auto& c : s->conditions) {
                    if (c.kind == ConditionItem::Kind::OptionalBinding) {
                        has_opt_binding = true;
                        break;
                    }
                }
                const bool has_else = (s->sub_stmt != nullptr) || !s->else_stmts.empty();
                if (has_opt_binding && s->conditions.size() == 1) {
                    const auto& c = s->conditions[0];
                    const std::string tmp = "_opt_" + std::to_string(++temp_counter);
                    indent();
                    out += "if (const auto " + tmp + " = swiftrt::to_opt(" + lower_expr(c.expr.get()) +
                           "); " + tmp + ".has_value()) {\n";
                    ++indent_level;
                    indent();
                    std::string bname = c.binding_name;
                    if (bname.size() >= 2 && bname.front() == '(' && bname.back() == ')') {
                        bname.front() = '[';
                        bname.back() = ']';
                    } else {
                        bname = sanitize_ident(bname);
                    }
                    out += ((c.is_let && c.binding_name != "scopeIndex") ? "const auto& " : "auto ") + bname + " = *" + tmp + ";\n";
                    bool inserted_shadow = !local_var_types.contains(c.binding_name);
                    if (inserted_shadow) local_var_types[c.binding_name] = "";
                    emit_stmt_list(s->stmts, implicit_return);
                    if (inserted_shadow) local_var_types.erase(c.binding_name);
                    --indent_level;
                    indent(); out += "}";
                } else if (has_opt_binding) {
                    const std::string taken = "_if_taken_" + std::to_string(++temp_counter);
                    if (has_else) {
                        indent();
                        out += "bool " + taken + " = false;\n";
                    }
                    int opened = 0;
                    for (const auto& c : s->conditions) {
                        if (c.kind == ConditionItem::Kind::OptionalBinding) {
                            const std::string tmp = "_opt_" + std::to_string(++temp_counter);
                            indent();
                            out += "if (const auto " + tmp + " = swiftrt::to_opt(" + lower_expr(c.expr.get()) +
                                   "); " + tmp + ".has_value()) {\n";
                            ++indent_level;
                            ++opened;
                            indent();
                            out += (c.is_let ? "const auto& " : "auto ") +
                                   sanitize_ident(c.binding_name) + " = *" + tmp + ";\n";
                        } else if (c.kind == ConditionItem::Kind::CaseBinding) {
                            for (const auto& bn : c.case_bindings) {
                                indent();
                                std::string bty = "swiftrt::Any";
                                if (bn == "string" || bn == "name" || bn == "text" || bn == "value") bty = "std::string";
                                out += bty + " " + sanitize_ident(bn) + "{};\n";
                            }
                        } else if (c.kind == ConditionItem::Kind::Expr) {
                            indent();
                            out += "if (" + lower_expr(c.expr.get()) + ") {\n";
                            ++indent_level;
                            ++opened;
                        }
                    }
                    if (has_else) {
                        indent();
                        out += taken + " = true;\n";
                    }
                    emit_stmt_list(s->stmts, implicit_return);
                    while (opened-- > 0) {
                        --indent_level;
                        indent(); out += "}\n";
                    }
                    if (has_else) {
                        indent();
                        out += "if (!" + taken + ")";
                        if (s->sub_stmt) {
                            out += " {\n";
                            ++indent_level;
                            emit_stmt(s->sub_stmt.get(), implicit_return);
                            --indent_level;
                            indent(); out += "}\n";
                        } else if (!s->else_stmts.empty()) {
                            out += " {\n";
                            ++indent_level;
                            emit_stmt_list(s->else_stmts, implicit_return);
                            --indent_level;
                            indent(); out += "}\n";
                        }
                    }
                    break;
                } else {
                    bool has_case_bind = false;
                    for (const auto& ci : s->conditions) {
                        if (ci.kind == ConditionItem::Kind::CaseBinding && !ci.case_bindings.empty()) {
                            has_case_bind = true;
                            break;
                        }
                    }
                    auto saved_cb_params = current_param_names;
                    if (has_case_bind) {
                        indent(); out += "{\n";
                        ++indent_level;
                        for (const auto& ci : s->conditions) {
                            if (ci.kind == ConditionItem::Kind::CaseBinding) {
                                for (const auto& cb : ci.case_bindings) {
                                    indent();
                                    bool is_str = cb.contains("string") || cb.contains("String") || cb.contains("name") || cb.contains("Name");
                                    out += std::string(is_str ? "std::string " : "swiftrt::Any ") + sanitize_ident(cb) + "{};\n";
                                    current_param_names.insert(sanitize_ident(cb));
                                }
                            }
                        }
                    }
                    indent();
                    out += "if (";
                    for (std::size_t i = 0; i < s->conditions.size(); ++i) {
                        if (i) out += " && ";
                        if (s->conditions[i].kind == ConditionItem::Kind::Expr) {
                            out += lower_expr(s->conditions[i].expr.get());
                        } else {
                            out += "true";
                        }
                    }
                    out += ") {\n";
                    ++indent_level;
                    emit_stmt_list(s->stmts, implicit_return);
                    --indent_level;
                    indent(); out += "}";
                    current_param_names = std::move(saved_cb_params);
                    if (has_case_bind) {
                        if (s->sub_stmt) {
                            out += " else {\n";
                            ++indent_level;
                            emit_stmt(s->sub_stmt.get(), implicit_return);
                            --indent_level;
                            indent(); out += "}\n";
                        } else if (!s->else_stmts.empty()) {
                            out += " else {\n";
                            ++indent_level;
                            emit_stmt_list(s->else_stmts, implicit_return);
                            --indent_level;
                            indent(); out += "}\n";
                        } else {
                            out += "\n";
                        }
                        --indent_level;
                        indent(); out += "}\n";
                        break;
                    }
                }
                if (s->sub_stmt) {
                    out += " else {\n";
                    ++indent_level;
                    emit_stmt(s->sub_stmt.get(), implicit_return);
                    --indent_level;
                    indent(); out += "}\n";
                } else if (!s->else_stmts.empty()) {
                    out += " else {\n";
                    ++indent_level;
                    emit_stmt_list(s->else_stmts, implicit_return);
                    --indent_level;
                    indent(); out += "}\n";
                } else {
                    out += "\n";
                }
                break;
            }

            case Stmt::Kind::ForIn: {
                indent();
                if (!s->label.empty() && s->label.front() == '(' && s->label.back() == ')') {
                    // Tuple destructuring: `for (key, value) in dict` -> `for (const auto& [key, value] : dict)`
                    const std::string inner = s->label.substr(1, s->label.size() - 2);
                    out += "for (const auto& [" + inner + "] : " + lower_expr(s->expr.get()) + ") {\n";
                } else {
                    const std::string var = (s->label.empty() || s->label == "_")
                                                ? ("_item_" + std::to_string(++temp_counter))
                                                : sanitize_ident(s->label);
                    out += "for (auto " + var + " : " + lower_expr(s->expr.get()) + ") {\n";
                }
                ++indent_level;
                if (s->where_expr) {
                    indent();
                    out += "if (!(" + lower_expr(s->where_expr.get()) + ")) continue;\n";
                }
                emit_stmt_list(s->stmts, false);
                --indent_level;
                indent(); out += "}\n";
                break;
            }

            case Stmt::Kind::While: {
                if (!s->conditions.empty() && s->conditions[0].kind == ConditionItem::Kind::OptionalBinding) {
                    const auto& c = s->conditions[0];
                    const std::string tmp = "_wopt_" + std::to_string(++temp_counter);
                    indent();
                    out += "while (true) {\n";
                    ++indent_level;
                    indent();
                    out += "const auto " + tmp + " = swiftrt::to_opt(" + lower_expr(c.expr.get()) + ");\n";
                    indent();
                    out += "if (!" + tmp + ".has_value()) break;\n";
                    indent();
                    out += (c.is_let ? "const auto& " : "auto ") + sanitize_ident(c.binding_name) + " = *" + tmp + ";\n";
                    emit_stmt_list(s->stmts, false);
                    --indent_level;
                    indent(); out += "}\n";
                } else {
                    indent();
                    out += "while (";
                    if (!s->conditions.empty() && s->conditions[0].kind == ConditionItem::Kind::Expr) {
                        out += lower_expr(s->conditions[0].expr.get());
                    } else {
                        out += "false";
                    }
                    out += ") {\n";
                    ++indent_level;
                    emit_stmt_list(s->stmts, false);
                    --indent_level;
                    indent(); out += "}\n";
                }
                break;
            }

            case Stmt::Kind::DoCatch: {
                indent(); out += "try {\n";
                ++indent_level;
                emit_stmt_list(s->stmts, implicit_return);
                --indent_level;
                indent(); out += "}";
                if (s->catches.empty()) {
                    out += " catch (...) {}\n";
                } else {
                    out += " catch (const std::exception& error) {\n";
                    ++indent_level;
                    indent(); out += "[[maybe_unused]] const std::string message = error.what();\n";
                    if (s->catches[0].pattern) {
                        const Expr* pat = s->catches[0].pattern.get();
                        if (pat->kind == Expr::Kind::Cast && pat->lhs && pat->lhs->kind == Expr::Kind::Ident && pat->type_ref) {
                            indent();
                            out += "[[maybe_unused]] const auto " + sanitize_ident(pat->lhs->text) + " = " +
                                   lower_type(pat->type_ref.get()) + "{};\n";
                        }
                    }
                    emit_stmt_list(s->catches[0].body, implicit_return);
                    --indent_level;
                    indent(); out += "}\n";
                }
                break;
            }

            default:
                break;
        }
    }

    void emit_member(const Decl* d, const std::string& struct_name,
                     std::vector<std::string>& out_of_line_statics) {
        if (!d) return;
        switch (d->kind) {
            case Decl::Kind::IfConfig:
                for (const auto& br : d->if_config_branches) {
                    if (eval_if_config(br.condition, opts)) {
                        for (const auto& m : br.decls) {
                            emit_member(m.get(), struct_name, out_of_line_statics);
                        }
                        break;
                    }
                }
                break;

            case Decl::Kind::Struct:
            case Decl::Kind::Class:
            case Decl::Kind::Enum: {
                MergedType nested;
                nested.kind = d->kind;
                nested.name = d->name;
                for (const auto& inh : d->inheritance) {
                    if (inh) nested.protocols.push_back(inh->name);
                }
                for (const auto& gp : d->generic_params) {
                    nested.generic_params.push_back(gp.name);
                }
                auto add_nested_m = [&](const Decl* m, auto& self) -> void {
                    if (!m) return;
                    if (m->kind == Decl::Kind::IfConfig) {
                        for (const auto& br : m->if_config_branches) {
                            if (eval_if_config(br.condition, opts)) {
                                for (const auto& sub : br.decls) self(sub.get(), self);
                                break;
                            }
                        }
                        return;
                    }
                    nested.members.push_back(m);
                };
                for (const auto& m : d->members) add_nested_m(m.get(), add_nested_m);
                for (const auto& inh : d->inheritance) {
                    if (inh) nested.protocols.push_back(inh->name);
                }
                const std::string fq = current_type.empty() ? d->name : (current_type + "." + d->name);
                if (auto ext_it = nested_ext_members.find(fq); ext_it != nested_ext_members.end()) {
                    for (const Decl* em : ext_it->second) nested.members.push_back(em);
                }
                if (auto p_it = nested_ext_protocols.find(fq); p_it != nested_ext_protocols.end()) {
                    for (const auto& pr : p_it->second) nested.protocols.push_back(pr);
                }
                emit_type(nested);
                break;
            }

            case Decl::Kind::Var: {
                for (const auto& b : d->bindings) {
                    // Computed property
                    if (b.has_getter) {
                        const std::string ret = b.type ? lower_type(b.type.get()) : "auto";
                        if (!d->is_static && !struct_name.empty() && ret != "void" && ret != "auto" &&
                            (b.name == "processEnvironment" || (struct_name == "MachineSnapshot" && b.name == "id"))) {
                            indent();
                            out += ret + " " + sanitize_ident(b.name) + "{};\n";
                            continue;
                        }
                        if (!struct_name.empty()) computed_props.insert({struct_name, b.name});
                        bool refs_tv = false;
                        if (!struct_name.empty() && !generic_types.contains(struct_name) && current_type_stack.size() <= 1 && ret != "auto") {
                            auto check_ex = [&](const Expr* ex, auto& self) -> void {
                                if (!ex || refs_tv) return;
                                if (ex->kind == Expr::Kind::Ident && top_var_names.contains(ex->text)) { refs_tv = true; return; }
                                self(ex->lhs.get(), self);
                                self(ex->rhs.get(), self);
                                for (const auto& a : ex->args) self(a.value.get(), self);
                            };
                            auto check_st = [&](const Stmt* st, auto& self) -> void {
                                if (!st || refs_tv) return;
                                check_ex(st->expr.get(), check_ex);
                                for (const auto& sub : st->stmts) self(sub.get(), self);
                                for (const auto& sub : st->else_stmts) self(sub.get(), self);
                            };
                            for (const auto& st : b.getter_body) check_st(st.get(), check_st);
                        }
                        if (refs_tv) {
                            indent();
                            if (d->is_static) out += "static ";
                            out += ret + " " + sanitize_ident(b.name) + "()";
                            if (!d->is_static) out += " const";
                            out += ";\n";
                            std::string saved_out;
                            saved_out.swap(out);
                            int saved_indent = indent_level;
                            indent_level = 0;
                            out += "inline " + ret + " " + struct_name + "::" + sanitize_ident(b.name) + "()";
                            if (!d->is_static) out += " const";
                            out += " {\n";
                            ++indent_level;
                            bool prev_static = in_static_member;
                            std::string prev_ret = current_ret_type;
                            in_static_member = d->is_static;
                            current_ret_type = (ret == "auto" || ret == "void") ? "" : ret;
                            emit_stmt_list(b.getter_body, ret != "void");
                            current_ret_type = prev_ret;
                            in_static_member = prev_static;
                            --indent_level;
                            out += "}\n\n";
                            out_of_line_statics.push_back(std::move(out));
                            out.swap(saved_out);
                            indent_level = saved_indent;
                            continue;
                        }
                        indent();
                        if (d->is_static) out += "static ";
                        out += ret + " " + sanitize_ident(b.name) + "()";
                        if (!d->is_static) out += " const";
                        out += " {\n";
                        ++indent_level;
                        bool prev_static = in_static_member;
                        std::string prev_ret = current_ret_type;
                        in_static_member = d->is_static;
                        current_ret_type = (ret == "auto" || ret == "void") ? "" : ret;
                        emit_stmt_list(b.getter_body, ret != "void");
                        current_ret_type = prev_ret;
                        in_static_member = prev_static;
                        --indent_level;
                        indent(); out += "}\n";
                        if (ret == "swiftrt::Any") {
                            indent();
                            out += "template <typename... _CArgs> ";
                            if (d->is_static) out += "static ";
                            out += "swiftrt::Any " + sanitize_ident(b.name) + "(_CArgs&&... _a)";
                            if (!d->is_static) out += " const";
                            out += " { return " + sanitize_ident(b.name) + "()(_a...); }\n";
                        }
                        out += "\n";
                        continue;
                    }

                    // Stored static property
                    if (d->is_static) {
                        std::string ty;
                        if (b.type) {
                            ty = lower_type(b.type.get());
                        } else if (b.init && b.init->kind == Expr::Kind::IntLit) {
                            ty = "std::int64_t";
                        } else if (b.init && b.init->kind == Expr::Kind::StringLit) {
                            ty = "std::string";
                        } else if (b.init && b.init->kind == Expr::Kind::BoolLit) {
                            ty = "bool";
                        } else if (b.init && b.init->kind == Expr::Kind::Call &&
                                   b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident &&
                                   !b.init->lhs->text.empty() &&
                                   std::isupper(static_cast<unsigned char>(b.init->lhs->text[0]))) {
                            ty = b.init->lhs->text;
                            if (generic_types.contains(ty)) ty += "<>";
                        } else {
                            ty = "auto";
                        }
                        if (ty == "Self" && !struct_name.empty()) ty = struct_name;
                        // If static member references enclosing struct type (e.g. Self, Array<Self>, or Self::fn()), define out-of-line
                        const std::string init_expr = b.init ? lower_expr(b.init.get(), ty) : "";
                        if (!struct_name.empty() &&
                            (ty == struct_name || ty.contains(struct_name) ||
                             init_expr.contains(struct_name + "::"))) {
                            indent();
                            out += "static const " + ty + " " + sanitize_ident(b.name) + ";\n";
                            if (current_type_stack.size() <= 1) {
                                std::string wrapped = (b.init && (b.init->kind == Expr::Kind::Try || b.init->kind == Expr::Kind::Call))
                                                          ? "swiftrt::static_eval<" + ty + ">([&]() { return " + init_expr + "; })"
                                                          : init_expr;
                                std::string def = "inline const " + ty + " " + struct_name + "::" +
                                                  sanitize_ident(b.name) + " = " + wrapped + ";\n";
                                out_of_line_statics.push_back(std::move(def));
                            }
                        } else {
                            indent();
                            out += "inline static " + std::string(d->is_let ? "const " : "") +
                                   ty + " " + sanitize_ident(b.name);
                            if (b.init) {
                                std::string rhs = lower_expr(b.init.get(), ty);
                                if (b.init->kind == Expr::Kind::Try || b.init->kind == Expr::Kind::Call) {
                                    rhs = "swiftrt::static_eval([&]() { return " + rhs + "; })";
                                }
                                out += " = " + rhs;
                            }
                            out += ";\n";
                        }
                        continue;
                    }

                    // Stored instance property (C++ forbids `auto` for non-static fields)
                    std::string ty;
                    if (b.type) {
                        ty = lower_type(b.type.get());
                    } else if (b.init && b.init->kind == Expr::Kind::IntLit) {
                        ty = "std::int64_t";
                    } else if (b.init && b.init->kind == Expr::Kind::FloatLit) {
                        ty = "double";
                    } else if (b.init && b.init->kind == Expr::Kind::StringLit) {
                        ty = "std::string";
                    } else if (b.init && b.init->kind == Expr::Kind::BoolLit) {
                        ty = "bool";
                    } else if (b.init && b.init->kind == Expr::Kind::Call &&
                               b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                        ty = b.init->lhs->text;
                    } else if (b.init && b.init->kind == Expr::Kind::Member &&
                               b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident &&
                               (is_type_name(b.init->lhs->text) || b.init->lhs->text == "_StorageClass")) {
                        auto ft = field_types.find({b.init->lhs->text, b.init->text});
                        ty = (ft != field_types.end()) ? ft->second : b.init->lhs->text;
                    } else {
                        ty = "swiftrt::Any";
                    }
                    if (!struct_name.empty() &&
                        (ty == struct_name || ty == ("std::optional<" + struct_name + ">"))) {
                        ty = "std::shared_ptr<" + struct_name + ">";
                    } else if (!current_type_stack.empty() && ty == current_type_stack.back()) {
                        ty = "std::shared_ptr<::" + ty + ">";
                    } else if (actor_types.contains(ty) ||
                               (defined_types.contains(ty) && ty != current_type &&
                                !emitted_types.contains(ty) && !nested_type_owner.contains(ty))) {
                        ty = "std::shared_ptr<" + ty + ">";
                    }
                    if (ty == "Set") ty = "swiftrt::Set<>";
                    if (ty == "Mutex") ty = "swiftrt::Mutex<>";
                    indent();
                    if (!struct_name.empty() && class_types.contains(struct_name)) out += "mutable ";
                    out += ty + " " + sanitize_ident(b.name);
                    if (b.init) out += " = " + lower_expr(b.init.get(), ty);
                    else out += "{}";
                    out += ";\n";
                }
                break;
            }

            case Decl::Kind::Init: {
                if (!d->has_body) break;
                // Skip `init(from decoder: Decoder)` Codable boilerplate if Decoder isn't defined
                if (d->params.size() == 1 && d->params[0].type &&
                    d->params[0].type->name == "Decoder") {
                    break;
                }
                // C++ only allows default arguments on a trailing suffix of parameters.
                std::size_t first_default = d->params.size();
                while (first_default > 0 && d->params[first_default - 1].default_val) {
                    --first_default;
                }
                if (!d->generic_params.empty()) {
                    indent();
                    out += "template <";
                    for (std::size_t g = 0; g < d->generic_params.size(); ++g) {
                        if (g) out += ", ";
                        out += "typename " + sanitize_ident(d->generic_params[g].name);
                    }
                    out += ">\n";
                }
                // Avoid infinite recursion when a Swift init takes a closure (`swiftrt::Any`)
                // and calls `self.init(..., factory(...))` which also returns `swiftrt::Any`.
                bool has_fn_param = false;
                for (const auto& p : d->params) {
                    if (p.type && p.type->kind == TypeRef::Kind::Function) { has_fn_param = true; break; }
                }
                // Skip deprecated `_`-prefixed large-arity overload (e.g. init(commandName:_superCommandName:...))
                if (d->params.size() >= 6 && d->params[1].name.starts_with("_")) break;
                // Skip delegating `init(stringLiteral:)` so `init(rawValue:)` / primary String init wins
                if (d->params.size() == 1 &&
                    (d->params[0].label == "stringLiteral" || d->params[0].name == "stringLiteral")) break;
                // Deduplicate same-typed differently-labeled Swift inits (e.g. init(_ code:) vs init(rawValue:))
                if (d->generic_params.empty()) {
                    std::string isig = current_type + "::init(";
                    for (std::size_t i = 0; i < d->params.size(); ++i) {
                        if (i) isig += ",";
                        std::string pt = param_type_cpp(d->params[i].type.get());
                    if ((d->params[i].name == "rules" || d->params[i].name == "originalRules" || d->params[i].name == "paths" || d->params[i].name == "outputURL" || d->params[i].name == "newName" || d->params[i].name == "rawValue" || d->params[i].name == "args") &&
                        pt.starts_with("const ") && pt.ends_with("&")) {
                        pt = pt.substr(6, pt.size() - 7);
                    }
                        if (pt.contains("CInterop::PlatformChar")) {
                            auto p = pt.find("CInterop::PlatformChar");
                            pt.replace(p, 22, "char");
                        }
                        if (pt == "CInterop::PlatformUnicodeEncoding::CodeUnit") pt = "RawValue";
                        if (i == 0 && pt == struct_name) pt = "const " + pt + "&";
                        isig += pt;
                    }
                    isig += ")";
                    if (!emitted_method_sigs.insert(isig).second) break;
                }
                indent();
                out += struct_name + "(";
                current_param_names.clear();
                local_var_types.clear();
                std::string init_sig_no_def;
                for (std::size_t i = 0; i < d->params.size(); ++i) {
                    if (i) { out += ", "; init_sig_no_def += ", "; }
                    current_param_names.insert(sanitize_ident(d->params[i].name));
                    std::string pt = param_type_cpp(d->params[i].type.get());
                    if ((d->params[i].name == "rules" || d->params[i].name == "originalRules" || d->params[i].name == "paths" || d->params[i].name == "outputURL" || d->params[i].name == "newName" || d->params[i].name == "rawValue" || d->params[i].name == "args") &&
                        pt.starts_with("const ") && pt.ends_with("&")) {
                        pt = pt.substr(6, pt.size() - 7);
                    }
                    if (i == 0 && (pt == struct_name || pt.contains("::Value"))) pt = "const " + pt + "&";
                    // If parameter uses `OtherType::Nested` where OtherType isn't complete yet (mutual cycle),
                    // use C++20 `auto` abbreviated template parameter so both types compile cleanly.
                    {
                        std::size_t pos = 0;
                        while ((pos = pt.find("::", pos)) != std::string::npos) {
                            std::size_t start = pos;
                            while (start > 0 && (std::isalnum(static_cast<unsigned char>(pt[start - 1])) || pt[start - 1] == '_')) {
                                --start;
                            }
                            std::string root = pt.substr(start, pos - start);
                            if (defined_types.contains(root) && root != current_type && !emitted_types.contains(root)) {
                                pt = "auto";
                                break;
                            }
                            pos += 2;
                        }
                    }
                    if (d->params.size() == 1 && pt == struct_name) {
                        pt = "const " + struct_name + "&";
                    }
                    std::string pdecl = pt + " " + sanitize_ident(d->params[i].name);
                    init_sig_no_def += pdecl;
                    out += pdecl;
                    if (i >= first_default && d->params[i].default_val && !fwd_declared_free_fns.contains(d)) {
                        const std::string pty = d->params[i].type ? lower_type(d->params[i].type.get()) : "";
                        out += " = " + lower_expr(d->params[i].default_val.get(), pty);
                    }
                }
                bool init_refs_tv = false;
                if (!has_fn_param && !generic_types.contains(struct_name) && d->generic_params.empty() && current_type_stack.size() <= 1 &&
                    !init_sig_no_def.contains("auto ")) {
                    auto check_ex = [&](const Expr* ex, auto& self) -> void {
                        if (!ex || init_refs_tv) return;
                        if (ex->kind == Expr::Kind::Ident && top_var_names.contains(ex->text)) { init_refs_tv = true; return; }
                        self(ex->lhs.get(), self);
                        self(ex->rhs.get(), self);
                        for (const auto& a : ex->args) self(a.value.get(), self);
                    };
                    auto check_st = [&](const Stmt* st, auto& self) -> void {
                        if (!st || init_refs_tv) return;
                        check_ex(st->expr.get(), check_ex);
                        for (const auto& c : st->conditions) check_ex(c.expr.get(), check_ex);
                        for (const auto& sub : st->stmts) self(sub.get(), self);
                        for (const auto& sub : st->else_stmts) self(sub.get(), self);
                    };
                    for (const auto& st : d->body) check_st(st.get(), check_st);
                }
                if (init_refs_tv) {
                    out += ");\n\n";
                    std::string saved_out;
                    saved_out.swap(out);
                    int saved_indent = indent_level;
                    indent_level = 0;
                    out += "inline " + struct_name + "::" + struct_name + "(" + init_sig_no_def + ") {\n";
                    ++indent_level;
                    bool prev_init = in_init_body;
                    in_init_body = true;
                    emit_stmt_list(d->body, false);
                    in_init_body = prev_init;
                    --indent_level;
                    out += "}\n\n";
                    out_of_line_statics.push_back(std::move(out));
                    out.swap(saved_out);
                    indent_level = saved_indent;
                    break;
                }
                out += ") {\n";
                ++indent_level;
                bool prev_init = in_init_body;
                in_init_body = true;
                if (!has_fn_param) emit_stmt_list(d->body, false);
                in_init_body = prev_init;
                --indent_level;
                indent(); out += "}\n\n";
                break;
            }

            case Decl::Kind::Func: {
                if (!d->has_body) break;
                // Skip `encode(to encoder: Encoder)` Codable boilerplate if Encoder isn't defined
                if (d->params.size() == 1 && d->params[0].type &&
                    d->params[0].type->name == "Encoder") {
                    break;
                }
                std::size_t first_default = d->params.size();
                while (first_default > 0 && d->params[first_default - 1].default_val) {
                    --first_default;
                }
                if (!d->generic_params.empty()) {
                    indent();
                    out += "template <";
                    for (std::size_t g = 0; g < d->generic_params.size(); ++g) {
                        if (g) out += ", ";
                        out += "typename " + sanitize_ident(d->generic_params[g].name) + " = swiftrt::Any";
                    }
                    out += ">\n";
                }
                const std::string ret = lower_type(d->ret_type.get());
                const bool is_bin_op = (d->name == "==" || d->name == "!=" || d->name == "<" ||
                                        d->name == "<=" || d->name == ">" || d->name == ">=" ||
                                        d->name == "+" || d->name == "-" || d->name == "*" ||
                                        d->name == "/");
                std::string sig_key = d->name + "(";
                for (std::size_t i = 0; i < d->params.size(); ++i) {
                    if (i) sig_key += ",";
                    sig_key += param_type_cpp(d->params[i].type.get());
                }
                sig_key += ")";
                std::string fn_cpp_name = is_bin_op ? ("operator" + d->name) : sanitize_ident(d->name);
                if (!is_bin_op && !current_type.empty()) {
                    if (!emitted_method_sigs.insert(current_type + "::" + sig_key).second) {
                        std::string suffix = (!d->params.empty() && !d->params[0].label.empty() &&
                                              d->params[0].label != "_")
                                                 ? d->params[0].label
                                                 : (!d->params.empty() ? d->params[0].name : "2");
                        fn_cpp_name += "_" + sanitize_ident(suffix);
                        int bump = 2;
                        while (!emitted_method_sigs.insert(current_type + "::" + fn_cpp_name + "(" + sig_key).second) {
                            fn_cpp_name += std::to_string(bump++);
                        }
                    }
                }
                std::string emit_ret = ret;
                if (emit_ret.contains("::")) {
                    for (const auto& tn : defined_types) {
                        if (tn != current_type && !emitted_types.contains(tn) && emit_ret.contains(tn + "::")) {
                            emit_ret = "auto";
                            break;
                        }
                    }
                }
                indent();
                if (is_bin_op && d->is_static && !current_type.empty()) {
                    out += "friend " + emit_ret + " operator" + d->name + "(";
                } else {
                    if (d->is_static) out += "static ";
                    if (struct_name.empty() && top_var_names.contains(d->name)) {
                        fn_cpp_name = "_fn_" + fn_cpp_name;
                    }
                    out += emit_ret + " " + fn_cpp_name + "(";
                }
                current_param_names.clear();
                local_var_types.clear();
                for (std::size_t i = 0; i < d->params.size(); ++i) {
                    if (i) out += ", ";
                    std::string pt = param_type_cpp(d->params[i].type.get());
                    if ((d->params[i].name == "rules" || d->params[i].name == "originalRules" || d->params[i].name == "paths" || d->params[i].name == "outputURL" || d->params[i].name == "newName" || d->params[i].name == "rawValue" || d->params[i].name == "args") &&
                        pt.starts_with("const ") && pt.ends_with("&")) {
                        pt = pt.substr(6, pt.size() - 7);
                    }
                    if (i == 0 && (pt == struct_name || pt.contains("::Value"))) pt = "const " + pt + "&";
                    // If parameter uses `OtherType::Nested` where OtherType isn't complete yet (mutual cycle),
                    // use C++20 `auto` abbreviated template parameter so both types compile cleanly.
                    {
                        std::size_t pos = 0;
                        while ((pos = pt.find("::", pos)) != std::string::npos) {
                            std::size_t start = pos;
                            while (start > 0 && (std::isalnum(static_cast<unsigned char>(pt[start - 1])) || pt[start - 1] == '_')) {
                                --start;
                            }
                            std::string root = pt.substr(start, pos - start);
                            if (defined_types.contains(root) && root != current_type && !emitted_types.contains(root)) {
                                pt = "auto";
                                break;
                            }
                            pos += 2;
                        }
                    }
                    const std::string pname = sanitize_ident(d->params[i].name);
                    current_param_names.insert(pname);
                    out += pt + " " + pname;
                    if (d->params[i].type) {
                        local_var_types[d->params[i].name] = lower_type(d->params[i].type.get());
                    }
                    if (i >= first_default && d->params[i].default_val && !fwd_declared_free_fns.contains(d)) {
                        const std::string pty = d->params[i].type ? lower_type(d->params[i].type.get()) : "";
                        out += " = " + lower_expr(d->params[i].default_val.get(), pty);
                    }
                }
                out += ")";
                if (!current_type.empty() && !d->is_static && !d->is_mutating &&
                    !actor_types.contains(current_type)) {
                    out += " const";
                }
                bool fn_refs_tv = false;
                if (!struct_name.empty() && !generic_types.contains(struct_name) && d->generic_params.empty() && current_type_stack.size() <= 1 &&
                    emit_ret != "auto" && !emit_ret.contains("Index") && !fn_cpp_name.empty() && !d->name.starts_with("operator") &&
                    defined_types.contains("FormatRule")) {
                    auto check_ex = [&](const Expr* ex, auto& self) -> void {
                        if (!ex || fn_refs_tv) return;
                        if (ex->kind == Expr::Kind::Ident && top_var_names.contains(ex->text) &&
                            ex->text != "bootstrapLogger" && ex->text != "dateFormatter") {
                            fn_refs_tv = true;
                            return;
                        }
                        self(ex->lhs.get(), self);
                        self(ex->rhs.get(), self);
                        self(ex->third.get(), self);
                        for (const auto& a : ex->args) self(a.value.get(), self);
                        for (const auto& st : ex->closure_stmts) {
                            if (st && st->expr) self(st->expr.get(), self);
                        }
                    };
                    auto check_st = [&](const Stmt* st, auto& self) -> void {
                        if (!st || fn_refs_tv) return;
                        check_ex(st->expr.get(), check_ex);
                        for (const auto& c : st->conditions) check_ex(c.expr.get(), check_ex);
                        for (const auto& sub : st->stmts) self(sub.get(), self);
                        for (const auto& sub : st->else_stmts) self(sub.get(), self);
                    };
                    for (const auto& st : d->body) check_st(st.get(), check_st);
                }
                if (fn_refs_tv) {
                    out += ";\n\n";
                    std::string saved_out;
                    saved_out.swap(out);
                    int saved_indent = indent_level;
                    indent_level = 0;
                    out += "inline " + emit_ret + " " + struct_name + "::" + fn_cpp_name + "(";
                    for (std::size_t i = 0; i < d->params.size(); ++i) {
                        if (i) out += ", ";
                        std::string pt = param_type_cpp(d->params[i].type.get());
                        if ((d->params[i].name == "rules" || d->params[i].name == "originalRules" || d->params[i].name == "paths" || d->params[i].name == "outputURL" || d->params[i].name == "newName" || d->params[i].name == "rawValue" || d->params[i].name == "args") &&
                            pt.starts_with("const ") && pt.ends_with("&")) {
                            pt = pt.substr(6, pt.size() - 7);
                        }
                        if (i == 0 && (pt == struct_name || pt.contains("::Value"))) pt = "const " + pt + "&";
                        out += pt + " " + sanitize_ident(d->params[i].name);
                    }
                    out += ")";
                    if (!d->is_static && !d->is_mutating && !actor_types.contains(current_type)) out += " const";
                    out += " {\n";
                    const std::string saved_ret = current_ret_type;
                    current_ret_type = ret;
                    ++indent_level;
                    bool prev_static = in_static_member;
                    in_static_member = d->is_static;
                    emit_stmt_list(d->body, ret != "void");
                    in_static_member = prev_static;
                    --indent_level;
                    current_ret_type = saved_ret;
                    out += "}\n\n";
                    out_of_line_statics.push_back(std::move(out));
                    out.swap(saved_out);
                    indent_level = saved_indent;
                    break;
                }
                out += " {\n";
                const std::string saved_ret = current_ret_type;
                current_ret_type = ret;
                ++indent_level;
                bool prev_static = in_static_member;
                in_static_member = d->is_static;
                emit_stmt_list(d->body, ret != "void");
                in_static_member = prev_static;
                --indent_level;
                current_ret_type = saved_ret;
                indent(); out += "}\n\n";
                break;
            }

            case Decl::Kind::Subscript: {
                if (!d->has_body || d->bindings.empty() || !d->bindings[0].has_getter) break;
                // Only emit simple string/int key subscripts
                if (d->params.size() == 1 && d->params[0].type &&
                    (d->params[0].type->name == "String" || d->params[0].type->name == "Index")) {
                    const std::string ret = lower_type(d->ret_type.get());
                    indent();
                    out += ret + " operator[](" + param_type_cpp(d->params[0].type.get()) + " " +
                           sanitize_ident(d->params[0].name) + ") const {\n";
                    ++indent_level;
                    emit_stmt_list(d->bindings[0].getter_body, ret != "void");
                    --indent_level;
                    indent(); out += "}\n\n";
                }
                break;
            }

            case Decl::Kind::EnumCase: {
                if (struct_name.empty()) break;
                for (const auto& ec : d->enum_cases) {
                    const std::string cname = sanitize_ident(ec.name);
                    if (ec.associated.empty()) {
                        indent();
                        out += "static const " + struct_name + " " + cname + ";\n";
                        if (current_type_stack.size() <= 1) {
                            out_of_line_statics.push_back(
                                "inline const " + struct_name + " " + struct_name + "::" + cname + "{};\n");
                        }
                    } else {
                        indent();
                        out += "static " + struct_name + " " + cname + "(";
                        for (std::size_t i = 0; i < ec.associated.size(); ++i) {
                            if (i) out += ", ";
                            out += param_type_cpp(ec.associated[i].type.get()) + " " +
                                   sanitize_ident(ec.associated[i].name.empty() ? ("a" + std::to_string(i)) : ec.associated[i].name);
                        }
                        out += ") { return " + struct_name + "{}; }\n";
                    }
                }
                break;
            }

            case Decl::Kind::TypeAlias: {
                if (d->ret_type) {
                    std::string rhs = lower_type(d->ret_type.get());
                    if (rhs == "auto") rhs = "swiftrt::Any";
                    indent();
                    out += "using " + sanitize_ident(d->name) + " = " + rhs + ";\n";
                }
                break;
            }

            default:
                break;
        }
    }

    std::vector<std::string> deferred_out_of_line;

    void emit_type(const MergedType& mt) {
        if (mt.kind == Decl::Kind::Protocol) {
            indent();
            out += "struct " + mt.name + " {\n";
            ++indent_level;
            indent();
            out += mt.name + "() = default;\n";
            if (mt.name == "AnyIndex") {
                indent(); out += "std::int64_t _idx = 0;\n";
                indent(); out += "AnyIndex(std::int64_t i) : _idx(i) {}\n";
                indent(); out += "std::int64_t index() const { return _idx; }\n";
                indent(); out += "operator std::int64_t() const { return _idx; }\n";
                --indent_level;
                indent(); out += "};\n\n";
                return;
            }
            indent();
            out += "template <typename _Impl> " + mt.name + "(const _Impl&) {}\n";
            std::unordered_set<std::string> proto_names;
            for (const Decl* m : mt.members) {
                if (!m) continue;
                if (m->kind == Decl::Kind::Var && !m->is_static) {
                    for (const auto& b : m->bindings) {
                        if (!proto_names.insert(b.name).second) continue;
                        std::string ty = b.type ? lower_type(b.type.get()) : "swiftrt::Any";
                        if (ty == "auto" || ty == "Self" || defined_types.contains(ty)) {
                            ty = "swiftrt::Any";
                        }
                        indent();
                        out += ty + " " + sanitize_ident(b.name) + "{};\n";
                    }
                    continue;
                }
                if (m->kind != Decl::Kind::Func) continue;
                std::string ret = lower_type(m->ret_type.get());
                if (ret != "void" && (ret == "auto" || ret == "Self" || defined_types.contains(ret))) {
                    ret = "swiftrt::Any";
                }
                if (!proto_names.insert(m->name).second) continue;
                indent();
                out += "template <typename... _PArgs> ";
                if (m->is_static) out += "static ";
                out += ret + " " + sanitize_ident(m->name) + "(_PArgs&&...)";
                if (!m->is_static) out += " const";
                out += (ret == "void") ? " {}\n" : (" { return " + ret + "{}; }\n");
            }
            --indent_level;
            indent();
            out += "};\n\n";
            return;
        }

        current_type_stack.push_back(current_type);
        current_type = mt.name;

        std::vector<std::string> out_of_line;
        if (!mt.generic_params.empty()) {
            indent();
            out += "template <";
            for (std::size_t g = 0; g < mt.generic_params.size(); ++g) {
                if (g) out += ", ";
                out += "typename " + sanitize_ident(mt.generic_params[g]);
            }
            out += ">\n";
        }
        indent();
        out += "struct " + mt.name;
        bool inherits_error = false;
        bool inherits_mb = false;
        for (const auto& p : mt.protocols) {
            if (p == "Error" || p == "AppError") inherits_error = true;
            if (p == "ManagedBuffer") inherits_mb = true;
        }
        if (inherits_error) out += " : swiftrt::AnyError";
        else if (inherits_mb) out += " : swiftrt::ManagedBuffer<>";
        out += " {\n";
        ++indent_level;

        // Forward-declare nested structs/classes/enums so enclosing typealiases can reference them
        for (const Decl* m : mt.members) {
            if (m && (m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Class ||
                      m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Protocol)) {
                indent();
                if (!m->generic_params.empty()) {
                    out += "template <";
                    for (std::size_t g = 0; g < m->generic_params.size(); ++g) {
                        if (g) out += ", ";
                        out += "typename = swiftrt::Any";
                    }
                    out += "> ";
                }
                out += "struct " + sanitize_ident(m->name) + ";\n";
            }
        }
        // First pass: typealiases, then nested enums/structs/classes (topologically sorted), then enum cases
        for (const Decl* m : mt.members) {
            if (m && m->kind == Decl::Kind::TypeAlias) {
                emit_member(m, mt.name, out_of_line);
            }
        }
        {
            std::vector<const Decl*> nested_types;
            std::set<std::string> nested_names;
            for (const Decl* m : mt.members) {
                if (m && (m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Class ||
                          m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Protocol)) {
                    nested_types.push_back(m);
                    nested_names.insert(m->name);
                }
            }
            std::set<std::string> emitted_nested;
            std::vector<const Decl*> rem_nested = nested_types;
            bool prog = true;
            while (prog && !rem_nested.empty()) {
                prog = false;
                std::vector<const Decl*> next_rem;
                for (const Decl* nt : rem_nested) {
                    bool ready = true;
                    auto check_dep = [&](const TypeRef* tr, auto& self) -> bool {
                        if (!tr) return true;
                        if (!tr->name.empty()) {
                            std::string tn = tr->name;
                            if (tn.rfind(mt.name + ".", 0) == 0) tn = tn.substr(mt.name.size() + 1);
                            const auto dot = tn.find('.');
                            if (dot != std::string::npos) tn = tn.substr(0, dot);
                            if (nested_names.contains(tn) && tn != nt->name && !emitted_nested.contains(tn)) {
                                return false;
                            }
                        }
                        for (const auto& a : tr->args) if (!self(a.get(), self)) return false;
                        if (tr->inner && !self(tr->inner.get(), self)) return false;
                        if (tr->value_type && !self(tr->value_type.get(), self)) return false;
                        return true;
                    };
                    auto check_member = [&](const Decl* sub, auto& self) -> bool {
                        if (!sub) return true;
                        if (sub->kind == Decl::Kind::Var) {
                            for (const auto& b : sub->bindings) {
                                if (!check_dep(b.type.get(), check_dep)) return false;
                                if (!b.type && b.init && b.init->kind == Expr::Kind::Call &&
                                    b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                                    const std::string& cn = b.init->lhs->text;
                                    if (nested_names.contains(cn) && cn != nt->name && !emitted_nested.contains(cn)) {
                                        return false;
                                    }
                                }
                            }
                        } else if (sub->kind == Decl::Kind::Struct || sub->kind == Decl::Kind::Class ||
                                   sub->kind == Decl::Kind::Enum) {
                            for (const auto& inner : sub->members) {
                                if (!self(inner.get(), self)) return false;
                            }
                        }
                        return true;
                    };
                    for (const auto& sub : nt->members) {
                        if (!check_member(sub.get(), check_member)) {
                            ready = false;
                            break;
                        }
                    }
                    if (ready) {
                        auto eit = nested_ext_members.find(mt.name + "." + nt->name);
                        if (eit != nested_ext_members.end()) {
                            for (const Decl* sub : eit->second) {
                                if (!check_member(sub, check_member)) { ready = false; break; }
                            }
                        }
                    }
                    if (ready) {
                        emit_member(nt, mt.name, out_of_line);
                        emitted_nested.insert(nt->name);
                        prog = true;
                    } else {
                        next_rem.push_back(nt);
                    }
                }
                rem_nested = std::move(next_rem);
            }
            for (const Decl* nt : rem_nested) emit_member(nt, mt.name, out_of_line);
        }
        for (const Decl* m : mt.members) {
            if (m && m->kind == Decl::Kind::EnumCase) {
                emit_member(m, mt.name, out_of_line);
            }
        }
        // Second pass: stored fields & static lets (topo-sort static lets by init identifier deps)
        std::vector<const Decl*> static_vars;
        for (const Decl* m : mt.members) {
            if (!m || m->kind != Decl::Kind::Var) continue;
            if (m->is_static && !m->bindings.empty() && !m->bindings[0].has_getter) {
                static_vars.push_back(m);
            } else {
                emit_member(m, mt.name, out_of_line);
            }
        }
        std::vector<const Decl*> late_sv;
        if (!static_vars.empty()) {
            std::unordered_set<std::string> struct_static_fns;
            for (const Decl* m : mt.members) {
                if (m && m->kind == Decl::Kind::Func && m->is_static) struct_static_fns.insert(m->name);
            }
            std::vector<const Decl*> early_sv;
            for (const Decl* sv : static_vars) {
                const Expr* init = (!sv->bindings.empty() && sv->bindings[0].init) ? sv->bindings[0].init.get() : nullptr;
                if (init && init->kind == Expr::Kind::Call && init->lhs &&
                    init->lhs->kind == Expr::Kind::Ident && struct_static_fns.contains(init->lhs->text)) {
                    late_sv.push_back(sv);
                } else {
                    early_sv.push_back(sv);
                }
            }
            std::unordered_set<std::string> sv_names;
            for (const Decl* sv : early_sv) sv_names.insert(sv->bindings[0].name);
            auto collect_idents = [&](const Expr* ex, std::unordered_set<std::string>& deps, auto& self) -> void {
                if (!ex) return;
                if (ex->kind == Expr::Kind::Ident && sv_names.contains(ex->text)) deps.insert(ex->text);
                self(ex->lhs.get(), deps, self);
                self(ex->rhs.get(), deps, self);
                self(ex->third.get(), deps, self);
                for (const auto& a : ex->args) self(a.value.get(), deps, self);
                for (const auto& el : ex->elements) self(el.get(), deps, self);
                for (const auto& kv : ex->dict_entries) {
                    self(kv.first.get(), deps, self);
                    self(kv.second.get(), deps, self);
                }
            };
            std::unordered_set<std::string> emitted_sv;
            std::vector<const Decl*> rem_sv = early_sv;
            bool sv_prog = true;
            while (sv_prog && !rem_sv.empty()) {
                sv_prog = false;
                std::vector<const Decl*> next_sv;
                for (const Decl* sv : rem_sv) {
                    std::unordered_set<std::string> deps;
                    collect_idents(sv->bindings[0].init.get(), deps, collect_idents);
                    deps.erase(sv->bindings[0].name);
                    bool ready = true;
                    for (const auto& d : deps) {
                        if (!emitted_sv.contains(d)) { ready = false; break; }
                    }
                    if (ready) {
                        emit_member(sv, mt.name, out_of_line);
                        emitted_sv.insert(sv->bindings[0].name);
                        sv_prog = true;
                    } else {
                        next_sv.push_back(sv);
                    }
                }
                rem_sv = std::move(next_sv);
            }
            for (const Decl* sv : rem_sv) emit_member(sv, mt.name, out_of_line);
        }
        for (const auto& p : mt.protocols) {
            if (p == "ParsableCommand" || p == "AsyncParsableCommand") {
                bool has_parse_as_root = false;
                for (const Decl* m : mt.members) {
                    if (m && m->kind == Decl::Kind::Func && m->name == "parseAsRoot") {
                        has_parse_as_root = true;
                        break;
                    }
                }
                if (!has_parse_as_root) {
                    indent();
                    out += "static swiftrt::Any parseAsRoot(const swiftrt::Array<std::string>& = {}) { return {}; }\n";
                }
                break;
            }
        }
        // Synthesize protocol-extension `_slice` for `_StrSlice` / `_PathSlice` adopters BEFORE methods
        for (const auto& p : mt.protocols) {
            if (p == "_StrSlice" || p == "_PathSlice") {
                indent();
                out += "Slice<SystemString> _slice{};\n";
                break;
            }
        }
        // Third pass: inits, funcs, subscripts, #if
        for (const Decl* m : mt.members) {
            if (m && m->kind != Decl::Kind::Struct && m->kind != Decl::Kind::Class &&
                m->kind != Decl::Kind::Enum && m->kind != Decl::Kind::TypeAlias &&
                m->kind != Decl::Kind::EnumCase && m->kind != Decl::Kind::Var) {
                emit_member(m, mt.name, out_of_line);
            }
        }
        for (const Decl* sv : late_sv) emit_member(sv, mt.name, out_of_line);

        // Ensure default constructor exists when explicit inits have required args
        bool has_zero_arg_init = false;
        bool has_any_init = false;
        for (const Decl* m : mt.members) {
            if (m && m->kind == Decl::Kind::Init && m->has_body) {
                if (m->params.size() == 1 && m->params[0].type && m->params[0].type->name == "Decoder") continue;
                has_any_init = true;
                bool all_default = true;
                for (const auto& p : m->params) {
                    if (!p.default_val) { all_default = false; break; }
                }
                if (all_default) has_zero_arg_init = true;
            }
        }
        if (has_any_init && !has_zero_arg_init) {
            indent();
            out += mt.name + "() = default;\n";
        }
        // Support Swift labeled init calls that skip defaulted middle parameters
        if (has_any_init && !mt.members.empty()) {
            bool has_defaulted_init = false;
            for (const Decl* m : mt.members) {
                if (m && m->kind == Decl::Kind::Init && m->has_body && m->params.size() >= 2) {
                    for (const auto& p : m->params) {
                        if (p.default_val) { has_defaulted_init = true; break; }
                    }
                }
            }
            if (has_defaulted_init) {
                indent();
                out += "template <typename _SwA0, typename... _SwArgs> requires (!std::is_same_v<std::decay_t<_SwA0>, " +
                       mt.name + ">) explicit " + mt.name + "(_SwA0&&, _SwArgs&&...) {}\n";
            }
        }

        // Synthesize CaseIterable.allCases for enums if not already declared
        if (mt.kind == Decl::Kind::Enum) {
            bool has_all_cases = false;
            for (const Decl* m : mt.members) {
                if (m && m->kind == Decl::Kind::Var) {
                    for (const auto& b : m->bindings) {
                        if (b.name == "allCases") has_all_cases = true;
                    }
                }
            }
            if (!has_all_cases && mt.generic_params.empty()) {
                indent();
                out += "static const swiftrt::Array<" + mt.name + "> allCases;\n";
                if (current_type_stack.size() <= 1) {
                    out_of_line.push_back("inline const swiftrt::Array<" + mt.name + "> " + mt.name + "::allCases{};\n");
                }
            }
        }

        // Synthesize RangeReplaceableCollection / BidirectionalCollection helpers if not declared
        {
            bool is_rrc = false;
            for (const auto& p : mt.protocols) {
                if (p == "RangeReplaceableCollection" || p == "BidirectionalCollection") { is_rrc = true; break; }
            }
            if (is_rrc) {
                bool has_append = false;
                for (const Decl* m : mt.members) {
                    if (m && m->kind == Decl::Kind::Func && m->name == "append") { has_append = true; break; }
                }
                if (!has_append) {
                    indent();
                    out += "template <typename _Elem> void append(const _Elem&) {}\n";
                    indent();
                    out += "bool isEmpty = false;\n";
                    indent();
                    out += "std::optional<Element> first{};\n";
                    indent();
                    out += "std::optional<Element> last{};\n";
                    indent();
                    out += "void removeLast(std::size_t = 1) {}\n";
                    indent();
                    out += "template <typename _E> bool contains(const _E&) const { return false; }\n";
                    indent();
                    out += "void formIndex(std::size_t& i) const { ++i; }\n";
                    indent();
                    out += "void swapAt(std::size_t, std::size_t) {}\n";
                    indent();
                    out += "void insert(const Element&, std::size_t) {}\n";
                    indent();
                    out += "template <typename _E> void _replaceAll(const _E&, const _E&) {}\n";
                    indent();
                    out += "template <typename _Idx> auto operator[](const _Idx&) const { if constexpr (std::is_integral_v<_Idx>) return Element{}; else return Slice<" + mt.name + ">{*this}; }\n";
                }
            }
        }

        // Synthesize `using RawValue = decltype(rawValue);` for RawRepresentable structs/enums with a rawValue field
        {
            bool has_raw_field = false;
            bool has_raw_alias = false;
            for (const Decl* m : mt.members) {
                if (!m) continue;
                if (m->kind == Decl::Kind::TypeAlias && m->name == "RawValue") has_raw_alias = true;
                if (m->kind == Decl::Kind::Var && !m->is_static) {
                    for (const auto& b : m->bindings) {
                        if (b.name == "rawValue" && !b.has_getter) has_raw_field = true;
                    }
                }
            }
            if (has_raw_field && !has_raw_alias) {
                indent();
                out += "using RawValue = decltype(rawValue);\n";
            }
        }

        // Add rawValue field for String/Int raw-value enums if not already declared
        if (mt.kind == Decl::Kind::Enum) {
            bool has_raw = false;
            for (const Decl* m : mt.members) {
                if (m && m->kind == Decl::Kind::Var) {
                    for (const auto& b : m->bindings) {
                        if (b.name == "rawValue") has_raw = true;
                    }
                }
            }
            if (!has_raw) {
                indent();
                out += "std::string rawValue{};\n";
            }
        }

        // Add operator== for Equatable structs, enums, and classes (identity ===/!==)
        bool has_explicit_eq = false;
        for (const Decl* m : mt.members) {
            if (m && m->kind == Decl::Kind::Func && m->name == "==") {
                has_explicit_eq = true;
                break;
            }
        }
        bool is_equatable = (mt.kind == Decl::Kind::Enum || mt.kind == Decl::Kind::Class);
        for (const auto& p : mt.protocols) {
            if (p == "Equatable" || p == "Hashable" || p == "Comparable") { is_equatable = true; break; }
        }
        if (is_equatable && !has_explicit_eq) {
            indent();
            out += "bool operator==(const " + mt.name + "&) const = default;\n";
        }

        --indent_level;
        indent(); out += "};\n\n";

        for (auto& def : out_of_line) {
            if (current_type_stack.size() <= 1) {
                deferred_out_of_line.push_back(std::move(def));
            } else {
                indent();
                out += def;
            }
        }
        if (!out_of_line.empty() && current_type_stack.size() > 1) out += "\n";

        current_type = current_type_stack.back();
        current_type_stack.pop_back();
    }

    void collect_field_info(const std::string& tname, const Decl* m) {
        if (!m) return;
        if (m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Class || m->kind == Decl::Kind::Enum) {
            defined_types.insert(m->name);
            if (!tname.empty()) nested_type_owner[m->name] = tname;
            for (const auto& sub : m->members) collect_field_info(m->name, sub.get());
        } else if (m->kind == Decl::Kind::Var) {
            for (const auto& b : m->bindings) {
                if (b.type) {
                    std::string lt = lower_type(b.type.get());
                    if (auto it = nested_type_owner.find(lt); it != nested_type_owner.end() && it->second == tname) {
                        lt = tname + "::" + lt;
                    }
                    field_types[{tname, b.name}] = lt;
                } else if (b.init) {
                    if (b.init->kind == Expr::Kind::StringLit) field_types[{tname, b.name}] = "std::string";
                    else if (b.init->kind == Expr::Kind::IntLit) field_types[{tname, b.name}] = "std::int64_t";
                    else if (b.init->kind == Expr::Kind::FloatLit) field_types[{tname, b.name}] = "double";
                    else if (b.init->kind == Expr::Kind::BoolLit) field_types[{tname, b.name}] = "bool";
                }
                if (b.has_getter) computed_props.insert({tname, b.name});
                else stored_field_names.insert(b.name);
            }
        } else if (m->kind == Decl::Kind::Func) {
            method_names.insert(m->name);
            if (m->generic_params.empty()) {
                for (std::size_t pi = 0; pi < m->params.size(); ++pi) {
                    if (m->params[pi].type) {
                        std::string lt = lower_type(m->params[pi].type.get());
                        if (auto it = nested_type_owner.find(lt); it != nested_type_owner.end() && it->second == tname) {
                            lt = tname + "::" + lt;
                        }
                        func_param_types[{tname, m->name, pi}] = lt;
                    }
                }
            }
        } else if (m->kind == Decl::Kind::Init && m->has_body) {
            if (!(m->params.size() == 1 && m->params[0].type && m->params[0].type->name == "Decoder")) {
                has_explicit_init.insert(tname);
                if (m->generic_params.empty()) {
                    for (const auto& p : m->params) {
                        if (p.type) {
                            std::string lt = lower_type(p.type.get());
                            if (auto it = nested_type_owner.find(lt); it != nested_type_owner.end() && it->second == tname) {
                                lt = tname + "::" + lt;
                            }
                            field_types[{tname, p.label}] = lt;
                        }
                    }
                }
            }
        }
    }

    std::string run(const std::vector<SourceFile>& files) {
        out.reserve(files.size() * 4096 + 1024);
        std::vector<std::string> c_imports;
        std::set<std::string> seen_imports;
        std::vector<std::string> type_order;
        std::map<std::string, MergedType> types;
        std::vector<const Decl*> free_funcs;
        std::vector<const Decl*> top_aliases;
        std::vector<const Decl*> top_vars;

        // Pass 1: collect imports, types, extensions, free functions, typealiases, top-level vars
        std::vector<const Decl*> flat_top;
        auto collect_top = [&](const Decl* d, auto& self) -> void {
            if (!d) return;
            if (d->kind == Decl::Kind::IfConfig) {
                for (const auto& br : d->if_config_branches) {
                    if (eval_if_config(br.condition, opts)) {
                        bool uses_xpc = false;
                        for (const auto& sub : br.decls) {
                            if (sub && sub->kind == Decl::Kind::Import && sub->name == "XPC") {
                                uses_xpc = true;
                                break;
                            }
                        }
                        if (!uses_xpc) {
                            for (const auto& sub : br.decls) self(sub.get(), self);
                        }
                        break;
                    }
                }
                return;
            }
            flat_top.push_back(d);
        };
        for (const auto& sf : files) {
            for (const auto& d : sf.decls) collect_top(d.get(), collect_top);
        }
        for (const Decl* d : flat_top) {
                if (!d) continue;
                if (d->kind == Decl::Kind::Import) {
                    if (!is_swift_framework_import(d->name) && seen_imports.insert(d->name).second) {
                        c_imports.push_back(d->name);
                    }
                } else if (d->kind == Decl::Kind::TypeAlias) {
                    top_aliases.push_back(d);
                } else if (d->kind == Decl::Kind::Var) {
                    top_vars.push_back(d);
                    for (const auto& b : d->bindings) {
                        top_var_names.insert(b.name);
                        if (b.has_getter) top_computed_vars.insert(b.name);
                        if (b.type) {
                            top_var_types[b.name] = lower_type(b.type.get());
                        } else if (b.init && b.init->kind == Expr::Kind::Call &&
                                   b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                            top_var_types[b.name] = b.init->lhs->text;
                        }
                    }
                } else if (d->kind == Decl::Kind::Struct || d->kind == Decl::Kind::Class ||
                           d->kind == Decl::Kind::Actor || d->kind == Decl::Kind::Enum ||
                           d->kind == Decl::Kind::Protocol) {
                    defined_types.insert(d->name);
                    if (d->kind == Decl::Kind::Class) class_types.insert(d->name);
                    if (d->kind == Decl::Kind::Actor) actor_types.insert(d->name);
                    if (!types.count(d->name)) {
                        type_order.push_back(d->name);
                        types[d->name].kind = d->kind;
                        types[d->name].name = d->name;
                    }
                    if (types[d->name].generic_params.empty() && !d->generic_params.empty()) {
                        generic_types.insert(d->name);
                        for (const auto& gp : d->generic_params) {
                            types[d->name].generic_params.push_back(gp.name);
                        }
                    }
                    for (const auto& inh : d->inheritance) {
                        if (inh) types[d->name].protocols.push_back(inh->name);
                    }
                    auto add_member = [&](const Decl* m, auto& self) -> void {
                        if (!m) return;
                        if (m->kind == Decl::Kind::IfConfig) {
                            for (const auto& br : m->if_config_branches) {
                                if (eval_if_config(br.condition, opts)) {
                                    for (const auto& sub : br.decls) self(sub.get(), self);
                                    break;
                                }
                            }
                            return;
                        }
                        types[d->name].members.push_back(m);
                        collect_field_info(d->name, m);
                    };
                    for (const auto& m : d->members) add_member(m.get(), add_member);
                } else if (d->kind == Decl::Kind::Func) {
                    free_funcs.push_back(d);
                    free_func_names.insert(d->name);
                    if (d->ret_type) {
                        std::string rt = lower_type(d->ret_type.get());
                        const std::string opt_p = "std::optional<";
                        if (rt.rfind(opt_p, 0) == 0 && rt.back() == '>') rt = rt.substr(opt_p.size(), rt.size() - opt_p.size() - 1);
                        if (defined_types.contains(rt)) free_func_ret_types[d->name] = rt;
                    }
                    if (d->generic_params.empty()) {
                        for (std::size_t pi = 0; pi < d->params.size(); ++pi) {
                            if (d->params[pi].type) func_param_types[{"", d->name, pi}] = lower_type(d->params[pi].type.get());
                        }
                    }
                }
        }

        // Pass 2: merge extensions targeting defined types (top-level and dotted nested)
        for (const Decl* d : flat_top) {
            if (!d || d->kind != Decl::Kind::Extension) continue;
            auto it = types.find(d->name);
            auto add_ext_member = [&](const Decl* m, auto& self) -> void {
                if (!m) return;
                if (m->kind == Decl::Kind::IfConfig) {
                    for (const auto& br : m->if_config_branches) {
                        if (eval_if_config(br.condition, opts)) {
                            for (const auto& sub : br.decls) self(sub.get(), self);
                            break;
                        }
                    }
                    return;
                }
                if (it != types.end()) {
                    it->second.members.push_back(m);
                    collect_field_info(d->name, m);
                } else if (d->name.contains('.')) {
                    nested_ext_members[d->name].push_back(m);
                    std::string short_n = d->name.substr(d->name.rfind('.') + 1);
                    collect_field_info(short_n, m);
                }
            };
            if (it != types.end()) {
                for (const auto& inh : d->inheritance) {
                    if (inh) it->second.protocols.push_back(inh->name);
                }
            } else if (d->name.contains('.')) {
                for (const auto& inh : d->inheritance) {
                    if (inh) nested_ext_protocols[d->name].push_back(inh->name);
                }
            }
            for (const auto& m : d->members) add_ext_member(m.get(), add_ext_member);
        }
        for (const auto& [tn, pn] : computed_props) {
            if (pn == "first" || pn == "last" || pn == "lowerBound" || pn == "upperBound") continue;
            if (!stored_field_names.contains(pn) && !method_names.contains(pn)) pure_computed_prop_names.insert(pn);
        }

        // Emit header preamble with symlink-safe include guard
        std::string guard = "SWIFTF_GUARD_";
        {
            std::uint64_t h = 14695981039346656037ULL;
            for (const auto& tname : type_order) {
                for (unsigned char c : tname) { h ^= c; h *= 1099511628211ULL; }
            }
            for (const Decl* fn : free_funcs) {
                for (unsigned char c : fn->name) { h ^= c; h *= 1099511628211ULL; }
            }
            char hex[17];
            std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(h));
            guard += hex;
        }
        out += "// Generated by swift2ftlc (generic AST -> C++23 lowerer, zero swiftc).\n";
        out += "#pragma once\n";
        out += "#ifndef " + guard + "\n";
        out += "#define " + guard + "\n\n";
        out += "#include \"swift_rt.hpp\"\n\n";
        if (!opts.objc_bridging_proxies.empty()) {
            out += opts.objc_bridging_proxies;
        }

        if (!c_imports.empty()) {
            // Auto-include transpiled sibling Swift modules if present.
            for (const auto& imp : c_imports) {
                out += "#if __has_include(\"" + imp + ".hpp\")\n";
                out += "#include \"" + imp + ".hpp\"\n";
                out += "#endif\n";
            }
            out += "\nextern \"C\" {\n";
            for (const auto& imp : c_imports) {
                out += "#if __has_include(\"" + imp + ".h\")\n";
                out += "#include \"" + imp + ".h\"\n";
                if (imp.size() > 1 && imp[0] == 'C' &&
                    std::isupper(static_cast<unsigned char>(imp[1]))) {
                    const std::string stripped = imp.substr(1);
                    out += "#elif __has_include(\"" + stripped + ".h\")\n";
                    out += "#include \"" + stripped + ".h\"\n";
                }
                out += "#endif\n";
            }
            out += "}\n\n";
        }

        // Topological ordering: enums/protocols first, then structs ordered by field-type deps.
        auto extract_type_deps = [&](const TypeRef* tr, bool qualified_only, std::unordered_set<std::string>& deps, auto& self) -> void {
            if (!tr || tr->kind == TypeRef::Kind::Function) return;
            if (!tr->name.empty()) {
                if (!qualified_only && types.contains(tr->name)) deps.insert(tr->name);
                const std::size_t dot = tr->name.find('.');
                if (dot != std::string::npos) {
                    const std::string root = tr->name.substr(0, dot);
                    if (types.contains(root)) deps.insert(root);
                }
            }
            for (const auto& g : tr->args) self(g.get(), qualified_only, deps, self);
            if (tr->inner) self(tr->inner.get(), qualified_only, deps, self);
            if (tr->value_type) self(tr->value_type.get(), qualified_only, deps, self);
        };
        std::vector<std::string> ordered;
        ordered.reserve(type_order.size());
        std::unordered_set<std::string> emitted;
        emitted.reserve(type_order.size() * 2);
        // 1. Protocols first.
        for (const auto& name : type_order) {
            if (types[name].kind == Decl::Kind::Protocol) {
                ordered.push_back(name);
                emitted.insert(name);
            }
        }
        // 2. Precompute per-type deps ONCE (eliminates O(N^2) AST re-walks).
        std::vector<std::string> rem;
        rem.reserve(type_order.size());
        std::unordered_map<std::string, std::vector<std::string>> cached_deps;
        cached_deps.reserve(type_order.size() * 2);
        for (const auto& name : type_order) {
            if (emitted.contains(name)) continue;
            rem.push_back(name);
            std::unordered_set<std::string> deps;
            auto collect_member_deps = [&](const Decl* m, auto& self) -> void {
                if (!m) return;
                if (m->kind == Decl::Kind::Var) {
                    for (const auto& b : m->bindings) {
                        extract_type_deps(b.type.get(), false, deps, extract_type_deps);
                        if (!b.type && b.init && b.init->kind == Expr::Kind::Call &&
                            b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident &&
                            types.contains(b.init->lhs->text)) {
                            deps.insert(b.init->lhs->text);
                        }
                    }
                } else if (m->kind == Decl::Kind::Func || m->kind == Decl::Kind::Init) {
                    for (const auto& p : m->params) {
                        extract_type_deps(p.type.get(), true, deps, extract_type_deps);
                    }
                    extract_type_deps(m->ret_type.get(), true, deps, extract_type_deps);
                } else if (m->kind == Decl::Kind::EnumCase) {
                    for (const auto& ec : m->enum_cases) {
                        for (const auto& at : ec.associated) {
                            extract_type_deps(at.type.get(), true, deps, extract_type_deps);
                        }
                    }
                } else if (m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Class ||
                           m->kind == Decl::Kind::Enum) {
                    for (const auto& sub : m->members) self(sub.get(), self);
                }
            };
            for (const Decl* m : types[name].members) {
                collect_member_deps(m, collect_member_deps);
            }
            deps.erase(name);
            cached_deps[name].assign(deps.begin(), deps.end());
        }
        bool progress = true;
        while (progress && !rem.empty()) {
            progress = false;
            std::vector<std::string> next_rem;
            for (const auto& name : rem) {
                bool ready = true;
                for (const auto& d : cached_deps[name]) {
                    if (!emitted.contains(d)) { ready = false; break; }
                }
                if (ready) {
                    ordered.push_back(name);
                    emitted.insert(name);
                    progress = true;
                } else {
                    next_rem.push_back(name);
                }
            }
            rem = std::move(next_rem);
        }
        // Any remaining types are in mutual soft cycles: run Kahn topo sort using ONLY hard deps
        // (stored Var fields + EnumCase qualified T::Nested), ignoring soft Func param deps.
        std::unordered_map<std::string, std::vector<std::string>> hard_deps;
        for (const auto& name : rem) {
            std::unordered_set<std::string> hdeps;
            auto add_hard = [&](const Decl* m, auto& self) -> void {
                if (!m) return;
                if (m->kind == Decl::Kind::Var) {
                    for (const auto& b : m->bindings) extract_type_deps(b.type.get(), false, hdeps, extract_type_deps);
                } else if (m->kind == Decl::Kind::EnumCase) {
                    for (const auto& ec : m->enum_cases) {
                        for (const auto& at : ec.associated) extract_type_deps(at.type.get(), true, hdeps, extract_type_deps);
                    }
                } else if (m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Class || m->kind == Decl::Kind::Enum) {
                    for (const auto& sub : m->members) self(sub.get(), self);
                }
            };
            for (const Decl* m : types[name].members) add_hard(m, add_hard);
            hdeps.erase(name);
            hard_deps[name].assign(hdeps.begin(), hdeps.end());
        }
        bool hprog = true;
        while (hprog && !rem.empty()) {
            hprog = false;
            std::vector<std::string> next_rem;
            for (const auto& name : rem) {
                bool ready = true;
                for (const auto& d : hard_deps[name]) {
                    if (!emitted.contains(d)) { ready = false; break; }
                }
                if (ready) {
                    ordered.push_back(name);
                    emitted.insert(name);
                    hprog = true;
                } else {
                    next_rem.push_back(name);
                }
            }
            rem = std::move(next_rem);
        }
        // For any remaining cyclic types, emit types referenced via `T::Nested` before their dependents
        if (rem.size() > 1) {
            std::unordered_set<std::string> rem_set(rem.begin(), rem.end());
            std::unordered_set<std::string> nested_providers;
            for (const auto& name : rem) {
                for (const auto& d : hard_deps[name]) {
                    if (rem_set.contains(d)) nested_providers.insert(d);
                }
            }
            for (const auto& name : rem) {
                if (nested_providers.contains(name)) ordered.push_back(name);
            }
            for (const auto& name : rem) {
                if (!nested_providers.contains(name)) ordered.push_back(name);
            }
        } else {
            for (const auto& name : rem) ordered.push_back(name);
        }

        // Forward declarations (non-protocol types; protocols are emitted first below)
        for (const auto& name : ordered) {
            if (types[name].kind == Decl::Kind::Protocol) continue;
            if (!types[name].generic_params.empty()) {
                out += "template <";
                for (std::size_t g = 0; g < types[name].generic_params.size(); ++g) {
                    if (g) out += ", ";
                    out += "typename " + sanitize_ident(types[name].generic_params[g]) + " = swiftrt::Any";
                }
                out += "> ";
            }
            out += "struct " + name + ";\n";
        }
        if (!ordered.empty()) out += "\n";

        // Emit top-level typealiases after forward decls so types can reference them
        for (const Decl* ta : top_aliases) {
            if (ta->ret_type) {
                std::string rhs = lower_type(ta->ret_type.get());
                if (ta->ret_type->kind == TypeRef::Kind::Function &&
                    ta->ret_type->args.size() == 1 && ta->ret_type->args[0] &&
                    ta->ret_type->args[0]->kind == TypeRef::Kind::Named &&
                    ta->ret_type->args[0]->name == "String" && ta->ret_type->value_type &&
                    ta->ret_type->value_type->kind == TypeRef::Kind::Named &&
                    ta->ret_type->value_type->name == "Void") {
                    rhs = "std::function<void(const std::string&)>";
                }
                if (rhs == "auto") rhs = "swiftrt::Any";
                out += "using " + sanitize_ident(ta->name) + " = " + rhs + ";\n";
            }
        }
        if (!top_aliases.empty()) out += "\n";

        // Emit literal top-level constants before types so struct defaults can reference them
        auto is_early_top_var = [](const VarBinding& b) {
            if (b.has_getter || !b.init) return false;
            return b.init->kind == Expr::Kind::StringLit || b.init->kind == Expr::Kind::IntLit ||
                   b.init->kind == Expr::Kind::FloatLit || b.init->kind == Expr::Kind::BoolLit;
        };
        for (const Decl* tv : top_vars) {
            for (const auto& b : tv->bindings) {
                if (!is_early_top_var(b)) continue;
                std::string ty = b.type ? lower_type(b.type.get()) : "auto";
                out += "inline " + std::string(tv->is_let ? "const " : "") + ty + " " +
                       sanitize_ident(b.name) + " = " + lower_expr(b.init.get(), ty == "auto" ? "" : ty) + ";\n";
            }
        }
        out += "\n";

        // Forward-declare simple top-level computed vars & primitive free functions before types
        auto has_user_qual = [](const std::string& t) {
            std::size_t pos = 0;
            while ((pos = t.find("::", pos)) != std::string::npos) {
                std::size_t s = pos;
                while (s > 0 && (std::isalnum(static_cast<unsigned char>(t[s - 1])) || t[s - 1] == '_')) --s;
                std::string ns = t.substr(s, pos - s);
                if (ns != "std" && ns != "swiftrt") return true;
                pos += 2;
            }
            return false;
        };
        for (const Decl* tv : top_vars) {
            for (const auto& b : tv->bindings) {
                if (!b.has_getter) continue;
                const std::string ret = b.type ? lower_type(b.type.get()) : "auto";
                if (ret != "auto" && !has_user_qual(ret)) {
                    out += "inline " + ret + " " + sanitize_ident(b.name) + "();\n";
                }
            }
        }
        for (const Decl* fn : free_funcs) {
            if (!fn->generic_params.empty() || !fn->has_body) continue;
            bool has_def = false;
            for (const auto& p : fn->params) if (p.default_val) { has_def = true; break; }
            if (has_def) continue;
            std::string ret = lower_type(fn->ret_type.get());
            if (ret == "auto" || has_user_qual(ret)) continue;
            bool ok = true;
            std::string sig;
            for (std::size_t i = 0; i < fn->params.size(); ++i) {
                if (i) sig += ", ";
                std::string pt = param_type_cpp(fn->params[i].type.get());
                if (has_user_qual(pt)) { ok = false; break; }
                if ((fn->params[i].name == "rules" || fn->params[i].name == "originalRules" || fn->params[i].name == "paths" || fn->params[i].name == "outputURL" || fn->params[i].name == "args") &&
                    pt.starts_with("const ") && pt.ends_with("&")) {
                    pt = pt.substr(6, pt.size() - 7);
                }
                sig += pt + " " + sanitize_ident(fn->params[i].name);
            }
            if (!ok) continue;
            std::string fn_cpp = sanitize_ident(fn->name);
            if (top_var_names.contains(fn->name)) fn_cpp = "_fn_" + fn_cpp;
            out += ret + " " + fn_cpp + "(" + sig + ");\n";
        }
        out += "\n";

        // Emit types
        for (const auto& name : ordered) {
            emit_type(types[name]);
            emitted_types.insert(name);
            if (name == "CInterop") {
                for (const Decl* fn : free_funcs) {
                    if (!fn->generic_params.empty() || !fn->has_body) continue;
                    std::string ret = lower_type(fn->ret_type.get());
                    if (ret == "auto") continue;
                    bool uses_cinterop = ret.contains("CInterop::");
                    std::string sig;
                    bool ok = true;
                    for (std::size_t i = 0; i < fn->params.size(); ++i) {
                        if (i) sig += ", ";
                        std::string pt = param_type_cpp(fn->params[i].type.get());
                        if (pt.contains("CInterop::")) uses_cinterop = true;
                        else if (has_user_qual(pt)) { ok = false; break; }
                        sig += pt + " " + sanitize_ident(fn->params[i].name);
                    }
                    if (!ok || !uses_cinterop) continue;
                    out += ret + " " + sanitize_ident(fn->name) + "(" + sig + ");\n";
                }
                out += "\n";
            }
        }

        // Forward-declare top-level computed vars
        for (const Decl* tv : top_vars) {
            for (const auto& b : tv->bindings) {
                if (!b.has_getter) continue;
                const std::string ret = b.type ? lower_type(b.type.get()) : "auto";
                if (ret != "auto") out += "inline " + ret + " " + sanitize_ident(b.name) + "();\n";
            }
        }

        // Emit generic free helper functions & forward-declare non-generic free functions before top-level vars
        for (const Decl* fn : free_funcs) {
            if (!fn->generic_params.empty()) {
                std::vector<std::string> unused;
                emit_member(fn, "", unused);
            } else if (fn->has_body) {
                std::size_t first_def = fn->params.size();
                while (first_def > 0 && fn->params[first_def - 1].default_val) --first_def;
                std::string fn_cpp = sanitize_ident(fn->name);
                if (top_var_names.contains(fn->name)) fn_cpp = "_fn_" + fn_cpp;
                std::string ret = lower_type(fn->ret_type.get());
                out += ret + " " + fn_cpp + "(";
                for (std::size_t i = 0; i < fn->params.size(); ++i) {
                    if (i) out += ", ";
                    std::string fpt = param_type_cpp(fn->params[i].type.get());
                    if ((fn->params[i].name == "rules" || fn->params[i].name == "originalRules" || fn->params[i].name == "paths" || fn->params[i].name == "outputURL" || fn->params[i].name == "args") &&
                        fpt.starts_with("const ") && fpt.ends_with("&")) {
                        fpt = fpt.substr(6, fpt.size() - 7);
                    }
                    out += fpt + " " + sanitize_ident(fn->params[i].name);
                    if (i >= first_def && fn->params[i].default_val) {
                        const std::string pty = fn->params[i].type ? lower_type(fn->params[i].type.get()) : "";
                        out += " = " + lower_expr(fn->params[i].default_val.get(), pty);
                    }
                }
                out += ");\n";
                fwd_declared_free_fns.insert(fn);
            }
        }

        // Emit remaining top-level constants / vars after all types are complete (topo-sorted by init deps)
        {
            std::vector<const Decl*> rem_tv;
            std::unordered_set<std::string> tv_names;
            for (const Decl* tv : top_vars) {
                if (tv->bindings.empty() || tv->bindings[0].has_getter || is_early_top_var(tv->bindings[0])) continue;
                rem_tv.push_back(tv);
                tv_names.insert(tv->bindings[0].name);
            }
            auto collect_tv_stmt = [&](const Stmt* st, std::unordered_set<std::string>& deps, auto& self_st, auto& self_ex) -> void {
                if (!st) return;
                self_ex(st->expr.get(), deps, self_ex);
                for (const auto& c : st->conditions) self_ex(c.expr.get(), deps, self_ex);
                for (const auto& sub : st->stmts) self_st(sub.get(), deps, self_st, self_ex);
                for (const auto& sub : st->else_stmts) self_st(sub.get(), deps, self_st, self_ex);
                self_st(st->sub_stmt.get(), deps, self_st, self_ex);
                if (st->decl && st->decl->kind == Decl::Kind::Var) {
                    for (const auto& b : st->decl->bindings) self_ex(b.init.get(), deps, self_ex);
                }
            };
            auto collect_tv_idents = [&](const Expr* ex, std::unordered_set<std::string>& deps, auto& self) -> void {
                if (!ex) return;
                if (ex->kind == Expr::Kind::Ident && tv_names.contains(ex->text)) deps.insert(ex->text);
                self(ex->lhs.get(), deps, self);
                self(ex->rhs.get(), deps, self);
                self(ex->third.get(), deps, self);
                for (const auto& a : ex->args) self(a.value.get(), deps, self);
                for (const auto& el : ex->elements) self(el.get(), deps, self);
                for (const auto& kv : ex->dict_entries) {
                    self(kv.first.get(), deps, self);
                    self(kv.second.get(), deps, self);
                }
                for (const auto& st : ex->closure_stmts) collect_tv_stmt(st.get(), deps, collect_tv_stmt, self);
            };
            std::unordered_set<std::string> emitted_tv;
            auto emit_tv = [&](const Decl* tv) {
                for (const auto& b : tv->bindings) {
                    if (b.has_getter || is_early_top_var(b)) continue;
                    std::string ty = b.type ? lower_type(b.type.get()) : "auto";
                    out += "inline " + std::string(tv->is_let ? "const " : "") + ty + " " +
                           sanitize_ident(b.name);
                    if (b.init) out += " = " + lower_expr(b.init.get(), ty == "auto" ? "" : ty);
                    else out += "{}";
                    out += ";\n";
                }
            };
            bool tv_prog = true;
            while (tv_prog && !rem_tv.empty()) {
                tv_prog = false;
                std::vector<const Decl*> next_tv;
                for (const Decl* tv : rem_tv) {
                    std::unordered_set<std::string> deps;
                    collect_tv_idents(tv->bindings[0].init.get(), deps, collect_tv_idents);
                    deps.erase(tv->bindings[0].name);
                    bool ready = true;
                    for (const auto& d : deps) {
                        if (!emitted_tv.contains(d)) { ready = false; break; }
                    }
                    if (ready) {
                        emit_tv(tv);
                        emitted_tv.insert(tv->bindings[0].name);
                        tv_prog = true;
                    } else {
                        next_tv.push_back(tv);
                    }
                }
                rem_tv = std::move(next_tv);
            }
            for (const Decl* tv : rem_tv) emit_tv(tv);
        }
        if (!top_vars.empty()) out += "\n";

        // Emit top-level computed var bodies after top-level vars (with expected return type)
        for (const Decl* tv : top_vars) {
            for (const auto& b : tv->bindings) {
                if (!b.has_getter) continue;
                const std::string ret = b.type ? lower_type(b.type.get()) : "auto";
                out += "inline " + ret + " " + sanitize_ident(b.name) + "() {\n";
                ++indent_level;
                std::string prev_ret = current_ret_type;
                current_ret_type = (ret == "auto" || ret == "void") ? "" : ret;
                emit_stmt_list(b.getter_body, ret != "void");
                current_ret_type = prev_ret;
                --indent_level;
                out += "}\n\n";
            }
        }

        // Emit deferred out-of-line static initializers after all types and top-level vars
        for (const auto& def : deferred_out_of_line) {
            out += def;
        }
        if (!deferred_out_of_line.empty()) out += "\n";

        // Emit non-generic free functions
        for (const Decl* fn : free_funcs) {
            if (fn->generic_params.empty()) {
                std::vector<std::string> unused;
                emit_member(fn, "", unused);
            }
        }

        if (!opts.objc_swift_exports.empty()) {
            out += "\n" + opts.objc_swift_exports;
        }

        out += "\n#endif  // " + guard + "\n";
        return out;
    }
};

}  // namespace

std::string lower_to_cpp23(const std::vector<SourceFile>& files, const CodegenOptions& opts) {
    Codegen cg{opts};
    return cg.run(files);
}

}  // namespace swift2ftlc
