#include "ftlc_objc.hpp"

#include <cstdio>

int main() {
    // Load Foundation at runtime via real dyld-bound dlopen (not FTLC's stub).
    constexpr int kRtldLazy = 1;
    void* foundation = ftlc_objc::dlopen(
        "/System/Library/Frameworks/Foundation.framework/Foundation",
        kRtldLazy);
    if (!foundation) {
        std::fprintf(stderr, "dlopen Foundation failed: %s\n", ftlc_objc::dlerror());
        return 1;
    }

    ftlc_objc::AutoreleasePool pool;

    ftlc_objc::Class ns_string = ftlc_objc::get_class("NSString");
    if (!ns_string) {
        std::fprintf(stderr, "NSString class not found\n");
        return 2;
    }

    ftlc_objc::id str = ftlc_objc::msg_send<ftlc_objc::id>(
        ns_string,
        ftlc_objc::sel("stringWithUTF8String:"),
        "hello from FTLC via libobjc");

    const char* utf8 = ftlc_objc::msg_send<const char*>(
        str,
        ftlc_objc::sel("UTF8String"));

    std::printf("OK: %s\n", utf8 ? utf8 : "(null)");
    return utf8 ? 0 : 3;
}
