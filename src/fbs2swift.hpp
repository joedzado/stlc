#pragma once

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ftlc_fbs {

struct FbsField {
    std::string name;
    std::string raw_type;
    bool is_vector = false;
    bool is_required = false;
};

struct FbsDecl {
    enum class Kind { Table, Struct, Union, Enum } kind = Kind::Table;
    std::string name;
    std::string base_type;
    std::vector<FbsField> fields;
    std::vector<std::string> items;
};

inline std::string fbs_enum_case_name(const std::string& raw) {
    if (raw.empty()) return "value";
    std::string out = raw;
    out[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[0])));
    return out;
}

inline std::string fbs_union_case_name(const std::string& raw) {
    // flatc --swift: lowercases segments and camel-cases after '_' (e.g. TelegramGroupRole_Creator -> telegramgrouproleCreator)
    std::string out;
    bool cap_next = false;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        char ch = raw[i];
        if (ch == '_') {
            cap_next = !out.empty();
            continue;
        }
        if (cap_next) {
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
            cap_next = false;
        } else {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        }
    }
    if (out.empty()) out = "value";
    return out;
}

inline std::string fbs_scalar_swift_type(const std::string& t) {
    if (t == "bool") return "Bool";
    if (t == "byte" || t == "int8") return "Int8";
    if (t == "ubyte" || t == "uint8") return "UInt8";
    if (t == "short" || t == "int16") return "Int16";
    if (t == "ushort" || t == "uint16") return "UInt16";
    if (t == "int" || t == "int32") return "Int32";
    if (t == "uint" || t == "uint32") return "UInt32";
    if (t == "long" || t == "int64") return "Int64";
    if (t == "ulong" || t == "uint64") return "UInt64";
    if (t == "float" || t == "float32") return "Float32";
    if (t == "double" || t == "float64") return "Double";
    if (t == "string") return "String";
    return "";
}

inline std::string fbs_strip_comments(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    for (std::size_t i = 0; i < src.size(); ++i) {
        if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            if (i < src.size()) out.push_back('\n');
        } else if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            ++i;
        } else {
            out.push_back(src[i]);
        }
    }
    return out;
}

inline std::vector<std::string> fbs_tokenize(const std::string& s) {
    std::vector<std::string> toks;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i >= s.size()) break;
        char c = s[i];
        if (c == '"') {
            std::size_t st = i++;
            while (i < s.size() && s[i] != '"') {
                if (s[i] == '\\' && i + 1 < s.size()) ++i;
                ++i;
            }
            if (i < s.size()) ++i;
            toks.push_back(s.substr(st, i - st));
        } else if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            std::size_t st = i++;
            while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_' || s[i] == '.')) ++i;
            toks.push_back(s.substr(st, i - st));
        } else {
            toks.emplace_back(1, c);
            ++i;
        }
    }
    return toks;
}

inline bool generate_swift_from_fbs(const std::filesystem::path& fbs_path,
                                    const std::filesystem::path& out_swift_path,
                                    const std::unordered_set<std::string>& all_struct_names = {},
                                    const std::unordered_set<std::string>& all_union_names = {},
                                    const std::unordered_set<std::string>& all_enum_names = {}) {
    std::ifstream in(fbs_path);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    const auto toks = fbs_tokenize(fbs_strip_comments(ss.str()));

    std::string ns;
    std::vector<FbsDecl> decls;
    std::unordered_set<std::string> local_structs = all_struct_names;
    std::unordered_set<std::string> local_unions = all_union_names;
    std::unordered_set<std::string> local_enums = all_enum_names;

    for (std::size_t i = 0; i < toks.size(); ) {
        const std::string& t = toks[i];
        if (t == "namespace" && i + 1 < toks.size()) {
            ns = toks[i + 1];
            for (char& ch : ns) if (ch == '.') ch = '_';
            i += 2;
            while (i < toks.size() && toks[i] != ";") ++i;
            if (i < toks.size()) ++i;
        } else if (t == "include" || t == "root_type" || t == "file_identifier" || t == "file_extension") {
            ++i;
            while (i < toks.size() && toks[i] != ";") ++i;
            if (i < toks.size()) ++i;
        } else if ((t == "table" || t == "struct" || t == "union" || t == "enum") && i + 1 < toks.size()) {
            FbsDecl d;
            d.kind = (t == "table") ? FbsDecl::Kind::Table
                   : (t == "struct") ? FbsDecl::Kind::Struct
                   : (t == "union") ? FbsDecl::Kind::Union
                                    : FbsDecl::Kind::Enum;
            d.name = toks[i + 1];
            i += 2;
            if (i < toks.size() && toks[i] == ":") {
                ++i;
                if (i < toks.size()) d.base_type = toks[i++];
            }
            while (i < toks.size() && toks[i] != "{") ++i;
            if (i < toks.size()) ++i; // '{'
            if (d.kind == FbsDecl::Kind::Table || d.kind == FbsDecl::Kind::Struct) {
                while (i < toks.size() && toks[i] != "}") {
                    FbsField f;
                    f.name = toks[i++];
                    if (i < toks.size() && toks[i] == ":") ++i;
                    if (i < toks.size() && toks[i] == "[") {
                        f.is_vector = true;
                        ++i;
                        if (i < toks.size()) f.raw_type = toks[i++];
                        if (i < toks.size() && toks[i] == "]") ++i;
                    } else if (i < toks.size()) {
                        f.raw_type = toks[i++];
                    }
                    while (i < toks.size() && toks[i] != ";" && toks[i] != "}") {
                        if (toks[i] == "required") f.is_required = true;
                        ++i;
                    }
                    if (i < toks.size() && toks[i] == ";") ++i;
                    if (!f.name.empty() && !f.raw_type.empty()) d.fields.push_back(std::move(f));
                }
                if (d.kind == FbsDecl::Kind::Struct) local_structs.insert(d.name);
            } else {
                while (i < toks.size() && toks[i] != "}") {
                    std::string item = toks[i++];
                    if (item == ",") continue;
                    while (i < toks.size() && toks[i] != "," && toks[i] != "}") ++i;
                    if (i < toks.size() && toks[i] == ",") ++i;
                    if (!item.empty()) d.items.push_back(std::move(item));
                }
                if (d.kind == FbsDecl::Kind::Union) local_unions.insert(d.name);
                else local_enums.insert(d.name);
            }
            if (i < toks.size() && toks[i] == "}") ++i;
            decls.push_back(std::move(d));
        } else {
            ++i;
        }
    }

    auto qual = [&](const std::string& n) -> std::string {
        if (ns.empty()) return n;
        return ns + "_" + n;
    };
    auto swift_ty = [&](const std::string& rt) -> std::string {
        std::string sc = fbs_scalar_swift_type(rt);
        if (!sc.empty()) return sc;
        if (rt.contains('.')) {
            std::string r = rt;
            for (char& ch : r) if (ch == '.') ch = '_';
            return r;
        }
        return qual(rt);
    };

    std::ostringstream res;
    res << "import FlatBuffers\n\n";
    for (const auto& d : decls) {
        const std::string qn = qual(d.name);
        if (d.kind == FbsDecl::Kind::Enum) {
            std::string bt = fbs_scalar_swift_type(d.base_type);
            if (bt.empty()) bt = "Int32";
            res << "public enum " << qn << ": " << bt << ", Enum {\n";
            res << "    public typealias T = " << bt << "\n";
            res << "    public static var byteSize: Int { return MemoryLayout<" << bt << ">.size }\n";
            res << "    public var value: " << bt << " { return self.rawValue }\n";
            for (std::size_t k = 0; k < d.items.size(); ++k) {
                res << "    case " << fbs_enum_case_name(d.items[k]) << " = " << k << "\n";
            }
            res << "}\n\n";
        } else if (d.kind == FbsDecl::Kind::Union) {
            res << "public enum " << qn << ": UInt8, UnionEnum {\n";
            res << "    public typealias T = UInt8\n";
            res << "    public static var byteSize: Int { return MemoryLayout<UInt8>.size }\n";
            res << "    public var value: UInt8 { return self.rawValue }\n";
            res << "    case none_ = 0\n";
            for (std::size_t k = 0; k < d.items.size(); ++k) {
                res << "    case " << fbs_union_case_name(d.items[k]) << " = " << (k + 1) << "\n";
            }
            res << "}\n\n";
        } else if (d.kind == FbsDecl::Kind::Struct) {
            res << "public struct " << qn << ": NativeStruct {\n";
            for (const auto& f : d.fields) {
                res << "    public var " << f.name << ": " << swift_ty(f.raw_type) << "\n";
            }
            res << "    public init(";
            for (std::size_t k = 0; k < d.fields.size(); ++k) {
                if (k) res << ", ";
                res << d.fields[k].name << ": " << swift_ty(d.fields[k].raw_type);
            }
            res << ") {\n";
            for (const auto& f : d.fields) res << "        self." << f.name << " = " << f.name << "\n";
            res << "    }\n}\n\n";
        } else {
            res << "public struct " << qn << ": FlatBufferObject {\n";
            res << "    public var __buffer: ByteBuffer!\n";
            res << "    public init(_ bb: ByteBuffer, o: Int32) { self.__buffer = bb }\n";
            res << "    public static func getRootAs" << d.name << "(bb: ByteBuffer) -> " << qn << " { return " << qn << "(bb, o: 0) }\n";
            for (const auto& f : d.fields) {
                const std::string st = swift_ty(f.raw_type);
                const bool is_sc = !fbs_scalar_swift_type(f.raw_type).empty() && f.raw_type != "string";
                const bool is_enum = local_enums.contains(f.raw_type);
                const bool is_union = local_unions.contains(f.raw_type);
                const bool is_struct = local_structs.contains(f.raw_type);
                if (f.is_vector) {
                    res << "    public var " << f.name << "Count: Int32 { return 0 }\n";
                    if (is_sc || is_enum || is_struct || f.raw_type == "string") {
                        res << "    public func " << f.name << "(at index: Int32) -> " << st << (f.raw_type == "string" ? "?" : "") << " { return " << (f.raw_type == "string" ? "nil" : (st + "()")) << " }\n";
                        res << "    public var " << f.name << ": [" << st << "] { return [] }\n";
                    } else {
                        res << "    public func " << f.name << "(at index: Int32) -> " << st << "? { return nil }\n";
                    }
                    res << "    public static func addVectorOf(" << f.name << ": Offset, _ fbb: inout FlatBufferBuilder) {}\n";
                } else if (is_union) {
                    res << "    public var " << f.name << "Type: " << st << " { return .none_ }\n";
                    res << "    public func " << f.name << "<T: FlatBufferObject>(type: T.Type) -> T? { return nil }\n";
                    res << "    public static func add(" << f.name << "Type: " << st << ", _ fbb: inout FlatBufferBuilder) {}\n";
                    res << "    public static func add(" << f.name << ": Any, _ fbb: inout FlatBufferBuilder) {}\n";
                } else {
                    const bool opt = !f.is_required && !is_sc && !is_enum;
                    res << "    public var " << f.name << ": " << st << (opt ? "?" : "") << " { return " << (opt ? "nil" : (st + "()")) << " }\n";
                    res << "    public static func add(" << f.name << ": Any, _ fbb: inout FlatBufferBuilder) {}\n";
                }
            }
            res << "    public static func start" << d.name << "(_ fbb: inout FlatBufferBuilder) -> UOffset { return 0 }\n";
            res << "    public static func end" << d.name << "(_ fbb: inout FlatBufferBuilder, start: UOffset) -> Offset { return Offset() }\n";
            res << "    public static func create" << d.name << "(_ fbb: inout FlatBufferBuilder";
            for (const auto& f : d.fields) {
                const std::string st = swift_ty(f.raw_type);
                const bool is_sc = !fbs_scalar_swift_type(f.raw_type).empty() && f.raw_type != "string";
                const bool is_enum = local_enums.contains(f.raw_type);
                const bool is_union = local_unions.contains(f.raw_type);
                const bool is_struct = local_structs.contains(f.raw_type);
                if (f.is_vector) {
                    res << ", " << f.name << "VectorOffset " << f.name << ": Offset = Offset()";
                } else if (is_union) {
                    res << ", " << f.name << "Type: " << st << " = .none_, " << f.name << ": Offset = Offset()";
                } else if (is_sc || is_enum) {
                    res << ", " << f.name << ": " << st << " = " << (f.raw_type == "bool" ? "false" : (is_enum ? ".none_" : "0"));
                } else if (is_struct) {
                    res << ", " << f.name << ": " << st << "? = nil";
                } else {
                    res << ", " << f.name << "Offset " << f.name << ": Offset = Offset()";
                }
            }
            res << ") -> Offset { return Offset() }\n";
            res << "}\n\n";
        }
    }

    std::filesystem::create_directories(out_swift_path.parent_path());
    std::ofstream ofs(out_swift_path);
    if (!ofs) return false;
    ofs << res.str();
    return true;
}

inline bool generate_swift_from_fbs_dir(const std::vector<std::filesystem::path>& fbs_files,
                                        const std::filesystem::path& out_dir,
                                        std::vector<std::filesystem::path>& out_swift_files) {
    // Pass 1: collect all struct/union/enum names across all .fbs files (so cross-file includes resolve cleanly)
    std::unordered_set<std::string> all_structs, all_unions, all_enums;
    for (const auto& fp : fbs_files) {
        std::ifstream in(fp);
        if (!in) continue;
        std::ostringstream ss;
        ss << in.rdbuf();
        const auto toks = fbs_tokenize(fbs_strip_comments(ss.str()));
        for (std::size_t i = 0; i + 1 < toks.size(); ++i) {
            if (toks[i] == "struct") all_structs.insert(toks[i + 1]);
            else if (toks[i] == "union") all_unions.insert(toks[i + 1]);
            else if (toks[i] == "enum") all_enums.insert(toks[i + 1]);
        }
    }
    for (const auto& fp : fbs_files) {
        std::filesystem::path out_p = out_dir / (fp.stem().string() + "_generated.swift");
        if (generate_swift_from_fbs(fp, out_p, all_structs, all_unions, all_enums)) {
            out_swift_files.push_back(out_p);
        }
    }
    return !out_swift_files.empty();
}

}  // namespace ftlc_fbs
