#pragma once

#include "ast.hpp"
#include "objc_bridge.hpp"

#include <string>
#include <utility>
#include <vector>

namespace swift2ftlc {

struct ObjCEnumDef {
    std::string name;
    // (swift_case_name, c_enumerator_or_value)
    std::vector<std::pair<std::string, std::string>> cases;
    bool is_gpb_enum = false;  // true if NOT defined in bridging_c_decls.hpp (emit full Swift struct)
};

struct CodegenOptions {
    bool debug_build = false;
    bool target_ios = false;
    bool allow_external_types = false;
    std::string objc_bridging_proxies;
    std::string objc_swift_exports;
    // Optional: include Apple SDK + transpiled bridging C declarations header in Swift output
    std::string swift_c_decls_include;
    // Optional: Obj-C classes/protocols exposed as Swift-side proxy structs (mergeable with Swift extensions)
    std::vector<ObjCInterface> objc_proxies;
    // Optional: Obj-C C/GPB enums (NS_ENUM, NS_OPTIONS, GPB_ENUM) with Swift-stripped case names
    std::vector<ObjCEnumDef> objc_enums;
    // Optional: C value struct types from bridging header (available for Swift extension UFCS)
    std::vector<std::string> c_struct_types;
    std::vector<std::string> c_func_names;
    std::vector<std::string> c_func_nsstring_ret;
    std::vector<std::pair<std::string, std::string>> c_func_objc_ret;
    std::vector<std::pair<std::string, std::string>> c_func_ret_types;
    std::vector<std::pair<std::string, std::vector<std::string>>> c_func_param_types;
    std::vector<std::string> objc_notification_names;
    std::vector<std::string> objc_nsstring_globals;
    std::vector<std::pair<std::string, std::string>> objc_type_aliases;
    std::vector<std::string> c_global_int_enums;
    std::vector<std::string> c_defined_macros;
};

struct EmittedUnits {
    std::string decls_hpp;
    std::vector<std::pair<std::string, std::string>> unit_cpps;
};

std::string lower_to_cpp23(const std::vector<SourceFile>& files, const CodegenOptions& opts);
EmittedUnits lower_to_cpp23_units(const std::vector<SourceFile>& files, const CodegenOptions& opts);

}  // namespace swift2ftlc
