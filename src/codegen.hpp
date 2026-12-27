#pragma once

#include "ast.hpp"

#include <string>
#include <vector>

namespace swift2ftlc {

struct CodegenOptions {
    bool debug_build = false;
    std::string objc_bridging_proxies;
    std::string objc_swift_exports;
};

std::string lower_to_cpp23(const std::vector<SourceFile>& files, const CodegenOptions& opts);

}  // namespace swift2ftlc
