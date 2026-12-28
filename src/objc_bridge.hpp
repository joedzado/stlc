#pragma once

#include "ast.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace swift2ftlc {

struct ObjCParam {
    std::string sel_part;
    std::string raw_type;
    std::string name;
};

struct ObjCMethod {
    bool is_class = false;
    std::string ret_type;
    std::string selector;      // e.g. "greetWithName:" or "version"
    std::string swift_name;    // e.g. "greet" or "version"
    std::vector<ObjCParam> params;
};

struct ObjCProperty {
    std::string raw_type;
    std::string name;
    std::string getter_sel;
    bool is_readonly = false;
    bool is_class = false;
};

struct ObjCInterface {
    std::string name;
    std::string super_name = "NSObject";
    bool is_protocol = false;
    std::vector<std::string> protocols;
    std::vector<ObjCProperty> properties;
    std::vector<ObjCMethod> methods;
};

std::vector<ObjCInterface> parse_objc_bridging_header(const std::string& src);
std::string emit_objc_bridging_proxies(const std::vector<ObjCInterface>& ifaces);

struct SwiftObjCExport {
    std::string cpp_registration;  // IMP trampolines + [[gnu::constructor]] libobjc registration
    std::string objc_header;       // Generated *-Swift.h content
    bool has_exports = false;
};

SwiftObjCExport emit_swift_objc_exports(
    const std::vector<SourceFile>& files,
    const std::unordered_map<std::string, std::string>* objc_value_types = nullptr,
    const std::string* extra_header_decls = nullptr,
    const std::unordered_set<std::string>* objc_known_classes = nullptr,
    bool emit_units_mode = false,
    const std::string* swift_ns_prefix = nullptr);

}  // namespace swift2ftlc
