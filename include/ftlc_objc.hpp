#pragma once
#ifndef FTLC_OBJC_HPP
#define FTLC_OBJC_HPP

#include "ftlc_bind.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>

// Minimal Objective-C runtime bridge for FTLC on arm64 macOS.
// Declares real dyld-bound slots for libobjc.A.dylib, CoreFoundation, and libSystem
// dlopen/dlsym, patched after compilation by `ftlc-bind` + `codesign -s - -f`.

namespace ftlc_objc {

using id = void*;
using Class = void*;
using SEL = void*;
using Protocol = void*;

// C-compatible void* return wrapper for raw-buffer Obj-C methods (e.g. -[NSData bytes], mutableBytes)
struct AnyVoidPtr {
    void* ptr = nullptr;
    AnyVoidPtr() = default;
    AnyVoidPtr(std::nullptr_t) : ptr(nullptr) {}
    template <typename T>
    AnyVoidPtr(T* p) : ptr(const_cast<void*>(static_cast<const void*>(p))) {}
    operator void*() const { return ptr; }
    operator const void*() const { return ptr; }
    template <typename T>
    operator T*() const { return reinterpret_cast<T*>(ptr); }
    explicit operator bool() const { return ptr != nullptr; }
    bool operator==(std::nullptr_t) const { return ptr == nullptr; }
    bool operator!=(std::nullptr_t) const { return ptr != nullptr; }
    AnyVoidPtr operator+(std::ptrdiff_t n) const { return static_cast<char*>(ptr) + n; }
    AnyVoidPtr operator-(std::ptrdiff_t n) const { return static_cast<char*>(ptr) - n; }
    int operator[](std::ptrdiff_t i) const { return ptr ? static_cast<const int*>(ptr)[i] : 0; }
};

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
inline FTLC_IMPORT_SLOT(slot_class_replaceMethod, "/usr/lib/libobjc.A.dylib", "_class_replaceMethod");
inline FTLC_IMPORT_SLOT(slot_class_addIvar, "/usr/lib/libobjc.A.dylib", "_class_addIvar");
inline FTLC_IMPORT_SLOT(slot_class_getInstanceVariable, "/usr/lib/libobjc.A.dylib", "_class_getInstanceVariable");
inline FTLC_IMPORT_SLOT(slot_ivar_getOffset, "/usr/lib/libobjc.A.dylib", "_ivar_getOffset");
inline FTLC_IMPORT_SLOT(slot_object_getClass, "/usr/lib/libobjc.A.dylib", "_object_getClass");
inline FTLC_IMPORT_SLOT(slot_class_isMetaClass, "/usr/lib/libobjc.A.dylib", "_class_isMetaClass");
inline FTLC_IMPORT_SLOT(slot_objc_msgSendSuper2, "/usr/lib/libobjc.A.dylib", "_objc_msgSendSuper2");
inline FTLC_IMPORT_SLOT(slot_objc_setAssociatedObject, "/usr/lib/libobjc.A.dylib", "_objc_setAssociatedObject");
inline FTLC_IMPORT_SLOT(slot_objc_getAssociatedObject, "/usr/lib/libobjc.A.dylib", "_objc_getAssociatedObject");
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

inline void* dlsym_default(const char* symbol) {
    void* const kRtldDefault = reinterpret_cast<void*>(static_cast<std::intptr_t>(-2));
    return dlsym(kRtldDefault, symbol);
}

inline void* load_framework(const char* path) {
    return dlopen(path, 1 | 8);  // RTLD_LAZY | RTLD_GLOBAL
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
    Protocol p = fn(name);
    if (!p && name) {
        static auto alloc_p = reinterpret_cast<Protocol (*)(const char*)>(dlsym_default("objc_allocateProtocol"));
        static auto reg_p = reinterpret_cast<void (*)(Protocol)>(dlsym_default("objc_registerProtocol"));
        if (alloc_p && reg_p) {
            p = alloc_p(name);
            if (p) reg_p(p);
        }
    }
    return p;
}

inline SEL sel(const char* name) {
    auto fn = reinterpret_cast<SEL (*)(const char*)>(static_cast<std::uintptr_t>(detail::slot_sel_registerName.target));
    return fn(name);
}

inline SEL register_sel(const char* name) {
    return sel(name);
}

inline const char* sel_name(SEL s) {
    if (!s) return "";
    static auto fn = reinterpret_cast<const char* (*)(SEL)>(dlsym_default("sel_getName"));
    return fn ? fn(s) : "";
}

struct objc_super {
    id receiver;
    Class super_class;
};

template <typename Ret = id, typename... Args>
inline Ret msg_send_super(id receiver, Class current_cls, SEL selector, Args... args) {
    if (receiver && current_cls) {
        auto ogc = reinterpret_cast<Class (*)(id)>(static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
        auto is_meta = reinterpret_cast<bool (*)(Class)>(static_cast<std::uintptr_t>(detail::slot_class_isMetaClass.target));
        if (is_meta(ogc(receiver))) {
            current_cls = ogc(reinterpret_cast<id>(current_cls));
        }
    }
    objc_super sup{receiver, current_cls};
    auto fn = reinterpret_cast<Ret (*)(objc_super*, SEL, Args...)>(
        static_cast<std::uintptr_t>(detail::slot_objc_msgSendSuper2.target));
    return fn(&sup, selector, args...);
}

inline void set_associated_object(id obj, const void* key, id value, std::uintptr_t policy = 0) {
    auto fn = reinterpret_cast<void (*)(id, const void*, id, std::uintptr_t)>(
        static_cast<std::uintptr_t>(detail::slot_objc_setAssociatedObject.target));
    fn(obj, key, value, policy);
}

inline id get_associated_object(id obj, const void* key) {
    auto fn = reinterpret_cast<id (*)(id, const void*)>(
        static_cast<std::uintptr_t>(detail::slot_objc_getAssociatedObject.target));
    return fn(obj, key);
}

// Apple Objective-C Block ABI (arm64 macOS)
struct BlockDescriptor {
    unsigned long reserved;
    unsigned long size;
};

struct BlockHeader {
    void* isa;
    int flags;
    int reserved;
    void* invoke;
    const BlockDescriptor* descriptor;
};

template <typename Fn>
struct HeapBlock {
    BlockHeader hdr;
    Fn fn;
};

inline void* block_isa_stack() {
    static void* isa = dlsym_default("_NSConcreteStackBlock");
    return isa;
}

inline void* block_copy(void* b) {
    static auto fn = reinterpret_cast<void* (*)(const void*)>(dlsym_default("_Block_copy"));
    return fn ? fn(b) : b;
}

template <typename Fn>
inline id make_objc_block(void* native_invoke_ptr, Fn&& fn) {
    using DecayFn = std::decay_t<Fn>;
    static const BlockDescriptor desc{0, sizeof(HeapBlock<DecayFn>)};
    HeapBlock<DecayFn> stack_blk{
        BlockHeader{block_isa_stack(), 0, 0, native_invoke_ptr, &desc},
        std::forward<Fn>(fn),
    };
    return block_copy(&stack_blk);
}

extern "C" __attribute__((noinline)) inline void __ftlc_apple_blk_noop(void*) {}
FTLC_NATIVE_PTR_VOID_CALL(__ftlc_np_apple_blk_noop, __ftlc_apple_blk_noop(reinterpret_cast<void*>(_v)))

inline void* make_apple_noop_block() {
    static const BlockDescriptor desc{0, sizeof(BlockHeader)};
    static void* cached = []() -> void* {
        BlockHeader hdr{block_isa_stack(), 0, 0, __ftlc_np_apple_blk_noop(), &desc};
        return block_copy(&hdr);
    }();
    return cached;
}

inline bool is_local_imp(void* imp) {
    if (!imp) return false;
    struct DlInfoLocal {
        const char* dli_fname;
        void* dli_fbase;
        const char* dli_sname;
        void* dli_saddr;
    };
    static auto dladdr_fn = reinterpret_cast<int (*)(const void*, DlInfoLocal*)>(dlsym_default("dladdr"));
    if (!dladdr_fn) return false;
    static void* self_base = []() -> void* {
        DlInfoLocal info{};
        if (dladdr_fn(reinterpret_cast<const void*>(&detail::slot_objc_msgSend), &info)) return info.dli_fbase;
        return nullptr;
    }();
    if (!self_base) return false;
    DlInfoLocal info{};
    return dladdr_fn(imp, &info) != 0 && info.dli_fbase == self_base;
}

inline void* lookup_imp(id receiver, SEL selector) {
    if (!receiver || !selector) return nullptr;
    static auto get_cls = reinterpret_cast<Class (*)(id)>(
        static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
    static auto get_imp = reinterpret_cast<void* (*)(Class, SEL)>(dlsym_default("class_getMethodImplementation"));
    if (!get_imp) return nullptr;
    Class cls = get_cls(receiver);
    return cls ? get_imp(cls, selector) : nullptr;
}

template <typename Sig>
struct Block;

template <typename T>
struct is_ftlc_block : std::false_type {};
template <typename Sig>
struct is_ftlc_block<Block<Sig>> : std::true_type {};

template <typename M>
struct lambda_sig;
template <typename C, typename R, typename... P>
struct lambda_sig<R (C::*)(P...) const> { using type = R(P...); };
template <typename C, typename R, typename... P>
struct lambda_sig<R (C::*)(P...)> { using type = R(P...); };

template <typename T>
inline auto wrap_msg_arg(T v) {
    using D = std::decay_t<T>;
    if constexpr (!std::is_pointer_v<D> && !std::is_arithmetic_v<D> && !std::is_enum_v<D> &&
                  !std::is_same_v<D, std::nullptr_t> && !std::is_same_v<D, AnyVoidPtr> &&
                  !is_ftlc_block<D>::value &&
                  requires { &D::operator(); }) {
        using Sig = typename lambda_sig<decltype(&D::operator())>::type;
        return Block<Sig>(std::move(v));
    } else {
        return v;
    }
}

template <typename T>
struct MsgArgHolder {
    static constexpr bool is_blk = false;
    T val;
    T abi_arg(bool) const { return val; }
};

template <typename Sig>
struct MsgArgHolder<Block<Sig>> {
    static constexpr bool is_blk = true;
    Block<Sig> val;
    const void* abi_arg(bool is_local) const {
        if (!val) return nullptr;
        return is_local ? static_cast<const void*>(&val) : make_apple_noop_block();
    }
};

template <typename T>
inline auto hold_msg_arg(T v) {
    auto w = wrap_msg_arg(std::move(v));
    return MsgArgHolder<decltype(w)>{std::move(w)};
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_raw(id receiver, SEL selector, Args... args) {
    if constexpr (std::is_same_v<Ret, id>) {
        static SEL s_rop = sel("remoteObjectProxy");
        static SEL s_rope = sel("remoteObjectProxyWithErrorHandler:");
        if (receiver && (selector == s_rop || selector == s_rope)) {
            static Class c_xpc = get_class("NSXPCConnection");
            static SEL s_kind = sel("isKindOfClass:");
            static SEL s_iface = sel("remoteObjectInterface");
            static SEL s_proto = sel("protocol");
            static auto copy_md = reinterpret_cast<void* (*)(Protocol, signed char, signed char, unsigned int*)>(
                dlsym_default("protocol_copyMethodDescriptionList"));
            auto fn_kind = reinterpret_cast<signed char (*)(id, SEL, Class)>(
                static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
            auto fn_id = reinterpret_cast<id (*)(id, SEL)>(
                static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
            if (c_xpc && copy_md && fn_kind(receiver, s_kind, c_xpc)) {
                id iface = fn_id(receiver, s_iface);
                Protocol pr = iface ? fn_id(iface, s_proto) : nullptr;
                unsigned int cnt = 0;
                if (pr) {
                    if (void* lst = copy_md(pr, 1, 1, &cnt)) std::free(lst);
                }
                if (cnt == 0) return nullptr;
            }
        }
    }
    if constexpr (std::is_void_v<Ret> && sizeof...(Args) == 1) {
        static SEL s_add = sel("addObject:");
        if (selector == s_add) {
            auto a0 = std::get<0>(std::tuple<Args...>(args...));
            if constexpr (std::is_pointer_v<std::decay_t<decltype(a0)>> || std::is_same_v<std::decay_t<decltype(a0)>, std::nullptr_t>) {
                if (!a0) return;
            }
        }
    }
    if constexpr (!std::is_void_v<Ret>) {
        if constexpr (sizeof(Ret) > 16) {
            if (!receiver) return Ret{};
            if (void* imp = lookup_imp(receiver, selector); is_local_imp(imp)) {
                Ret ret{};
                auto fn = reinterpret_cast<void (*)(Ret*, id, SEL, Args...)>(imp);
                fn(&ret, receiver, selector, args...);
                return ret;
            }
        }
    }
    auto fn = reinterpret_cast<Ret (*)(id, SEL, Args...)>(static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
    return fn(receiver, selector, args...);
}

template <typename Ret = id, typename... Holders>
inline Ret msg_send_held(id receiver, SEL selector, const Holders&... holders) {
    bool local = true;
    if constexpr ((Holders::is_blk || ...)) {
        local = is_local_imp(lookup_imp(receiver, selector));
    }
    return msg_send_raw<Ret>(receiver, selector, holders.abi_arg(local)...);
}

template <typename Ret = id, typename... Args>
inline Ret msg_send(id receiver, SEL selector, Args... args) {
    return msg_send_held<Ret>(receiver, selector, hold_msg_arg(std::move(args))...);
}

template <typename Ret = id, typename... Args>
inline Ret msg_send(const void* receiver, SEL selector, Args... args) {
    return msg_send<Ret>(const_cast<id>(receiver), selector, args...);
}

inline id ns_value_ptr(const void* p) {
    if (!p) return nullptr;
    static Class cls = get_class("NSValue");
    static SEL s_fn = sel("valueWithPointer:");
    return msg_send<id>(cls, s_fn, p);
}

inline void* unwrap_ns_value_ptr(id obj) {
    if (!obj) return nullptr;
    static Class cls = get_class("NSValue");
    static SEL s_kind = sel("isKindOfClass:");
    static SEL s_ptr = sel("pointerValue");
    if (msg_send<signed char>(obj, s_kind, cls)) {
        return msg_send<void*>(obj, s_ptr);
    }
    return nullptr;
}

// Objective-C Block wrapper bridging C++ lambdas seamlessly to/from Obj-C `id` (NSArray/NSDictionary/userInfo storage)
template <typename Sig>
struct Block;

template <typename R, typename... Args>
struct Block<R(Args...)> {
    std::function<R(Args...)> fn;

    Block() = default;
    Block(std::nullptr_t) : fn(nullptr) {}
    Block(const Block& o) {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) fn = o.fn;
    }
    Block(Block&& o) noexcept {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) fn = std::move(o.fn);
    }
    Block& operator=(const Block& o) {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) fn = o.fn; else fn = nullptr;
        return *this;
    }
    Block& operator=(Block&& o) noexcept {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) fn = std::move(o.fn); else fn = nullptr;
        return *this;
    }
    Block& operator=(std::nullptr_t) { fn = nullptr; return *this; }

    Block(id raw) {
        if (void* p = unwrap_ns_value_ptr(raw)) {
            fn = *reinterpret_cast<std::function<R(Args...)>*>(p);
        }
    }
    Block& operator=(id raw) {
        if (void* p = unwrap_ns_value_ptr(raw)) {
            fn = *reinterpret_cast<std::function<R(Args...)>*>(p);
        } else {
            fn = nullptr;
        }
        return *this;
    }

    template <typename F>
        requires (!std::is_same_v<std::decay_t<F>, Block> &&
                  !std::is_same_v<std::decay_t<F>, id> &&
                  !std::is_same_v<std::decay_t<F>, std::nullptr_t> &&
                  !std::is_pointer_v<std::decay_t<F>>)
    Block(F&& f) {
        if constexpr (std::is_integral_v<std::decay_t<F>>) {
            // Allow `0` / `NULL` (often `0L`) to construct a null block
            fn = nullptr;
        } else if constexpr (std::is_pointer_v<R> && !std::is_const_v<std::remove_pointer_t<R>> &&
                             !std::is_convertible_v<F, std::function<R(Args...)>>) {
            fn = [g = std::forward<F>(f)](Args... a) mutable -> R {
                auto _res = g(std::forward<Args>(a)...);
                if constexpr (std::is_pointer_v<decltype(_res)>) return const_cast<R>(_res);
                else return nullptr;
            };
        } else if constexpr (std::is_convertible_v<F, std::function<R(Args...)>>) {
            fn = std::forward<F>(f);
        } else {
            fn = nullptr;
        }
    }

    operator id() const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        if (!p || !fn) return nullptr;
        return ns_value_ptr(new std::function<R(Args...)>(fn));
    }

    explicit operator bool() const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return p && static_cast<bool>(fn);
    }
    bool operator==(std::nullptr_t) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return !p || !fn;
    }
    bool operator!=(std::nullptr_t) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return p && static_cast<bool>(fn);
    }

    R operator()(Args... args) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        if constexpr (std::is_same_v<R, void>) {
            if (p && fn) fn(args...);
        } else {
            return (p && fn) ? fn(args...) : R{};
        }
    }
    template <typename... UArgs>
        requires (sizeof...(UArgs) == sizeof...(Args) &&
                  (std::is_same_v<std::decay_t<UArgs>, std::nullopt_t> || ...))
    R operator()(UArgs&&... uargs) const {
        auto conv = []<typename Target, typename U>(U&& u) -> Target {
            if constexpr (std::is_same_v<std::decay_t<U>, std::nullopt_t>) {
                if constexpr (std::is_pointer_v<Target>) return nullptr;
                else return Target{};
            } else if constexpr (std::is_convertible_v<U, Target>) {
                return static_cast<Target>(std::forward<U>(u));
            } else if constexpr (std::is_pointer_v<Target>) {
                return nullptr;
            } else {
                return Target{};
            }
        };
        return (*this)(conv.template operator()<Args>(std::forward<UArgs>(uargs))...);
    }
};

template <typename... Args>
inline id invoke_id_block(id raw, Args... args) {
    if (!raw) return nullptr;
    auto& fn = *reinterpret_cast<std::function<id(Args...)>*>(raw);
    return fn ? fn(args...) : nullptr;
}

// Objective-C block message sends (e.g. [block copy], [block autorelease], [block release])
template <typename Ret = id, typename Sig>
inline auto msg_send(const Block<Sig>& block, SEL) {
    if constexpr (std::is_same_v<Ret, void>) {
        return;
    } else {
        return block;
    }
}

template <typename Ret = id, typename Sig>
inline auto msg_send(const std::function<Sig>& block, SEL) {
    if constexpr (std::is_same_v<Ret, void>) {
        return;
    } else if constexpr (std::is_same_v<Ret, std::function<Sig>>) {
        return block;
    } else if constexpr (std::is_same_v<Ret, id>) {
        return block;
    } else {
        return Ret{};
    }
}

// Raw C++ lambda block message sends (e.g. [^{ ... } copy])
template <typename Ret = id, typename F>
    requires (!std::is_pointer_v<std::decay_t<F>> && !std::is_same_v<std::decay_t<F>, AnyVoidPtr> &&
              !std::is_integral_v<std::decay_t<F>> && !std::is_same_v<std::decay_t<F>, std::nullptr_t>)
inline auto msg_send(F&& block, SEL) {
    if constexpr (std::is_same_v<Ret, void>) {
        return;
    } else {
        return std::forward<F>(block);
    }
}

// Objective-C dot-property assignment returns the assigned value (matching Obj-C expression semantics)
template <typename Val>
inline Val prop_set(id receiver, SEL setter, Val val) {
    msg_send<void>(receiver, setter, val);
    return val;
}

// Per-method intrusive registration node so #if-guarded Obj-C methods register conditionally inside the same guard.
struct MethodRegNode {
    bool is_class;
    const char* sel;
    void* imp;
    MethodRegNode* next;
};

inline int register_method_node(MethodRegNode*& head, MethodRegNode& node) {
    node.next = head;
    head = &node;
    return 1;
}

// ABI-exact return-type-deduced message send for Obj-C macros whose selector is a macro parameter.
struct DynamicMsgResult {
    id recv;
    SEL s;
    operator id() const { return msg_send<id>(recv, s); }
    operator bool() const { return msg_send<signed char>(recv, s) != 0; }
    operator signed char() const { return msg_send<signed char>(recv, s); }
    operator char() const { return msg_send<char>(recv, s); }
    operator short() const { return msg_send<short>(recv, s); }
    operator unsigned short() const { return msg_send<unsigned short>(recv, s); }
    operator int() const { return msg_send<int>(recv, s); }
    operator unsigned int() const { return msg_send<unsigned int>(recv, s); }
    operator long() const { return msg_send<long>(recv, s); }
    operator unsigned long() const { return msg_send<unsigned long>(recv, s); }
    operator long long() const { return msg_send<long long>(recv, s); }
    operator unsigned long long() const { return msg_send<unsigned long long>(recv, s); }
    operator float() const { return msg_send<float>(recv, s); }
    operator double() const { return msg_send<double>(recv, s); }
};

inline DynamicMsgResult msg_send_dyn(id recv, SEL s) {
    return DynamicMsgResult{recv, s};
}

template <typename A0>
struct DynamicMsgResult1 {
    id recv;
    SEL s;
    A0 a0;
    operator id() const { return msg_send<id>(recv, s, a0); }
    operator bool() const { return msg_send<signed char>(recv, s, a0) != 0; }
    operator signed char() const { return msg_send<signed char>(recv, s, a0); }
    operator char() const { return msg_send<char>(recv, s, a0); }
    operator int() const { return msg_send<int>(recv, s, a0); }
    operator unsigned int() const { return msg_send<unsigned int>(recv, s, a0); }
    operator long() const { return msg_send<long>(recv, s, a0); }
    operator unsigned long() const { return msg_send<unsigned long>(recv, s, a0); }
    operator long long() const { return msg_send<long long>(recv, s, a0); }
    operator unsigned long long() const { return msg_send<unsigned long long>(recv, s, a0); }
    operator float() const { return msg_send<float>(recv, s, a0); }
    operator double() const { return msg_send<double>(recv, s, a0); }
};

template <typename A0>
inline DynamicMsgResult1<A0> msg_send_dyn(id recv, SEL s, A0 a0) {
    return DynamicMsgResult1<A0>{recv, s, a0};
}
template <typename A0, typename A1, typename... Rest>
inline id msg_send_dyn(id recv, SEL s, A0&& a0, A1&& a1, Rest&&... rest) {
    return msg_send<id>(recv, s, std::forward<A0>(a0), std::forward<A1>(a1), std::forward<Rest>(rest)...);
}

inline id ns_string_concat(id a, id b) {
    static SEL s_app = sel("stringByAppendingString:");
    return msg_send<id>(a, s_app, b);
}

template <typename... Rest>
inline id ns_string_concat(id a, id b, Rest... rest) {
    return ns_string_concat(ns_string_concat(a, b), rest...);
}

inline id subscript_get(id receiver, id key) {
    return msg_send<id>(receiver, sel("objectForKeyedSubscript:"), key);
}
inline id subscript_get(id receiver, unsigned long idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), idx);
}
inline id subscript_get(id receiver, long idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, int idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, unsigned int idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, long long idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, unsigned long long idx) {
    return msg_send<id>(receiver, sel("objectAtIndexedSubscript:"), static_cast<unsigned long>(idx));
}

template <typename T>
inline std::uint64_t va_slot(T v) {
    if constexpr (std::is_same_v<std::decay_t<T>, AnyVoidPtr>) {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(v.ptr));
    } else if constexpr (std::is_pointer_v<T>) {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(v));
    } else if constexpr (std::is_floating_point_v<T>) {
        double d = static_cast<double>(v);
        std::uint64_t bits = 0;
        __builtin_memcpy(&bits, &d, sizeof(bits));
        return bits;
    } else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
        return static_cast<std::uint64_t>(static_cast<std::int64_t>(v));
    } else {
        return 0;
    }
}

struct FmtPrefix {
    const char* s;
};
inline FmtPrefix fmt_prefix(const char* s) { return FmtPrefix{s}; }

template <typename Ret = id, typename Fixed, typename... Args>
inline Ret msg_send_varargs(id receiver, SEL selector, Fixed fixed, Args... args) {
    (void)selector;
    std::uint64_t slots[sizeof...(Args) > 0 ? sizeof...(Args) : 1] = { va_slot(args)... };
    id alloced = msg_send<id>(receiver, sel("alloc"));
    return msg_send<Ret>(alloced, sel("initWithFormat:arguments:"), fixed, reinterpret_cast<char*>(slots));
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_varargs(id receiver, SEL selector, FmtPrefix prefix, id fmt, Args... args) {
    static Class ns_str = get_class("NSString");
    static SEL s_utf8 = sel("stringWithUTF8String:");
    static SEL s_app = sel("stringByAppendingString:");
    id pref_str = msg_send<id>(ns_str, s_utf8, prefix.s ? prefix.s : "");
    id full_fmt = fmt ? msg_send<id>(pref_str, s_app, fmt) : pref_str;
    return msg_send_varargs<Ret>(receiver, selector, full_fmt, args...);
}

inline id _objc_retain(id obj) {
    auto fn = reinterpret_cast<id (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_retain.target));
    return fn(obj);
}

inline void _objc_release(id obj) {
    auto fn = reinterpret_cast<void (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_release.target));
    fn(obj);
}

inline void store_strong(id* loc, id val) {
    if (!loc) return;
    id old = *loc;
    if (old == val) return;
    if (val) _objc_retain(val);
    *loc = val;
    if (old) _objc_release(old);
}

inline void store_copy(id* loc, id val) {
    if (!loc) return;
    id old = *loc;
    id cpy = val ? msg_send<id>(val, sel("copy")) : nullptr;
    *loc = cpy;
    if (old) _objc_release(old);
}

inline id _objc_autorelease(id obj) {
    auto fn = reinterpret_cast<id (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_autorelease.target));
    return fn(obj);
}

inline Class allocate_class(const char* name, const char* super_name = "NSObject") {
    if (get_class(name)) return nullptr;
    Class super_cls = get_class(super_name);
    if (!super_cls && super_name && std::strcmp(super_name, "NSObject") != 0) {
        super_cls = get_class("NSObject");
    }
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

inline bool replace_method(Class cls, const char* sel_name, void* imp, const char* types = "@@:") {
    if (!cls || !imp) return false;
    auto fn = reinterpret_cast<void* (*)(Class, SEL, void*, const char*)>(
        static_cast<std::uintptr_t>(detail::slot_class_replaceMethod.target));
    fn(cls, sel(sel_name), imp, types);
    return true;
}

inline bool replace_class_method(Class cls, const char* sel_name, void* imp, const char* types = "@@:") {
    if (!cls || !imp) return false;
    Class meta = object_get_class(cls);
    return replace_method(meta, sel_name, imp, types);
}

inline bool add_ivar(Class cls, const char* name, std::size_t size, std::uint8_t align_log2, const char* types) {
    if (!cls) return false;
    auto fn = reinterpret_cast<signed char (*)(Class, const char*, std::size_t, std::uint8_t, const char*)>(
        static_cast<std::uintptr_t>(detail::slot_class_addIvar.target));
    return fn(cls, name, size, align_log2, types) != 0;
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

template <typename T>
inline id to_id(T&& v) {
    using D = std::decay_t<T>;
    if constexpr (std::is_convertible_v<T, id>) {
        return static_cast<id>(v);
    } else if constexpr (std::is_same_v<D, std::string>) {
        return ns_string(v.c_str());
    } else if constexpr (std::is_same_v<D, const char*> || std::is_same_v<D, char*>) {
        return v ? ns_string(v) : nullptr;
    } else if constexpr (std::is_pointer_v<D>) {
        return const_cast<void*>(static_cast<const void*>(v));
    } else if constexpr (std::is_enum_v<D>) {
        return ns_number(static_cast<long>(v));
    } else if constexpr (std::is_arithmetic_v<D>) {
        return ns_number(v);
    } else {
        return ns_value_ptr(new D(std::forward<T>(v)));
    }
}

template <typename... Args>
inline id ns_array(Args&&... args) {
    static Class cls = get_class("NSArray");
    static SEL s_fn = sel("arrayWithObjects:count:");
    id raw[] = { to_id(std::forward<Args>(args))... };
    id objs[sizeof...(Args)];
    unsigned long n = 0;
    for (id o : raw) {
        if (o) objs[n++] = o;
    }
    return msg_send<id>(cls, s_fn, static_cast<const id*>(objs), n);
}

template <typename V>
inline void subscript_set(id receiver, id key, V&& val) {
    msg_send<void>(receiver, sel("setObject:forKeyedSubscript:"), to_id(std::forward<V>(val)), key);
}
template <typename V>
inline void subscript_set(id receiver, unsigned long idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), idx);
}
template <typename V>
inline void subscript_set(id receiver, long idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), static_cast<unsigned long>(idx));
}
template <typename V>
inline void subscript_set(id receiver, int idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), static_cast<unsigned long>(idx));
}
template <typename V>
inline void subscript_set(id receiver, unsigned int idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), static_cast<unsigned long>(idx));
}
template <typename V>
inline void subscript_set(id receiver, long long idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), static_cast<unsigned long>(idx));
}
template <typename V>
inline void subscript_set(id receiver, unsigned long long idx, V&& val) {
    msg_send<void>(receiver, sel("setObject:atIndexedSubscript:"), to_id(std::forward<V>(val)), static_cast<unsigned long>(idx));
}

inline id ns_dict() {
    static Class cls = get_class("NSDictionary");
    static SEL s_fn = sel("dictionary");
    return msg_send<id>(cls, s_fn);
}

template <typename... Args>
inline id ns_dict(Args&&... args) {
    static_assert(sizeof...(Args) % 2 == 0, "ns_dict requires key-value pairs");
    static Class cls = get_class("NSDictionary");
    static SEL s_fn = sel("dictionaryWithObjects:forKeys:count:");
    constexpr std::size_t n = sizeof...(Args) / 2;
    id flat[] = { to_id(std::forward<Args>(args))... };
    id keys[n];
    id vals[n];
    unsigned long cnt = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (flat[i * 2] && flat[i * 2 + 1]) {
            keys[cnt] = flat[i * 2];
            vals[cnt] = flat[i * 2 + 1];
            ++cnt;
        }
    }
    return msg_send<id>(cls, s_fn, static_cast<const id*>(vals), static_cast<const id*>(keys), cnt);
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
