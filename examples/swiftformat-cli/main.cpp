#include "SwiftFormat193.hpp"
#include <cstdio>

int main() {
    const auto ver = swiftFormatVersion;
    const auto v59 = Version(std::string("5.9"));
    const auto v60 = Version(std::string("6.0"));
    const auto opts = FormatOptions::default_;
    const auto rule_count = FormatRules.all().size();
    const auto desc_count = Descriptors.all().size();
    const auto md = stripMarkdown(std::string("hello `world`"));
    const auto parts = parseCommaDelimitedList(std::string("indent, trailingSpace, wrap"));
    std::printf("SwiftFormat FTLC: version=%s v59<v60=%d indent=%zu rules=%zu descriptors=%zu csv=%zu md=%s\n",
                ver.c_str(),
                static_cast<int>(v59 < v60),
                opts.indent.size(),
                rule_count,
                desc_count,
                parts.size(),
                md.c_str());
    return 0;
}
