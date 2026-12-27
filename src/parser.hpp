#pragma once

#include "ast.hpp"
#include "lexer.hpp"

#include <string>
#include <vector>

namespace swift2ftlc {

struct ParseError {
    std::uint32_t line = 0;
    std::uint32_t col = 0;
    std::string message;
    std::string category;
};

struct ParseResult {
    SourceFile file;
    std::vector<ParseError> errors;
    bool ok() const { return errors.empty(); }
};

ParseResult parse_swift(const std::string& path, const std::string& src);

}  // namespace swift2ftlc
