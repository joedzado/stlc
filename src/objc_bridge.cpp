#include "objc_bridge.hpp"

#include <cctype>
#include <string_view>

namespace swift2ftlc {

namespace {

std::string trim(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

std::string strip_spaces(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (!std::isspace(static_cast<unsigned char>(c))) out += c;
    }
    return out;
}

std::string strip_objc_qualifiers(std::string_view raw) {
    static const char* const kQuals[] = {
        "nullable", "_Nullable", "nonnull", "_Nonnull", "null_unspecified",
        "__strong", "__weak", "__unsafe_unretained", "__autoreleasing",
        "oneway", "in", "out", "inout", "bycopy", "byref",
    };
    std::string out;
    std::size_t i = 0;
    while (i < raw.size()) {
        while (i < raw.size() && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
        if (i >= raw.size()) break;
        if (std::isalpha(static_cast<unsigned char>(raw[i])) || raw[i] == '_') {
            std::size_t start = i;
            while (i < raw.size() && (std::isalnum(static_cast<unsigned char>(raw[i])) || raw[i] == '_')) ++i;
            std::string_view tok = raw.substr(start, i - start);
            bool skip = false;
            for (const char* q : kQuals) {
                if (tok == q) { skip = true; break; }
            }
            if (!skip) {
                if (!out.empty()) out += ' ';
                out += tok;
            }
        } else {
            out += raw[i++];
        }
    }
    return trim(out);
}

struct BridgedType {
    std::string swift_cpp;  // Type in Swift C++23 world
    std::string objc_abi;   // ABI type for objc_msgSend / IMP
    std::string objc_decl;  // Type for generated *-Swift.h
    bool is_void = false;
};

BridgedType map_objc_to_bridged(const std::string& raw_in) {
    std::string clean = strip_objc_qualifiers(raw_in);
    std::string compact = strip_spaces(clean);
    if (compact.empty() || compact == "void") {
        return {"void", "void", "void", true};
    }
    if (compact == "NSString*" || compact == "NSMutableString*") {
        return {"std::string", "::ftlc_objc::id", "NSString *", false};
    }
    if (compact == "NSArray*" || compact == "NSMutableArray*" ||
        compact.starts_with("NSArray<") || compact.starts_with("NSMutableArray<")) {
        return {"::swiftrt::Array<std::string>", "::ftlc_objc::id", "NSArray *", false};
    }
    if (compact == "NSInteger" || compact == "long" || compact == "int64_t" || compact == "int") {
        return {"int64_t", "long", "NSInteger", false};
    }
    if (compact == "NSUInteger" || compact == "unsignedlong" || compact == "uint64_t") {
        return {"uint64_t", "unsigned long", "NSUInteger", false};
    }
    if (compact == "BOOL" || compact == "bool") {
        return {"bool", "signed char", "BOOL", false};
    }
    if (compact == "double" || compact == "CGFloat") {
        return {"double", "double", "double", false};
    }
    if (compact == "float") {
        return {"float", "float", "float", false};
    }
    if (!compact.contains('*') && compact != "id" && compact != "instancetype" && compact != "Class" && compact != "SEL") {
        return {"int64_t", "long", "NSInteger", false};
    }
    return {"::ftlc_objc::id", "::ftlc_objc::id", "id", false};
}

BridgedType map_swift_type_to_bridged(const TypeRef* tr) {
    if (!tr) return {"void", "void", "void", true};
    if (tr->kind == TypeRef::Kind::Optional && tr->inner) {
        BridgedType inner = map_swift_type_to_bridged(tr->inner.get());
        return {"std::optional<" + inner.swift_cpp + ">", "::ftlc_objc::id", "id", false};
    }
    if (tr->kind == TypeRef::Kind::Array) {
        return {"::swiftrt::Array<std::string>", "::ftlc_objc::id", "NSArray *", false};
    }
    if (tr->kind == TypeRef::Kind::Dict) {
        return {"::swiftrt::Dict<std::string, std::string>", "::ftlc_objc::id", "NSDictionary *", false};
    }
    if (tr->kind == TypeRef::Kind::Named) {
        if (tr->name == "Void") return {"void", "void", "void", true};
        if (tr->name == "String") return {"std::string", "::ftlc_objc::id", "NSString *", false};
        if (tr->name == "Data") return {"::swiftrt::Data", "::ftlc_objc::id", "NSData *", false};
        if (tr->name == "Int" || tr->name == "Int64" || tr->name == "Int32") {
            return {"int64_t", "long", "NSInteger", false};
        }
        if (tr->name == "UInt" || tr->name == "UInt64") {
            return {"uint64_t", "unsigned long", "NSUInteger", false};
        }
        if (tr->name == "Bool") return {"bool", "signed char", "BOOL", false};
        if (tr->name == "Double") return {"double", "double", "double", false};
        if (tr->name == "Float") return {"float", "float", "float", false};
        return {tr->name, "::ftlc_objc::id", "id", false};
    }
    return {"::ftlc_objc::id", "::ftlc_objc::id", "id", false};
}

std::string objc_selector_to_swift_name(const std::string& first_part) {
    // Strip trailing "With<Upper>..." per Apple Obj-C -> Swift selector import rules.
    const std::size_t pos = first_part.find("With");
    if (pos != std::string::npos && pos > 0 && pos + 4 < first_part.size() &&
        std::isupper(static_cast<unsigned char>(first_part[pos + 4]))) {
        return first_part.substr(0, pos);
    }
    return first_part;
}

std::string capitalize_first(const std::string& s) {
    if (s.empty()) return s;
    std::string out = s;
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

std::string sanitize_sel_ident(const std::string& sel) {
    std::string out;
    for (char c : sel) out += (c == ':') ? '_' : c;
    return out;
}

bool has_attr(const Decl& d, std::string_view name) {
    for (const auto& a : d.attrs) {
        if (a.name == name) return true;
    }
    return false;
}

bool has_mod(const Decl& d, std::string_view name) {
    for (const auto& m : d.modifiers) {
        if (m == name) return true;
    }
    return false;
}

std::string strip_comments(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    std::size_t i = 0;
    while (i < src.size()) {
        if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
        } else if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            if (i + 1 < src.size()) i += 2;
        } else {
            out += src[i++];
        }
    }
    return out;
}

}  // namespace

std::vector<ObjCInterface> parse_objc_bridging_header(const std::string& raw_src) {
    std::vector<ObjCInterface> out;
    const std::string src = strip_comments(raw_src);
    std::size_t pos = 0;

    while (pos < src.size()) {
        const std::size_t iface_pos = src.find("@interface", pos);
        if (iface_pos == std::string::npos) break;
        const std::size_t end_pos = src.find("@end", iface_pos + 10);
        if (end_pos == std::string::npos) break;

        std::size_t p = iface_pos + 10;
        while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
        std::size_t name_start = p;
        while (p < end_pos && (std::isalnum(static_cast<unsigned char>(src[p])) || src[p] == '_')) ++p;
        if (p == name_start) {
            pos = end_pos + 4;
            continue;
        }

        ObjCInterface iface;
        iface.name = src.substr(name_start, p - name_start);

        // Optional `: SuperClass`
        while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
        if (p < end_pos && src[p] == ':') {
            ++p;
            while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
            std::size_t sup_start = p;
            while (p < end_pos && (std::isalnum(static_cast<unsigned char>(src[p])) || src[p] == '_')) ++p;
            if (p > sup_start) iface.super_name = src.substr(sup_start, p - sup_start);
        }

        // Skip rest of header line / ivar block
        while (p < end_pos && src[p] != '\n' && src[p] != '{') ++p;
        if (p < end_pos && src[p] == '{') {
            int depth = 1;
            ++p;
            while (p < end_pos && depth > 0) {
                if (src[p] == '{') ++depth;
                else if (src[p] == '}') --depth;
                ++p;
            }
        }

        // Parse `@property (...) Type name;`, `- (Ret)...;`, and `+ (Ret)...;`
        while (p < end_pos) {
            while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
            if (p >= end_pos) break;
            if (src.compare(p, 9, "@property") == 0) {
                p += 9;
                while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                if (p < end_pos && src[p] == '(') {
                    int depth = 1;
                    ++p;
                    while (p < end_pos && depth > 0) {
                        if (src[p] == '(') ++depth;
                        else if (src[p] == ')') --depth;
                        ++p;
                    }
                }
                const std::size_t semi = src.find(';', p);
                if (semi == std::string::npos || semi > end_pos) break;
                std::string decl = trim(std::string_view(src).substr(p, semi - p));
                // Strip trailing macros like GPB_DEPRECATED_MSG(...), NS_SWIFT_NAME(...), __attribute__((...))
                if (const std::size_t lp = decl.find('('); lp != std::string::npos) {
                    std::size_t cut = lp;
                    while (cut > 0 && std::isspace(static_cast<unsigned char>(decl[cut - 1]))) --cut;
                    while (cut > 0 && (std::isalnum(static_cast<unsigned char>(decl[cut - 1])) || decl[cut - 1] == '_')) --cut;
                    decl = trim(std::string_view(decl).substr(0, cut));
                }
                // Extract last identifier as property name
                std::size_t end_id = decl.size();
                while (end_id > 0 && std::isspace(static_cast<unsigned char>(decl[end_id - 1]))) --end_id;
                std::size_t start_id = end_id;
                while (start_id > 0 && (std::isalnum(static_cast<unsigned char>(decl[start_id - 1])) || decl[start_id - 1] == '_')) {
                    --start_id;
                }
                if (start_id < end_id) {
                    std::string pname = decl.substr(start_id, end_id - start_id);
                    std::string ptype = trim(std::string_view(decl).substr(0, start_id));
                    bool dup = false;
                    for (const auto& ep : iface.properties) {
                        if (ep.name == pname) { dup = true; break; }
                    }
                    if (!dup && pname != "raw") {
                        iface.properties.push_back(ObjCProperty{std::move(ptype), std::move(pname)});
                    }
                }
                p = semi + 1;
                continue;
            }
            if (src[p] != '-' && src[p] != '+') {
                while (p < end_pos && src[p] != '\n') ++p;
                continue;
            }
            const bool is_class = (src[p] == '+');
            ++p;
            while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
            if (p >= end_pos || src[p] != '(') {
                while (p < end_pos && src[p] != '\n') ++p;
                continue;
            }
            const std::size_t ret_open = p++;
            int depth = 1;
            while (p < end_pos && depth > 0) {
                if (src[p] == '(') ++depth;
                else if (src[p] == ')') --depth;
                ++p;
            }
            const std::size_t ret_close = p - 1;
            const std::size_t semi = src.find(';', p);
            if (semi == std::string::npos || semi > end_pos) break;

            ObjCMethod m;
            m.is_class = is_class;
            m.ret_type = trim(std::string_view(src).substr(ret_open + 1, ret_close - ret_open - 1));

            std::size_t cur = p;
            std::string first_part;
            while (cur < semi) {
                while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                if (cur >= semi) break;
                std::size_t id_start = cur;
                while (cur < semi && (std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                if (cur == id_start) { ++cur; continue; }
                std::string part = src.substr(id_start, cur - id_start);
                while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                if (cur < semi && src[cur] == ':') {
                    ++cur;
                    if (first_part.empty()) first_part = part;
                    m.selector += part + ":";
                    while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                    std::string ptype = "id";
                    if (cur < semi && src[cur] == '(') {
                        std::size_t po = cur++;
                        int pd = 1;
                        while (cur < semi && pd > 0) {
                            if (src[cur] == '(') ++pd;
                            else if (src[cur] == ')') --pd;
                            ++cur;
                        }
                        ptype = trim(std::string_view(src).substr(po + 1, (cur - 1) - po - 1));
                    }
                    while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                    std::size_t pn_start = cur;
                    while (cur < semi && (std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                    std::string pname = (cur > pn_start) ? src.substr(pn_start, cur - pn_start)
                                                         : ("_a" + std::to_string(m.params.size()));
                    m.params.push_back(ObjCParam{part, std::move(ptype), std::move(pname)});
                } else if (m.selector.empty()) {
                    first_part = part;
                    m.selector = part;
                    break;
                } else {
                    break;
                }
            }

            if (!m.selector.empty()) {
                m.swift_name = objc_selector_to_swift_name(first_part);
                iface.methods.push_back(std::move(m));
            }
            p = semi + 1;
        }

        out.push_back(std::move(iface));
        pos = end_pos + 4;
    }

    return out;
}

std::string emit_objc_bridging_proxies(const std::vector<ObjCInterface>& ifaces) {
    if (ifaces.empty()) return {};
    std::string out;
    out += "#include \"ftlc_bridge.hpp\"\n\n";

    std::vector<std::string> known_names;
    known_names.reserve(ifaces.size());
    for (const auto& iface : ifaces) {
        known_names.push_back(iface.name);
        out += "struct " + iface.name + ";\n";
    }
    out += "\n";

    auto is_known = [&](std::string_view n) {
        for (const auto& k : known_names) {
            if (k == n) return true;
        }
        return false;
    };

    auto extract_prop_iface = [&](const std::string& raw_type) -> std::string {
        std::string c = strip_spaces(strip_objc_qualifiers(raw_type));
        if (!c.empty() && c.back() == '*') {
            std::string base = c.substr(0, c.size() - 1);
            if (is_known(base)) return base;
        }
        return {};
    };

    auto extract_prop_array_elem = [&](const std::string& raw_type) -> std::string {
        const std::size_t lt = raw_type.find('<');
        const std::size_t gt = raw_type.find('>');
        if (lt != std::string::npos && gt != std::string::npos && gt > lt + 1) {
            std::string inner = strip_spaces(strip_objc_qualifiers(std::string_view(raw_type).substr(lt + 1, gt - lt - 1)));
            if (!inner.empty() && inner.back() == '*') inner.pop_back();
            if (is_known(inner)) return inner;
        }
        return {};
    };

    // Emit leaf interfaces before composite ones so typed Obj-C object properties resolve cleanly
    std::vector<std::size_t> order;
    std::vector<bool> emitted(ifaces.size(), false);
    bool progress = true;
    while (progress && order.size() < ifaces.size()) {
        progress = false;
        for (std::size_t idx = 0; idx < ifaces.size(); ++idx) {
            if (emitted[idx]) continue;
            bool ready = true;
            for (const auto& prop : ifaces[idx].properties) {
                const std::string dep = extract_prop_iface(prop.raw_type);
                if (!dep.empty() && dep != ifaces[idx].name) {
                    for (std::size_t j = 0; j < ifaces.size(); ++j) {
                        if (ifaces[j].name == dep && !emitted[j]) { ready = false; break; }
                    }
                    if (!ready) break;
                }
            }
            if (ready) {
                emitted[idx] = true;
                order.push_back(idx);
                progress = true;
            }
        }
    }
    for (std::size_t idx = 0; idx < ifaces.size(); ++idx) {
        if (!emitted[idx]) order.push_back(idx);
    }

    std::vector<bool> emitted_so_far(ifaces.size(), false);
    for (std::size_t idx : order) {
        const auto& iface = ifaces[idx];
        out += "struct " + iface.name + " : ::ftlc_bridge::ObjCObject {\n";
        out += "    " + iface.name + "() {\n";
        out += "        ::ftlc_objc::Class _c = ::ftlc_objc::get_class(\"" + iface.name + "\");\n";
        out += "        ::ftlc_objc::id _a = ::ftlc_objc::msg_send<::ftlc_objc::id>(_c, FTLC_SEL(\"alloc\"));\n";
        out += "        raw = ::ftlc_objc::msg_send<::ftlc_objc::id>(_a, FTLC_SEL(\"init\"));\n";
        out += "    }\n";
        out += "    explicit " + iface.name + "(::ftlc_objc::id r) : ::ftlc_bridge::ObjCObject(r) {}\n";

        for (const auto& prop : iface.properties) {
            const std::string arr_elem = extract_prop_array_elem(prop.raw_type);
            if (!arr_elem.empty()) {
                out += "    mutable ::swiftrt::Array<" + arr_elem + "> " + prop.name + "{};\n";
                continue;
            }
            const std::string dep = extract_prop_iface(prop.raw_type);
            bool dep_ready = false;
            if (!dep.empty() && dep != iface.name) {
                for (std::size_t j = 0; j < ifaces.size(); ++j) {
                    if (ifaces[j].name == dep && emitted_so_far[j]) { dep_ready = true; break; }
                }
            }
            if (dep_ready) {
                out += "    mutable " + dep + " " + prop.name + "{};\n";
            } else {
                out += "    mutable ::swiftrt::Any " + prop.name + "{};\n";
            }
        }

        for (const auto& m : iface.methods) {
            const BridgedType ret = map_objc_to_bridged(m.ret_type);
            out += "    ";
            if (m.is_class) out += "static ";
            out += ret.swift_cpp + " " + m.swift_name + "(";
            for (std::size_t i = 0; i < m.params.size(); ++i) {
                if (i > 0) out += ", ";
                const BridgedType pt = map_objc_to_bridged(m.params[i].raw_type);
                if (pt.swift_cpp == "std::string" || pt.swift_cpp.starts_with("::swiftrt::")) {
                    out += "const " + pt.swift_cpp + "& " + m.params[i].name;
                } else {
                    out += pt.swift_cpp + " " + m.params[i].name;
                }
            }
            out += ")";
            if (!m.is_class) out += " const";
            out += " {\n";

            std::string recv = m.is_class
                                   ? ("::ftlc_objc::get_class(\"" + iface.name + "\")")
                                   : std::string("raw");
            std::string call = "::ftlc_objc::msg_send<" + ret.objc_abi + ">(" + recv +
                               ", FTLC_SEL(\"" + m.selector + "\")";
            for (const auto& p : m.params) {
                call += ", ::ftlc_bridge::to_objc(" + p.name + ")";
            }
            call += ")";

            if (ret.is_void) {
                out += "        " + call + ";\n";
            } else {
                out += "        auto _r = " + call + ";\n";
                out += "        return ::ftlc_bridge::from_objc<" + ret.swift_cpp + ">(_r);\n";
            }
            out += "    }\n";
        }
        out += "};\n\n";
        emitted_so_far[idx] = true;
    }
    return out;
}

SwiftObjCExport emit_swift_objc_exports(const std::vector<SourceFile>& files) {
    SwiftObjCExport res;
    std::string cpp;
    std::string hdr = "#pragma once\n#import <Foundation/Foundation.h>\n\n";

    for (const auto& sf : files) {
        for (const auto& d : sf.decls) {
            if (!d || d->kind != Decl::Kind::Class) continue;
            const bool class_is_objc = has_attr(*d, "objc");
            std::vector<const Decl*> exported_methods;
            for (const auto& m : d->members) {
                if (!m || m->kind != Decl::Kind::Func) continue;
                if (class_is_objc || has_attr(*m, "objc")) {
                    exported_methods.push_back(m.get());
                }
            }
            if (!class_is_objc && exported_methods.empty()) continue;

            res.has_exports = true;
            hdr += "@interface " + d->name + " : NSObject\n";

            struct RegEntry {
                bool is_class;
                std::string sel;
                std::string imp_name;
            };
            std::vector<RegEntry> regs;

            for (const Decl* m : exported_methods) {
                const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
                const BridgedType ret = map_swift_type_to_bridged(m->ret_type.get());

                // Build Obj-C selector from Swift method name + param labels
                std::string sel;
                if (m->params.empty()) {
                    sel = m->name;
                } else {
                    for (std::size_t i = 0; i < m->params.size(); ++i) {
                        const auto& p = m->params[i];
                        const std::string lbl = p.label.empty() ? p.name : p.label;
                        if (i == 0) {
                            if (lbl == "_") {
                                sel += m->name + ":";
                            } else {
                                sel += m->name + "With" + capitalize_first(lbl) + ":";
                            }
                        } else {
                            sel += (lbl == "_" ? p.name : lbl) + ":";
                        }
                    }
                }

                // Emit Obj-C header declaration
                hdr += is_static ? "+ (" : "- (";
                hdr += ret.objc_decl + ")";
                if (m->params.empty()) {
                    hdr += m->name + ";\n";
                } else {
                    for (std::size_t i = 0; i < m->params.size(); ++i) {
                        const auto& p = m->params[i];
                        const BridgedType pt = map_swift_type_to_bridged(p.type.get());
                        const std::string lbl = p.label.empty() ? p.name : p.label;
                        if (i == 0) {
                            if (lbl == "_") {
                                hdr += m->name + ":(" + pt.objc_decl + ")" + p.name;
                            } else {
                                hdr += m->name + "With" + capitalize_first(lbl) + ":(" + pt.objc_decl + ")" + p.name;
                            }
                        } else {
                            hdr += " " + (lbl == "_" ? p.name : lbl) + ":(" + pt.objc_decl + ")" + p.name;
                        }
                    }
                    hdr += ";\n";
                }

                // Emit C-ABI IMP trampoline
                const std::string imp_name = "__ftlc_swift_imp_" + d->name + "_" + sanitize_sel_ident(sel);
                cpp += "extern \"C\" __attribute__((noinline)) " + ret.objc_abi + " " + imp_name + "(::ftlc_objc::id, ::ftlc_objc::SEL";
                std::string dummy_args = "reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
                for (std::size_t i = 0; i < m->params.size(); ++i) {
                    const BridgedType pt = map_swift_type_to_bridged(m->params[i].type.get());
                    cpp += ", " + pt.objc_abi + " _p" + std::to_string(i);
                    if (pt.objc_abi == "::ftlc_objc::id" || pt.objc_abi.ends_with("*")) {
                        dummy_args += ", reinterpret_cast<" + pt.objc_abi + ">(_v)";
                    } else {
                        dummy_args += ", static_cast<" + pt.objc_abi + ">(_v)";
                    }
                }
                cpp += ") {\n";

                std::string args_str;
                for (std::size_t i = 0; i < m->params.size(); ++i) {
                    if (i > 0) args_str += ", ";
                    const BridgedType pt = map_swift_type_to_bridged(m->params[i].type.get());
                    args_str += "::ftlc_bridge::from_objc<" + pt.swift_cpp + ">(_p" + std::to_string(i) + ")";
                }

                std::string call;
                if (is_static) {
                    call = d->name + "::" + m->name + "(" + args_str + ")";
                } else {
                    cpp += "    " + d->name + " _inst{};\n";
                    call = "_inst." + m->name + "(" + args_str + ")";
                }

                if (ret.is_void) {
                    cpp += "    " + call + ";\n";
                } else {
                    cpp += "    auto _res = " + call + ";\n";
                    cpp += "    return ::ftlc_bridge::to_objc(_res);\n";
                }
                cpp += "}\n";
                cpp += (ret.is_void ? "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "FTLC_NATIVE_PTR_CALL(__ftlc_np_") +
                       imp_name + ", " + imp_name + "(" + dummy_args + "))\n";

                regs.push_back(RegEntry{is_static, sel, imp_name});
            }

            hdr += "@end\n\n";

            cpp += "static const int __ftlc_swift_reg_" + d->name + "_init = []() -> int {\n";
            cpp += "    ::ftlc_objc::Class _c = ::ftlc_objc::allocate_class(\"" + d->name + "\", \"NSObject\");\n";
            for (const auto& r : regs) {
                cpp += r.is_class ? "    ::ftlc_objc::add_class_method(_c, \""
                                  : "    ::ftlc_objc::add_method(_c, \"";
                cpp += r.sel + "\", __ftlc_np_" + r.imp_name + "());\n";
            }
            cpp += "    ::ftlc_objc::register_class(_c);\n";
            cpp += "    return 1;\n}();\n\n";
        }
    }

    if (res.has_exports) {
        res.cpp_registration = "#include \"ftlc_bridge.hpp\"\n\n" + cpp;
        res.objc_header = hdr;
    }
    return res;
}

}  // namespace swift2ftlc
