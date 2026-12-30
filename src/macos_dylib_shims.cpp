// General-purpose macOS system dylib runtime shims for ftlc whole-program linking.
// Resolves macOS-only libSystem.B / CoreGraphics / Security / libicucore SPIs via dlopen/dlsym.
#define FTLC_MACHO_SHARD_IMPL 1
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/types.h>
#include "ftlc_objc.hpp"

struct termios;
struct winsize;
struct uregex;
struct UParseError;

extern "C" volatile std::uintptr_t __ftl_obj_inits_bounds[2] = {1, 1};

namespace {
inline void* icu_sym(const char* name) {
    static void* handle = ::ftlc_objc::dlopen("/usr/lib/libicucore.A.dylib", 1);
    return handle ? ::ftlc_objc::dlsym(handle, name) : ::ftlc_objc::dlsym_default(name);
}

static __attribute__((noinline)) int preload_macos_frameworks() {
    static const char* const kSysFrameworks[] = {
        "/System/Library/Frameworks/Foundation.framework/Foundation",
        "/System/Library/Frameworks/AppKit.framework/AppKit",
        "/System/Library/Frameworks/Cocoa.framework/Cocoa",
        "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
        "/System/Library/Frameworks/QuartzCore.framework/QuartzCore",
        "/System/Library/Frameworks/Metal.framework/Metal",
        "/System/Library/Frameworks/MetalKit.framework/MetalKit",
        "/System/Library/Frameworks/Security.framework/Security",
        "/System/Library/Frameworks/WebKit.framework/WebKit",
        "/System/Library/Frameworks/Carbon.framework/Carbon",
        "/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",
        "/System/Library/Frameworks/AVFoundation.framework/AVFoundation",
        "/System/Library/Frameworks/CoreText.framework/CoreText",
        "/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers",
        "/System/Library/Frameworks/UserNotifications.framework/UserNotifications",
        "/System/Library/Frameworks/LocalAuthentication.framework/LocalAuthentication",
        "/System/Library/Frameworks/ServiceManagement.framework/ServiceManagement",
        "/System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration",
        "/usr/lib/libicucore.A.dylib",
        "/usr/lib/libsqlite3.dylib",
        "/usr/lib/libz.1.dylib",
    };
    for (const char* fw : kSysFrameworks) ::ftlc_objc::dlopen(fw, 1);

    // Load any embedded *.framework bundles from Contents/Frameworks/ relative to the executable
    using GetExePathFn = int (*)(char*, std::uint32_t*);
    auto get_exe = reinterpret_cast<GetExePathFn>(::ftlc_objc::dlsym_default("_NSGetExecutablePath"));
    if (get_exe) {
        char buf[4096];
        std::uint32_t sz = sizeof(buf);
        if (get_exe(buf, &sz) == 0) {
            std::string ep(buf);
            auto s1 = ep.rfind('/');
            auto s2 = (s1 != std::string::npos && s1 > 0) ? ep.rfind('/', s1 - 1) : std::string::npos;
            if (s2 != std::string::npos) {
                std::string fw_dir = ep.substr(0, s2) + "/Frameworks";
                if (DIR* d = ::opendir(fw_dir.c_str())) {
                    while (struct dirent* ent = ::readdir(d)) {
                        std::string nm(ent->d_name);
                        if (nm.size() > 10 && nm.ends_with(".framework")) {
                            std::string stem = nm.substr(0, nm.size() - 10);
                            std::string bin = fw_dir + "/" + nm + "/" + stem;
                            ::ftlc_objc::dlopen(bin.c_str(), 1);
                        }
                    }
                    ::closedir(d);
                }
            }
        }
    }
    if (__ftl_obj_inits_bounds[0] > 1 && __ftl_obj_inits_bounds[1] > __ftl_obj_inits_bounds[0]) {
        auto* p = reinterpret_cast<void (**)(void)>(__ftl_obj_inits_bounds[0]);
        auto* e = reinterpret_cast<void (**)(void)>(__ftl_obj_inits_bounds[1]);
        while (p < e) {
            if (*p) (*p)();
            ++p;
        }
    }
    return 1;
}
static const int __ftlc_preload_macos_fws = preload_macos_frameworks();
}  // namespace

extern "C" {

int bootstrap_parent(unsigned int bp, unsigned int* parent_port) {
    using Fn = int (*)(unsigned int, unsigned int*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("bootstrap_parent"));
    return fn ? fn(bp, parent_port) : -1;
}

int bootstrap_look_up(unsigned int bp, const char* service_name, unsigned int* sp) {
    using Fn = int (*)(unsigned int, const char*, unsigned int*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("bootstrap_look_up"));
    return fn ? fn(bp, service_name, sp) : -1;
}

int bootstrap_check_in(unsigned int bp, const char* service_name, unsigned int* sp) {
    using Fn = int (*)(unsigned int, const char*, unsigned int*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("bootstrap_check_in"));
    return fn ? fn(bp, service_name, sp) : -1;
}

int bootstrap_register(unsigned int bp, char* service_name, unsigned int sp) {
    using Fn = int (*)(unsigned int, char*, unsigned int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("bootstrap_register"));
    return fn ? fn(bp, service_name, sp) : -1;
}

int mach_port_mod_refs(unsigned int task, unsigned int name, unsigned int right, int delta) {
    using Fn = int (*)(unsigned int, unsigned int, unsigned int, int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("mach_port_mod_refs"));
    return fn ? fn(task, name, right, delta) : -1;
}

int task_set_bootstrap_port(unsigned int task, unsigned int bp) {
    using Fn = int (*)(unsigned int, unsigned int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("task_set_bootstrap_port"));
    return fn ? fn(task, bp) : -1;
}

int task_set_special_port(unsigned int task, int which_port, unsigned int special_port) {
    using Fn = int (*)(unsigned int, int, unsigned int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("task_set_special_port"));
    return fn ? fn(task, which_port, special_port) : -1;
}

[[noreturn]] void __assert_rtn(const char* func, const char* file, int line, const char* expr) {
    using Fn = void (*)(const char*, const char*, int, const char*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("__assert_rtn"));
    if (fn) fn(func, file, line, expr);
    std::abort();
}

char* fgetln(void* stream, std::size_t* len) {
    using Fn = char* (*)(void*, std::size_t*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("fgetln"));
    return fn ? fn(stream, len) : nullptr;
}

int getpeereid(int fildes, unsigned int* euid, unsigned int* egid) {
    using Fn = int (*)(int, unsigned int*, unsigned int*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("getpeereid"));
    return fn ? fn(fildes, euid, egid) : -1;
}

int forkpty(int* amaster, char* name, struct termios* termp, struct winsize* winp) {
    using Fn = int (*)(int*, char*, struct termios*, struct winsize*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("forkpty"));
    return fn ? fn(amaster, name, termp, winp) : -1;
}

int openpty(int* amaster, int* aslave, char* name, struct termios* termp, struct winsize* winp) {
    using Fn = int (*)(int*, int*, char*, struct termios*, struct winsize*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("openpty"));
    return fn ? fn(amaster, aslave, name, termp, winp) : -1;
}

void* reallocf(void* ptr, std::size_t size) {
    using Fn = void* (*)(void*, std::size_t);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("reallocf"));
    return fn ? fn(ptr, size) : nullptr;
}

std::uint64_t clock_gettime_nsec_np(int clock_id) {
    using Fn = std::uint64_t (*)(int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("clock_gettime_nsec_np"));
    return fn ? fn(clock_id) : 0;
}

int mkstemps(char* path, int slen) {
    using Fn = int (*)(char*, int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("mkstemps"));
    return fn ? fn(path, slen) : -1;
}

int renameat(int fromfd, const char* from, int tofd, const char* to) {
    using Fn = int (*)(int, const char*, int, const char*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("renameat"));
    return fn ? fn(fromfd, from, tofd, to) : -1;
}

int renamex_np(const char* from, const char* to, unsigned int flags) {
    using Fn = int (*)(const char*, const char*, unsigned int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("renamex_np"));
    return fn ? fn(from, to, flags) : -1;
}

int posix_spawnattr_init(void** attr) {
    using Fn = int (*)(void**);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("posix_spawnattr_init"));
    return fn ? fn(attr) : -1;
}

int posix_spawnattr_destroy(void** attr) {
    using Fn = int (*)(void**);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("posix_spawnattr_destroy"));
    return fn ? fn(attr) : -1;
}

int posix_spawnattr_setflags(void** attr, short flags) {
    using Fn = int (*)(void**, short);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("posix_spawnattr_setflags"));
    return fn ? fn(attr, flags) : -1;
}

int posix_spawn_file_actions_init(void** fa) {
    using Fn = int (*)(void**);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("posix_spawn_file_actions_init"));
    return fn ? fn(fa) : -1;
}

int posix_spawn_file_actions_destroy(void** fa) {
    using Fn = int (*)(void**);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("posix_spawn_file_actions_destroy"));
    return fn ? fn(fa) : -1;
}

ssize_t getxattr(const char* path, const char* name, void* value, std::size_t size, unsigned int position, int options) {
    using Fn = ssize_t (*)(const char*, const char*, void*, std::size_t, unsigned int, int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("getxattr"));
    return fn ? fn(path, name, value, size, position, options) : -1;
}

int CGSDefaultConnectionForThread(void) {
    using Fn = int (*)(void);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("CGSDefaultConnectionForThread"));
    return fn ? fn() : 0;
}

void CGContextSetFontSmoothingStyle(void* ctx, int style) {
    using Fn = void (*)(void*, int);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("CGContextSetFontSmoothingStyle"));
    if (fn) fn(ctx, style);
}

int CGContextGetFontSmoothingStyle(void* ctx) {
    using Fn = int (*)(void*);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("CGContextGetFontSmoothingStyle"));
    return fn ? fn(ctx) : 0;
}

const void* SecTranslocateCreateOriginalPathForURL(const void* translocatedPath, void** error) {
    using Fn = const void* (*)(const void*, void**);
    static auto fn = reinterpret_cast<Fn>(::ftlc_objc::dlsym_default("SecTranslocateCreateOriginalPathForURL"));
    return fn ? fn(translocatedPath, error) : nullptr;
}

// libicucore.A.dylib regex / Unicode C++ linkage shims (for Obj-C TUs declaring them without extern "C")
const char* u_errorName(int status) {
    using Fn = const char* (*)(int);
    static auto fn = reinterpret_cast<Fn>(icu_sym("u_errorName"));
    return fn ? fn(status) : "";
}

int u_strlen(const unsigned short* s) {
    using Fn = int (*)(const unsigned short*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("u_strlen"));
    return fn ? fn(s) : 0;
}

uregex* uregex_open(const unsigned short* pattern, int patternLength, unsigned int flags, UParseError* parseError, int* status) {
    using Fn = uregex* (*)(const unsigned short*, int, unsigned int, UParseError*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_open"));
    return fn ? fn(pattern, patternLength, flags, parseError, status) : nullptr;
}

void uregex_close(uregex* regexp) {
    using Fn = void (*)(uregex*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_close"));
    if (fn) fn(regexp);
}

uregex* uregex_clone(const uregex* regexp, int* status) {
    using Fn = uregex* (*)(const uregex*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_clone"));
    return fn ? fn(regexp, status) : nullptr;
}

void uregex_setText(uregex* regexp, const unsigned short* text, int textLength, int* status) {
    using Fn = void (*)(uregex*, const unsigned short*, int, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_setText"));
    if (fn) fn(regexp, text, textLength, status);
}

void uregex_reset(uregex* regexp, int index, int* status) {
    using Fn = void (*)(uregex*, int, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_reset"));
    if (fn) fn(regexp, index, status);
}

signed char uregex_find(uregex* regexp, int startIndex, int* status) {
    using Fn = signed char (*)(uregex*, int, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_find"));
    return fn ? fn(regexp, startIndex, status) : 0;
}

signed char uregex_findNext(uregex* regexp, int* status) {
    using Fn = signed char (*)(uregex*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_findNext"));
    return fn ? fn(regexp, status) : 0;
}

int uregex_start(uregex* regexp, int groupNum, int* status) {
    using Fn = int (*)(uregex*, int, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_start"));
    return fn ? fn(regexp, groupNum, status) : -1;
}

int uregex_end(uregex* regexp, int groupNum, int* status) {
    using Fn = int (*)(uregex*, int, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_end"));
    return fn ? fn(regexp, groupNum, status) : -1;
}

int uregex_groupCount(uregex* regexp, int* status) {
    using Fn = int (*)(uregex*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_groupCount"));
    return fn ? fn(regexp, status) : 0;
}

int uregex_appendReplacement(uregex* regexp, const unsigned short* replacementText, int replacementLength, unsigned short** destBuf, int* destCapacity, int* status) {
    using Fn = int (*)(uregex*, const unsigned short*, int, unsigned short**, int*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_appendReplacement"));
    return fn ? fn(regexp, replacementText, replacementLength, destBuf, destCapacity, status) : 0;
}

int uregex_appendTail(uregex* regexp, unsigned short** destBuf, int* destCapacity, int* status) {
    using Fn = int (*)(uregex*, unsigned short**, int*, int*);
    static auto fn = reinterpret_cast<Fn>(icu_sym("uregex_appendTail"));
    return fn ? fn(regexp, destBuf, destCapacity, status) : 0;
}

bool* ftlc_objc_in_varargs_flag() {
    static thread_local bool f = false;
    return &f;
}

void** ftlc_objc_synth_super_ceil() {
    static thread_local void* c = nullptr;
    return &c;
}

void* ftlc_objc_synth_prop_table() {
    static ::ftlc_objc::SynthPropTable t{};
    return &t;
}

void* ftlc_objc_assign_assoc_store() {
    static ::ftlc_objc::detail::AssignAssocStore* s = new ::ftlc_objc::detail::AssignAssocStore();
    return s;
}

void** ftlc_qsort_b_tls() {
    static thread_local void* fn = nullptr;
    return &fn;
}
}  // extern "C"
