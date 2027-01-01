#include "objc_bridge.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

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

BridgedType map_swift_type_to_bridged(const TypeRef* tr,
                                      const std::unordered_map<std::string, std::string>* objc_enums = nullptr,
                                      const std::unordered_map<std::string, std::string>* objc_value_types = nullptr,
                                      std::unordered_set<std::string>* used_headers = nullptr,
                                      const std::unordered_set<std::string>* objc_known_classes = nullptr,
                                      const std::unordered_map<std::string, std::string>* swift_class_objc_names = nullptr) {
    if (!tr) return {"void", "void", "void", true};
    if (tr->kind == TypeRef::Kind::Optional && tr->inner) {
        BridgedType inner = map_swift_type_to_bridged(tr->inner.get(), objc_enums, objc_value_types, used_headers, objc_known_classes, swift_class_objc_names);
        std::string opt_decl = inner.objc_decl.ends_with("*") ? inner.objc_decl : std::string("id");
        return {"std::optional<" + inner.swift_cpp + ">", "::ftlc_objc::id", opt_decl, false};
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
        if (tr->name == "Int" || tr->name == "Int64" || tr->name == "NSInteger" || tr->name == "ComparisonResult" ||
            tr->name == "NSModalResponse" || tr->name == "ModalResponse" || tr->name == "NSApplication.ModalResponse") {
            return {"int64_t", "long", "NSInteger", false};
        }
        if (tr->name == "UnsafePointer" || tr->name == "UnsafeMutablePointer" ||
            tr->name == "UnsafeRawPointer" || tr->name == "UnsafeMutableRawPointer") {
            return {"void*", "::ftlc_objc::AnyVoidPtr", "const void *", false};
        }
        if (tr->name == "Int32" || tr->name == "CInt" || tr->name == "pid_t" || tr->name == "dev_t") {
            return {"int32_t", "int", "int", false};
        }
        if (tr->name == "Int16") {
            return {"int16_t", "short", "short", false};
        }
        if (tr->name == "UInt16" || tr->name == "unichar" || tr->name == "UniChar") {
            return {"uint16_t", "unsigned short", "unichar", false};
        }
        if (tr->name == "Int8") {
            return {"int8_t", "signed char", "int8_t", false};
        }
        if (tr->name == "UInt8") {
            return {"uint8_t", "unsigned char", "uint8_t", false};
        }
        if (tr->name == "UInt" || tr->name == "UInt64" || tr->name == "NSUInteger" ||
            tr->name == "NSDragOperation" || tr->name == "DragOperation" ||
            tr->name == "NSEvent.ModifierFlags" || tr->name == "ModifierFlags") {
            return {"uint64_t", "unsigned long", "NSUInteger", false};
        }
        if (tr->name == "UInt32" || tr->name == "UTF32Char") {
            return {"uint32_t", "unsigned int", "uint32_t", false};
        }
        if (tr->name == "Bool") return {"bool", "signed char", "BOOL", false};
        if (tr->name == "Double" || tr->name == "CGFloat" || tr->name == "TimeInterval" || tr->name == "NSTimeInterval") {
            return {"double", "double", "double", false};
        }
        if (tr->name == "Float") return {"float", "float", "float", false};
        if (tr->name == "CGSize" || tr->name == "NSSize") return {"CGSize", "CGSize", "CGSize", false};
        if (tr->name == "CGRect" || tr->name == "NSRect") return {"CGRect", "CGRect", "CGRect", false};
        if (tr->name == "CGPoint" || tr->name == "NSPoint") return {"CGPoint", "CGPoint", "CGPoint", false};
        if (tr->name == "NSRange") return {"NSRange", "NSRange", "NSRange", false};
        if (tr->name == "MTLScissorRect" || tr->name == "MTLOrigin" || tr->name == "MTLSize" ||
            tr->name == "MTLRegion" || tr->name == "MTLViewport" || tr->name == "MTLClearColor" ||
            tr->name == "NSEdgeInsets" || tr->name == "CGAffineTransform" || tr->name == "CATransform3D" ||
            tr->name == "simd_float2" || tr->name == "simd_float3" || tr->name == "simd_float4" ||
            tr->name == "vector_float2" || tr->name == "vector_float3" || tr->name == "vector_float4" ||
            tr->name == "vector_uint2" || tr->name == "simd_uint2") {
            return {tr->name, tr->name, tr->name, false};
        }
        if (objc_enums) {
            if (auto it = objc_enums->find(tr->name); it != objc_enums->end()) {
                return {it->second, it->second, it->second, false};
            }
        }
        if (objc_value_types) {
            if (auto it = objc_value_types->find(tr->name); it != objc_value_types->end()) {
                if (used_headers && !it->second.empty()) used_headers->insert(it->second);
                return {tr->name, tr->name, tr->name, false};
            }
        }
        if (swift_class_objc_names) {
            if (auto it = swift_class_objc_names->find(tr->name); it != swift_class_objc_names->end()) {
                return {tr->name, "::ftlc_objc::id", it->second + " *", false};
            }
        }
        if (objc_known_classes && objc_known_classes->contains(tr->name)) {
            return {tr->name, "::ftlc_objc::id", tr->name + " *", false};
        }
        return {tr->name, "::ftlc_objc::id", "id", false};
    }
    return {"::ftlc_objc::id", "::ftlc_objc::id", "id", false};
}

bool starts_with_objc_preposition(std::string_view lbl) {
    static constexpr std::string_view kPreps[] = {
        "with", "by", "for", "from", "in", "of", "on", "to", "at", "as",
        "into", "onto", "over", "under", "through", "using", "after",
        "before", "without", "between", "above", "below"
    };
    for (std::string_view p : kPreps) {
        if (lbl.starts_with(p)) {
            if (lbl.size() == p.size() || std::isupper(static_cast<unsigned char>(lbl[p.size()]))) {
                return true;
            }
        }
    }
    return false;
}

std::string objc_selector_to_swift_name(const std::string& first_part) {
    // Strip trailing preposition suffix per Apple Obj-C -> Swift selector import rules
    // (e.g. stringForColumn: -> string, initWithFrame: -> init, objectAtIndex: -> object).
    static constexpr std::string_view kPreps[] = {
        "With", "For", "From", "Into", "Using", "After", "Before", "Between",
        "At", "By", "In", "Of", "On", "To", "As"
    };
    std::size_t best = std::string::npos;
    for (std::string_view prep : kPreps) {
        const std::size_t pos = first_part.find(prep);
        if (pos != std::string::npos && pos > 0 &&
            (pos + prep.size() == first_part.size() ||
             std::isupper(static_cast<unsigned char>(first_part[pos + prep.size()])))) {
            if (best == std::string::npos || pos < best) best = pos;
        }
    }
    if (best != std::string::npos) return first_part.substr(0, best);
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

std::string sanitize_cpp_ident(const std::string& id) {
    static const std::unordered_set<std::string_view> kKw = {
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
        "bool", "break", "case", "catch", "char", "char8_t", "char16_t", "char32_t",
        "class", "compl", "concept", "const", "consteval", "constexpr", "constinit",
        "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype",
        "default", "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit",
        "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline",
        "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq",
        "nullptr", "operator", "or", "or_eq", "private", "protected", "public",
        "register", "reinterpret_cast", "requires", "return", "short", "signed",
        "sizeof", "static", "static_assert", "static_cast", "struct", "switch",
        "template", "this", "thread_local", "throw", "true", "try", "typedef",
        "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
        "volatile", "wchar_t", "while", "xor", "xor_eq"
    };
    if (kKw.contains(id)) return id + "_";
    return id;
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
        const std::size_t proto_pos = src.find("@protocol", pos);
        const bool is_proto = (proto_pos != std::string::npos &&
                               (iface_pos == std::string::npos || proto_pos < iface_pos));
        const std::size_t kw_pos = is_proto ? proto_pos : iface_pos;
        if (kw_pos == std::string::npos) break;
        const std::size_t kw_len = is_proto ? 9 : 10;

        std::size_t p = kw_pos + kw_len;
        while (p < src.size() && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
        std::size_t name_start = p;
        while (p < src.size() && (std::isalnum(static_cast<unsigned char>(src[p])) || src[p] == '_')) ++p;
        if (p == name_start) {
            pos = kw_pos + kw_len;
            continue;
        }
        // Skip forward `@protocol Foo, Bar;`
        {
            std::size_t p2 = p;
            while (p2 < src.size() && std::isspace(static_cast<unsigned char>(src[p2]))) ++p2;
            if (is_proto && p2 < src.size() && (src[p2] == ';' || src[p2] == ',')) {
                pos = p2 + 1;
                continue;
            }
        }
        const std::size_t end_pos = src.find("@end", p);
        if (end_pos == std::string::npos) break;

        ObjCInterface iface;
        iface.name = src.substr(name_start, p - name_start);
        iface.is_protocol = is_proto;
        if (is_proto) iface.super_name = "NSObject";

        auto is_hspace = [](char ch) { return ch == ' ' || ch == '\t' || ch == '\r'; };
        // Optional Obj-C lightweight generics `<...>` on the same header line before `: SuperClass`
        while (p < end_pos && is_hspace(src[p])) ++p;
        if (!is_proto && p < end_pos && src[p] == '<') {
            int ad = 1;
            ++p;
            while (p < end_pos && ad > 0) {
                if (src[p] == '<') ++ad;
                else if (src[p] == '>') --ad;
                ++p;
            }
        }
        // Optional `: SuperClass` and `<Proto1, Proto2>` on the header line (never skip across `\n`!)
        while (p < end_pos && is_hspace(src[p])) ++p;
        if (p < end_pos && src[p] == ':') {
            ++p;
            while (p < end_pos && is_hspace(src[p])) ++p;
            std::size_t sup_start = p;
            while (p < end_pos && (std::isalnum(static_cast<unsigned char>(src[p])) || src[p] == '_')) ++p;
            if (p > sup_start) iface.super_name = src.substr(sup_start, p - sup_start);
            // Skip optional superclass lightweight generics / protocols `<...>` on the same line
            while (p < end_pos && is_hspace(src[p])) ++p;
            if (p < end_pos && src[p] == '<') {
                int ad = 1;
                std::size_t cur = ++p;
                while (p < end_pos && ad > 0) {
                    if (src[p] == '<') ++ad;
                    else if (src[p] == '>') --ad;
                    ++p;
                }
                std::size_t gt = (ad == 0) ? (p - 1) : p;
                while (cur < gt) {
                    while (cur < gt && !(std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                    std::size_t ps = cur;
                    while (cur < gt && (std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                    if (cur > ps) iface.protocols.push_back(src.substr(ps, cur - ps));
                }
            }
        } else if (p < end_pos && src[p] == '(') {
            // Category `@interface Foo (Bar)` — don't overwrite real superclass
            iface.super_name.clear();
            auto rp = src.find(')', p);
            if (rp != std::string::npos && rp < end_pos) p = rp + 1;
        }
        while (p < end_pos && is_hspace(src[p])) ++p;
        if (p < end_pos && src[p] == '<') {
            int ad = 1;
            std::size_t cur = ++p;
            while (p < end_pos && ad > 0) {
                if (src[p] == '<') ++ad;
                else if (src[p] == '>') --ad;
                ++p;
            }
            std::size_t gt = (ad == 0) ? (p - 1) : p;
            while (cur < gt) {
                while (cur < gt && !(std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                std::size_t ps = cur;
                while (cur < gt && (std::isalnum(static_cast<unsigned char>(src[cur])) || src[cur] == '_')) ++cur;
                if (cur > ps) iface.protocols.push_back(src.substr(ps, cur - ps));
            }
        }

        // Skip remainder of the `@interface` header line (and optional ivar block `{ ... }`) without eating the next line
        while (p < end_pos && src[p] != '\n' && src[p] != '{') ++p;
        if (p < end_pos && src[p] == '\n') ++p;
        while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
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
                bool is_ro = false;
                bool is_cls_prop = false;
                std::string gsel;
                while (p < end_pos && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                if (p < end_pos && src[p] == '(') {
                    const std::size_t ao = p;
                    int depth = 1;
                    ++p;
                    while (p < end_pos && depth > 0) {
                        if (src[p] == '(') ++depth;
                        else if (src[p] == ')') --depth;
                        ++p;
                    }
                    std::string attrs = src.substr(ao + 1, (p - 1) - ao - 1);
                    if (attrs.contains("readonly")) is_ro = true;
                    if (attrs.contains("class")) is_cls_prop = true;
                    if (auto gp = attrs.find("getter="); gp != std::string::npos) {
                        std::size_t gs = gp + 7;
                        while (gs < attrs.size() && std::isspace(static_cast<unsigned char>(attrs[gs]))) ++gs;
                        std::size_t ge = gs;
                        while (ge < attrs.size() && (std::isalnum(static_cast<unsigned char>(attrs[ge])) || attrs[ge] == '_')) ++ge;
                        if (ge > gs) gsel = attrs.substr(gs, ge - gs);
                    }
                }
                const std::size_t semi = src.find(';', p);
                if (semi == std::string::npos || semi > end_pos) break;
                std::string decl = trim(std::string_view(src).substr(p, semi - p));
                // Handle Obj-C block properties: `RetType (^propName)(Args...)`
                if (const std::size_t blk = decl.find("(^"); blk != std::string::npos) {
                    std::size_t bp = blk + 2;
                    while (bp < decl.size() && (std::isspace(static_cast<unsigned char>(decl[bp])) || decl[bp] == '*')) ++bp;
                    // Skip nullability qualifier inside `(^ _Nullable name)`
                    auto skip_qual = [&](std::size_t& q) {
                        while (q < decl.size()) {
                            std::size_t qs = q;
                            while (q < decl.size() && (std::isalnum(static_cast<unsigned char>(decl[q])) || decl[q] == '_')) ++q;
                            std::string_view tok = std::string_view(decl).substr(qs, q - qs);
                            if (tok == "_Nullable" || tok == "_Nonnull" || tok == "__nullable" || tok == "__nonnull" ||
                                tok == "nullable" || tok == "nonnull" || tok == "_Null_unspecified") {
                                while (q < decl.size() && std::isspace(static_cast<unsigned char>(decl[q]))) ++q;
                            } else {
                                q = qs;
                                break;
                            }
                        }
                    };
                    skip_qual(bp);
                    std::size_t bstart = bp;
                    while (bp < decl.size() && (std::isalnum(static_cast<unsigned char>(decl[bp])) || decl[bp] == '_')) ++bp;
                    if (bp > bstart) {
                        std::string pname = decl.substr(bstart, bp - bstart);
                        bool dup = false;
                        for (const auto& ep : iface.properties) {
                            if (ep.name == pname) { dup = true; break; }
                        }
                        if (!dup && pname != "raw") {
                            iface.properties.push_back(ObjCProperty{"id", std::move(pname), std::move(gsel), is_ro, is_cls_prop});
                        }
                    }
                    p = semi + 1;
                    continue;
                }
                // Strip trailing macros like GPB_DEPRECATED_MSG(...), NS_SWIFT_NAME(...), NS_RETURNS_*, __attribute__((...))
                if (const std::size_t lp = decl.find('('); lp != std::string::npos) {
                    std::size_t cut = lp;
                    while (cut > 0 && std::isspace(static_cast<unsigned char>(decl[cut - 1]))) --cut;
                    while (cut > 0 && (std::isalnum(static_cast<unsigned char>(decl[cut - 1])) || decl[cut - 1] == '_')) --cut;
                    decl = trim(std::string_view(decl).substr(0, cut));
                }
                for (const char* mac : {"NS_RETURNS_", "CF_RETURNS_", "API_", "NS_AVAILABLE", "NS_DEPRECATED",
                                        "NS_UNAVAILABLE", "NS_SWIFT_", "NS_DESIGNATED_", "__attribute__",
                                        "NS_FORMAT_", "NS_REQUIRES_", "NS_NOESCAPE", "GPB_"}) {
                    if (auto mp = decl.find(mac); mp != std::string::npos) {
                        decl = trim(std::string_view(decl).substr(0, mp));
                    }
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
                        iface.properties.push_back(ObjCProperty{std::move(ptype), std::move(pname), std::move(gsel), is_ro, is_cls_prop});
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
                // SE-0005 preposition stripping ONLY applies to selectors taking arguments (`:` present), NEVER 0-arg selectors!
                m.swift_name = m.selector.contains(':') ? objc_selector_to_swift_name(first_part) : first_part;
                std::string swift_override;
                if (auto snp = src.find("NS_SWIFT_NAME(", p); snp != std::string::npos && snp < semi) {
                    std::size_t s0 = snp + 14;
                    while (s0 < semi && std::isspace(static_cast<unsigned char>(src[s0]))) ++s0;
                    std::size_t s1 = s0;
                    while (s1 < semi && (std::isalnum(static_cast<unsigned char>(src[s1])) || src[s1] == '_')) ++s1;
                    if (s1 > s0) swift_override = src.substr(s0, s1 - s0);
                }
                if (!swift_override.empty() && swift_override != m.swift_name) {
                    ObjCMethod m2 = m;
                    m2.swift_name = std::move(swift_override);
                    iface.methods.push_back(std::move(m2));
                }
                iface.methods.push_back(std::move(m));
            }
            p = semi + 1;
        }

        out.push_back(std::move(iface));
        pos = end_pos + 4;
    }

    // Also harvest C functions annotated with `__swift_name__("getter:Cls.Prop(self:)")` or
    // `__swift_name__("Cls.Method(self:...)")` and attach them to their target ObjCInterface.
    if (src.contains("__swift_name__")) {
        std::unordered_map<std::string, std::size_t> by_name;
        for (std::size_t idx = 0; idx < out.size(); ++idx) by_name[out[idx].name] = idx;
        std::size_t sp = 0;
        while ((sp = src.find("__swift_name__(", sp)) != std::string::npos) {
            std::size_t q1 = src.find('"', sp + 15);
            if (q1 == std::string::npos) break;
            std::size_t q2 = src.find('"', q1 + 1);
            if (q2 == std::string::npos) break;
            std::string_view sn(src.data() + q1 + 1, q2 - q1 - 1);
            sp = q2 + 1;
            bool is_getter = sn.starts_with("getter:");
            if (is_getter) sn.remove_prefix(7);
            auto dot = sn.find('.');
            auto lp = sn.find('(');
            if (dot == std::string_view::npos || lp == std::string_view::npos || lp <= dot + 1) continue;
            std::string cls(sn.substr(0, dot));
            std::string mem(sn.substr(dot + 1, lp - dot - 1));
            auto it = by_name.find(cls);
            if (it == by_name.end()) continue;
            // Determine return type from start of declaration line
            std::size_t lstart = src.rfind('\n', q1);
            lstart = (lstart == std::string::npos) ? 0 : lstart + 1;
            std::string_view decl_pfx(src.data() + lstart, (q1 > lstart ? q1 - lstart : 0));
            std::string rty = "NSString *";
            if (decl_pfx.contains("void ")) rty = "void";
            else if (decl_pfx.contains("BOOL ")) rty = "BOOL";
            else if (decl_pfx.contains("NSInteger ")) rty = "NSInteger";
            if (is_getter) {
                ObjCProperty prop;
                prop.name = mem;
                prop.getter_sel = mem;
                prop.raw_type = rty;
                prop.is_readonly = true;
                out[it->second].properties.push_back(std::move(prop));
            } else {
                // Count arguments after `self:`
                std::string_view params_sv = sn.substr(lp + 1);
                if (params_sv.starts_with("self:")) params_sv.remove_prefix(5);
                ObjCMethod m;
                m.swift_name = mem;
                m.selector = mem;
                m.ret_type = rty;
                std::size_t pc = 0;
                for (char ch : params_sv) if (ch == ':') ++pc;
                for (std::size_t pi = 0; pi < pc; ++pi) {
                    std::string pn = "a" + std::to_string(pi);
                    m.params.push_back({pn, "NSString *", pn});
                    m.selector += (pi == 0 ? ":" : "a:");
                }
                out[it->second].methods.push_back(std::move(m));
            }
        }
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

SwiftObjCExport emit_swift_objc_exports(
    const std::vector<SourceFile>& files,
    const std::unordered_map<std::string, std::string>* objc_value_types,
    const std::string* extra_header_decls,
    const std::unordered_set<std::string>* objc_known_classes,
    bool emit_units_mode,
    const std::string* swift_ns_prefix) {
    SwiftObjCExport res;
    std::string cpp;
    std::string hdr_body;
    std::unordered_set<std::string> used_headers;
    std::string& hdr = hdr_body;
    const std::string ns_pfx = (swift_ns_prefix && !swift_ns_prefix->empty()) ? *swift_ns_prefix : std::string{};

    auto get_objc_explicit = [&](const Decl& decl) -> std::string {
        for (const auto& a : decl.attrs) {
            if (a.name == "objc" && !a.raw_args.empty()) {
                std::string s = trim(a.raw_args);
                if (!s.empty() && s.front() == '(' && s.back() == ')') s = trim(s.substr(1, s.size() - 2));
                if (!s.empty()) return s;
            }
        }
        return {};
    };
    auto get_objc_name = [&](const Decl& decl) -> std::string {
        std::string e = get_objc_explicit(decl);
        return e.empty() ? decl.name : e;
    };

    // Pre-scan all `@objc enum` names (including nested and `#if` branches) mapping Swift name -> Obj-C name
    std::unordered_map<std::string, std::string> objc_enums;
    auto collect_enums = [&](auto&& self, const Decl* d) -> void {
        if (!d) return;
        if (d->kind == Decl::Kind::IfConfig) {
            for (const auto& br : d->if_config_branches) {
                for (const auto& md : br.decls) self(self, md.get());
            }
            return;
        }
        if (d->kind == Decl::Kind::Enum && has_attr(*d, "objc")) {
            std::string oname = get_objc_name(*d);
            objc_enums[d->name] = oname;
            objc_enums[oname] = oname;
        }
        for (const auto& m : d->members) {
            if (m && (m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Class ||
                      m->kind == Decl::Kind::Struct || m->kind == Decl::Kind::Extension ||
                      m->kind == Decl::Kind::IfConfig)) {
                self(self, m.get());
            }
        }
    };
    for (const auto& sf : files) {
        for (const auto& d : sf.decls) collect_enums(collect_enums, d.get());
    }

    auto emit_method_header = [&](const Decl* m, bool is_static, const BridgedType& ret, std::string& out_sel) {
        const std::string exp = get_objc_explicit(*m);
        hdr += is_static ? "+ (" : "- (";
        hdr += (m->is_throws && ret.is_void) ? "BOOL)" : (ret.objc_decl + ")");
        if (!exp.empty()) {
            out_sel = exp;
            if (!exp.contains(':')) {
                hdr += exp + ";\n";
            } else {
                std::size_t pos = 0;
                std::size_t pi = 0;
                while (pos < exp.size()) {
                    std::size_t col = exp.find(':', pos);
                    if (col == std::string::npos) break;
                    std::string part = exp.substr(pos, col - pos);
                    if (pi > 0) hdr += ' ';
                    std::string pt_decl = "id";
                    std::string pname = "_a" + std::to_string(pi);
                    if (pi < m->params.size()) {
                        pt_decl = map_swift_type_to_bridged(m->params[pi].type.get(), &objc_enums, objc_value_types, &used_headers).objc_decl;
                        if (!m->params[pi].name.empty()) pname = m->params[pi].name;
                    }
                    hdr += part + ":(" + pt_decl + ")" + pname;
                    pos = col + 1;
                    ++pi;
                }
                hdr += ";\n";
            }
            return;
        }
        if (m->params.empty()) {
            if (m->is_throws) {
                out_sel = m->name + "AndReturnError:";
                hdr += m->name + "AndReturnError:(NSError **)error;\n";
            } else {
                out_sel = m->name;
                hdr += m->name + ";\n";
            }
            return;
        }
        for (std::size_t i = 0; i < m->params.size(); ++i) {
            const auto& p = m->params[i];
            const BridgedType pt = map_swift_type_to_bridged(p.type.get(), &objc_enums, objc_value_types, &used_headers);
            const std::string lbl = p.label.empty() ? p.name : p.label;
            if (i == 0) {
                std::string p0;
                if (lbl == "_") {
                    p0 = m->name;
                } else if (starts_with_objc_preposition(lbl)) {
                    p0 = m->name + capitalize_first(lbl);
                } else {
                    p0 = m->name + "With" + capitalize_first(lbl);
                }
                out_sel += p0 + ":";
                hdr += p0 + ":(" + pt.objc_decl + ")" + p.name;
            } else {
                std::string pk = (lbl == "_") ? p.name : lbl;
                out_sel += pk + ":";
                hdr += " " + pk + ":(" + pt.objc_decl + ")" + p.name;
            }
        }
        if (m->is_throws) {
            out_sel += "error:";
            hdr += " error:(NSError **)error";
        }
        hdr += ";\n";
    };

    // Pre-scan all Swift classes that are Obj-C-visible (explicit `@objc` OR transitively inherit from an Obj-C class like NSObject/NSView/etc.)
    std::unordered_set<std::string> swift_objc_classes;
    std::unordered_map<std::string, std::string> swift_class_objc_names;
    auto is_likely_objc_base = [&](const std::string& b) -> bool {
        if (b == "NSObject") return true;
        if (objc_known_classes && objc_known_classes->contains(b)) return true;
        if (b.size() >= 3 && std::isupper(static_cast<unsigned char>(b[2]))) {
            if (b.starts_with("NS") || b.starts_with("UI") || b.starts_with("WK") ||
                b.starts_with("CA") || b.starts_with("MK") || b.starts_with("AV") ||
                b.starts_with("SK") || b.starts_with("CN") || b.starts_with("CL") ||
                b.starts_with("UN") || b.starts_with("MT") || b.starts_with("CT")) {
                return true;
            }
        }
        return false;
    };
    std::vector<const Decl*> all_classes;
    std::unordered_map<std::string, std::vector<const Decl*>> class_extensions;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> proto_method_objc_sel;
    auto is_base_class_name = [&](const std::string& n) {
        return n == "NSObject" || n == "NSView" || n == "NSWindow" || n == "NSResponder" ||
               n == "NSWindowController" || n == "NSViewController" || n == "NSDocument" ||
               n == "NSApplication" || n == "NSControl" || n == "NSButton" || n == "NSTextField" ||
               (objc_known_classes && objc_known_classes->contains(n));
    };
    auto collect_classes = [&](auto&& self, const Decl* d) -> void {
        if (!d) return;
        if (d->kind == Decl::Kind::IfConfig) {
            for (const auto& br : d->if_config_branches) {
                for (const auto& md : br.decls) self(self, md.get());
            }
            return;
        }
        if (d->kind == Decl::Kind::Class) all_classes.push_back(d);
        if (d->kind == Decl::Kind::Extension && !d->name.empty()) {
            class_extensions[d->name].push_back(d);
        }
        if (d->kind == Decl::Kind::Class || d->kind == Decl::Kind::Extension || d->kind == Decl::Kind::Protocol) {
            std::vector<std::string> protos;
            if (d->kind == Decl::Kind::Protocol && !d->name.empty()) protos.push_back(d->name);
            for (const auto& inh : d->inheritance) {
                if (inh && inh->kind == TypeRef::Kind::Named && !inh->name.empty() && !is_base_class_name(inh->name)) {
                    protos.push_back(inh->name);
                }
            }
            if (!protos.empty()) {
                for (const auto& m : d->members) {
                    if (!m || m->kind != Decl::Kind::Func || m->name.empty()) continue;
                    std::string exp = get_objc_explicit(*m);
                    if (!exp.empty()) {
                        std::size_t colons = static_cast<std::size_t>(std::count(exp.begin(), exp.end(), ':'));
                        if (colons == m->params.size()) {
                            std::string key = m->name + "#" + std::to_string(m->params.size());
                            for (const auto& p : protos) proto_method_objc_sel[p].try_emplace(key, exp);
                        }
                    }
                }
            }
        }
        for (const auto& m : d->members) {
            if (m && (m->kind == Decl::Kind::Class || m->kind == Decl::Kind::Struct ||
                      m->kind == Decl::Kind::Extension || m->kind == Decl::Kind::Protocol ||
                      m->kind == Decl::Kind::IfConfig)) {
                self(self, m.get());
            }
        }
    };
    for (const auto& sf : files) {
        for (const auto& d : sf.decls) collect_classes(collect_classes, d.get());
    }
    for (const Decl* c : all_classes) {
        if (has_attr(*c, "objc")) {
            swift_objc_classes.insert(c->name);
            continue;
        }
        for (const auto& inh : c->inheritance) {
            if (inh && inh->kind == TypeRef::Kind::Named && is_likely_objc_base(inh->name)) {
                swift_objc_classes.insert(c->name);
                break;
            }
        }
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Decl* c : all_classes) {
            if (swift_objc_classes.contains(c->name)) continue;
            for (const auto& inh : c->inheritance) {
                if (inh && inh->kind == TypeRef::Kind::Named && swift_objc_classes.contains(inh->name)) {
                    swift_objc_classes.insert(c->name);
                    changed = true;
                    break;
                }
            }
        }
    }
    for (const Decl* c : all_classes) {
        if (swift_objc_classes.contains(c->name)) {
            swift_class_objc_names[c->name] = get_objc_name(*c);
        }
    }

    struct RegEntry {
        bool is_class;
        std::string sel;
        std::string imp_name;
    };
    struct ClassReg {
        std::string objc_name;
        std::string super_objc;
        std::vector<RegEntry> regs;
    };
    std::vector<ClassReg> class_regs;
    std::unordered_map<std::string, std::vector<RegEntry>> objc_ext_regs;
    std::unordered_map<std::string, std::unordered_set<std::string>> objc_ext_sels;
    std::unordered_set<std::string> seen_reg_classes;
    std::unordered_set<std::string> emitted_imps;
    std::unordered_set<std::string> top_level_classes;
    for (const auto& sf : files) {
        for (const auto& d : sf.decls) {
            if (d && d->kind == Decl::Kind::Class) top_level_classes.insert(d->name);
        }
    }

    auto is_simple_bridge_type = [](const TypeRef* tr) -> bool {
        if (!tr) return true;
        if (tr->kind == TypeRef::Kind::Array) {
            return tr->inner && tr->inner->kind == TypeRef::Kind::Named && tr->inner->name == "String";
        }
        if (tr->kind != TypeRef::Kind::Named) return false;
        const std::string& n = tr->name;
        return n == "Void" || n == "Bool" || n == "String" ||
               n == "Int" || n == "Int64" || n == "NSInteger" ||
               n == "UInt" || n == "UInt64" || n == "NSUInteger" ||
               n == "Int32" || n == "CInt" || n == "UInt32" ||
               n == "Int16" || n == "UInt16" || n == "Int8" || n == "UInt8" ||
               n == "Double" || n == "CGFloat" || n == "TimeInterval" || n == "NSTimeInterval" ||
               n == "Float";
    };

    auto is_nonescaping_void_closure = [](const TypeRef* tr) -> bool {
        if (!tr || tr->kind != TypeRef::Kind::Function || tr->is_escaping || !tr->args.empty()) return false;
        if (!tr->value_type) return true;
        if (tr->value_type->kind == TypeRef::Kind::Named && tr->value_type->name == "Void") return true;
        if (tr->value_type->kind == TypeRef::Kind::Tuple && tr->value_type->args.empty()) return true;
        return false;
    };

    auto make_dummy_arg = [](const std::string& abi) -> std::string {
        if (abi == "::ftlc_objc::id" || abi.ends_with("*")) {
            return "reinterpret_cast<" + abi + ">(_v)";
        }
        if (abi == "long" || abi == "unsigned long" || abi == "int" || abi == "unsigned int" ||
            abi == "short" || abi == "unsigned short" || abi == "signed char" || abi == "unsigned char" ||
            abi == "double" || abi == "float" || abi == "bool" || abi == "int8_t" || abi == "uint8_t" ||
            abi == "int16_t" || abi == "uint16_t" || abi == "int32_t" || abi == "uint32_t" ||
            abi == "int64_t" || abi == "uint64_t") {
            return "static_cast<" + abi + ">(_v)";
        }
        return "*reinterpret_cast<std::remove_reference_t<" + abi + ">*>(_v)";
    };

    std::size_t ext_serial = 0;
    auto process_decl = [&](auto&& self, const Decl* d) -> void {
        if (!d) return;
        if (d->kind == Decl::Kind::IfConfig) {
            for (const auto& br : d->if_config_branches) {
                for (const auto& md : br.decls) self(self, md.get());
            }
            return;
        }
        const bool is_objc_decl = has_attr(*d, "objc");
        if (d->kind == Decl::Kind::Enum && is_objc_decl) {
            res.has_exports = true;
            std::string ename = get_objc_name(*d);
            hdr += "typedef NS_ENUM(NSInteger, " + ename + ") {\n";
            for (const auto& m : d->members) {
                if (m && m->kind == Decl::Kind::EnumCase) {
                    for (const auto& ci : m->enum_cases) {
                        std::string cname = ename + capitalize_first(ci.name);
                        hdr += "    " + cname + ",\n";
                    }
                }
            }
            hdr += "};\n\n";
            return;
        }
        if (d->kind == Decl::Kind::Protocol && is_objc_decl) {
            res.has_exports = true;
            std::string pname = get_objc_name(*d);
            std::string inh_list;
            for (const auto& inh : d->inheritance) {
                if (inh && inh->kind == TypeRef::Kind::Named && !inh->name.empty()) {
                    if (inh->name == "AnyObject" || inh->name == "Sendable" || inh->name == "Hashable" ||
                        inh->name == "Equatable" || inh->name == "Codable" || inh->name == "Encodable" ||
                        inh->name == "Decodable" || inh->name == "CustomStringConvertible" ||
                        inh->name == "CustomDebugStringConvertible" || inh->name == "Identifiable") continue;
                    if (!inh_list.empty()) inh_list += ", ";
                    std::string iname = inh->name;
                    if (iname.size() > 8 && iname.ends_with("Protocol")) {
                        std::string base = iname.substr(0, iname.size() - 8);
                        if (base == "NSObject" || (objc_known_classes && objc_known_classes->contains(base))) {
                            iname = std::move(base);
                        }
                    }
                    inh_list += iname;
                }
            }
            if (inh_list.empty()) inh_list = "NSObject";
            hdr += "@protocol " + pname + " <" + inh_list + ">\n";
            for (const auto& m : d->members) {
                if (!m) continue;
                if (m->kind == Decl::Kind::Var) {
                    const std::string exp = get_objc_explicit(*m);
                    for (const auto& b : m->bindings) {
                        if (b.name.empty() || !b.type) continue;
                        const BridgedType pt = map_swift_type_to_bridged(b.type.get(), &objc_enums, objc_value_types, &used_headers, objc_known_classes, &swift_class_objc_names);
                        if (!pt.is_void) {
                            hdr += "@property (nonatomic) " + pt.objc_decl + " " + (exp.empty() ? b.name : exp) + ";\n";
                        }
                    }
                } else if (m->kind == Decl::Kind::Func) {
                    const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
                    const BridgedType ret = map_swift_type_to_bridged(m->ret_type.get(), &objc_enums, objc_value_types, &used_headers, objc_known_classes, &swift_class_objc_names);
                    std::string sel;
                    emit_method_header(m.get(), is_static, ret, sel);
                }
            }
            hdr += "@end\n\n";
            return;
        }
        if (d->kind == Decl::Kind::Struct) {
            for (const auto& m : d->members) {
                if (m && (m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Class ||
                          m->kind == Decl::Kind::Protocol || m->kind == Decl::Kind::Struct)) {
                    self(self, m.get());
                }
            }
            return;
        }
        if (d->kind == Decl::Kind::Extension) {
            for (const auto& m : d->members) {
                if (m && (m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Class ||
                          m->kind == Decl::Kind::Protocol || m->kind == Decl::Kind::Struct)) {
                    self(self, m.get());
                }
            }
            // Export `@objc` methods and properties from `extension Cls { ... }` into `*-Swift.h`
            const bool ext_is_objc = is_objc_decl;
            std::vector<const Decl*> ext_methods;
            std::vector<const Decl*> ext_vars;
            for (const auto& m : d->members) {
                if (!m) continue;
                if (m->kind == Decl::Kind::Func && (ext_is_objc || has_attr(*m, "objc"))) ext_methods.push_back(m.get());
                else if (m->kind == Decl::Kind::Var && (ext_is_objc || has_attr(*m, "objc"))) ext_vars.push_back(m.get());
            }
            if (!d->name.empty() && (!ext_methods.empty() || !ext_vars.empty())) {
                auto map_swift_ext_objc_class = [](const std::string& n) -> std::string {
                    if (n == "Bundle") return "NSBundle";
                    if (n == "URL") return "NSURL";
                    if (n == "Date") return "NSDate";
                    if (n == "Data") return "NSData";
                    if (n == "String") return "NSString";
                    if (n == "Array") return "NSArray";
                    if (n == "Dictionary") return "NSDictionary";
                    if (n == "Set") return "NSSet";
                    if (n == "IndexSet") return "NSIndexSet";
                    if (n == "CharacterSet") return "NSCharacterSet";
                    if (n == "NotificationCenter") return "NSNotificationCenter";
                    if (n == "UserDefaults") return "NSUserDefaults";
                    if (n == "FileManager") return "NSFileManager";
                    if (n == "ProcessInfo") return "NSProcessInfo";
                    if (n == "RunLoop") return "NSRunLoop";
                    if (n == "Timer") return "NSTimer";
                    if (n == "Thread") return "NSThread";
                    if (n == "Locale") return "NSLocale";
                    if (n == "Calendar") return "NSCalendar";
                    if (n == "TimeZone") return "NSTimeZone";
                    if (n == "UUID") return "NSUUID";
                    if (n == "IndexPath") return "NSIndexPath";
                    if (n == "Notification") return "NSNotification";
                    if (n == "AttributedString") return "NSAttributedString";
                    if (n == "URLRequest") return "NSURLRequest";
                    if (n == "URLComponents") return "NSURLComponents";
                    if (n == "URLQueryItem") return "NSURLQueryItem";
                    return n;
                };
                const std::string ext_objc_cls = map_swift_ext_objc_class(d->name);
                res.has_exports = true;
                hdr += "@interface " + ext_objc_cls + " (SwiftExt" + std::to_string(++ext_serial) + ")\n";
                for (const Decl* v : ext_vars) {
                    const std::string exp = get_objc_explicit(*v);
                    const bool is_static = v->is_static || v->is_class_member || has_mod(*v, "static") || has_mod(*v, "class");
                    for (const auto& b : v->bindings) {
                        if (b.name.empty()) continue;
                        std::string pdecl = "id";
                        if (b.type) {
                            pdecl = map_swift_type_to_bridged(b.type.get(), &objc_enums, objc_value_types, &used_headers, objc_known_classes, &swift_class_objc_names).objc_decl;
                        } else if (b.init) {
                            if (b.init->kind == Expr::Kind::BoolLit) pdecl = "BOOL";
                            else if (b.init->kind == Expr::Kind::IntLit) pdecl = "NSInteger";
                            else if (b.init->kind == Expr::Kind::FloatLit) pdecl = "double";
                            else if (b.init->kind == Expr::Kind::StringLit) pdecl = "NSString *";
                            else if (b.init->kind == Expr::Kind::Call && b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                                const std::string& cn = b.init->lhs->text;
                                if (cn == "CGFloat" || cn == "Double" || cn == "TimeInterval" || cn == "NSTimeInterval") pdecl = "double";
                                else if (cn == "Float") pdecl = "float";
                                else if (cn == "Int" || cn == "Int64" || cn == "NSInteger") pdecl = "NSInteger";
                                else if (cn == "UInt" || cn == "UInt64" || cn == "NSUInteger") pdecl = "NSUInteger";
                                else if (cn == "Int32" || cn == "CInt") pdecl = "int";
                                else if (cn == "UInt32") pdecl = "uint32_t";
                                else if (cn == "Bool") pdecl = "BOOL";
                                else if (cn == "String") pdecl = "NSString *";
                                else if (cn == "NSRect" || cn == "CGRect") pdecl = "CGRect";
                                else if (cn == "NSSize" || cn == "CGSize") pdecl = "CGSize";
                                else if (cn == "NSPoint" || cn == "CGPoint") pdecl = "CGPoint";
                                else if (objc_enums.contains(cn)) pdecl = objc_enums[cn];
                                else if (objc_value_types && objc_value_types->contains(cn)) {
                                    if (!objc_value_types->at(cn).empty()) used_headers.insert(objc_value_types->at(cn));
                                    pdecl = cn;
                                }
                                else if (swift_class_objc_names.contains(cn) && swift_objc_classes.contains(cn)) pdecl = swift_class_objc_names[cn] + " *";
                                else if (objc_known_classes && objc_known_classes->contains(cn)) pdecl = cn + " *";
                            } else if (b.init->kind == Expr::Kind::Member && b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                                const std::string& bn = b.init->lhs->text;
                                if (bn == "NSRect" || bn == "CGRect") pdecl = "CGRect";
                                else if (bn == "NSSize" || bn == "CGSize") pdecl = "CGSize";
                                else if (bn == "NSPoint" || bn == "CGPoint") pdecl = "CGPoint";
                                else if (objc_enums.contains(bn)) pdecl = objc_enums[bn];
                                else if (objc_value_types && objc_value_types->contains(bn)) {
                                    if (!objc_value_types->at(bn).empty()) used_headers.insert(objc_value_types->at(bn));
                                    pdecl = bn;
                                }
                            } else if (b.init->kind == Expr::Kind::Ident) {
                                if (b.init->text == "NSZeroRect" || b.init->text == "CGRectZero") pdecl = "CGRect";
                                else if (b.init->text == "NSZeroSize" || b.init->text == "CGSizeZero") pdecl = "CGSize";
                                else if (b.init->text == "NSZeroPoint" || b.init->text == "CGPointZero") pdecl = "CGPoint";
                            }
                        }
                        if (pdecl != "void") {
                            hdr += is_static ? "@property (class, nonatomic) " : "@property (nonatomic) ";
                            hdr += pdecl + " " + (exp.empty() ? b.name : exp) + ";\n";
                        }
                    }
                }
                for (const Decl* m : ext_methods) {
                    const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
                    const BridgedType ret = map_swift_type_to_bridged(m->ret_type.get(), &objc_enums, objc_value_types, &used_headers, objc_known_classes, &swift_class_objc_names);
                    std::string sel;
                    emit_method_header(m, is_static, ret, sel);
                    if (emit_units_mode && !swift_class_objc_names.contains(d->name)) {
                        if (objc_ext_sels[ext_objc_cls].insert((is_static ? "+" : "-") + sel).second) {
                            auto is_apple_struct = [](const std::string& n) {
                                return n == "NSSize" || n == "CGSize" || n == "NSRect" || n == "CGRect" ||
                                       n == "NSPoint" || n == "CGPoint" || n == "NSRange";
                            };
                            auto ext_param_ok = [&](const TypeRef* tr, std::string& abi, std::string& conv_pfx, std::string& conv_sfx) -> bool {
                                if (!tr) return false;
                                if (is_simple_bridge_type(tr)) {
                                    auto pt = map_swift_type_to_bridged(tr, &objc_enums);
                                    abi = pt.objc_abi;
                                    conv_pfx = "::ftlc_bridge::from_objc<" + pt.swift_cpp + ">(";
                                    conv_sfx = ")";
                                    return true;
                                }
                                if (tr->kind == TypeRef::Kind::Named && is_apple_struct(tr->name)) {
                                    abi = tr->name;
                                    conv_pfx = "";
                                    conv_sfx = "";
                                    return true;
                                }
                                if (tr->kind == TypeRef::Kind::Named && objc_known_classes && objc_known_classes->contains(tr->name)) {
                                    abi = "::ftlc_objc::id";
                                    conv_pfx = "::ftlc_bridge::from_objc<" + ns_pfx + sanitize_cpp_ident(tr->name) + ">(";
                                    conv_sfx = ")";
                                    return true;
                                }
                                if ((tr->kind == TypeRef::Kind::Optional || tr->kind == TypeRef::Kind::ImplicitOpt) && tr->inner) {
                                    const TypeRef* in = tr->inner.get();
                                    if (in->kind == TypeRef::Kind::Named && in->name == "UnsafePointer" && in->args.size() == 1 &&
                                        in->args[0] && in->args[0]->kind == TypeRef::Kind::Named && is_apple_struct(in->args[0]->name)) {
                                        const std::string& elem = in->args[0]->name;
                                        abi = "const " + elem + "*";
                                        conv_pfx = "(";
                                        conv_sfx = " ? std::optional<const " + elem + "*>("; // handled specially
                                        return true;
                                    }
                                    if (in->kind == TypeRef::Kind::Named && objc_known_classes && objc_known_classes->contains(in->name)) {
                                        abi = "::ftlc_objc::id";
                                        conv_pfx = "::ftlc_bridge::from_objc<std::optional<" + ns_pfx + sanitize_cpp_ident(in->name) + ">>(";
                                        conv_sfx = ")";
                                        return true;
                                    }
                                }
                                if (tr->kind == TypeRef::Kind::Function && !tr->is_escaping && tr->args.empty() &&
                                    tr->value_type && tr->value_type->kind == TypeRef::Kind::Named && is_apple_struct(tr->value_type->name)) {
                                    const std::string& rt = tr->value_type->name;
                                    abi = "::ftlc_objc::Block<" + rt + "()>";
                                    conv_pfx = "__BLK_RET__" + rt;
                                    conv_sfx = "";
                                    return true;
                                }
                                return false;
                            };
                            bool can_ext_imp = !m->is_async && !m->is_throws && m->generic_params.empty() &&
                                               !has_mod(*m, "private") && !has_mod(*m, "fileprivate") &&
                                               !m->name.empty() && objc_known_classes && objc_known_classes->contains(d->name) &&
                                               (ret.is_void || is_simple_bridge_type(m->ret_type.get()) ||
                                                (m->ret_type && m->ret_type->kind == TypeRef::Kind::Named && is_apple_struct(m->ret_type->name)));
                            std::vector<std::string> p_abis, p_exprs;
                            if (can_ext_imp) {
                                for (std::size_t pi = 0; pi < m->params.size(); ++pi) {
                                    const auto& p = m->params[pi];
                                    std::string abi, pfx, sfx;
                                    if (p.is_inout || p.is_variadic || !ext_param_ok(p.type.get(), abi, pfx, sfx)) {
                                        can_ext_imp = false;
                                        break;
                                    }
                                    p_abis.push_back(abi);
                                    std::string pn = "_p" + std::to_string(pi);
                                    if (sfx.contains("std::optional<const ")) {
                                        p_exprs.push_back("(" + pn + sfx + pn + ") : std::nullopt)");
                                    } else if (pfx.starts_with("__BLK_RET__")) {
                                        std::string rt = pfx.substr(11);
                                        p_exprs.push_back("swiftrt::Fn<" + rt + "()>([=]() -> " + rt + " { return " + pn + " ? " + pn + "() : " + rt + "{}; })");
                                    } else {
                                        p_exprs.push_back(pfx + pn + sfx);
                                    }
                                }
                            }
                            if (can_ext_imp) {
                                const std::string imp_name = "__ftlc_swift_ext_" + d->name + "_" + sanitize_sel_ident(sel);
                                if (emitted_imps.insert(imp_name).second) {
                                    const bool ret_is_struct = (m->ret_type && m->ret_type->kind == TypeRef::Kind::Named && is_apple_struct(m->ret_type->name));
                                    const std::string ret_abi = ret_is_struct ? m->ret_type->name : ret.objc_abi;
                                    cpp += "extern \"C\" __attribute__((noinline)) " + ret_abi + " " + imp_name + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd";
                                    std::string dummy_args = "reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
                                    for (std::size_t pi = 0; pi < p_abis.size(); ++pi) {
                                        cpp += ", " + p_abis[pi] + " _p" + std::to_string(pi);
                                        dummy_args += ", " + make_dummy_arg(p_abis[pi]);
                                    }
                                    cpp += ") {\n    (void)_self; (void)_cmd;\n    try {\n";
                                    const std::string qual_cls = ns_pfx + sanitize_cpp_ident(d->name);
                                    const std::string cpp_method = sanitize_cpp_ident(m->name);
                                    std::string args_str;
                                    for (std::size_t pi = 0; pi < p_exprs.size(); ++pi) {
                                        if (pi > 0) args_str += ", ";
                                        args_str += p_exprs[pi];
                                    }
                                    if (is_static) {
                                        std::string call = qual_cls + "::" + cpp_method + "(" + args_str + ")";
                                        if (ret.is_void) {
                                            cpp += "        if constexpr (requires { " + call + "; }) { " + call + "; }\n";
                                        } else if (ret_is_struct) {
                                            cpp += "        if constexpr (requires { " + call + "; }) return " + call + ";\n";
                                        } else {
                                            cpp += "        if constexpr (requires { " + call + "; }) return ::ftlc_bridge::to_objc(" + call + ");\n";
                                        }
                                    } else {
                                        cpp += "        auto _inst = ::ftlc_bridge::from_objc<" + qual_cls + ">(_self);\n";
                                        std::string call = "_inst." + cpp_method + "(" + args_str + ")";
                                        if (ret.is_void) {
                                            cpp += "        if constexpr (requires { " + call + "; }) { " + call + "; }\n";
                                        } else if (ret_is_struct) {
                                            cpp += "        if constexpr (requires { " + call + "; }) return " + call + ";\n";
                                        } else {
                                            cpp += "        if constexpr (requires { " + call + "; }) return ::ftlc_bridge::to_objc(" + call + ");\n";
                                        }
                                    }
                                    cpp += "    } catch (...) {}\n";
                                    if (!ret.is_void) cpp += "    return " + ret_abi + "{};\n";
                                    cpp += "}\n";
                                    bool any_param_struct = false;
                                    for (const auto& pa : p_abis) {
                                        if (is_apple_struct(pa)) { any_param_struct = true; break; }
                                    }
                                    if (ret_is_struct || any_param_struct) {
                                        cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + imp_name + "_raw, (void)" + imp_name + "(" + dummy_args + "))\n";
                                        std::string wsig = ret_abi + ", ::ftlc_objc::id, ::ftlc_objc::SEL";
                                        for (const auto& pa : p_abis) wsig += ", " + pa;
                                        cpp += "static void* __ftlc_np_" + imp_name + "() { return ::ftlc_objc::wrap_struct_imp<" + wsig + ">(__ftlc_np_" + imp_name + "_raw()); }\n";
                                    } else if (ret.is_void) {
                                        cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + imp_name + ", (void)" + imp_name + "(" + dummy_args + "))\n";
                                    } else {
                                        cpp += "FTLC_NATIVE_PTR_CALL(__ftlc_np_" + imp_name + ", " + imp_name + "(" + dummy_args + "))\n";
                                    }
                                }
                                objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, sel, imp_name});
                            } else {
                                std::string fb = ret.is_void ? "__ftlc_sw_noop_void"
                                               : (ret.objc_abi == "double" ? "__ftlc_sw_noop_f64"
                                               : (ret.objc_abi == "float" ? "__ftlc_sw_noop_f32"
                                               : (ret.objc_abi == "::ftlc_objc::id" ? "__ftlc_sw_noop_id" : "__ftlc_sw_noop_i64")));
                                objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, sel, fb});
                            }
                        }
                    }
                }
                if (emit_units_mode && !swift_class_objc_names.contains(d->name)) {
                    auto prop_imp_kind = [](const std::string& pdecl) -> std::string {
                        if (pdecl == "BOOL") return "i8";
                        if (pdecl == "NSInteger" || pdecl == "NSUInteger" || pdecl == "int" || pdecl == "uint32_t" ||
                            pdecl == "short" || pdecl == "unichar" || pdecl == "int8_t" || pdecl == "uint8_t") return "i64";
                        if (pdecl == "double" || pdecl == "CGFloat") return "f64";
                        if (pdecl == "float") return "f32";
                        if (pdecl == "CGRect" || pdecl == "NSRect") return "CGRect";
                        if (pdecl == "CGSize" || pdecl == "NSSize") return "CGSize";
                        if (pdecl == "CGPoint" || pdecl == "NSPoint") return "CGPoint";
                        if (pdecl == "NSRange" || pdecl == "CFRange") return "NSRange";
                        return "id";
                    };
                    const bool can_ext_var_cls = (objc_known_classes && objc_known_classes->contains(d->name));
                    const std::string qual_cls = ns_pfx + sanitize_cpp_ident(d->name);
                    for (const Decl* v : ext_vars) {
                        const std::string exp = get_objc_explicit(*v);
                        const bool is_static = v->is_static || v->is_class_member || has_mod(*v, "static") || has_mod(*v, "class");
                        const bool can_ext_var = can_ext_var_cls && !has_mod(*v, "private") && !has_mod(*v, "fileprivate");
                        for (const auto& b : v->bindings) {
                            if (b.name.empty()) continue;
                            const std::string pname = exp.empty() ? b.name : exp;
                            if (pname.contains(':')) continue;
                            std::string pdecl = b.type ? map_swift_type_to_bridged(b.type.get(), &objc_enums, objc_value_types, nullptr, objc_known_classes, &swift_class_objc_names).objc_decl : "id";
                            if (pdecl == "void") continue;
                            const std::string kind = prop_imp_kind(pdecl);
                            const bool is_struct_kind = (kind == "CGRect" || kind == "CGSize" || kind == "CGPoint" || kind == "NSRange");
                            const std::string pabi = is_struct_kind ? kind
                                                   : (kind == "id") ? "::ftlc_objc::id"
                                                   : (kind == "i8") ? "signed char"
                                                   : (kind == "f64") ? "double"
                                                   : (kind == "f32") ? "float"
                                                   : "long";
                            const std::string cpp_prop = sanitize_cpp_ident(b.name);
                            if (objc_ext_sels[ext_objc_cls].insert((is_static ? "+" : "-") + pname).second) {
                                if (can_ext_var && b.name != "description" && b.name != "debugDescription") {
                                    const std::string gimp = "__ftlc_swift_ext_pget_" + d->name + "_" + sanitize_sel_ident(pname);
                                    if (emitted_imps.insert(gimp).second) {
                                        cpp += "extern \"C\" __attribute__((noinline)) " + pabi + " " + gimp + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd) {\n";
                                        cpp += "    (void)_self; (void)_cmd;\n    try {\n";
                                        if (is_static) {
                                            cpp += "        return [&]<typename _C = " + qual_cls + ">() -> " + pabi + " {\n";
                                            cpp += "            if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + "()); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + "());\n";
                                            cpp += "            else if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + "); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + ");\n";
                                            cpp += "            else return __ftlc_sw_pget_" + kind + "(_self, _cmd);\n";
                                            cpp += "        }();\n";
                                        } else {
                                            cpp += "        auto _inst = ::ftlc_bridge::from_objc<" + qual_cls + ">(_self);\n";
                                            cpp += "        return [&](auto& _o) -> " + pabi + " {\n";
                                            cpp += "            if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "()); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "());\n";
                                            cpp += "            else if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + ");\n";
                                            cpp += "            else return __ftlc_sw_pget_" + kind + "(_self, _cmd);\n";
                                            cpp += "        }(_inst);\n";
                                        }
                                        cpp += "    } catch (...) {}\n    return " + pabi + "{};\n}\n";
                                        if (is_struct_kind) {
                                            cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + gimp + "_raw, (void)" + gimp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                                            cpp += "static void* __ftlc_np_" + gimp + "() { return ::ftlc_objc::wrap_struct_imp<" + pabi + ", ::ftlc_objc::id, ::ftlc_objc::SEL>(__ftlc_np_" + gimp + "_raw()); }\n";
                                        } else {
                                            cpp += "FTLC_NATIVE_PTR_CALL(__ftlc_np_" + gimp + ", " + gimp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                                        }
                                    }
                                    objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, pname, gimp});
                                } else if (is_struct_kind) {
                                    const std::string gimp = "__ftlc_sw_pget_abi_" + kind;
                                    if (emitted_imps.insert(gimp).second) {
                                        cpp += "static void* __ftlc_np_" + gimp + "() { return ::ftlc_objc::wrap_struct_imp<" + kind + ", ::ftlc_objc::id, ::ftlc_objc::SEL>(__ftlc_np___ftlc_sw_pget_" + kind + "()); }\n";
                                    }
                                    objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, pname, gimp});
                                } else {
                                    objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, pname, "__ftlc_sw_pget_" + kind});
                                }
                            }
                            if (!v->is_let && (!b.has_getter || b.has_setter)) {
                                const std::string ssel = "set" + capitalize_first(pname) + ":";
                                if (objc_ext_sels[ext_objc_cls].insert((is_static ? "+" : "-") + ssel).second) {
                                    if (can_ext_var && b.has_setter) {
                                        const std::string simp = "__ftlc_swift_ext_pset_" + d->name + "_" + sanitize_sel_ident(pname);
                                        if (emitted_imps.insert(simp).second) {
                                            cpp += "extern \"C\" __attribute__((noinline)) void " + simp + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd, " + pabi + " _val) {\n";
                                            cpp += "    (void)_self; (void)_cmd;\n    try {\n";
                                            if (is_static) {
                                                cpp += "        [&]<typename _C = " + qual_cls + ">() {\n";
                                                cpp += "            if constexpr (requires { _C::set_" + cpp_prop + "(_val); }) _C::set_" + cpp_prop + "(_val);\n";
                                                cpp += "            else __ftlc_sw_pset_" + kind + "(_self, _cmd, _val);\n";
                                                cpp += "        }();\n";
                                            } else {
                                                cpp += "        auto _inst = ::ftlc_bridge::from_objc<" + qual_cls + ">(_self);\n";
                                                cpp += "        [&](auto& _o) {\n";
                                                cpp += "            if constexpr (requires { _o.set_" + cpp_prop + "(_val); }) _o.set_" + cpp_prop + "(_val);\n";
                                                cpp += "            else __ftlc_sw_pset_" + kind + "(_self, _cmd, _val);\n";
                                                cpp += "        }(_inst);\n";
                                            }
                                            cpp += "    } catch (...) {}\n}\n";
                                            if (is_struct_kind) {
                                                cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + simp + "_raw, " + simp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + pabi + "{}))\n";
                                                cpp += "static void* __ftlc_np_" + simp + "() { return ::ftlc_objc::wrap_struct_imp<void, ::ftlc_objc::id, ::ftlc_objc::SEL, " + pabi + ">(__ftlc_np_" + simp + "_raw()); }\n";
                                            } else {
                                                cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + simp + ", " + simp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + make_dummy_arg(pabi) + "))\n";
                                            }
                                        }
                                        objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, ssel, simp});
                                    } else if (is_struct_kind) {
                                        const std::string simp = "__ftlc_sw_pset_abi_" + kind;
                                        if (emitted_imps.insert(simp).second) {
                                            cpp += "static void* __ftlc_np_" + simp + "() { return ::ftlc_objc::wrap_struct_imp<void, ::ftlc_objc::id, ::ftlc_objc::SEL, " + kind + ">(__ftlc_np___ftlc_sw_pset_" + kind + "()); }\n";
                                        }
                                        objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, ssel, simp});
                                    } else {
                                        objc_ext_regs[ext_objc_cls].push_back(RegEntry{is_static, ssel, "__ftlc_sw_pset_" + kind});
                                    }
                                }
                            }
                        }
                    }
                }
                hdr += "@end\n\n";
            }
            return;
        }
        if (d->kind != Decl::Kind::Class) return;
        // Also export nested `@objc` enums/classes/protocols declared inside a class
        for (const auto& m : d->members) {
            if (m && (m->kind == Decl::Kind::Enum || m->kind == Decl::Kind::Class ||
                      m->kind == Decl::Kind::Protocol || m->kind == Decl::Kind::Struct)) {
                self(self, m.get());
            }
        }
        const bool class_is_objc = is_objc_decl || swift_objc_classes.contains(d->name);
        std::vector<std::string> class_protos;
        for (const auto& inh : d->inheritance) {
            if (inh && inh->kind == TypeRef::Kind::Named && !inh->name.empty()) class_protos.push_back(inh->name);
        }
        std::vector<const Decl*> exported_methods;
        std::unordered_set<const Decl*> runtime_only_methods;
        std::unordered_map<const Decl*, std::string> proto_sel_override;
        auto lookup_proto_sel = [&](const Decl* m, const std::vector<std::string>& protos) -> std::string {
            if (!get_objc_explicit(*m).empty()) return {};
            std::string mkey = m->name + "#" + std::to_string(m->params.size());
            for (const auto& p : protos) {
                auto pit = proto_method_objc_sel.find(p);
                if (pit != proto_method_objc_sel.end()) {
                    auto mit = pit->second.find(mkey);
                    if (mit != pit->second.end()) return mit->second;
                }
            }
            return {};
        };
        for (const auto& m : d->members) {
            if (!m || m->kind != Decl::Kind::Func) continue;
            std::string psel = lookup_proto_sel(m.get(), class_protos);
            if (is_objc_decl || has_attr(*m, "objc") || !psel.empty()) {
                exported_methods.push_back(m.get());
                if (!psel.empty()) proto_sel_override[m.get()] = std::move(psel);
            }
        }
        if (auto eit = class_extensions.find(d->name); eit != class_extensions.end()) {
            for (const Decl* ext : eit->second) {
                const bool ext_objc = has_attr(*ext, "objc");
                const bool ext_has_proto = !ext->inheritance.empty();
                std::vector<std::string> ext_protos = class_protos;
                for (const auto& inh : ext->inheritance) {
                    if (inh && inh->kind == TypeRef::Kind::Named && !inh->name.empty()) ext_protos.push_back(inh->name);
                }
                for (const auto& m : ext->members) {
                    if (!m || m->kind != Decl::Kind::Func) continue;
                    std::string psel = lookup_proto_sel(m.get(), ext_protos);
                    const bool is_pub = !has_mod(*m, "private") && !has_mod(*m, "fileprivate");
                    if (ext_objc || has_attr(*m, "objc") || !psel.empty()) {
                        exported_methods.push_back(m.get());
                        if (!psel.empty()) proto_sel_override[m.get()] = std::move(psel);
                    } else if (ext_has_proto && is_pub && emit_units_mode) {
                        exported_methods.push_back(m.get());
                        runtime_only_methods.insert(m.get());
                    }
                }
            }
        }
        if (!class_is_objc && exported_methods.empty()) return;

        res.has_exports = true;
        const std::string objc_cls_name = get_objc_name(*d);
        std::string super_objc = "NSObject";
        for (const auto& inh : d->inheritance) {
            if (inh && inh->kind == TypeRef::Kind::Named) {
                if (auto sit = swift_class_objc_names.find(inh->name);
                    sit != swift_class_objc_names.end() && swift_objc_classes.contains(inh->name)) {
                    super_objc = sit->second;
                    break;
                }
                if (is_likely_objc_base(inh->name)) {
                    super_objc = inh->name;
                    break;
                }
            }
        }
        hdr += "@interface " + objc_cls_name + " : " + super_objc + "\n";

        // Export `@objc` stored/computed properties into the Obj-C header
        for (const auto& m : d->members) {
            if (!m || m->kind != Decl::Kind::Var) continue;
            if (!is_objc_decl && !has_attr(*m, "objc")) continue;
            const std::string exp = get_objc_explicit(*m);
            const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
            for (const auto& b : m->bindings) {
                if (b.name.empty()) continue;
                std::string pdecl = "id";
                if (b.type) {
                    pdecl = map_swift_type_to_bridged(b.type.get(), &objc_enums, objc_value_types, &used_headers, objc_known_classes, &swift_class_objc_names).objc_decl;
                } else if (b.init) {
                    if (b.init->kind == Expr::Kind::BoolLit) pdecl = "BOOL";
                    else if (b.init->kind == Expr::Kind::IntLit) pdecl = "NSInteger";
                    else if (b.init->kind == Expr::Kind::FloatLit) pdecl = "double";
                    else if (b.init->kind == Expr::Kind::StringLit) pdecl = "NSString *";
                    else if (b.init->kind == Expr::Kind::Call && b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                        const std::string& cn = b.init->lhs->text;
                        if (cn == "CGFloat" || cn == "Double" || cn == "TimeInterval" || cn == "NSTimeInterval") pdecl = "double";
                        else if (cn == "Float") pdecl = "float";
                        else if (cn == "Int" || cn == "Int64" || cn == "NSInteger") pdecl = "NSInteger";
                        else if (cn == "UInt" || cn == "UInt64" || cn == "NSUInteger") pdecl = "NSUInteger";
                        else if (cn == "Int32" || cn == "CInt") pdecl = "int";
                        else if (cn == "UInt32") pdecl = "uint32_t";
                        else if (cn == "Bool") pdecl = "BOOL";
                        else if (cn == "String") pdecl = "NSString *";
                        else if (cn == "NSRect" || cn == "CGRect") pdecl = "CGRect";
                        else if (cn == "NSSize" || cn == "CGSize") pdecl = "CGSize";
                        else if (cn == "NSPoint" || cn == "CGPoint") pdecl = "CGPoint";
                        else if (objc_enums.contains(cn)) pdecl = objc_enums[cn];
                        else if (objc_value_types && objc_value_types->contains(cn)) {
                            if (!objc_value_types->at(cn).empty()) used_headers.insert(objc_value_types->at(cn));
                            pdecl = cn;
                        }
                        else if (swift_class_objc_names.contains(cn) && swift_objc_classes.contains(cn)) pdecl = swift_class_objc_names[cn] + " *";
                        else if (objc_known_classes && objc_known_classes->contains(cn)) pdecl = cn + " *";
                    } else if (b.init->kind == Expr::Kind::Member && b.init->lhs && b.init->lhs->kind == Expr::Kind::Ident) {
                        const std::string& bn = b.init->lhs->text;
                        if (bn == "NSRect" || bn == "CGRect") pdecl = "CGRect";
                        else if (bn == "NSSize" || bn == "CGSize") pdecl = "CGSize";
                        else if (bn == "NSPoint" || bn == "CGPoint") pdecl = "CGPoint";
                        else if (objc_enums.contains(bn)) pdecl = objc_enums[bn];
                        else if (objc_value_types && objc_value_types->contains(bn)) {
                            if (!objc_value_types->at(bn).empty()) used_headers.insert(objc_value_types->at(bn));
                            pdecl = bn;
                        }
                    } else if (b.init->kind == Expr::Kind::Ident) {
                        if (b.init->text == "NSZeroRect" || b.init->text == "CGRectZero") pdecl = "CGRect";
                        else if (b.init->text == "NSZeroSize" || b.init->text == "CGSizeZero") pdecl = "CGSize";
                        else if (b.init->text == "NSZeroPoint" || b.init->text == "CGPointZero") pdecl = "CGPoint";
                    }
                }
                if (pdecl != "void") {
                    hdr += is_static ? "@property (class, nonatomic) " : "@property (nonatomic) ";
                    hdr += pdecl + " " + (exp.empty() ? b.name : exp) + ";\n";
                }
            }
        }

        std::vector<RegEntry> regs;
        std::unordered_set<std::string> reg_sels;

        // Register `@objc` property getters and setters using shared ABI-typed IMPs.
        const bool can_emit_imps =
            !emit_units_mode ||
            (top_level_classes.contains(d->name) && d->generic_params.empty() &&
             !has_mod(*d, "private") && !has_mod(*d, "fileprivate"));
        if (emit_units_mode) {
            auto prop_imp_kind = [](const std::string& pdecl) -> std::string {
                if (pdecl == "BOOL") return "i8";
                if (pdecl == "NSInteger" || pdecl == "NSUInteger" || pdecl == "int" || pdecl == "uint32_t" ||
                    pdecl == "short" || pdecl == "unichar" || pdecl == "int8_t" || pdecl == "uint8_t") return "i64";
                if (pdecl == "double" || pdecl == "CGFloat") return "f64";
                if (pdecl == "float") return "f32";
                if (pdecl == "CGRect" || pdecl == "NSRect") return "CGRect";
                if (pdecl == "CGSize" || pdecl == "NSSize") return "CGSize";
                if (pdecl == "CGPoint" || pdecl == "NSPoint") return "CGPoint";
                if (pdecl == "NSRange" || pdecl == "CFRange") return "NSRange";
                return "id";
            };
            auto register_var_decl = [&](const Decl* m, bool force_export) {
                if (!m || m->kind != Decl::Kind::Var) return;
                if ((has_mod(*m, "private") || has_mod(*m, "fileprivate")) && !has_attr(*m, "objc")) return;
                if (!force_export && !is_objc_decl && !has_attr(*m, "objc")) return;
                const std::string exp = get_objc_explicit(*m);
                const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
                for (const auto& b : m->bindings) {
                    if (b.name.empty()) continue;
                    std::string pdecl = "id";
                    if (b.type) {
                        pdecl = map_swift_type_to_bridged(b.type.get(), &objc_enums, objc_value_types, nullptr, objc_known_classes, &swift_class_objc_names).objc_decl;
                    } else if (b.init) {
                        if (b.init->kind == Expr::Kind::BoolLit) pdecl = "BOOL";
                        else if (b.init->kind == Expr::Kind::IntLit) pdecl = "NSInteger";
                        else if (b.init->kind == Expr::Kind::FloatLit) pdecl = "double";
                    }
                    if (pdecl == "void") continue;
                    const std::string pname = exp.empty() ? b.name : exp;
                    if (pname.contains(':')) continue;
                    const std::string kind = prop_imp_kind(pdecl);
                    const bool is_struct_kind = (kind == "CGRect" || kind == "CGSize" || kind == "CGPoint" || kind == "NSRange");
                    const std::string pabi = is_struct_kind ? kind
                                           : (kind == "id") ? "::ftlc_objc::id"
                                           : (kind == "i8") ? "signed char"
                                           : (kind == "f64") ? "double"
                                           : (kind == "f32") ? "float"
                                           : "long";
                    const std::string qual_cls = ns_pfx + sanitize_cpp_ident(d->name);
                    const std::string cpp_prop = sanitize_cpp_ident(b.name);
                    if (reg_sels.insert((is_static ? "+" : "-") + pname).second) {
                        const bool safe_comp_prop = (b.name != "description" && b.name != "debugDescription");
                        if (can_emit_imps && (is_static || !b.has_getter || safe_comp_prop)) {
                            const std::string gimp = "__ftlc_swift_pget_" + d->name + "_" + sanitize_sel_ident(pname);
                            if (emitted_imps.insert(gimp).second) {
                                cpp += "extern \"C\" __attribute__((noinline)) " + pabi + " " + gimp + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd) {\n";
                                if (is_static) {
                                    const bool is_self_singleton = (pabi == "::ftlc_objc::id" && b.init &&
                                        b.init->kind == Expr::Kind::Call && b.init->lhs &&
                                        b.init->lhs->kind == Expr::Kind::Ident && b.init->lhs->text == d->name);
                                    if (is_self_singleton) {
                                        cpp += "    (void)_cmd;\n    static ::ftlc_objc::id _cached = nullptr;\n";
                                        cpp += "    if (!_cached) _cached = ::ftlc_objc::msg_send<::ftlc_objc::id>(_self, ::ftlc_objc::sel(\"new\"));\n";
                                        cpp += "    return _cached;\n}\n";
                                    } else {
                                        cpp += "    try {\n        return [&]<typename _C = " + qual_cls + ">() -> " + pabi + " {\n";
                                        cpp += "            if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + "()); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_C::" + cpp_prop + "());\n";
                                        cpp += "            else return __ftlc_sw_pget_" + kind + "(_self, _cmd);\n";
                                        cpp += "        }();\n    } catch (...) { return " + pabi + "{}; }\n}\n";
                                    }
                                } else if (!b.has_getter) {
                                    cpp += "    auto& _inst = ::ftlc_bridge::swift_instance<" + qual_cls + ">(_self);\n";
                                    cpp += "    return [&](auto& _o) -> " + pabi + " {\n";
                                    cpp += "        if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + ");\n";
                                    cpp += "        else return __ftlc_sw_pget_" + kind + "(_self, _cmd);\n";
                                    cpp += "    }(_inst);\n}\n";
                                } else {
                                    cpp += "    static ::ftlc_objc::id _in_self = nullptr;\n";
                                    cpp += "    if (_in_self == _self) return ::ftlc_objc::msg_send_super<" + pabi + ">(_self, ::ftlc_objc::get_class(\"" + objc_cls_name + "\"), _cmd);\n";
                                    cpp += "    ::ftlc_bridge::ReGuard _rg{_in_self, _in_self};\n";
                                    cpp += "    _in_self = _self;\n";
                                    cpp += "    try {\n        auto& _inst = ::ftlc_bridge::swift_instance<" + qual_cls + ">(_self);\n";
                                    cpp += "        return [&](auto& _o) -> " + pabi + " {\n";
                                    cpp += "            if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "()); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "());\n";
                                    cpp += "            else if constexpr (requires { ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + "); }) return ::ftlc_bridge::get_swift_prop<" + pabi + ">(_o." + cpp_prop + ");\n";
                                    cpp += "            else return __ftlc_sw_pget_" + kind + "(_self, _cmd);\n";
                                    cpp += "        }(_inst);\n    } catch (...) { return " + pabi + "{}; }\n}\n";
                                }
                                if (is_struct_kind) {
                                    cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + gimp + "_raw, (void)" + gimp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                                    cpp += "static void* __ftlc_np_" + gimp + "() { return ::ftlc_objc::wrap_struct_imp<" + pabi + ", ::ftlc_objc::id, ::ftlc_objc::SEL>(__ftlc_np_" + gimp + "_raw()); }\n";
                                } else {
                                    cpp += "FTLC_NATIVE_PTR_CALL(__ftlc_np_" + gimp + ", " + gimp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))\n";
                                }
                            }
                            regs.push_back(RegEntry{is_static, pname, gimp});
                        } else if (is_struct_kind) {
                            const std::string gimp = "__ftlc_sw_pget_abi_" + kind;
                            if (emitted_imps.insert(gimp).second) {
                                cpp += "static void* __ftlc_np_" + gimp + "() { return ::ftlc_objc::wrap_struct_imp<" + kind + ", ::ftlc_objc::id, ::ftlc_objc::SEL>(__ftlc_np___ftlc_sw_pget_" + kind + "()); }\n";
                            }
                            regs.push_back(RegEntry{is_static, pname, gimp});
                        } else {
                            regs.push_back(RegEntry{is_static, pname, "__ftlc_sw_pget_" + kind});
                        }
                    }
                    if (!m->is_let) {
                        const std::string ssel = "set" + capitalize_first(pname) + ":";
                        if (reg_sels.insert((is_static ? "+" : "-") + ssel).second) {
                            if (!is_static && can_emit_imps && !b.has_getter) {
                                const std::string simp = "__ftlc_swift_pset_" + d->name + "_" + sanitize_sel_ident(pname);
                                if (emitted_imps.insert(simp).second) {
                                    cpp += "extern \"C\" __attribute__((noinline)) void " + simp + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd, " + pabi + " _val) {\n";
                                    cpp += "    auto& _inst = ::ftlc_bridge::swift_instance<" + qual_cls + ">(_self);\n";
                                    cpp += "    [&](auto& _o) {\n";
                                    cpp += "        if constexpr (requires { ::ftlc_bridge::set_swift_prop(_o." + cpp_prop + ", _val); }) ::ftlc_bridge::set_swift_prop(_o." + cpp_prop + ", _val);\n";
                                    cpp += "        else __ftlc_sw_pset_" + kind + "(_self, _cmd, _val);\n";
                                    cpp += "    }(_inst);\n}\n";
                                    if (is_struct_kind) {
                                        cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + simp + "_raw, " + simp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + pabi + "{}))\n";
                                        cpp += "static void* __ftlc_np_" + simp + "() { return ::ftlc_objc::wrap_struct_imp<void, ::ftlc_objc::id, ::ftlc_objc::SEL, " + pabi + ">(__ftlc_np_" + simp + "_raw()); }\n";
                                    } else {
                                        cpp += "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" + simp + ", " + simp + "(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), " + make_dummy_arg(pabi) + "))\n";
                                    }
                                }
                                regs.push_back(RegEntry{is_static, ssel, simp});
                            } else if (is_struct_kind) {
                                const std::string simp = "__ftlc_sw_pset_abi_" + kind;
                                if (emitted_imps.insert(simp).second) {
                                    cpp += "static void* __ftlc_np_" + simp + "() { return ::ftlc_objc::wrap_struct_imp<void, ::ftlc_objc::id, ::ftlc_objc::SEL, " + kind + ">(__ftlc_np___ftlc_sw_pset_" + kind + "()); }\n";
                                }
                                regs.push_back(RegEntry{is_static, ssel, simp});
                            } else {
                                regs.push_back(RegEntry{is_static, ssel, "__ftlc_sw_pset_" + kind});
                            }
                        }
                    }
                }
            };
            for (const auto& m : d->members) register_var_decl(m.get(), false);
            if (auto eit = class_extensions.find(d->name); eit != class_extensions.end()) {
                for (const Decl* ext : eit->second) {
                    const bool ext_force = has_attr(*ext, "objc") || !ext->inheritance.empty();
                    for (const auto& m : ext->members) {
                        if (!m || m->kind != Decl::Kind::Var) continue;
                        const bool is_pub = !has_mod(*m, "private") && !has_mod(*m, "fileprivate");
                        register_var_decl(m.get(), ext_force && is_pub);
                    }
                }
            }
            // Register `@objc` init selectors (`initWith...:`)
            for (const auto& m : d->members) {
                if (!m || m->kind != Decl::Kind::Init) continue;
                if (!is_objc_decl && !has_attr(*m, "objc")) continue;
                std::string isel = get_objc_explicit(*m);
                if (isel.empty()) {
                    if (m->params.empty()) {
                        isel = "init";
                    } else {
                        for (std::size_t i = 0; i < m->params.size(); ++i) {
                            const auto& p = m->params[i];
                            const std::string lbl = p.label.empty() ? p.name : p.label;
                            if (i == 0) {
                                if (lbl == "_") isel += "init:";
                                else if (starts_with_objc_preposition(lbl)) isel += "init" + capitalize_first(lbl) + ":";
                                else isel += "initWith" + capitalize_first(lbl) + ":";
                            } else {
                                isel += ((lbl == "_") ? p.name : lbl) + ":";
                            }
                        }
                    }
                }
                if (isel != "init" && isel != "initWithFrame:" && isel != "initWithCoder:" &&
                    reg_sels.insert("-" + isel).second) {
                    auto unwrap_p = [](const TypeRef* t) -> const TypeRef* {
                        while (t && t->kind == TypeRef::Kind::Tuple && t->args.size() == 1) t = t->args[0].get();
                        return t;
                    };
                    auto res_obj = [&](const TypeRef* t) -> std::string {
                        t = unwrap_p(t);
                        if (!t || t->kind != TypeRef::Kind::Named) return {};
                        if (t->name == "AnyObject") return "::ftlc_bridge::ObjCObject";
                        if (t->name == "NSData" || t->name == "NSNumber" || t->name == "NSError" ||
                            (objc_known_classes && objc_known_classes->contains(t->name)) ||
                            swift_class_objc_names.contains(t->name)) {
                            return ns_pfx + sanitize_cpp_ident(t->name);
                        }
                        return {};
                    };
                    bool init_ok = can_emit_imps && !m->params.empty() && !m->is_throws && !m->is_async &&
                                   m->generic_params.empty() && !has_mod(*m, "private") && !has_mod(*m, "fileprivate");
                    std::vector<std::string> ip_abis, ip_exprs;
                    if (init_ok) {
                        for (std::size_t pi = 0; pi < m->params.size(); ++pi) {
                            const auto& p = m->params[pi];
                            const std::string pn = "_p" + std::to_string(pi);
                            if (p.is_inout || p.is_variadic || !p.type) { init_ok = false; break; }
                            if (is_simple_bridge_type(p.type.get())) {
                                const BridgedType pt = map_swift_type_to_bridged(p.type.get(), &objc_enums);
                                if (pt.objc_abi == "void" || pt.swift_cpp == "void") { init_ok = false; break; }
                                ip_abis.push_back(pt.objc_abi);
                                ip_exprs.push_back("::ftlc_bridge::from_objc<" + pt.swift_cpp + ">(" + pn + ")");
                                continue;
                            }
                            const TypeRef* tr = unwrap_p(p.type.get());
                            if (tr && tr->kind == TypeRef::Kind::Named && tr->name == d->name) {
                                init_ok = false;
                                break;
                            }
                            if (tr && tr->kind == TypeRef::Kind::Optional && tr->inner &&
                                tr->inner->kind == TypeRef::Kind::Named && tr->inner->name == d->name) {
                                init_ok = false;
                                break;
                            }
                            std::string d_ocpp = res_obj(tr);
                            if (!d_ocpp.empty()) {
                                ip_abis.push_back("::ftlc_objc::id");
                                ip_exprs.push_back(d_ocpp + "(::ftlc_objc::msg_send<::ftlc_objc::id>(" + pn + ", ::ftlc_objc::sel(\"retain\")))");
                                continue;
                            }
                            if (tr && tr->kind == TypeRef::Kind::Optional && tr->inner) {
                                std::string ocpp = res_obj(tr->inner.get());
                                if (!ocpp.empty()) {
                                    ip_abis.push_back("::ftlc_objc::id");
                                    ip_exprs.push_back("(" + pn + " ? std::optional<" + ocpp + ">(" + ocpp + "(::ftlc_objc::msg_send<::ftlc_objc::id>(" + pn + ", ::ftlc_objc::sel(\"retain\")))) : std::nullopt)");
                                    continue;
                                }
                            }
                            init_ok = false;
                            break;
                        }
                    }
                    if (init_ok) {
                        const std::string iimp = "__ftlc_swift_init_" + d->name + "_" + sanitize_sel_ident(isel);
                        if (emitted_imps.insert(iimp).second) {
                            const std::string qual_cls = ns_pfx + sanitize_cpp_ident(d->name);
                            cpp += "extern \"C\" __attribute__((noinline)) ::ftlc_objc::id " + iimp + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd";
                            std::string dummy_args = "reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
                            std::string args_str;
                            for (std::size_t pi = 0; pi < ip_abis.size(); ++pi) {
                                cpp += ", " + ip_abis[pi] + " _p" + std::to_string(pi);
                                dummy_args += ", " + make_dummy_arg(ip_abis[pi]);
                                if (pi > 0) args_str += ", ";
                                args_str += ip_exprs[pi];
                            }
                            cpp += ") {\n    _self = __ftlc_sw_init_self(_self, _cmd);\n    if (!_self) return nullptr;\n";
                            cpp += "    try {\n        [&]<typename _C = " + qual_cls + ">() {\n";
                            cpp += "            if constexpr (requires { _C(" + args_str + "); }) {\n";
                            cpp += "                ::ftlc_bridge::swift_instance<_C>(_self) = _C(" + args_str + ");\n";
                            cpp += "                ::ftlc_bridge::bind_self(::ftlc_bridge::swift_instance<_C>(_self), _self);\n";
                            cpp += "            }\n";
                            cpp += "        }();\n    } catch (...) {}\n    return _self;\n}\n";
                            cpp += "FTLC_NATIVE_PTR_CALL(__ftlc_np_" + iimp + ", " + iimp + "(" + dummy_args + "))\n";
                        }
                        regs.push_back(RegEntry{false, isel, iimp});
                    } else {
                        regs.push_back(RegEntry{false, isel, "__ftlc_sw_init_self"});
                    }
                }
            }
        }

        std::unordered_map<std::string, int> method_name_counts;
        if (emit_units_mode) {
            for (const auto& m : d->members) {
                if (m && m->kind == Decl::Kind::Func && !m->name.empty()) {
                    method_name_counts[m->name]++;
                }
            }
        }

        for (const Decl* m : exported_methods) {
            const bool is_static = m->is_static || m->is_class_member || has_mod(*m, "static") || has_mod(*m, "class");
            const bool rt_only = runtime_only_methods.contains(m);
            const BridgedType ret = map_swift_type_to_bridged(m->ret_type.get(), &objc_enums, objc_value_types, rt_only ? nullptr : &used_headers, objc_known_classes, &swift_class_objc_names);

            std::string sel;
            if (rt_only) {
                std::string saved_hdr = std::move(hdr);
                auto saved_uh = used_headers;
                emit_method_header(m, is_static, ret, sel);
                hdr = std::move(saved_hdr);
                used_headers = std::move(saved_uh);
            } else {
                emit_method_header(m, is_static, ret, sel);
            }
            if (auto oit = proto_sel_override.find(m); oit != proto_sel_override.end() && !oit->second.empty()) {
                sel = oit->second;
            }

            auto add_prep_alias = [&](const std::string& imp_fn) {
                if (!m->params.empty() && get_objc_explicit(*m).empty()) {
                    const auto& p0 = m->params[0];
                    if (!p0.label.empty() && p0.label != "_" && !p0.name.empty() && p0.name != p0.label &&
                        starts_with_objc_preposition(p0.label)) {
                        std::size_t first_colon = sel.find(':');
                        std::string rest = (first_colon != std::string::npos) ? sel.substr(first_colon + 1) : std::string();
                        std::string alt = m->name + capitalize_first(p0.label) + capitalize_first(p0.name) + ":" + rest;
                        if (alt != sel && reg_sels.insert((is_static ? "+" : "-") + alt).second) {
                            regs.push_back(RegEntry{is_static, alt, imp_fn});
                        }
                    }
                }
            };
            auto is_self_factory = [&]() -> bool {
                if (!is_static || !m->params.empty() || !m->ret_type) return false;
                const TypeRef* rt = m->ret_type.get();
                if (rt->kind != TypeRef::Kind::Named) return false;
                return rt->name == "Self" || rt->name == d->name || rt->name == objc_cls_name;
            };
            if (!can_emit_imps) {
                if (emit_units_mode && reg_sels.insert((is_static ? "+" : "-") + sel).second) {
                    const bool run_blk0 = ret.is_void && m->params.size() == 1 && is_nonescaping_void_closure(m->params[0].type.get());
                    std::string fb = run_blk0 ? "__ftlc_sw_run_blk0"
                                   : (is_self_factory() ? "__ftlc_sw_factory_self"
                                   : (ret.is_void ? "__ftlc_sw_noop_void"
                                   : (ret.objc_abi == "double" ? "__ftlc_sw_noop_f64"
                                   : (ret.objc_abi == "float" ? "__ftlc_sw_noop_f32"
                                   : (ret.objc_abi == "::ftlc_objc::id" ? "__ftlc_sw_noop_id" : "__ftlc_sw_noop_i64")))));
                    regs.push_back(RegEntry{is_static, sel, fb});
                    add_prep_alias(fb);
                }
                continue;
            }
            bool ret_is_swift_cls = false;
            std::string ret_swift_cpp_cls;
            std::string ret_swift_objc_cls;
            std::vector<std::string> cls_p_abis;
            std::vector<std::string> cls_p_exprs;
            if (emit_units_mode) {
                bool skip_real = false;
                if (m->is_async || m->is_throws || !m->generic_params.empty() ||
                    has_mod(*m, "private") || has_mod(*m, "fileprivate") ||
                    m->name.empty() || method_name_counts[m->name] > 1) {
                    skip_real = true;
                }
                if (!skip_real && !is_simple_bridge_type(m->ret_type.get())) {
                    if (m->ret_type && m->ret_type->kind == TypeRef::Kind::Named &&
                        swift_class_objc_names.contains(m->ret_type->name)) {
                        ret_is_swift_cls = true;
                        ret_swift_cpp_cls = ns_pfx + sanitize_cpp_ident(m->ret_type->name);
                        ret_swift_objc_cls = swift_class_objc_names[m->ret_type->name];
                    } else {
                        skip_real = true;
                    }
                }
                auto unwrap_paren = [](const TypeRef* t) -> const TypeRef* {
                    while (t && t->kind == TypeRef::Kind::Tuple && t->args.size() == 1) {
                        t = t->args[0].get();
                    }
                    return t;
                };
                auto is_void_ret_ty = [&](const TypeRef* t) -> bool {
                    t = unwrap_paren(t);
                    if (!t) return true;
                    if (t->kind == TypeRef::Kind::Named && t->name == "Void") return true;
                    if (t->kind == TypeRef::Kind::Tuple && t->args.empty()) return true;
                    return false;
                };
                auto resolve_obj_cpp = [&](const TypeRef* t) -> std::string {
                    t = unwrap_paren(t);
                    if (!t || t->kind != TypeRef::Kind::Named) return {};
                    if (t->name == "AnyObject") return "::ftlc_bridge::ObjCObject";
                    if (t->name == "NSError" || t->name == "NSNumber" ||
                        (objc_known_classes && objc_known_classes->contains(t->name)) ||
                        swift_class_objc_names.contains(t->name)) {
                        return ns_pfx + sanitize_cpp_ident(t->name);
                    }
                    return {};
                };
                if (!skip_real) {
                    for (std::size_t pi = 0; pi < m->params.size(); ++pi) {
                        const auto& p = m->params[pi];
                        const std::string pn = "_p" + std::to_string(pi);
                        if (p.is_inout || p.is_variadic || !p.type) {
                            skip_real = true;
                            break;
                        }
                        if (is_simple_bridge_type(p.type.get())) {
                            const BridgedType pt = map_swift_type_to_bridged(p.type.get(), &objc_enums);
                            cls_p_abis.push_back(pt.objc_abi);
                            cls_p_exprs.push_back("::ftlc_bridge::from_objc<" + pt.swift_cpp + ">(" + pn + ")");
                            continue;
                        }
                        const TypeRef* tr = unwrap_paren(p.type.get());
                        if (tr && tr->kind == TypeRef::Kind::Array && tr->inner) {
                            std::string ecpp = resolve_obj_cpp(tr->inner.get());
                            if (!ecpp.empty()) {
                                cls_p_abis.push_back("::ftlc_objc::id");
                                cls_p_exprs.push_back("::ftlc_bridge::from_objc<::swiftrt::Array<" + ecpp + ">>(" + pn + ")");
                                continue;
                            }
                        }
                        auto bridge_void_fn = [&](const TypeRef* fn_ty, bool is_opt) -> std::string {
                            fn_ty = unwrap_paren(fn_ty);
                            if (!fn_ty || fn_ty->kind != TypeRef::Kind::Function || !is_void_ret_ty(fn_ty->value_type.get())) {
                                return {};
                            }
                            if (fn_ty->args.empty()) {
                                std::string fne = "swiftrt::Fn<void()>([_b = ::ftlc_objc::Block<void()>::from_abi(" + pn + ")]() { _b(); })";
                                return is_opt ? ("(" + pn + " ? std::optional<swiftrt::Fn<void()>>(" + fne + ") : std::nullopt)") : fne;
                            }
                            if (fn_ty->args.size() == 1) {
                                std::string acpp = resolve_obj_cpp(fn_ty->args[0].get());
                                if (!acpp.empty()) {
                                    std::string fne = "swiftrt::Fn<void(" + acpp + ")>([_b = ::ftlc_objc::Block<void(::ftlc_objc::id)>::from_abi(" + pn + ")](" + acpp + " _a) { _b(::ftlc_bridge::to_objc(_a)); })";
                                    return is_opt ? ("(" + pn + " ? std::optional<swiftrt::Fn<void(" + acpp + ")>>(" + fne + ") : std::nullopt)") : fne;
                                }
                                if (is_simple_bridge_type(fn_ty->args[0].get())) {
                                    const BridgedType abt = map_swift_type_to_bridged(fn_ty->args[0].get(), &objc_enums);
                                    if (abt.objc_abi != "void" && abt.swift_cpp != "void") {
                                        std::string fne = "swiftrt::Fn<void(" + abt.swift_cpp + ")>([_b = ::ftlc_objc::Block<void(" + abt.objc_abi + ")>::from_abi(" + pn + ")](" + abt.swift_cpp + " _a) { _b(static_cast<" + abt.objc_abi + ">(::ftlc_bridge::to_objc(_a))); })";
                                        return is_opt ? ("(" + pn + " ? std::optional<swiftrt::Fn<void(" + abt.swift_cpp + ")>>(" + fne + ") : std::nullopt)") : fne;
                                    }
                                }
                            }
                            return {};
                        };
                        if (tr && tr->kind == TypeRef::Kind::Function) {
                            std::string fexpr = bridge_void_fn(tr, false);
                            if (!fexpr.empty()) {
                                cls_p_abis.push_back("::ftlc_objc::id");
                                cls_p_exprs.push_back(std::move(fexpr));
                                continue;
                            }
                        }
                        if (tr && tr->kind == TypeRef::Kind::Optional && tr->inner) {
                            const TypeRef* in = unwrap_paren(tr->inner.get());
                            std::string ocpp = resolve_obj_cpp(in);
                            if (!ocpp.empty()) {
                                cls_p_abis.push_back("::ftlc_objc::id");
                                cls_p_exprs.push_back("(" + pn + " ? std::optional<" + ocpp + ">(" + ocpp + "(::ftlc_objc::msg_send<::ftlc_objc::id>(" + pn + ", ::ftlc_objc::sel(\"retain\")))) : std::nullopt)");
                                continue;
                            }
                            std::string fexpr = bridge_void_fn(in, true);
                            if (!fexpr.empty()) {
                                cls_p_abis.push_back("::ftlc_objc::id");
                                cls_p_exprs.push_back(std::move(fexpr));
                                continue;
                            }
                        }
                        skip_real = true;
                        break;
                    }
                }
                if (skip_real) {
                    if (reg_sels.insert((is_static ? "+" : "-") + sel).second) {
                        const bool run_blk0 = ret.is_void && m->params.size() == 1 && is_nonescaping_void_closure(m->params[0].type.get());
                        bool pass_comp2_4 = false;
                        if (ret.is_void && m->params.size() == 4) {
                            const auto& p3 = m->params[3];
                            if (p3.type && p3.type->kind == TypeRef::Kind::Function && p3.type->args.size() == 2 &&
                                (p3.label == "completion" || p3.name == "completion")) {
                                pass_comp2_4 = true;
                            }
                        }
                        std::string fb = run_blk0 ? "__ftlc_sw_run_blk0"
                                       : (pass_comp2_4 ? "__ftlc_sw_pass_comp2_4"
                                       : (is_self_factory() ? "__ftlc_sw_factory_self"
                                       : (ret.is_void ? "__ftlc_sw_noop_void"
                                       : (ret.objc_abi == "double" ? "__ftlc_sw_noop_f64"
                                       : (ret.objc_abi == "float" ? "__ftlc_sw_noop_f32"
                                       : (ret.objc_abi == "::ftlc_objc::id" ? "__ftlc_sw_noop_id" : "__ftlc_sw_noop_i64"))))));
                        regs.push_back(RegEntry{is_static, sel, fb});
                        add_prep_alias(fb);
                    }
                    continue;
                }
            }

            // Emit C-ABI IMP trampoline
            const std::string imp_name = "__ftlc_swift_imp_" + d->name + "_" + sanitize_sel_ident(sel);
            if (!emitted_imps.insert(imp_name).second) continue;

            const std::string ret_abi = ret_is_swift_cls ? "::ftlc_objc::id" : ret.objc_abi;
            cpp += "extern \"C\" __attribute__((noinline)) " + ret_abi + " " + imp_name + "(::ftlc_objc::id _self, ::ftlc_objc::SEL _cmd";
            std::string dummy_args = "reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)";
            std::string raw_pnames;
            for (std::size_t i = 0; i < m->params.size(); ++i) {
                const std::string p_abi = (i < cls_p_abis.size())
                    ? cls_p_abis[i]
                    : map_swift_type_to_bridged(m->params[i].type.get(), &objc_enums).objc_abi;
                cpp += ", " + p_abi + " _p" + std::to_string(i);
                dummy_args += ", " + make_dummy_arg(p_abi);
                raw_pnames += ", _p" + std::to_string(i);
            }
            cpp += ") {\n";
            cpp += "    (void)_self; (void)_cmd;\n";

            std::string args_str;
            for (std::size_t i = 0; i < m->params.size(); ++i) {
                if (i > 0) args_str += ", ";
                if (i < cls_p_exprs.size()) {
                    args_str += cls_p_exprs[i];
                } else {
                    const BridgedType pt = map_swift_type_to_bridged(m->params[i].type.get(), &objc_enums);
                    args_str += "::ftlc_bridge::from_objc<" + pt.swift_cpp + ">(_p" + std::to_string(i) + ")";
                }
            }

            const std::string qual_cls = ns_pfx + sanitize_cpp_ident(d->name);
            const std::string cpp_method = sanitize_cpp_ident(m->name);
            std::string call;
            if (is_static) {
                call = "_C::" + cpp_method + "(" + args_str + ")";
            } else {
                cpp += "    static ::ftlc_objc::id _in_self = nullptr;\n";
                cpp += "    if (_in_self == _self) {\n";
                if (ret.is_void) {
                    cpp += "        ::ftlc_objc::msg_send_super<void>(_self, ::ftlc_objc::get_class(\"" + objc_cls_name + "\"), _cmd" + raw_pnames + ");\n";
                    cpp += "        return;\n";
                } else {
                    cpp += "        return ::ftlc_objc::msg_send_super<" + ret_abi + ">(_self, ::ftlc_objc::get_class(\"" + objc_cls_name + "\"), _cmd" + raw_pnames + ");\n";
                }
                cpp += "    }\n";
                cpp += "    ::ftlc_bridge::ReGuard _rg{_in_self, _in_self};\n";
                cpp += "    _in_self = _self;\n";
                cpp += "    auto& _inst = ::ftlc_bridge::swift_instance<" + qual_cls + ">(_self);\n";
                call = "_o." + cpp_method + "(" + args_str + ")";
            }

            if (ret.is_void) {
                if (is_static) {
                    cpp += "    try { [&]<typename _C = " + qual_cls + ">() { if constexpr (requires { " + call + "; }) { " + call + "; } }(); } catch (...) {}\n";
                } else {
                    cpp += "    try { [&](auto& _o) { if constexpr (requires { " + call + "; }) { " + call + "; } }(_inst); } catch (...) {}\n";
                }
            } else if (ret_is_swift_cls) {
                cpp += "    try {\n";
                if (is_static) {
                    cpp += "        return [&]<typename _C = " + qual_cls + ">() -> ::ftlc_objc::id {\n";
                } else {
                    cpp += "        return [&](auto& _o) -> ::ftlc_objc::id {\n";
                }
                cpp += "            if constexpr (requires { " + call + "; }) {\n";
                cpp += "                auto _res = " + call + ";\n";
                cpp += "                ::ftlc_objc::id _obj = ::ftlc_objc::msg_send<::ftlc_objc::id>(::ftlc_objc::get_class(\"" + ret_swift_objc_cls + "\"), ::ftlc_objc::sel(\"new\"));\n";
                cpp += "                ::ftlc_bridge::swift_instance<" + ret_swift_cpp_cls + ">(_obj) = std::move(_res);\n";
                cpp += "                ::ftlc_bridge::bind_self(::ftlc_bridge::swift_instance<" + ret_swift_cpp_cls + ">(_obj), _obj);\n";
                cpp += "                return _obj;\n";
                cpp += "            }\n";
                cpp += "            return nullptr;\n";
                cpp += is_static ? "        }();\n" : "        }(_inst);\n";
                cpp += "    } catch (...) {}\n";
                cpp += "    return nullptr;\n";
            } else {
                if (is_static) {
                    cpp += "    try { return [&]<typename _C = " + qual_cls + ">() -> " + ret_abi + " { if constexpr (requires { " + call + "; }) return ::ftlc_bridge::to_objc(" + call + "); return " + ret_abi + "{}; }(); } catch (...) {}\n";
                } else {
                    cpp += "    try { return [&](auto& _o) -> " + ret_abi + " { if constexpr (requires { " + call + "; }) return ::ftlc_bridge::to_objc(" + call + "); return " + ret_abi + "{}; }(_inst); } catch (...) {}\n";
                }
                cpp += "    return " + ret_abi + "{};\n";
            }
            cpp += "}\n";
            cpp += (ret.is_void ? "FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_" : "FTLC_NATIVE_PTR_CALL(__ftlc_np_") +
                   imp_name + ", " + imp_name + "(" + dummy_args + "))\n";

            regs.push_back(RegEntry{is_static, sel, imp_name});
            add_prep_alias(imp_name);
        }

        hdr += "@end\n\n";

        if (seen_reg_classes.insert(objc_cls_name).second) {
            class_regs.push_back(ClassReg{objc_cls_name, super_objc, std::move(regs)});
        }
    };

    for (const auto& sf : files) {
        for (const auto& d : sf.decls) {
            process_decl(process_decl, d.get());
        }
    }

    // Topologically sort Swift Obj-C classes so superclasses register before subclasses.
    if (!class_regs.empty()) {
        std::unordered_map<std::string, std::size_t> name_to_idx;
        for (std::size_t i = 0; i < class_regs.size(); ++i) {
            name_to_idx[class_regs[i].objc_name] = i;
        }
        std::vector<std::uint8_t> vis(class_regs.size(), 0);
        std::vector<std::size_t> order;
        order.reserve(class_regs.size());
        auto dfs = [&](auto&& self, std::size_t idx) -> void {
            if (vis[idx] != 0) return;
            vis[idx] = 1;
            auto it = name_to_idx.find(class_regs[idx].super_objc);
            if (it != name_to_idx.end() && vis[it->second] == 0) {
                self(self, it->second);
            }
            vis[idx] = 2;
            order.push_back(idx);
        };
        for (std::size_t i = 0; i < class_regs.size(); ++i) dfs(dfs, i);

        auto shared_imp_code = [](const std::string& imp) -> int {
            if (imp == "__ftlc_sw_noop_void") return 1;
            if (imp == "__ftlc_sw_noop_id") return 2;
            if (imp == "__ftlc_sw_noop_i64") return 3;
            if (imp == "__ftlc_sw_noop_f64") return 4;
            if (imp == "__ftlc_sw_noop_f32") return 5;
            if (imp == "__ftlc_sw_init_self") return 6;
            if (imp == "__ftlc_sw_factory_self") return 7;
            if (imp == "__ftlc_sw_run_blk0") return 8;
            if (imp == "__ftlc_sw_pass_comp2_4") return 9;
            if (imp == "__ftlc_sw_pget_id") return 10;
            if (imp == "__ftlc_sw_pset_id") return 11;
            if (imp == "__ftlc_sw_pget_i64") return 12;
            if (imp == "__ftlc_sw_pset_i64") return 13;
            if (imp == "__ftlc_sw_pget_i8") return 14;
            if (imp == "__ftlc_sw_pset_i8") return 15;
            if (imp == "__ftlc_sw_pget_f64") return 16;
            if (imp == "__ftlc_sw_pset_f64") return 17;
            if (imp == "__ftlc_sw_pget_f32") return 18;
            if (imp == "__ftlc_sw_pset_f32") return 19;
            return 0;
        };
        // Emit chunked noinline registration batches so __ftl_global_init stays tiny.
        constexpr std::size_t kBatchSize = 64;
        std::size_t batch_idx = 0;
        for (std::size_t start = 0; start < order.size(); start += kBatchSize, ++batch_idx) {
            const std::size_t end = std::min(start + kBatchSize, order.size());
            const std::string bfn = "__ftlc_swift_reg_batch_" + std::to_string(batch_idx);
            cpp += "__attribute__((noinline)) static int " + bfn + "() {\n";
            for (std::size_t k = start; k < end; ++k) {
                const auto& cr = class_regs[order[k]];
                cpp += "    {\n";
                cpp += "        ::ftlc_objc::Class _c = ::ftlc_objc::allocate_class(\"" + cr.objc_name + "\", \"" + cr.super_objc + "\");\n";
                std::size_t shared_n = 0;
                for (const auto& r : cr.regs) if (emit_units_mode && shared_imp_code(r.imp_name) > 0) ++shared_n;
                if (shared_n > 0) {
                    cpp += "        static constexpr __FtlcSwSharedReg _sr[] = {\n";
                    for (const auto& r : cr.regs) {
                        int sc = shared_imp_code(r.imp_name);
                        if (sc > 0) {
                            cpp += "            {\"" + r.sel + "\", " + std::to_string(sc) + ", " + (r.is_class ? "1" : "0") + "},\n";
                        }
                    }
                    cpp += "        };\n        __ftlc_sw_reg_shared(_c, _sr, " + std::to_string(shared_n) + ");\n";
                }
                for (const auto& r : cr.regs) {
                    if (emit_units_mode && shared_imp_code(r.imp_name) > 0) continue;
                    cpp += r.is_class ? "        ::ftlc_objc::add_class_method(_c, \""
                                      : "        ::ftlc_objc::add_method(_c, \"";
                    cpp += r.sel + "\", __ftlc_np_" + r.imp_name + "());\n";
                }
                cpp += "        ::ftlc_objc::register_class(_c);\n";
                cpp += "    }\n";
            }
            cpp += "    return 1;\n}\n";
            cpp += "static const int " + bfn + "_init = " + bfn + "();\n\n";
        }
        // Register `@objc` methods/properties from Swift `extension ObjCClass { ... }` onto existing Obj-C classes.
        if (!objc_ext_regs.empty()) {
            std::vector<std::string> ext_names;
            ext_names.reserve(objc_ext_regs.size());
            for (const auto& [k, _] : objc_ext_regs) ext_names.push_back(k);
            std::sort(ext_names.begin(), ext_names.end());
            for (std::size_t start = 0; start < ext_names.size(); start += kBatchSize, ++batch_idx) {
                const std::size_t end = std::min(start + kBatchSize, ext_names.size());
                const std::string bfn = "__ftlc_swift_ext_batch_" + std::to_string(batch_idx);
                cpp += "__attribute__((noinline)) static int " + bfn + "() {\n";
                for (std::size_t k = start; k < end; ++k) {
                    const std::string& cname = ext_names[k];
                    cpp += "    if (::ftlc_objc::Class _c = ::ftlc_objc::get_class(\"" + cname + "\")) {\n";
                    const auto& eregs = objc_ext_regs[cname];
                    std::size_t shared_n = 0;
                    for (const auto& r : eregs) if (emit_units_mode && shared_imp_code(r.imp_name) > 0) ++shared_n;
                    if (shared_n > 0) {
                        cpp += "        static constexpr __FtlcSwSharedReg _sr[] = {\n";
                        for (const auto& r : eregs) {
                            int sc = shared_imp_code(r.imp_name);
                            if (sc > 0) {
                                const bool is_fb = r.imp_name.starts_with("__ftlc_sw_noop_") ||
                                                   r.imp_name.starts_with("__ftlc_sw_pget") ||
                                                   r.imp_name.starts_with("__ftlc_sw_pset");
                                const int mode = (is_fb ? 0 : 2) + (r.is_class ? 1 : 0);
                                cpp += "            {\"" + r.sel + "\", " + std::to_string(sc) + ", " + std::to_string(mode) + "},\n";
                            }
                        }
                        cpp += "        };\n        __ftlc_sw_reg_shared(_c, _sr, " + std::to_string(shared_n) + ");\n";
                    }
                    for (const auto& r : eregs) {
                        if (emit_units_mode && shared_imp_code(r.imp_name) > 0) continue;
                        const bool is_fb = r.imp_name.starts_with("__ftlc_sw_noop_") ||
                                           r.imp_name.starts_with("__ftlc_sw_pget") ||
                                           r.imp_name.starts_with("__ftlc_sw_pset");
                        if (is_fb) {
                            cpp += r.is_class ? "        ::ftlc_objc::add_class_method(_c, \""
                                              : "        ::ftlc_objc::add_method(_c, \"";
                        } else {
                            cpp += r.is_class ? "        ::ftlc_objc::replace_class_method(_c, \""
                                              : "        ::ftlc_objc::replace_method(_c, \"";
                        }
                        cpp += r.sel + "\", __ftlc_np_" + r.imp_name + "());\n";
                    }
                    cpp += "    }\n";
                }
                cpp += "    return 1;\n}\n";
                cpp += "static const int " + bfn + "_init = " + bfn + "();\n\n";
            }
        }
    }

    if (res.has_exports) {
        std::string shared_imps;
        if (emit_units_mode) {
            shared_imps = R"(
#include <unordered_map>
#include <cctype>
#include <cstring>

namespace {
inline ::ftlc_objc::SEL __ftlc_sw_norm_prop_sel(::ftlc_objc::SEL cmd) {
    static std::unordered_map<void*, ::ftlc_objc::SEL> cache;
    auto it = cache.find(cmd);
    if (it != cache.end()) return it->second;
    const char* nm = ::ftlc_objc::sel_name(cmd);
    ::ftlc_objc::SEL out = cmd;
    if (nm && std::strncmp(nm, "set", 3) == 0 && nm[3] != '\0') {
        std::size_t len = std::strlen(nm);
        if (len > 4 && nm[len - 1] == ':') {
            std::string prop(nm + 3, len - 4);
            prop[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(prop[0])));
            out = ::ftlc_objc::sel(prop.c_str());
        }
    }
    cache[cmd] = out;
    return out;
}
inline std::uint64_t __ftlc_sw_pkey(void* self, ::ftlc_objc::SEL cmd) {
    ::ftlc_objc::SEL n = __ftlc_sw_norm_prop_sel(cmd);
    return reinterpret_cast<std::uintptr_t>(self) ^ (reinterpret_cast<std::uintptr_t>(n) * 0x9e3779b97f4a7c15ULL);
}
template <typename T>
inline std::unordered_map<std::uint64_t, T>& __ftlc_sw_pmap() {
    static std::unordered_map<std::uint64_t, T> m;
    return m;
}
}  // namespace

extern "C" __attribute__((noinline)) ::ftlc_objc::id __ftlc_sw_init_self(::ftlc_objc::id _self, ::ftlc_objc::SEL) {
    if (!_self) return nullptr;
    ::ftlc_objc::Class _cls = ::ftlc_objc::object_get_class(_self);
    static ::ftlc_objc::Class c_view = ::ftlc_objc::get_class("NSView");
    static ::ftlc_objc::SEL s_kind = ::ftlc_objc::sel("isKindOfClass:");
    if (c_view && ::ftlc_objc::msg_send<signed char>(_self, s_kind, c_view)) {
        struct _SwRect { double x, y, w, h; };
        ::ftlc_objc::id _r = ::ftlc_objc::msg_send_super<::ftlc_objc::id>(_self, _cls, ::ftlc_objc::sel("initWithFrame:"), _SwRect{0, 0, 100, 20});
        if (_r) {
            ::ftlc_objc::id _ha = ::ftlc_objc::msg_send<::ftlc_objc::id>(_r, ::ftlc_objc::sel("heightAnchor"));
            if (_ha) {
                ::ftlc_objc::id _c = ::ftlc_objc::msg_send<::ftlc_objc::id>(_ha, ::ftlc_objc::sel("constraintGreaterThanOrEqualToConstant:"), 20.0);
                if (_c) {
                    ::ftlc_objc::msg_send<void>(_c, ::ftlc_objc::sel("setPriority:"), 250.0f);
                    ::ftlc_objc::msg_send<void>(_c, ::ftlc_objc::sel("setActive:"), static_cast<signed char>(1));
                }
            }
        }
        return _r;
    }
    return ::ftlc_objc::msg_send_super<::ftlc_objc::id>(_self, _cls, ::ftlc_objc::sel("init"));
}
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_init_self, __ftlc_sw_init_self(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))

extern "C" __attribute__((noinline)) void __ftlc_sw_noop_void(::ftlc_objc::id, ::ftlc_objc::SEL) {}
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np___ftlc_sw_noop_void, __ftlc_sw_noop_void(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))
extern "C" __attribute__((noinline)) void __ftlc_sw_run_blk0(::ftlc_objc::id, ::ftlc_objc::SEL, ::ftlc_objc::Block<void()> _b) {
    try { if (_b) _b(); } catch (...) {}
}
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np___ftlc_sw_run_blk0, __ftlc_sw_run_blk0(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), ::ftlc_objc::Block<void()>{}))
extern "C" __attribute__((noinline)) void __ftlc_sw_pass_comp2_4(::ftlc_objc::id, ::ftlc_objc::SEL, ::ftlc_objc::id, ::ftlc_objc::id _a, ::ftlc_objc::id _b, ::ftlc_objc::Block<void(::ftlc_objc::id, ::ftlc_objc::id)> _cb) {
    try { if (_cb) _cb(_a, _b); } catch (...) {}
}
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np___ftlc_sw_pass_comp2_4, __ftlc_sw_pass_comp2_4(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::id>(_v), ::ftlc_objc::Block<void(::ftlc_objc::id, ::ftlc_objc::id)>{}))
extern "C" __attribute__((noinline)) ::ftlc_objc::id __ftlc_sw_noop_id(::ftlc_objc::id, ::ftlc_objc::SEL) { return nullptr; }
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_noop_id, __ftlc_sw_noop_id(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))
extern "C" __attribute__((noinline)) ::ftlc_objc::id __ftlc_sw_factory_self(::ftlc_objc::id _self, ::ftlc_objc::SEL) {
    if (!_self) return nullptr;
    ::ftlc_objc::id _o = ::ftlc_objc::msg_send<::ftlc_objc::id>(_self, ::ftlc_objc::sel("alloc"));
    return _o ? ::ftlc_objc::msg_send<::ftlc_objc::id>(_o, ::ftlc_objc::sel("init")) : nullptr;
}
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_factory_self, __ftlc_sw_factory_self(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))
extern "C" __attribute__((noinline)) long __ftlc_sw_noop_i64(::ftlc_objc::id, ::ftlc_objc::SEL) { return 0; }
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_noop_i64, __ftlc_sw_noop_i64(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))
extern "C" __attribute__((noinline)) double __ftlc_sw_noop_f64(::ftlc_objc::id, ::ftlc_objc::SEL) { return 0.0; }
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_noop_f64, __ftlc_sw_noop_f64(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))
extern "C" __attribute__((noinline)) float __ftlc_sw_noop_f32(::ftlc_objc::id, ::ftlc_objc::SEL) { return 0.0f; }
FTLC_NATIVE_PTR_CALL(__ftlc_np___ftlc_sw_noop_f32, __ftlc_sw_noop_f32(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v)))

#define FTLC_SW_PROP_PAIR(TAG, TY, DUMMY) \
extern "C" __attribute__((noinline)) TY __ftlc_sw_pget_##TAG(::ftlc_objc::id _s, ::ftlc_objc::SEL _c) { \
    auto& m = __ftlc_sw_pmap<TY>(); auto it = m.find(__ftlc_sw_pkey(_s, _c)); return it == m.end() ? TY{} : it->second; \
} \
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np___ftlc_sw_pget_##TAG, (void)__ftlc_sw_pget_##TAG(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v))) \
extern "C" __attribute__((noinline)) void __ftlc_sw_pset_##TAG(::ftlc_objc::id _s, ::ftlc_objc::SEL _c, TY _val) { \
    __ftlc_sw_pmap<TY>()[__ftlc_sw_pkey(_s, _c)] = _val; \
} \
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np___ftlc_sw_pset_##TAG, __ftlc_sw_pset_##TAG(reinterpret_cast<::ftlc_objc::id>(_v), reinterpret_cast<::ftlc_objc::SEL>(_v), DUMMY))

FTLC_SW_PROP_PAIR(id, ::ftlc_objc::id, reinterpret_cast<::ftlc_objc::id>(_v))
FTLC_SW_PROP_PAIR(i64, long, static_cast<long>(_v))
FTLC_SW_PROP_PAIR(i8, signed char, static_cast<signed char>(_v))
FTLC_SW_PROP_PAIR(f64, double, static_cast<double>(_v))
FTLC_SW_PROP_PAIR(f32, float, static_cast<float>(_v))
FTLC_SW_PROP_PAIR(CGRect, CGRect, CGRect{})
FTLC_SW_PROP_PAIR(CGSize, CGSize, CGSize{})
FTLC_SW_PROP_PAIR(CGPoint, CGPoint, CGPoint{})
FTLC_SW_PROP_PAIR(NSRange, NSRange, NSRange{})
#undef FTLC_SW_PROP_PAIR

struct __FtlcSwSharedReg {
    const char* sel;
    std::uint8_t code;
    std::uint8_t mode;
};
static void __ftlc_sw_reg_shared(::ftlc_objc::Class cls, const __FtlcSwSharedReg* entries, std::size_t n) {
    if (!cls || !entries || n == 0) return;
    void* const imps[20] = {
        nullptr,
        __ftlc_np___ftlc_sw_noop_void(), __ftlc_np___ftlc_sw_noop_id(),
        __ftlc_np___ftlc_sw_noop_i64(), __ftlc_np___ftlc_sw_noop_f64(),
        __ftlc_np___ftlc_sw_noop_f32(), __ftlc_np___ftlc_sw_init_self(),
        __ftlc_np___ftlc_sw_factory_self(), __ftlc_np___ftlc_sw_run_blk0(),
        __ftlc_np___ftlc_sw_pass_comp2_4(),
        __ftlc_np___ftlc_sw_pget_id(), __ftlc_np___ftlc_sw_pset_id(),
        __ftlc_np___ftlc_sw_pget_i64(), __ftlc_np___ftlc_sw_pset_i64(),
        __ftlc_np___ftlc_sw_pget_i8(), __ftlc_np___ftlc_sw_pset_i8(),
        __ftlc_np___ftlc_sw_pget_f64(), __ftlc_np___ftlc_sw_pset_f64(),
        __ftlc_np___ftlc_sw_pget_f32(), __ftlc_np___ftlc_sw_pset_f32(),
    };
    for (std::size_t i = 0; i < n; ++i) {
        void* imp = (entries[i].code < 20) ? imps[entries[i].code] : nullptr;
        if (!imp) continue;
        switch (entries[i].mode) {
            case 0: ::ftlc_objc::add_method(cls, entries[i].sel, imp); break;
            case 1: ::ftlc_objc::add_class_method(cls, entries[i].sel, imp); break;
            case 2: ::ftlc_objc::replace_method(cls, entries[i].sel, imp); break;
            case 3: ::ftlc_objc::replace_class_method(cls, entries[i].sel, imp); break;
        }
    }
}

)";
        }
        const std::string inc_hdr = emit_units_mode
            ? "#include \"swift_decls.hpp\"\n#include \"ftlc_bridge.hpp\"\n" + shared_imps
            : "#include \"ftlc_bridge.hpp\"\n\n";
        res.cpp_registration = inc_hdr + cpp;
        std::string hdr_top = "#pragma once\n#import <Foundation/Foundation.h>\n";
        std::vector<std::string> sorted_hdrs(used_headers.begin(), used_headers.end());
        std::sort(sorted_hdrs.begin(), sorted_hdrs.end());
        for (const auto& h : sorted_hdrs) {
            hdr_top += "#import \"" + h + "\"\n";
        }
        if (extra_header_decls && !extra_header_decls->empty()) {
            hdr_top += *extra_header_decls;
        }
        std::vector<std::string> fwd_swift_cls;
        for (const auto& sc : swift_objc_classes) {
            if (auto it = swift_class_objc_names.find(sc); it != swift_class_objc_names.end()) {
                fwd_swift_cls.push_back(it->second);
            }
        }
        std::sort(fwd_swift_cls.begin(), fwd_swift_cls.end());
        fwd_swift_cls.erase(std::unique(fwd_swift_cls.begin(), fwd_swift_cls.end()), fwd_swift_cls.end());
        for (const auto& cn : fwd_swift_cls) {
            hdr_top += "@class " + cn + ";\n";
        }
        hdr_top += "\n";
        res.objc_header = hdr_top + hdr_body;
    }
    return res;
}

}  // namespace swift2ftlc
