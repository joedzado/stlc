#pragma once
#ifndef FTLC_OBJC_HPP
#define FTLC_OBJC_HPP

#include "ftlc_bind.hpp"

#include <cstddef>
#include <cstdint>

// Minimal Objective-C runtime bridge for FTLC on arm64 macOS.
// Declares real dyld-bound slots for libobjc.A.dylib, CoreFoundation, and libSystem
// dlopen/dlsym, patched after compilation by `ftlc-bind` + `codesign -s - -f`.

namespace ftlc_objc {

using id = void*;
using Class = void*;
using SEL = void*;
using Protocol = void*;

namespace detail {

inline FTLC_IMPORT_SLOT(slot_dlopen, "/usr/lib/libSystem.B.dylib", "_dlopen");
inline FTLC_IMPORT_SLOT(slot_dlsym, "/usr/lib/libSystem.B.dylib", "_dlsym");
inline FTLC_IMPORT_SLOT(slot_dlerror, "/usr/lib/libSystem.B.dylib", "_dlerror");
inline FTLC_IMPORT_SLOT(slot_objc_getClass, "/usr/lib/libobjc.A.dylib", "_objc_getClass");
inline FTLC_IMPORT_SLOT(slot_objc_getProtocol, "/usr/lib/libobjc.A.dylib", "_objc_getProtocol");
inline FTLC_IMPORT_SLOT(slot_sel_registerName, "/usr/lib/libobjc.A.dylib", "_sel_registerName");
inline FTLC_IMPORT_SLOT(slot_objc_msgSend, "/usr/lib/libobjc.A.dylib", "_objc_msgSend");
inline FTLC_IMPORT_SLOT(slot_pool_push, "/usr/lib/libobjc.A.dylib", "_objc_autoreleasePoolPush");
inline FTLC_IMPORT_SLOT(slot_pool_pop, "/usr/lib/libobjc.A.dylib", "_objc_autoreleasePoolPop");
inline FTLC_IMPORT_SLOT(slot_objc_retain, "/usr/lib/libobjc.A.dylib", "_objc_retain");
inline FTLC_IMPORT_SLOT(slot_objc_release, "/usr/lib/libobjc.A.dylib", "_objc_release");
inline FTLC_IMPORT_SLOT(slot_objc_autorelease, "/usr/lib/libobjc.A.dylib", "_objc_autorelease");
inline FTLC_IMPORT_SLOT(slot_objc_allocateClassPair, "/usr/lib/libobjc.A.dylib", "_objc_allocateClassPair");
inline FTLC_IMPORT_SLOT(slot_objc_registerClassPair, "/usr/lib/libobjc.A.dylib", "_objc_registerClassPair");
inline FTLC_IMPORT_SLOT(slot_class_addMethod, "/usr/lib/libobjc.A.dylib", "_class_addMethod");
inline FTLC_IMPORT_SLOT(slot_object_getClass, "/usr/lib/libobjc.A.dylib", "_object_getClass");
inline FTLC_IMPORT_SLOT(slot_cfstr_create,
                        "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
                        "_CFStringCreateWithCString");

inline void ensure_foundation() {
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        auto fn = reinterpret_cast<void* (*)(const char*, int)>(static_cast<std::uintptr_t>(slot_dlopen.target));
        fn("/System/Library/Frameworks/Foundation.framework/Foundation", 1);
    }
}

}  // namespace detail

inline void* dlopen(const char* path, int mode) {
    auto fn = reinterpret_cast<void* (*)(const char*, int)>(static_cast<std::uintptr_t>(detail::slot_dlopen.target));
    return fn(path, mode);
}

inline void* dlsym(void* handle, const char* symbol) {
    auto fn = reinterpret_cast<void* (*)(void*, const char*)>(static_cast<std::uintptr_t>(detail::slot_dlsym.target));
    return fn(handle, symbol);
}

inline const char* dlerror() {
    auto fn = reinterpret_cast<const char* (*)()>(static_cast<std::uintptr_t>(detail::slot_dlerror.target));
    return fn();
}

inline Class get_class(const char* name) {
    auto fn = reinterpret_cast<Class (*)(const char*)>(static_cast<std::uintptr_t>(detail::slot_objc_getClass.target));
    Class c = fn(name);
    if (!c) {
        detail::ensure_foundation();
        c = fn(name);
    }
    return c;
}

inline Protocol get_protocol(const char* name) {
    auto fn = reinterpret_cast<Protocol (*)(const char*)>(static_cast<std::uintptr_t>(detail::slot_objc_getProtocol.target));
    return fn(name);
}

inline SEL sel(const char* name) {
    auto fn = reinterpret_cast<SEL (*)(const char*)>(static_cast<std::uintptr_t>(detail::slot_sel_registerName.target));
    return fn(name);
}

template <typename Ret = id, typename... Args>
inline Ret msg_send(id receiver, SEL selector, Args... args) {
    auto fn = reinterpret_cast<Ret (*)(id, SEL, Args...)>(static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
    return fn(receiver, selector, args...);
}

inline std::uint64_t va_slot(id v) { return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(v)); }
inline std::uint64_t va_slot(const char* v) { return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(v)); }
inline std::uint64_t va_slot(long v) { return static_cast<std::uint64_t>(v); }
inline std::uint64_t va_slot(unsigned long v) { return static_cast<std::uint64_t>(v); }
inline std::uint64_t va_slot(int v) { return static_cast<std::uint64_t>(static_cast<long>(v)); }
inline std::uint64_t va_slot(unsigned int v) { return static_cast<std::uint64_t>(v); }
inline std::uint64_t va_slot(double v) {
    std::uint64_t bits = 0;
    __builtin_memcpy(&bits, &v, sizeof(bits));
    return bits;
}

template <typename Ret = id, typename Fixed, typename... Args>
inline Ret msg_send_varargs(id receiver, SEL selector, Fixed fixed, Args... args) {
    (void)selector;
    std::uint64_t slots[sizeof...(Args) > 0 ? sizeof...(Args) : 1] = { va_slot(args)... };
    id alloced = msg_send<id>(receiver, sel("alloc"));
    return msg_send<Ret>(alloced, sel("initWithFormat:arguments:"), fixed, reinterpret_cast<char*>(slots));
}

inline id _objc_retain(id obj) {
    auto fn = reinterpret_cast<id (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_retain.target));
    return fn(obj);
}

inline void _objc_release(id obj) {
    auto fn = reinterpret_cast<void (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_release.target));
    fn(obj);
}

inline id _objc_autorelease(id obj) {
    auto fn = reinterpret_cast<id (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_autorelease.target));
    return fn(obj);
}

inline Class allocate_class(const char* name, const char* super_name = "NSObject") {
    if (get_class(name)) return nullptr;
    Class super_cls = get_class(super_name);
    auto fn = reinterpret_cast<Class (*)(Class, const char*, std::size_t)>(
        static_cast<std::uintptr_t>(detail::slot_objc_allocateClassPair.target));
    return fn(super_cls, name, 0);
}

inline void register_class(Class cls) {
    if (!cls) return;
    auto fn = reinterpret_cast<void (*)(Class)>(
        static_cast<std::uintptr_t>(detail::slot_objc_registerClassPair.target));
    fn(cls);
}

inline Class object_get_class(id obj) {
    auto fn = reinterpret_cast<Class (*)(id)>(
        static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
    return fn(obj);
}

inline bool add_method(Class cls, const char* sel_name, void* imp, const char* types = "@@:") {
    if (!cls || !imp) return false;
    auto fn = reinterpret_cast<signed char (*)(Class, SEL, void*, const char*)>(
        static_cast<std::uintptr_t>(detail::slot_class_addMethod.target));
    return fn(cls, sel(sel_name), imp, types) != 0;
}

inline bool add_class_method(Class cls, const char* sel_name, void* imp, const char* types = "@@:") {
    if (!cls || !imp) return false;
    Class meta = object_get_class(cls);
    return add_method(meta, sel_name, imp, types);
}

template <typename T, typename U>
inline T bridge_cast(U val) {
    return (T)(val);
}

template <typename T, typename U>
inline T bridge_retained_cast(U val) {
    _objc_retain((id)(val));
    return (T)(val);
}

template <typename T, typename U>
inline T bridge_transfer_cast(U val) {
    return (T)(_objc_autorelease((id)(val)));
}

inline const void* cfstr(const char* s) {
    constexpr std::uint32_t kUTF8 = 0x08000100U;
    auto fn = reinterpret_cast<const void* (*)(const void*, const char*, std::uint32_t)>(
        static_cast<std::uintptr_t>(detail::slot_cfstr_create.target));
    return fn(nullptr, s, kUTF8);
}

struct AutoreleasePool {
    void* token;
    AutoreleasePool() {
        auto fn = reinterpret_cast<void* (*)()>(static_cast<std::uintptr_t>(detail::slot_pool_push.target));
        token = fn();
    }
    ~AutoreleasePool() {
        auto fn = reinterpret_cast<void (*)(void*)>(static_cast<std::uintptr_t>(detail::slot_pool_pop.target));
        fn(token);
    }
    AutoreleasePool(const AutoreleasePool&) = delete;
    AutoreleasePool& operator=(const AutoreleasePool&) = delete;
};

inline id ns_string(const char* s) {
    static Class cls = get_class("NSString");
    static SEL s_utf8 = sel("stringWithUTF8String:");
    return msg_send<id>(cls, s_utf8, s);
}

inline id ns_number(bool v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithBool:");
    return msg_send<id>(cls, s_fn, static_cast<signed char>(v ? 1 : 0));
}

inline id ns_number(char v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithChar:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(int v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithInt:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(unsigned int v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithUnsignedInt:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(long v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithLong:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(unsigned long v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithUnsignedLong:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(long long v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithLongLong:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(unsigned long long v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithUnsignedLongLong:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(float v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithFloat:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(double v) {
    static Class cls = get_class("NSNumber");
    static SEL s_fn = sel("numberWithDouble:");
    return msg_send<id>(cls, s_fn, v);
}

inline id ns_number(const char* v) {
    return ns_string(v);
}

inline id ns_array() {
    static Class cls = get_class("NSArray");
    static SEL s_fn = sel("array");
    return msg_send<id>(cls, s_fn);
}

template <typename... Args>
inline id ns_array(Args... args) {
    static Class cls = get_class("NSArray");
    static SEL s_fn = sel("arrayWithObjects:count:");
    id objs[] = { (id)(args)... };
    return msg_send<id>(cls, s_fn, static_cast<const id*>(objs), static_cast<unsigned long>(sizeof...(Args)));
}

inline id ns_dict() {
    static Class cls = get_class("NSDictionary");
    static SEL s_fn = sel("dictionary");
    return msg_send<id>(cls, s_fn);
}

template <typename... Args>
inline id ns_dict(Args... args) {
    static_assert(sizeof...(Args) % 2 == 0, "ns_dict requires key-value pairs");
    static Class cls = get_class("NSDictionary");
    static SEL s_fn = sel("dictionaryWithObjects:forKeys:count:");
    constexpr std::size_t n = sizeof...(Args) / 2;
    id flat[] = { (id)(args)... };
    id keys[n];
    id vals[n];
    for (std::size_t i = 0; i < n; ++i) {
        keys[i] = flat[i * 2];
        vals[i] = flat[i * 2 + 1];
    }
    return msg_send<id>(cls, s_fn, static_cast<const id*>(vals), static_cast<const id*>(keys), static_cast<unsigned long>(n));
}

}  // namespace ftlc_objc

// Cached function-local Class / SEL lookups (avoid hitting libobjc hash tables in hot loops).
#define FTLC_CLASS(name_literal)                                 \
    ([]() -> ::ftlc_objc::Class {                                \
        static ::ftlc_objc::Class cached =                       \
            ::ftlc_objc::get_class(name_literal);                \
        return cached;                                           \
    }())

#define FTLC_SEL(name_literal)                                   \
    ([]() -> ::ftlc_objc::SEL {                                  \
        static ::ftlc_objc::SEL cached =                         \
            ::ftlc_objc::sel(name_literal);                      \
        return cached;                                           \
    }())

#endif  // FTLC_OBJC_HPP
