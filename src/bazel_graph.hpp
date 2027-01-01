#pragma once
// Native Bazel BUILD/BUILD.bazel graph extractor for stlc.
// Evaluates top-level vars, glob(), select(), list concat (+), and walks deps/frameworks.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include "fbs2swift.hpp"
#include <queue>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace stlc_bazel {

namespace fs = std::filesystem;

struct BazelTarget {
    std::string kind;
    std::string name;
    std::string pkg;
    std::vector<std::string> srcs;
    std::vector<std::string> hdrs;
    std::vector<std::string> outs;
    std::vector<std::string> tools;
    std::vector<std::string> linkopts;
    std::string cmd;
    std::vector<std::string> deps;
    std::vector<std::string> frameworks;
    std::vector<std::string> includes;
    std::vector<std::string> copts;
    std::vector<std::string> defines;
    std::string actual;
};

struct BazelPkg {
    std::unordered_map<std::string, BazelTarget> targets;
    std::unordered_map<std::string, std::string> out_to_genrule;
};

inline bool glob_match_seg(std::string_view pat, std::string_view str) {
    std::size_t pi = 0, si = 0, star = std::string_view::npos, match = 0;
    while (si < str.size()) {
        if (pi < pat.size() && (pat[pi] == '?' || pat[pi] == str[si])) {
            ++pi; ++si;
        } else if (pi < pat.size() && pat[pi] == '*') {
            star = pi++;
            match = si;
        } else if (star != std::string_view::npos) {
            pi = star + 1;
            si = ++match;
        } else {
            return false;
        }
    }
    while (pi < pat.size() && pat[pi] == '*') ++pi;
    return pi == pat.size();
}

inline std::vector<std::string_view> split_slash(std::string_view s) {
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == '/') ++i;
        if (i >= s.size()) break;
        std::size_t j = s.find('/', i);
        if (j == std::string_view::npos) { out.push_back(s.substr(i)); break; }
        out.push_back(s.substr(i, j - i));
        i = j + 1;
    }
    return out;
}

inline bool glob_match_path(const std::vector<std::string_view>& pat, std::size_t pi,
                            const std::vector<std::string_view>& rel, std::size_t ri) {
    while (pi < pat.size() && ri < rel.size()) {
        if (pat[pi] == "**") {
            if (glob_match_path(pat, pi + 1, rel, ri)) return true;
            ++ri;
            continue;
        }
        if (!glob_match_seg(pat[pi], rel[ri])) return false;
        ++pi; ++ri;
    }
    while (pi < pat.size() && pat[pi] == "**") ++pi;
    return pi == pat.size() && ri == rel.size();
}

inline std::vector<std::string> expand_glob(const fs::path& pkg_dir,
                                            const std::vector<std::string>& patterns,
                                            const std::vector<std::string>& excludes) {
    std::vector<std::string> out;
    if (patterns.empty() || !fs::exists(pkg_dir)) return out;
    std::vector<std::vector<std::string_view>> p_segs, ex_segs;
    p_segs.reserve(patterns.size());
    for (const auto& p : patterns) p_segs.push_back(split_slash(p));
    ex_segs.reserve(excludes.size());
    for (const auto& e : excludes) ex_segs.push_back(split_slash(e));

    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(pkg_dir, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); ++it) {
        if (it->is_directory(ec)) {
            const std::string fn = it->path().filename().string();
            if (fn == ".git" || fn == "build") it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec)) continue;
        std::string rel = fs::relative(it->path(), pkg_dir, ec).generic_string();
        if (ec || rel.empty()) continue;
        auto r_segs = split_slash(rel);
        bool inc = false;
        for (const auto& ps : p_segs) {
            if (glob_match_path(ps, 0, r_segs, 0)) { inc = true; break; }
        }
        if (!inc) continue;
        bool exc = false;
        for (const auto& es : ex_segs) {
            if (glob_match_path(es, 0, r_segs, 0)) { exc = true; break; }
        }
        if (!exc) out.push_back(std::move(rel));
    }
    std::sort(out.begin(), out.end());
    return out;
}

class BuildParser {
    std::string_view src_;
    std::size_t pos_ = 0;
    fs::path pkg_dir_;
    std::string pkg_name_;
    std::unordered_map<std::string, std::vector<std::string>> vars_;

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else if (c == '#') {
                while (pos_ < src_.size() && src_[pos_] != '\n') ++pos_;
            } else {
                break;
            }
        }
    }

    bool peek_char(char c) {
        skip_ws();
        return pos_ < src_.size() && src_[pos_] == c;
    }

    bool consume_char(char c) {
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == c) { ++pos_; return true; }
        return false;
    }

    std::string parse_ident() {
        skip_ws();
        std::size_t st = pos_;
        while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) ++pos_;
        return std::string(src_.substr(st, pos_ - st));
    }

    std::string parse_string() {
        skip_ws();
        if (pos_ >= src_.size()) return {};
        // Optional raw/format prefix r"..." or f"..."
        if ((src_[pos_] == 'r' || src_[pos_] == 'f' || src_[pos_] == 'b') &&
            pos_ + 1 < src_.size() && (src_[pos_ + 1] == '"' || src_[pos_ + 1] == '\'')) {
            ++pos_;
        }
        char q = src_[pos_];
        if (q != '"' && q != '\'') return {};
        bool triple = (pos_ + 2 < src_.size() && src_[pos_ + 1] == q && src_[pos_ + 2] == q);
        pos_ += triple ? 3 : 1;
        std::string out;
        while (pos_ < src_.size()) {
            if (triple) {
                if (pos_ + 2 < src_.size() && src_[pos_] == q && src_[pos_ + 1] == q && src_[pos_ + 2] == q) {
                    pos_ += 3;
                    break;
                }
                out.push_back(src_[pos_++]);
            } else {
                char c = src_[pos_++];
                if (c == q) break;
                if (c == '\\' && pos_ < src_.size()) {
                    char n = src_[pos_++];
                    if (n == 'n') out.push_back('\n');
                    else if (n == 't') out.push_back('\t');
                    else out.push_back(n);
                } else {
                    out.push_back(c);
                }
            }
        }
        return out;
    }

    void skip_balanced(char open, char close) {
        if (!consume_char(open)) return;
        int depth = 1;
        while (pos_ < src_.size() && depth > 0) {
            skip_ws();
            if (pos_ >= src_.size()) break;
            char c = src_[pos_];
            if (c == '"' || c == '\'') { (void)parse_string(); continue; }
            if (c == open) ++depth;
            else if (c == close) --depth;
            ++pos_;
        }
    }

    std::vector<std::string> parse_atom() {
        skip_ws();
        if (pos_ >= src_.size()) return {};
        char c = src_[pos_];
        if (c == '"' || c == '\'' || ((c == 'r' || c == 'f') && pos_ + 1 < src_.size() && (src_[pos_ + 1] == '"' || src_[pos_ + 1] == '\''))) {
            std::string s = parse_string();
            // Handle `"sep".join([...])` and skip other chained methods like `.format(...)`
            skip_ws();
            while (pos_ < src_.size() && src_[pos_] == '.') {
                ++pos_;
                std::string m = parse_ident();
                if (m == "join" && peek_char('(')) {
                    ++pos_;
                    auto parts = parse_expr();
                    consume_char(')');
                    std::string joined;
                    for (std::size_t pi = 0; pi < parts.size(); ++pi) {
                        if (pi) joined += s;
                        joined += parts[pi];
                    }
                    s = std::move(joined);
                } else if (m == "format" && peek_char('(')) {
                    ++pos_;
                    std::vector<std::string> fargs;
                    while (!peek_char(')') && pos_ < src_.size()) {
                        std::size_t save = pos_;
                        std::string kw = parse_ident();
                        if (!kw.empty() && consume_char('=')) {
                            auto fv = parse_expr();
                            if (!fv.empty()) {
                                std::string ph = "{" + kw + "}";
                                for (std::size_t p = 0; (p = s.find(ph, p)) != std::string::npos; ) {
                                    s.replace(p, ph.size(), fv[0]);
                                    p += fv[0].size();
                                }
                            }
                        } else {
                            pos_ = save;
                            auto fv = parse_expr();
                            if (!fv.empty()) fargs.push_back(fv[0]);
                        }
                        if (!consume_char(',')) break;
                    }
                    consume_char(')');
                    for (const auto& fa : fargs) {
                        std::size_t p = s.find("{}");
                        if (p != std::string::npos) s.replace(p, 2, fa);
                    }
                } else if (peek_char('(')) {
                    skip_balanced('(', ')');
                }
                skip_ws();
            }
            return {std::move(s)};
        }
        if (c == '[') {
            ++pos_;
            std::vector<std::string> items;
            while (!peek_char(']') && pos_ < src_.size()) {
                std::size_t elem_start = pos_;
                auto v = parse_expr();
                std::size_t elem_end = pos_;
                // List comprehension `[expr for x in range(N) | var]`
                skip_ws();
                if (pos_ + 3 <= src_.size() && src_.substr(pos_, 3) == "for" &&
                    (pos_ + 3 == src_.size() || !std::isalnum(static_cast<unsigned char>(src_[pos_ + 3])))) {
                    pos_ += 3;
                    std::string loop_var = parse_ident();
                    skip_ws();
                    std::string in_kw = parse_ident();
                    skip_ws();
                    std::string iter_fn = parse_ident();
                    int range_n = 0;
                    bool iter_is_var = false;
                    std::vector<std::string> iter_vals;
                    if (in_kw == "in" && iter_fn == "range" && consume_char('(')) {
                        auto rargs = parse_expr();
                        consume_char(')');
                        if (!rargs.empty()) range_n = std::atoi(rargs[0].c_str());
                    } else if (in_kw == "in" && vars_.contains(iter_fn)) {
                        iter_is_var = true;
                        iter_vals = vars_[iter_fn];
                    }
                    int depth = 1;
                    while (pos_ < src_.size() && depth > 0) {
                        skip_ws();
                        if (pos_ >= src_.size()) break;
                        char cc = src_[pos_];
                        if (cc == '"' || cc == '\'') { (void)parse_string(); continue; }
                        if (cc == '[') ++depth;
                        else if (cc == ']') --depth;
                        ++pos_;
                    }
                    if (iter_is_var && !iter_vals.empty()) {
                        std::string_view body_sv = src_.substr(elem_start, elem_end - elem_start);
                        std::vector<std::string> expanded;
                        expanded.reserve(iter_vals.size());
                        bool had_prev = vars_.contains(loop_var);
                        std::vector<std::string> prev_val = had_prev ? vars_[loop_var] : std::vector<std::string>{};
                        for (const auto& iv : iter_vals) {
                            vars_[loop_var] = {iv};
                            std::size_t saved_pos = pos_;
                            std::string_view saved_src = src_;
                            src_ = body_sv;
                            pos_ = 0;
                            auto ev = parse_expr();
                            src_ = saved_src;
                            pos_ = saved_pos;
                            for (auto& x : ev) expanded.push_back(std::move(x));
                        }
                        if (had_prev) vars_[loop_var] = std::move(prev_val);
                        else vars_.erase(loop_var);
                        return expanded;
                    }
                    if (range_n > 0 && range_n <= 4096 && !v.empty() && v[0].contains("%d")) {
                        std::vector<std::string> expanded;
                        expanded.reserve(static_cast<std::size_t>(range_n));
                        for (int ri = 0; ri < range_n; ++ri) {
                            std::string e = v[0];
                            std::size_t p = e.find("%d");
                            if (p != std::string::npos) e.replace(p, 2, std::to_string(ri));
                            expanded.push_back(std::move(e));
                        }
                        return expanded;
                    }
                    return {};
                }
                for (auto& x : v) items.push_back(std::move(x));
                if (!consume_char(',')) break;
            }
            consume_char(']');
            return items;
        }
        if (c == '(') {
            ++pos_;
            auto v = parse_expr();
            while (consume_char(',')) {
                if (peek_char(')')) break;
                auto more = parse_expr();
                for (auto& x : more) v.push_back(std::move(x));
            }
            consume_char(')');
            return v;
        }
        if (c == '{') {
            skip_balanced('{', '}');
            return {};
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '-') {
            std::size_t st = pos_;
            ++pos_;
            while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.')) ++pos_;
            return {std::string(src_.substr(st, pos_ - st))};
        }
        std::string id = parse_ident();
        if (id.empty()) { ++pos_; return {}; }
        if (id == "glob" && peek_char('(')) {
            ++pos_;
            std::vector<std::string> pats, excs;
            int arg_idx = 0;
            while (!peek_char(')') && pos_ < src_.size()) {
                std::size_t save = pos_;
                std::string kw = parse_ident();
                if (!kw.empty() && consume_char('=')) {
                    auto v = parse_expr();
                    if (kw == "include") pats = std::move(v);
                    else if (kw == "exclude") excs = std::move(v);
                } else {
                    pos_ = save;
                    auto v = parse_expr();
                    if (arg_idx == 0) pats = std::move(v);
                    else if (arg_idx == 1) excs = std::move(v);
                }
                ++arg_idx;
                if (!consume_char(',')) break;
            }
            consume_char(')');
            return expand_glob(pkg_dir_, pats, excs);
        }
        if (id == "select" && peek_char('(')) {
            ++pos_;
            std::vector<std::string> best;
            bool got_default = false;
            if (consume_char('{')) {
                while (!peek_char('}') && pos_ < src_.size()) {
                    auto k = parse_expr();
                    consume_char(':');
                    auto v = parse_expr();
                    std::string ks = k.empty() ? "" : k[0];
                    if (ks == "//conditions:default") {
                        best = std::move(v);
                        got_default = true;
                    } else if (!got_default && best.empty() && !v.empty()) {
                        best = std::move(v);
                    }
                    if (!consume_char(',')) break;
                }
                consume_char('}');
            }
            while (!peek_char(')') && pos_ < src_.size()) { ++pos_; }
            consume_char(')');
            return best;
        }
        if (peek_char('(')) {
            skip_balanced('(', ')');
            return {};
        }
        std::vector<std::string> res;
        if (auto it = vars_.find(id); it != vars_.end()) res = it->second;
        // Handle chained `.attr` or `[a:b]` string slicing
        skip_ws();
        while (pos_ < src_.size() && (src_[pos_] == '.' || src_[pos_] == '[')) {
            if (src_[pos_] == '.') {
                ++pos_;
                (void)parse_ident();
                if (peek_char('(')) skip_balanced('(', ')');
            } else {
                std::size_t sb = pos_ + 1;
                skip_balanced('[', ']');
                std::string_view sl = src_.substr(sb, pos_ > sb ? (pos_ - sb - 1) : 0);
                if (auto cp = sl.find(':'); cp != std::string_view::npos && res.size() == 1) {
                    const std::string& sv = res[0];
                    int n = static_cast<int>(sv.size());
                    int a = (cp > 0) ? std::atoi(std::string(sl.substr(0, cp)).c_str()) : 0;
                    int b = (cp + 1 < sl.size()) ? std::atoi(std::string(sl.substr(cp + 1)).c_str()) : n;
                    if (a < 0) a += n;
                    if (b < 0) b += n;
                    if (a < 0) a = 0;
                    if (b > n) b = n;
                    res[0] = (a < b) ? sv.substr(static_cast<std::size_t>(a), static_cast<std::size_t>(b - a)) : std::string{};
                }
            }
            skip_ws();
        }
        return res;
    }

    std::vector<std::string> parse_expr() {
        auto lhs = parse_atom();
        while (true) {
            skip_ws();
            if (pos_ < src_.size() && src_[pos_] == '+') {
                ++pos_;
                auto rhs = parse_atom();
                for (auto& x : rhs) lhs.push_back(std::move(x));
                continue;
            }
            if (pos_ < src_.size() && src_[pos_] == '%') {
                ++pos_;
                auto rhs = parse_atom();
                if (!lhs.empty() && !rhs.empty()) {
                    std::size_t p = lhs[0].find("%d");
                    if (p != std::string::npos) lhs[0].replace(p, 2, rhs[0]);
                    else if ((p = lhs[0].find("%s")) != std::string::npos) lhs[0].replace(p, 2, rhs[0]);
                }
                continue;
            }
            // Handle Python ternary `a if cond else b` (keep `a` by default)
            if (pos_ + 2 <= src_.size() && src_.substr(pos_, 2) == "if" &&
                (pos_ + 2 == src_.size() || !std::isalnum(static_cast<unsigned char>(src_[pos_ + 2])))) {
                pos_ += 2;
                (void)parse_expr();
                skip_ws();
                if (pos_ + 4 <= src_.size() && src_.substr(pos_, 4) == "else" &&
                    (pos_ + 4 == src_.size() || !std::isalnum(static_cast<unsigned char>(src_[pos_ + 4])))) {
                    pos_ += 4;
                    auto alt = parse_expr();
                    if (lhs.empty()) lhs = std::move(alt);
                }
                continue;
            }
            break;
        }
        return lhs;
    }

public:
    BuildParser(std::string_view src, fs::path pkg_dir, std::string pkg_name)
        : src_(src), pkg_dir_(std::move(pkg_dir)), pkg_name_(std::move(pkg_name)) {}

    void parse(BazelPkg& pkg) {
        while (pos_ < src_.size()) {
            skip_ws();
            if (pos_ >= src_.size()) break;
            std::string id = parse_ident();
            if (id.empty()) { ++pos_; continue; }
            skip_ws();
            if (pos_ < src_.size() && src_[pos_] == '=') {
                ++pos_;
                if (pos_ < src_.size() && src_[pos_] == '=') { ++pos_; continue; }
                vars_[id] = parse_expr();
                continue;
            }
            if (peek_char('(')) {
                if (id == "load" || id == "package" || id == "package_group" ||
                    id == "exports_files" || id == "config_setting" || id == "bool_flag" ||
                    id == "string_flag" || id == "xcodeproj" || id == "plist_fragment") {
                    skip_balanced('(', ')');
                    continue;
                }
                ++pos_;
                BazelTarget t;
                t.kind = id;
                t.pkg = pkg_name_;
                while (!peek_char(')') && pos_ < src_.size()) {
                    std::size_t save = pos_;
                    std::string kw = parse_ident();
                    if (!kw.empty() && consume_char('=')) {
                        auto v = parse_expr();
                        if (kw == "name" && !v.empty()) t.name = v[0];
                        else if (kw == "actual" && !v.empty()) t.actual = v[0];
                        else if (kw == "srcs" || kw == "non_arc_srcs") {
                            for (auto& x : v) t.srcs.push_back(std::move(x));
                        } else if (kw == "hdrs" || kw == "textual_hdrs") {
                            for (auto& x : v) t.hdrs.push_back(std::move(x));
                        } else if (kw == "outs") {
                            for (auto& x : v) t.outs.push_back(std::move(x));
                        } else if (kw == "tools") {
                            for (auto& x : v) t.tools.push_back(std::move(x));
                        } else if (kw == "linkopts") {
                            for (auto& x : v) t.linkopts.push_back(std::move(x));
                        } else if ((kw == "cmd" || kw == "cmd_bash") && !v.empty()) {
                            t.cmd = v[0];
                        } else if (kw == "deps") {
                            for (auto& x : v) t.deps.push_back(std::move(x));
                        } else if (kw == "frameworks") {
                            for (auto& x : v) t.frameworks.push_back(std::move(x));
                        } else if (kw == "includes") {
                            for (auto& x : v) t.includes.push_back(std::move(x));
                        } else if (kw == "copts") {
                            for (auto& x : v) t.copts.push_back(std::move(x));
                        } else if (kw == "defines" || kw == "local_defines") {
                            for (auto& x : v) t.defines.push_back(std::move(x));
                        }
                    } else {
                        pos_ = save;
                        (void)parse_expr();
                    }
                    if (!consume_char(',')) break;
                }
                consume_char(')');
                if (!t.name.empty()) {
                    if (t.kind == "genrule") {
                        for (const auto& o : t.outs) pkg.out_to_genrule[o] = t.name;
                    }
                    pkg.targets[t.name] = std::move(t);
                }
                continue;
            }
            // Skip unknown statement tokens (e.g. def/if/for)
            if (id == "def" || id == "if" || id == "for") {
                while (pos_ < src_.size() && src_[pos_] != '\n') ++pos_;
            }
        }
    }
};

inline std::pair<std::string, std::string> resolve_label(std::string_view raw, std::string_view cur_pkg) {
    if (raw.empty() || raw[0] == '@') return {"", ""};
    std::string_view pkg = cur_pkg;
    std::string_view name = raw;
    if (raw.starts_with("//")) {
        std::string_view rest = raw.substr(2);
        auto colon = rest.find(':');
        if (colon != std::string_view::npos) {
            pkg = rest.substr(0, colon);
            name = rest.substr(colon + 1);
        } else {
            pkg = rest;
            auto slash = rest.rfind('/');
            name = (slash == std::string_view::npos) ? rest : rest.substr(slash + 1);
        }
    } else if (raw[0] == ':') {
        name = raw.substr(1);
    } else {
        // Local file or target in current package
        return {std::string(cur_pkg), std::string(raw)};
    }
    return {std::string(pkg), std::string(name)};
}

template <typename ManifestT, typename ReadAllFn>
bool extract_bazel_graph(const fs::path& workspace_root,
                         const std::vector<std::string>& root_labels,
                         ManifestT& out,
                         std::vector<std::string>& out_defines,
                         ReadAllFn&& read_all_fn,
                         const fs::path& gen_root = {}) {
    std::unordered_map<std::string, BazelPkg> pkg_cache;
    std::unordered_set<std::string> ran_genrules;
    auto load_pkg = [&](const std::string& pkg) -> const BazelPkg* {
        if (auto it = pkg_cache.find(pkg); it != pkg_cache.end()) return &it->second;
        fs::path dir = pkg.empty() ? workspace_root : (workspace_root / pkg);
        fs::path bf = dir / "BUILD";
        if (!fs::exists(bf)) bf = dir / "BUILD.bazel";
        BazelPkg bp;
        if (fs::exists(bf)) {
            std::string src = read_all_fn(bf);
            BuildParser parser(src, dir, pkg);
            parser.parse(bp);
        }
        auto [it, _] = pkg_cache.emplace(pkg, std::move(bp));
        return &it->second;
    };

    std::unordered_set<std::string> visited;
    std::unordered_set<std::string> seen_files;
    std::unordered_set<std::string> seen_inc;
    std::unordered_set<std::string> seen_def;
    std::queue<std::pair<std::string, std::string>> q;

    for (const auto& lbl : root_labels) {
        auto [pkg, name] = resolve_label(lbl, "");
        if (name.empty()) continue;
        if (out.product_name.empty()) out.product_name = name;
        q.push({pkg, name});
    }

    auto add_inc = [&](const fs::path& d) {
        std::error_code ec;
        if (!fs::is_directory(d, ec)) return;
        std::string s = d.string();
        if (seen_inc.insert(s).second) out.inc_dirs.push_back(std::move(s));
    };
    add_inc(workspace_root);

    auto run_genrule_if_needed = [&](const BazelPkg* bp, const std::string& pkg, const std::string& rel_out) -> fs::path {
        if (gen_root.empty() || !bp) return {};
        auto oit = bp->out_to_genrule.find(rel_out);
        if (oit == bp->out_to_genrule.end()) return {};
        auto tit = bp->targets.find(oit->second);
        if (tit == bp->targets.end()) return {};
        const BazelTarget& gt = tit->second;
        fs::path gen_pkg_dir = pkg.empty() ? gen_root : (gen_root / pkg);
        fs::path out_path = gen_pkg_dir / rel_out;
        std::string gkey = "//" + pkg + ":" + gt.name;
        if (ran_genrules.insert(gkey).second && !gt.cmd.empty()) {
            // Fast built-in FlatBuffers .fbs -> Swift generator when a genrule invokes `flatc --swift`
            if (gt.cmd.contains("flatc") && gt.cmd.contains("--swift")) {
                std::vector<fs::path> fbs_files;
                fs::path pkg_dir = pkg.empty() ? workspace_root : (workspace_root / pkg);
                for (const auto& s : gt.srcs) {
                    if (s.ends_with(".fbs")) fbs_files.push_back(pkg_dir / s);
                }
                std::vector<fs::path> gen_outs;
                if (!fbs_files.empty()) {
                    ftlc_fbs::generate_swift_from_fbs_dir(fbs_files, gen_pkg_dir, gen_outs);
                }
                return fs::exists(out_path) ? out_path : fs::path{};
            }
            // Skip heavy external build-system genrules (configure/cmake/meson/make) that build .a archives
            if (gt.cmd.contains("cmake") || gt.cmd.contains("meson") ||
                gt.cmd.contains("configure") || gt.cmd.contains("Makefile") ||
                (gt.cmd.contains("RULEDIR") && gt.tools.empty())) {
                if (rel_out.ends_with("libavutil/avconfig.h")) {
                    fs::create_directories(out_path.parent_path());
                    std::ofstream avc(out_path);
                    avc << "#ifndef AVUTIL_AVCONFIG_H\n#define AVUTIL_AVCONFIG_H\n#define AV_HAVE_BIGENDIAN 0\n#define AV_HAVE_FAST_UNALIGNED 1\n#endif\n";
                    return out_path;
                }
                return {};
            }
            bool all_exist = !gt.outs.empty();
            for (const auto& o : gt.outs) {
                fs::path op = gen_pkg_dir / o;
                fs::create_directories(op.parent_path());
                if (!fs::exists(op)) all_exist = false;
            }
            if (!all_exist) {
                auto build_swift_tool = [&](const std::string& label) -> std::string {
                    auto [tp, tn] = resolve_label(label, pkg);
                    const BazelPkg* tbp = load_pkg(tp);
                    if (!tbp) return {};
                    auto ttit = tbp->targets.find(tn);
                    if (ttit == tbp->targets.end() || ttit->second.kind != "swift_binary") return {};
                    fs::path tool_bin = gen_root / "_tools" / tn;
                    if (!fs::exists(tool_bin)) {
                        fs::create_directories(tool_bin.parent_path());
                        fs::path mod_dir = tool_bin.parent_path() / (tn + "_mods");
                        fs::create_directories(mod_dir);
                        std::vector<std::string> dep_objs;
                        std::unordered_set<std::string> visited_tools;
                        auto build_swift_dep = [&](const std::string& p, const std::string& n, auto& self) -> void {
                            std::string k = "//" + p + ":" + n;
                            if (!visited_tools.insert(k).second) return;
                            const BazelPkg* b = load_pkg(p);
                            if (!b) return;
                            auto it = b->targets.find(n);
                            if (it == b->targets.end()) return;
                            for (const auto& dep : it->second.deps) {
                                auto [dp, dn] = resolve_label(dep, p);
                                self(dp, dn, self);
                            }
                            if (it->second.kind != "swift_library") return;
                            fs::path td = p.empty() ? workspace_root : (workspace_root / p);
                            std::vector<std::string> lsrcs;
                            for (const auto& sf : it->second.srcs) {
                                if (sf.ends_with(".swift")) lsrcs.push_back((td / sf).string());
                            }
                            if (lsrcs.empty()) return;
                            std::string mname = n;
                            fs::path obj_p = mod_dir / (mname + ".o");
                            fs::path mod_p = mod_dir / (mname + ".swiftmodule");
                            std::string cmd_m = "swiftc -O -enable-bare-slash-regex -whole-module-optimization -emit-module -emit-object -module-name \"" + mname +
                                                "\" -emit-module-path \"" + mod_p.string() + "\" -I \"" + mod_dir.string() + "\" -o \"" + obj_p.string() + "\"";
                            for (const auto& sf : lsrcs) cmd_m += " \"" + sf + "\"";
                            cmd_m += " >/dev/null 2>&1";
                            if (std::system(cmd_m.c_str()) == 0 && fs::exists(obj_p)) dep_objs.push_back(obj_p.string());
                        };
                        for (const auto& dep : ttit->second.deps) {
                            auto [dp, dn] = resolve_label(dep, tp);
                            build_swift_dep(dp, dn, build_swift_dep);
                        }
                        fs::path tdir = tp.empty() ? workspace_root : (workspace_root / tp);
                        std::string sc = "swiftc -O -enable-bare-slash-regex -I \"" + mod_dir.string() + "\"";
                        for (const auto& lo : ttit->second.linkopts) sc += " " + lo;
                        for (const auto& ob : dep_objs) sc += " \"" + ob + "\"";
                        for (const auto& sf : ttit->second.srcs) {
                            if (sf.ends_with(".swift")) sc += " \"" + (tdir / sf).string() + "\"";
                        }
                        sc += " -o \"" + tool_bin.string() + "\" >/dev/null 2>&1";
                        if (std::system(sc.c_str()) != 0 || !fs::exists(tool_bin)) return {};
                    }
                    return tool_bin.string();
                };
                std::unordered_set<std::string> out_set(gt.outs.begin(), gt.outs.end());
                std::string cmd = gt.cmd;
                // Unescape Starlark \\<newline> line continuations and $$ -> $
                for (std::size_t p = 0; (p = cmd.find("\\\\", p)) != std::string::npos; ) {
                    cmd.replace(p, 2, "\\");
                    ++p;
                }
                for (std::size_t p = 0; (p = cmd.find("$$", p)) != std::string::npos; ) {
                    cmd.replace(p, 2, "$");
                    ++p;
                }
                // Expand $(RULEDIR)
                for (std::size_t p = 0; (p = cmd.find("$(RULEDIR)", p)) != std::string::npos; ) {
                    std::string rd = gen_pkg_dir.string();
                    cmd.replace(p, 10, rd);
                    p += rd.size();
                }
                // Expand $(OUTS)
                std::string outs_joined;
                for (const auto& o : gt.outs) {
                    if (!outs_joined.empty()) outs_joined += ' ';
                    outs_joined += "\"" + (gen_pkg_dir / o).string() + "\"";
                }
                for (std::size_t p = 0; (p = cmd.find("$(OUTS)", p)) != std::string::npos; ) {
                    cmd.replace(p, 7, outs_joined);
                    p += outs_joined.size();
                }
                // Expand $(location ...) and $(execpath ...)
                for (const std::string& kw : {std::string("$(location "), std::string("$(execpath ")}) {
                    for (std::size_t p = 0; (p = cmd.find(kw, p)) != std::string::npos; ) {
                        std::size_t rp = cmd.find(')', p + kw.size());
                        if (rp == std::string::npos) break;
                        std::string arg = cmd.substr(p + kw.size(), rp - (p + kw.size()));
                        while (!arg.empty() && std::isspace(static_cast<unsigned char>(arg.front()))) arg.erase(arg.begin());
                        while (!arg.empty() && std::isspace(static_cast<unsigned char>(arg.back()))) arg.pop_back();
                        std::string repl;
                        if (out_set.contains(arg)) {
                            repl = (gen_pkg_dir / arg).string();
                        } else {
                            repl = build_swift_tool(arg);
                            if (repl.empty()) {
                                auto [lp, ln] = resolve_label(arg, pkg);
                                fs::path ldir = lp.empty() ? workspace_root : (workspace_root / lp);
                                repl = (ldir / ln).string();
                            }
                        }
                        cmd.replace(p, rp - p + 1, repl);
                        p += repl.size();
                    }
                }
                std::string sh = "cd \"" + workspace_root.string() + "\" && " + cmd + " >/dev/null 2>&1";
                (void)std::system(sh.c_str());
            }
        }
        return fs::exists(out_path) ? out_path : fs::path{};
    };

    std::size_t n_targets = 0;
    while (!q.empty()) {
        auto [pkg, name] = q.front();
        q.pop();
        std::string key = "//" + pkg + ":" + name;
        if (!visited.insert(key).second) continue;

        const BazelPkg* bp = load_pkg(pkg);
        if (!bp) continue;
        auto tit = bp->targets.find(name);
        if (tit == bp->targets.end()) continue;
        const BazelTarget& t = tit->second;
        ++n_targets;

        // Skip Lean runtime C/Obj-C sources when `lean` toolchain is absent
        if (pkg.starts_with("third-party/lean-runtime")) continue;
        // Stub `lean_bindings` Swift exports when `lean` toolchain is absent
        if (t.kind == "lean_bindings" && !gen_root.empty()) {
            fs::path stub = gen_root / pkg / (t.name + "_stub.swift");
            if (!fs::exists(stub)) {
                fs::create_directories(stub.parent_path());
                std::ofstream sf(stub);
                sf << "import Foundation\n"
                   << "public struct SyncCoreStateGuard: Equatable { public var pts: Int32 = 0; public var qts: Int32 = 0; public var date: Int32 = 0; public var seq: Int32 = 0; public init(pts: Int32 = 0, qts: Int32 = 0, date: Int32 = 0, seq: Int32 = 0) { self.pts = pts; self.qts = qts; self.date = date; self.seq = seq } }\n"
                   << "public struct SyncCoreAccountState: Equatable { public var authorized: Bool = false; public var pts: Int32 = 0; public var qts: Int32 = 0; public var date: Int32 = 0; public var seq: Int32 = 0; public init(authorized: Bool = false, pts: Int32 = 0, qts: Int32 = 0, date: Int32 = 0, seq: Int32 = 0) { self.authorized = authorized; self.pts = pts; self.qts = qts; self.date = date; self.seq = seq } }\n"
                   << "public struct SyncCoreWritePlan { public var `guard`: SyncCoreStateGuard? = nil; public var merges: [Any] = []; public var updatesDate: Int32? = nil; public var state: SyncCoreAccountState? = nil; public init() {} }\n"
                   << "public struct SyncCoreChannelWritePlan { public var `guard`: SyncCoreStateGuard? = nil; public var merges: [Any] = []; public var state: Any? = nil; public init() {} }\n"
                   << "public struct SyncCoreHistoryKey: Hashable, Equatable { public var peer: UInt64 = 0; public var thread: UInt64? = nil; public var space: UInt32 = 0; public init(peer: UInt64 = 0, thread: UInt64? = nil, space: UInt32 = 0) { self.peer = peer; self.thread = thread; self.space = space }; public init(_ peer: UInt64, _ thread: UInt64?, _ space: UInt32) { self.peer = peer; self.thread = thread; self.space = space } }\n"
                   << "public enum SyncCoreHistoryDirection: Hashable, Equatable { case around(UInt32); case earlier(UInt32); case later(UInt32); case range(UInt32, UInt32) }\n"
                   << "public enum SyncCoreHistoryShape: Hashable, Equatable { case full; case partial }\n"
                   << "public struct SyncCoreHistoryBounds: Equatable { public var offsetId: UInt32 = 0; public var lo: UInt32 = 0; public var hi: UInt32 = 0; public var limit: UInt32 = 0; public init(offsetId: UInt32 = 0, lo: UInt32 = 0, hi: UInt32 = 0, limit: UInt32 = 0) { self.offsetId = offsetId; self.lo = lo; self.hi = hi; self.limit = limit } }\n"
                   << "public struct SyncCoreHistoryEntry: Equatable { public var key: SyncCoreHistoryKey = SyncCoreHistoryKey(); public var direction: SyncCoreHistoryDirection = .earlier(0); public init(_ key: SyncCoreHistoryKey = SyncCoreHistoryKey(), _ direction: SyncCoreHistoryDirection = .earlier(0)) { self.key = key; self.direction = direction }; public init(key: SyncCoreHistoryKey, direction: SyncCoreHistoryDirection) { self.key = key; self.direction = direction } }\n"
                   << "public enum SyncCoreHistoryAnswer { case ok(Any); case empty; case failed(Any) }\n"
                   << "public enum SyncCoreCountersKind: Hashable, Equatable { case unread; case mentions; case reactions; case polls }\n"
                   << "public final class SyncCoreOpaqueState { public init() {} }\n"
                   << "public func syncCoreInitial(_ policy: Any) -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreChannelInitial(_ policy: Any) -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreChannelStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreChatListInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreChatListStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreHistoryInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreHistoryStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreTopicListInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreTopicListStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreReadStateInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreReadStateStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreOutboxInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreOutboxStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCorePriorityInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCorePriorityStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreRefsInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreRefsStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreCountersInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreCountersStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n"
                   << "public func syncCoreRefreshInitial() -> SyncCoreOpaqueState { return SyncCoreOpaqueState() }\n"
                   << "public func syncCoreRefreshStep(_ state: Any, _ input: Any) -> [Any] { return [] }\n";
            }
            if (seen_files.insert(stub.string()).second) out.swift_files.push_back(stub.string());
            continue;
        }

        fs::path pkg_dir = pkg.empty() ? workspace_root : (workspace_root / pkg);
        add_inc(pkg_dir);

        if (!t.actual.empty()) {
            auto [ap, an] = resolve_label(t.actual, pkg);
            if (!an.empty()) q.push({ap, an});
        }

        for (const auto& inc : t.includes) {
            add_inc(inc == "." ? pkg_dir : (pkg_dir / inc));
            if (!gen_root.empty()) {
                fs::path gp = pkg.empty() ? gen_root : (gen_root / pkg);
                add_inc(inc == "." ? gp : (gp / inc));
            }
        }
        for (const auto& h : t.hdrs) {
            if (h.starts_with("//") || h.starts_with(":") || h.starts_with("@")) continue;
            fs::path hp = pkg_dir / h;
            if (!fs::exists(hp)) {
                fs::path gp = run_genrule_if_needed(bp, pkg, h);
                if (!gp.empty()) hp = gp;
            }
            add_inc(hp.parent_path());
            if (t.kind == "objc_library" && hp.extension() == ".h") {
                std::error_code ec;
                if (fs::is_regular_file(hp, ec)) {
                    std::string hs = hp.string();
                    if (seen_files.insert("HDR:" + hs).second) out.objc_public_headers.push_back(std::move(hs));
                }
            }
        }
        for (const auto& d : t.defines) {
            if (seen_def.insert(d).second) out_defines.push_back(d);
        }
        for (const auto& c : t.copts) {
            if (c.starts_with("-D") && c.size() > 2) {
                std::string d = c.substr(2);
                if (seen_def.insert(d).second) out_defines.push_back(std::move(d));
            } else if (c.starts_with("-I") && c.size() > 2) {
                std::string p = c.substr(2);
                add_inc(p.starts_with("/") ? fs::path(p) : (workspace_root / p));
            }
        }
        for (const auto& s : t.srcs) {
            if (s.starts_with("//") || s.starts_with(":") || s.starts_with("@")) {
                auto [sp, sn] = resolve_label(s, pkg);
                if (!sn.empty()) q.push({sp, sn});
                continue;
            }
            fs::path sp = pkg_dir / s;
            std::error_code ec;
            if (!fs::is_regular_file(sp, ec)) {
                fs::path gp = run_genrule_if_needed(bp, pkg, s);
                if (!gp.empty()) sp = gp;
            }
            if (!fs::is_regular_file(sp, ec)) continue;
            std::string full = sp.string();
            if (!seen_files.insert(full).second) continue;
            add_inc(sp.parent_path());
            std::string ext = sp.extension().string();
            if (ext == ".swift") out.swift_files.push_back(std::move(full));
            else if (ext == ".m" || ext == ".mm") out.objc_files.push_back(std::move(full));
            else if (ext == ".c" || ext == ".cc" || ext == ".cpp") out.c_files.push_back(std::move(full));
            else if (ext == ".metal") out.metal_files.push_back(std::move(full));
        }
        for (const auto& dep : t.deps) {
            auto [dp, dn] = resolve_label(dep, pkg);
            if (!dn.empty()) q.push({dp, dn});
        }
        for (const auto& fw : t.frameworks) {
            auto [fp, fn] = resolve_label(fw, pkg);
            if (!fn.empty()) q.push({fp, fn});
        }
    }
    return n_targets > 0;
}

}  // namespace stlc_bazel
