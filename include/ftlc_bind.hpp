#pragma once
#ifndef FTLC_BIND_HPP
#define FTLC_BIND_HPP

#include <cstdint>

// Magic sentinel embedded in __DATA,__data so ftlc-bind can discover import
// slots without relying on debug symbols or Mach-O symbol table entries.
// Every slot field MUST be non-zero initialized (e.g. sentinel value 1) so
// FTLC places it in __DATA,__data rather than zero-filled __DATA,__bss.

namespace ftlc_bind {

inline constexpr std::uint64_t kMagic0 = 0x444E4942434C5446ULL;  // "FTLCBIND"
inline constexpr std::uint64_t kMagic1 = 0x00000001314F484DULL;  // "MHO1\x01\x00\x00\x00"

struct ImportSlot {
    volatile std::uint64_t magic0;
    volatile std::uint64_t magic1;
    volatile std::uint64_t reserved;   // 0
    volatile std::uint64_t target;     // initialized to 1ULL, overwritten by dyld
    char dylib[128];                   // NUL-terminated path, e.g. "/usr/lib/libSystem.B.dylib"
    char symbol[128];                  // NUL-terminated Mach-O symbol, e.g. "_dlopen"
};

static_assert(sizeof(ImportSlot) == 288, "ImportSlot ABI size mismatch");

}  // namespace ftlc_bind

#define FTLC_IMPORT_SLOT(var_name, dylib_path, mach_symbol) \
    [[gnu::used]] alignas(8) ::ftlc_bind::ImportSlot var_name { \
        ::ftlc_bind::kMagic0,                               \
        ::ftlc_bind::kMagic1,                               \
        0ULL,                                               \
        1ULL,                                               \
        dylib_path,                                         \
        mach_symbol,                                        \
    }

// Direct dyld-bound framework function wrapper (inline deduplicates the slot).
#define FTLC_FW_FN(fn_name, dylib_path, mach_symbol, Ret, ...)           \
    namespace ftlc_fw_slots {                                            \
    inline FTLC_IMPORT_SLOT(fn_name##_slot, dylib_path, mach_symbol);    \
    }                                                                    \
    template <typename... FtArgs>                                        \
    inline Ret fn_name(FtArgs... ft_args) {                              \
        using FnPtr = Ret (*)(__VA_ARGS__);                              \
        return reinterpret_cast<FnPtr>(                                  \
            static_cast<std::uintptr_t>(                                 \
                ftlc_fw_slots::fn_name##_slot.target))(ft_args...);      \
    }

// Direct-call stub for framework functions (bypasses FTLC's 5-int-arg indirect
// call trampoline). ftlc-bind locates the 64-bit magic marker and rewrites the
// stub entry to: adrp x16, slot.target@PAGE; ldr x16, [x16, slot.target@PAGEOFF]; br x16.
#define FTLC_FW_STUB(fn_name, dylib_path, mach_symbol, Ret, ...)         \
    namespace ftlc_fw_slots {                                            \
    inline FTLC_IMPORT_SLOT(fn_name##_slot, dylib_path, mach_symbol);    \
    }                                                                    \
    [[gnu::noinline]] inline Ret fn_name(__VA_ARGS__) {                  \
        volatile std::uint64_t _ftlc_s0 = 0x53545542434C5446ULL;         \
        volatile std::uint64_t _ftlc_s1 =                                \
            ftlc_fw_slots::fn_name##_slot.target;                        \
        (void)(_ftlc_s0 ^ _ftlc_s1);                                     \
        return static_cast<Ret>(0);                                      \
    }

// Direct dyld-bound framework data global (e.g. kCGImageSourceShouldCacheImmediately).
#define FTLC_FW_DATA(var_name, dylib_path, mach_symbol, Type)            \
    namespace ftlc_fw_slots {                                            \
    inline FTLC_IMPORT_SLOT(var_name##_slot, dylib_path, mach_symbol);   \
    }                                                                    \
    inline const Type& var_name() {                                      \
        return *reinterpret_cast<const Type*>(                           \
            static_cast<std::uintptr_t>(                                 \
                ftlc_fw_slots::var_name##_slot.target));                 \
    }

// Returns the real arm64 native code address of a callback function (bypassing
// FTLC's function-table index representation) for passing to libdispatch, Obj-C
// blocks, XPC, signal/atexit, etc. ftlc-bind locates 0x424354414E434C54ULL and
// the subsequent `bl <target>`, rewriting the getter entry to PC-relative:
//   adrp x0, target@PAGE; add x0, x0, #target@PAGEOFF; ret.
#define FTLC_NATIVE_PTR_1(getter_name, fn)                               \
    [[gnu::noinline]] inline void* getter_name() {                       \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        if (_ftlc_cb == 1ULL) fn(reinterpret_cast<void*>(0x1000ULL));    \
        if (_ftlc_cb == 2ULL) fn(reinterpret_cast<void*>(0x2000ULL));    \
        return nullptr;                                                  \
    }

#define FTLC_NATIVE_PTR_2(getter_name, fn)                               \
    [[gnu::noinline]] inline void* getter_name() {                       \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        if (_ftlc_cb == 1ULL)                                            \
            fn(reinterpret_cast<void*>(0x1000ULL),                       \
               reinterpret_cast<void*>(0x1008ULL));                      \
        if (_ftlc_cb == 2ULL)                                            \
            fn(reinterpret_cast<void*>(0x2000ULL),                       \
               reinterpret_cast<void*>(0x2008ULL));                      \
        return nullptr;                                                  \
    }

#define FTLC_NATIVE_PTR_CALL(getter_name, ...)                           \
    __attribute__((noinline)) static void* getter_name() {               \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        std::uint64_t _v = _ftlc_cb;                                     \
        volatile std::uint64_t _ftlc_sink = 0;                           \
        if (_v == 1ULL) { _ftlc_sink = (std::uint64_t)(__VA_ARGS__); }   \
        if (_v == 2ULL) { _ftlc_sink = (std::uint64_t)(__VA_ARGS__); }   \
        (void)_ftlc_sink;                                                \
        return nullptr;                                                  \
    }

#define FTLC_NATIVE_PTR_VOID_CALL(getter_name, ...)                      \
    __attribute__((noinline)) static void* getter_name() {               \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        std::uint64_t _v = _ftlc_cb;                                     \
        if (_v == 1ULL) { __VA_ARGS__; }                                 \
        if (_v == 2ULL) { __VA_ARGS__; }                                 \
        return nullptr;                                                  \
    }

#define FTLC_NATIVE_PTR_INLINE_CALL(getter_name, ...)                    \
    [[gnu::noinline]] inline void* getter_name() {                       \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        std::uint64_t _v = _ftlc_cb;                                     \
        volatile std::uint64_t _ftlc_sink = 0;                           \
        if (_v == 1ULL) { _ftlc_sink = (std::uint64_t)(__VA_ARGS__); }   \
        if (_v == 2ULL) { _ftlc_sink = (std::uint64_t)(__VA_ARGS__); }   \
        (void)_ftlc_sink;                                                \
        return nullptr;                                                  \
    }

#define FTLC_NATIVE_PTR_INLINE_VOID_CALL(getter_name, ...)               \
    [[gnu::noinline]] inline void* getter_name() {                       \
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;         \
        std::uint64_t _v = _ftlc_cb;                                     \
        if (_v == 1ULL) { __VA_ARGS__; }                                 \
        if (_v == 2ULL) { __VA_ARGS__; }                                 \
        return nullptr;                                                  \
    }

#endif  // FTLC_BIND_HPP
