#pragma once
#ifndef FTLC_OBJC_HPP
#define FTLC_OBJC_HPP

#include "ftlc_bind.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

// Minimal Objective-C runtime bridge for FTLC on arm64 macOS.
// Declares real dyld-bound slots for libobjc.A.dylib, CoreFoundation, and libSystem
// dlopen/dlsym, patched after compilation by `ftlc-bind` + `codesign -s - -f`.

#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
extern "C" {
void* ftlc_objc_assign_assoc_store();
bool* ftlc_objc_in_varargs_flag();
void** ftlc_objc_synth_super_ceil();
void* ftlc_objc_synth_prop_table();
}
#endif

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
inline FTLC_IMPORT_SLOT(slot_class_getSuperclass, "/usr/lib/libobjc.A.dylib", "_class_getSuperclass");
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

template <typename F, typename T>
inline decltype(auto) fp_arg(T&& x) {
    if constexpr (std::is_arithmetic_v<std::decay_t<T>>) return static_cast<F>(x);
    else return std::forward<T>(x);
}

namespace detail {
struct AssocKeyHash {
    std::size_t operator()(const std::pair<void*, const void*>& p) const noexcept {
        return std::hash<void*>{}(p.first) ^ (std::hash<const void*>{}(p.second) * 0x9e3779b97f4a7c15ULL);
    }
};
struct AssignAssocStore {
    std::mutex mu;
    std::unordered_map<std::pair<void*, const void*>, id, AssocKeyHash> map;
};
#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
inline AssignAssocStore& assign_assoc_store() {
    return *reinterpret_cast<AssignAssocStore*>(::ftlc_objc_assign_assoc_store());
}
#else
inline AssignAssocStore& assign_assoc_store() {
    static AssignAssocStore* s = new AssignAssocStore();
    return *s;
}
#endif
}  // namespace detail

inline void set_associated_object(id obj, const void* key, id value, std::uintptr_t policy = 0) {
    if (!obj) return;
    if (policy == 0) {
        auto& st = detail::assign_assoc_store();
        std::lock_guard<std::mutex> lk(st.mu);
        if (value) st.map[{obj, key}] = value;
        else st.map.erase({obj, key});
        return;
    }
    auto fn = reinterpret_cast<void (*)(id, const void*, id, std::uintptr_t)>(
        static_cast<std::uintptr_t>(detail::slot_objc_setAssociatedObject.target));
    fn(obj, key, value, policy);
}

inline id get_associated_object(id obj, const void* key) {
    if (!obj) return nullptr;
    {
        auto& st = detail::assign_assoc_store();
        std::lock_guard<std::mutex> lk(st.mu);
        if (auto it = st.map.find({obj, key}); it != st.map.end()) return it->second;
    }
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
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_apple_blk_noop, __ftlc_apple_blk_noop(reinterpret_cast<void*>(_v)))

inline void* make_apple_noop_block() {
    static const BlockDescriptor desc{0, sizeof(BlockHeader)};
    static BlockHeader hdr{dlsym_default("_NSConcreteGlobalBlock"), (1 << 28), 0, __ftlc_np_apple_blk_noop(), &desc};
    return &hdr;
}

inline bool is_local_imp(void* imp);
inline bool is_ftlc_abi_imp(void* imp);
inline void* lookup_imp(id receiver, SEL selector);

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

inline id _objc_retain(id obj);
inline void store_strong(id* loc, id val);

struct StrongId {
    id p = nullptr;
    StrongId() = default;
    StrongId(std::nullptr_t) : p(nullptr) {}
    explicit StrongId(id v) : p(v) { if (p) _objc_retain(p); }
    StrongId(const StrongId& o) : p(o.p) { if (p) _objc_retain(p); }
    StrongId& operator=(id v) { store_strong(&p, v); return *this; }
    StrongId& operator=(const StrongId& o) { store_strong(&p, o.p); return *this; }
    operator id() const { return p; }
    id* operator&() { return &p; }
    explicit operator bool() const { return p != nullptr; }
    bool operator!() const { return p == nullptr; }
    bool operator==(const StrongId& o) const { return p == o.p; }
    bool operator!=(const StrongId& o) const { return p != o.p; }
    bool operator==(id o) const { return p == o; }
    bool operator!=(id o) const { return p != o; }
};

template <typename T>
inline auto wrap_msg_arg(T v) {
    using D = std::decay_t<T>;
    if constexpr (std::is_same_v<D, StrongId>) {
        return v.p;
    } else if constexpr (std::is_same_v<D, AnyVoidPtr>) {
        return v.ptr;
    } else if constexpr (std::is_same_v<D, std::nullptr_t>) {
        return static_cast<void*>(nullptr);
    } else if constexpr (!std::is_pointer_v<D> && !std::is_arithmetic_v<D> && !std::is_enum_v<D> &&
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

template <typename T>
inline constexpr bool is_plain_msg_arg_v =
    std::is_pointer_v<std::decay_t<T>> || std::is_arithmetic_v<std::decay_t<T>> || std::is_enum_v<std::decay_t<T>>;

namespace ffi_detail {
struct FfiType {
    std::size_t size;
    unsigned short alignment;
    unsigned short type;
    FfiType** elements;
};
struct FfiCif {
    unsigned abi;
    unsigned nargs;
    void** arg_types;
    void* rtype;
    unsigned bytes;
    unsigned flags;
    std::uint64_t pad[8];
};
struct FfiApi {
    int (*prep_cif)(FfiCif*, unsigned, unsigned, void*, void**);
    void (*call)(FfiCif*, void*, void*, void**);
    void* (*closure_alloc)(std::size_t, void**);
    int (*prep_closure_loc)(void*, FfiCif*, void (*)(void*, void*, void**, void*), void*, void*);
    void* t_void;
    void* t_ptr;
    void* t_s8;
    void* t_u8;
    void* t_s16;
    void* t_u16;
    void* t_s32;
    void* t_u32;
    void* t_s64;
    void* t_u64;
    void* t_f32;
    void* t_f64;
};
inline const FfiApi& api() {
    static const FfiApi a = []() {
        FfiApi r{};
        void* h = dlopen("/usr/lib/libffi.dylib", 1);
        if (!h) return r;
        r.prep_cif = reinterpret_cast<int (*)(FfiCif*, unsigned, unsigned, void*, void**)>(dlsym(h, "ffi_prep_cif"));
        r.call = reinterpret_cast<void (*)(FfiCif*, void*, void*, void**)>(dlsym(h, "ffi_call"));
        r.closure_alloc = reinterpret_cast<void* (*)(std::size_t, void**)>(dlsym(h, "ffi_closure_alloc"));
        r.prep_closure_loc = reinterpret_cast<int (*)(void*, FfiCif*, void (*)(void*, void*, void**, void*), void*, void*)>(dlsym(h, "ffi_prep_closure_loc"));
        r.t_void = dlsym(h, "ffi_type_void");
        r.t_ptr = dlsym(h, "ffi_type_pointer");
        r.t_s8 = dlsym(h, "ffi_type_sint8");
        r.t_u8 = dlsym(h, "ffi_type_uint8");
        r.t_s16 = dlsym(h, "ffi_type_sint16");
        r.t_u16 = dlsym(h, "ffi_type_uint16");
        r.t_s32 = dlsym(h, "ffi_type_sint32");
        r.t_u32 = dlsym(h, "ffi_type_uint32");
        r.t_s64 = dlsym(h, "ffi_type_sint64");
        r.t_u64 = dlsym(h, "ffi_type_uint64");
        r.t_f32 = dlsym(h, "ffi_type_float");
        r.t_f64 = dlsym(h, "ffi_type_double");
        return r;
    }();
    return a;
}
template <typename T>
inline void* scalar_type(const FfiApi& a) {
    using D = std::decay_t<T>;
    if constexpr (std::is_void_v<D>) return a.t_void;
    else if constexpr (std::is_pointer_v<D> || std::is_same_v<D, std::nullptr_t> || std::is_same_v<D, AnyVoidPtr> || is_ftlc_block<D>::value) return a.t_ptr;
    else if constexpr (std::is_same_v<D, float>) return a.t_f32;
    else if constexpr (std::is_same_v<D, double>) return a.t_f64;
    else if constexpr (std::is_same_v<D, bool> || std::is_same_v<D, unsigned char>) return a.t_u8;
    else if constexpr (std::is_same_v<D, signed char> || std::is_same_v<D, char>) return a.t_s8;
    else if constexpr (sizeof(D) == 2) return std::is_signed_v<D> ? a.t_s16 : a.t_u16;
    else if constexpr (sizeof(D) == 4) return std::is_signed_v<D> ? a.t_s32 : a.t_u32;
    else return std::is_signed_v<D> ? a.t_s64 : a.t_u64;
}
template <std::size_t N>
inline void* double_struct_type(const FfiApi& a) {
    static FfiType* elems[N + 1] = {};
    static FfiType st = [&]() {
        for (std::size_t i = 0; i < N; ++i) elems[i] = static_cast<FfiType*>(a.t_f64);
        elems[N] = nullptr;
        return FfiType{0, 0, 13, elems};
    }();
    return &st;
}
template <std::size_t N>
inline void* uint64_struct_type(const FfiApi& a) {
    static FfiType* elems[N + 1] = {};
    static FfiType st = [&]() {
        for (std::size_t i = 0; i < N; ++i) elems[i] = static_cast<FfiType*>(a.t_u64);
        elems[N] = nullptr;
        return FfiType{0, 0, 13, elems};
    }();
    return &st;
}
template <std::size_t N>
inline void* uint32_struct_type(const FfiApi& a) {
    static FfiType* elems[N + 1] = {};
    static FfiType st = [&]() {
        for (std::size_t i = 0; i < N; ++i) elems[i] = static_cast<FfiType*>(a.t_u32);
        elems[N] = nullptr;
        return FfiType{0, 0, 13, elems};
    }();
    return &st;
}
template <typename T>
inline constexpr bool is_abi_struct_v =
    std::is_class_v<std::decay_t<T>> &&
    !std::is_same_v<std::decay_t<T>, AnyVoidPtr> &&
    !std::is_same_v<std::decay_t<T>, StrongId> &&
    !is_ftlc_block<std::decay_t<T>>::value;
template <typename D>
inline void* struct_ffi_type(const FfiApi& a) {
    if constexpr (is_ftlc_block<std::decay_t<D>>::value) {
        return a.t_ptr;
    } else if constexpr (sizeof(D) == 8 && alignof(D) == 4) {
        return uint32_struct_type<2>(a);
    } else if constexpr (sizeof(D) == 16 && alignof(D) == 8) {
        if constexpr (requires(D d) { d.location; d.length; }) return uint64_struct_type<2>(a);
        else return double_struct_type<2>(a);
    } else if constexpr (sizeof(D) == 24 && alignof(D) == 8) {
        return uint64_struct_type<3>(a);
    } else if constexpr (sizeof(D) == 32 && alignof(D) == 8) {
        if constexpr (requires(D d) { d.x; d.y; d.width; d.height; }) return uint64_struct_type<4>(a);
        else return double_struct_type<4>(a);
    } else if constexpr (sizeof(D) == 48 && alignof(D) == 8) {
        return double_struct_type<6>(a);
    } else if constexpr (sizeof(D) == 128 && alignof(D) == 8) {
        return double_struct_type<16>(a);
    } else {
        return a.t_ptr;
    }
}
template <typename T>
inline void bind_arg(const FfiApi& a, bool local, T& arg, void*& out_type, void*& out_val, void*& ptr_slot) {
    using D = std::decay_t<T>;
    if constexpr (std::is_same_v<D, std::nullptr_t>) {
        ptr_slot = nullptr;
        out_type = a.t_ptr;
        out_val = &ptr_slot;
    } else if constexpr (std::is_same_v<D, AnyVoidPtr>) {
        ptr_slot = arg.ptr;
        out_type = a.t_ptr;
        out_val = &ptr_slot;
    } else if constexpr (std::is_same_v<D, StrongId>) {
        ptr_slot = arg.p;
        out_type = a.t_ptr;
        out_val = &ptr_slot;
    } else if constexpr (is_ftlc_block<D>::value) {
        ptr_slot = arg ? (local ? static_cast<void*>(&arg) : make_apple_noop_block()) : nullptr;
        out_type = a.t_ptr;
        out_val = &ptr_slot;
    } else if constexpr (std::is_class_v<D>) {
        if (local) {
            ptr_slot = &arg;
            out_type = a.t_ptr;
            out_val = &ptr_slot;
        } else if constexpr (requires(const D& d) { static_cast<id>(d); }) {
            ptr_slot = static_cast<id>(arg);
            out_type = a.t_ptr;
            out_val = &ptr_slot;
        } else {
            void* st = struct_ffi_type<D>(a);
            if (st == a.t_ptr) {
                ptr_slot = &arg;
                out_type = a.t_ptr;
                out_val = &ptr_slot;
            } else {
                out_type = st;
                out_val = &arg;
            }
        }
    } else {
        out_type = scalar_type<D>(a);
        out_val = &arg;
    }
}
struct ArgTypeMasks {
    std::uint32_t d_mask = 0;
    std::uint32_t f_mask = 0;
    std::uint32_t obj_mask = 0;
};
inline ArgTypeMasks get_fp_arg_masks(const FfiApi& a, Class cls, SEL selector, unsigned nargs) {
    if (!cls || !selector || nargs <= 2 || nargs > 32) return {};
    const std::uint64_t key = reinterpret_cast<std::uintptr_t>(cls) ^
                              (reinterpret_cast<std::uintptr_t>(selector) * 0x9e3779b97f4a7c15ULL);
    static std::unordered_map<std::uint64_t, ArgTypeMasks> cache;
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    static void* fn_get_m = dlsym_default("class_getInstanceMethod");
    static void* fn_get_at = dlsym_default("method_getArgumentType");
    if (!fn_get_m || !fn_get_at) return {};
    FfiCif c1{};
    void* t1[2] = { a.t_ptr, a.t_ptr };
    if (a.prep_cif(&c1, 1, 2, a.t_ptr, t1) != 0) return {};
    void* v1[2] = { &cls, &selector };
    void* meth = nullptr;
    a.call(&c1, fn_get_m, &meth, v1);
    ArgTypeMasks masks{};
    if (meth) {
        FfiCif c2{};
        void* t2[4] = { a.t_ptr, a.t_u32, a.t_ptr, a.t_u64 };
        if (a.prep_cif(&c2, 1, 4, a.t_void, t2) == 0) {
            char buf[32] = {};
            char* bp = buf;
            std::uint64_t blen = sizeof(buf);
            for (unsigned i = 2; i < nargs; ++i) {
                buf[0] = 0;
                std::uint32_t ii = i;
                void* v2[4] = { &meth, &ii, &bp, &blen };
                a.call(&c2, fn_get_at, nullptr, v2);
                const char* p = buf;
                while (*p == 'r' || *p == 'n' || *p == 'N' || *p == 'o' || *p == 'O' || *p == 'R' || *p == 'V') ++p;
                if (*p == 'd') masks.d_mask |= (1u << i);
                else if (*p == 'f') masks.f_mask |= (1u << i);
                else if (*p == '@' && p[1] != '?') masks.obj_mask |= (1u << i);
            }
        }
    }
    if (cache.size() < 65536) cache.emplace(key, masks);
    return masks;
}

}  // namespace ffi_detail

struct __ftlc_ObjcClosureCtx {
    void* ftlc_imp;
    ffi_detail::FfiCif ftlc_cif;
    ffi_detail::FfiCif objc_cif;
    void* ftlc_types[18];
    void* objc_types[18];
    unsigned nargs;
    bool sret;
    bool arg_is_struct[16];
};

extern "C" __attribute__((noinline)) inline void __ftlc_objc_closure_cb(void*, void* ret, void** args, void* user_data) {
    auto* ctx = static_cast<__ftlc_ObjcClosureCtx*>(user_data);
    const auto& a = ffi_detail::api();
    void* fvals[18];
    void* ptr_slots[18];
    unsigned out_i = 0;
    if (ctx->sret) {
        ptr_slots[0] = ret;
        fvals[out_i++] = &ptr_slots[0];
    }
    for (unsigned i = 0; i < ctx->nargs; ++i) {
        if (ctx->arg_is_struct[i]) {
            ptr_slots[out_i] = args[i];
            fvals[out_i] = &ptr_slots[out_i];
        } else {
            fvals[out_i] = args[i];
        }
        ++out_i;
    }
    a.call(&ctx->ftlc_cif, ctx->ftlc_imp, ctx->sret ? nullptr : ret, fvals);
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_objc_closure_cb, __ftlc_objc_closure_cb(reinterpret_cast<void*>(_v), reinterpret_cast<void*>(_v), reinterpret_cast<void**>(_v), reinterpret_cast<void*>(_v)))

template <typename Ret, typename... Args>
inline void* wrap_struct_imp(void* ftlc_imp) {
    constexpr bool ret_st = !std::is_void_v<Ret> && ffi_detail::is_abi_struct_v<Ret>;
    constexpr bool any_st = ret_st || (ffi_detail::is_abi_struct_v<Args> || ...);
    if constexpr (!any_st || sizeof...(Args) > 16) {
        return ftlc_imp;
    } else {
        if (!ftlc_imp) return nullptr;
        const auto& a = ffi_detail::api();
        if (!a.prep_cif || !a.call || !a.closure_alloc || !a.prep_closure_loc) return ftlc_imp;
        // Only wrap if at least one struct has a standard Apple HFA/pair ABI (16/32/48B)
        bool has_apple_struct = false;
        if constexpr (ret_st) {
            if (ffi_detail::struct_ffi_type<std::decay_t<Ret>>(a) != a.t_ptr) has_apple_struct = true;
        }
        auto check_arg = [&]<typename T>() {
            using D = std::decay_t<T>;
            if constexpr (ffi_detail::is_abi_struct_v<D>) {
                if (ffi_detail::struct_ffi_type<D>(a) != a.t_ptr) has_apple_struct = true;
            }
        };
        (check_arg.template operator()<Args>(), ...);
        if (!has_apple_struct) return ftlc_imp;

        auto* ctx = new __ftlc_ObjcClosureCtx{};
        ctx->ftlc_imp = ftlc_imp;
        ctx->nargs = static_cast<unsigned>(sizeof...(Args));
        ctx->sret = ret_st;
        unsigned oi = 0;
        unsigned fi = 0;
        if (ret_st) ctx->ftlc_types[fi++] = a.t_ptr;
        auto fill_arg = [&]<typename T>() {
            using D = std::decay_t<T>;
            if constexpr (ffi_detail::is_abi_struct_v<D>) {
                void* st = ffi_detail::struct_ffi_type<D>(a);
                if (st != a.t_ptr) {
                    ctx->objc_types[oi] = st;
                    ctx->ftlc_types[fi++] = a.t_ptr;
                    ctx->arg_is_struct[oi] = true;
                } else {
                    ctx->objc_types[oi] = a.t_ptr;
                    ctx->ftlc_types[fi++] = a.t_ptr;
                    ctx->arg_is_struct[oi] = false;
                }
            } else {
                void* st = ffi_detail::scalar_type<D>(a);
                ctx->objc_types[oi] = st;
                ctx->ftlc_types[fi++] = st;
                ctx->arg_is_struct[oi] = false;
            }
            ++oi;
        };
        (fill_arg.template operator()<Args>(), ...);
        void* objc_rtype = a.t_void;
        if constexpr (!std::is_void_v<Ret>) {
            if constexpr (ret_st) objc_rtype = ffi_detail::struct_ffi_type<std::decay_t<Ret>>(a);
            else objc_rtype = ffi_detail::scalar_type<Ret>(a);
        }
        void* ftlc_rtype = ret_st ? a.t_void : objc_rtype;
        if (a.prep_cif(&ctx->ftlc_cif, 1, fi, ftlc_rtype, ctx->ftlc_types) != 0) return ftlc_imp;
        if (a.prep_cif(&ctx->objc_cif, 1, oi, objc_rtype, ctx->objc_types) != 0) return ftlc_imp;
        void* code_ptr = nullptr;
        void* clos = a.closure_alloc(128, &code_ptr);
        if (!clos || !code_ptr) return ftlc_imp;
        auto cb = reinterpret_cast<void (*)(void*, void*, void**, void*)>(__ftlc_np_objc_closure_cb());
        if (a.prep_closure_loc(clos, &ctx->objc_cif, cb, ctx, code_ptr) != 0) return ftlc_imp;
        return code_ptr;
    }
}

inline bool c_call_ffi_raw(void* fn, unsigned nargs, void* rtype, void** types, void** vals, void* rbuf) {
    if (!fn) return false;
    const auto& a = ffi_detail::api();
    if (!a.prep_cif || !a.call) return false;
    ffi_detail::FfiCif cif{};
    if (a.prep_cif(&cif, 1 /* FFI_SYSV */, nargs, rtype, types) != 0) return false;
    a.call(&cif, fn, rbuf, vals);
    return true;
}

template <typename Ret, typename... Args>
inline Ret c_call_ffi(void* fn, Args... args) {
    if (!fn) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    const auto& a = ffi_detail::api();
    constexpr unsigned N = static_cast<unsigned>(sizeof...(Args));
    void* types[N ? N : 1];
    void* vals[N ? N : 1];
    void* ptr_slots[N ? N : 1] = {};
    unsigned idx = 0;
    (void)std::initializer_list<int>{(ffi_detail::bind_arg(a, false, args, types[idx], vals[idx], ptr_slots[idx]), ++idx, 0)...};
    void* rtype = a.t_void;
    if constexpr (!std::is_void_v<Ret>) {
        if constexpr (ffi_detail::is_abi_struct_v<Ret>) {
            rtype = ffi_detail::struct_ffi_type<std::decay_t<Ret>>(a);
        } else {
            rtype = ffi_detail::scalar_type<Ret>(a);
        }
    }
    if constexpr (std::is_void_v<Ret>) {
        c_call_ffi_raw(fn, N, rtype, types, vals, nullptr);
    } else {
        alignas(16) unsigned char rbuf[128] = {};
        if (!c_call_ffi_raw(fn, N, rtype, types, vals, rbuf)) return Ret{};
        if constexpr (std::is_integral_v<Ret> || std::is_enum_v<Ret>) {
            std::uint64_t rv = 0;
            __builtin_memcpy(&rv, rbuf, sizeof(rv));
            return static_cast<Ret>(rv);
        } else {
            Ret out{};
            __builtin_memcpy(&out, rbuf, sizeof(Ret));
            return out;
        }
    }
}

#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
inline bool& in_varargs_flag() {
    return *::ftlc_objc_in_varargs_flag();
}
#else
inline bool& in_varargs_flag() {
    static thread_local bool f = false;
    return f;
}
#endif

inline id ns_number(bool v);
inline id ns_number(long long v);
inline id ns_number(double v);

inline int prepare_ffi_dispatch_args(const ffi_detail::FfiApi& a, unsigned N, SEL selector, bool local, id local_self,
                                     void** types, void** vals, void** ptr_slots, double* dbl_slots, float* flt_slots,
                                     id& early_id) {
    if (N >= 3 && !local && local_self) {
        bool need_fp_check = false;
        for (unsigned i = 2; i < N; ++i) {
            void* ti = types[i];
            if (ti == a.t_s32 || ti == a.t_u32 || ti == a.t_s64 || ti == a.t_u64 ||
                ti == a.t_s16 || ti == a.t_u16 || ti == a.t_s8 || ti == a.t_u8 ||
                ti == a.t_f64 || ti == a.t_f32 ||
                (ti == a.t_ptr && vals[i] && *static_cast<void**>(vals[i]) == make_apple_noop_block())) {
                need_fp_check = true;
                break;
            }
        }
        if (need_fp_check) {
            auto ogc = reinterpret_cast<Class (*)(id)>(static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
            Class cls = ogc(local_self);
            auto masks = ffi_detail::get_fp_arg_masks(a, cls, selector, N);
            if (masks.d_mask || masks.f_mask || masks.obj_mask) {
                auto read_num = [&](unsigned i) -> double {
                    void* ti = types[i];
                    if (ti == a.t_s32) return static_cast<double>(*static_cast<std::int32_t*>(vals[i]));
                    if (ti == a.t_u32) return static_cast<double>(*static_cast<std::uint32_t*>(vals[i]));
                    if (ti == a.t_s64) return static_cast<double>(*static_cast<std::int64_t*>(vals[i]));
                    if (ti == a.t_u64) return static_cast<double>(*static_cast<std::uint64_t*>(vals[i]));
                    if (ti == a.t_s16) return static_cast<double>(*static_cast<std::int16_t*>(vals[i]));
                    if (ti == a.t_u16) return static_cast<double>(*static_cast<std::uint16_t*>(vals[i]));
                    if (ti == a.t_s8) return static_cast<double>(*static_cast<std::int8_t*>(vals[i]));
                    if (ti == a.t_u8) return static_cast<double>(*static_cast<std::uint8_t*>(vals[i]));
                    if (ti == a.t_f64) return *static_cast<double*>(vals[i]);
                    if (ti == a.t_f32) return static_cast<double>(*static_cast<float*>(vals[i]));
                    return 0.0;
                };
                for (unsigned i = 2; i < N; ++i) {
                    if ((masks.d_mask & (1u << i)) && types[i] != a.t_f64) {
                        dbl_slots[i] = read_num(i);
                        types[i] = a.t_f64;
                        vals[i] = &dbl_slots[i];
                    } else if ((masks.f_mask & (1u << i)) && types[i] != a.t_f32) {
                        flt_slots[i] = static_cast<float>(read_num(i));
                        types[i] = a.t_f32;
                        vals[i] = &flt_slots[i];
                    } else if ((masks.obj_mask & (1u << i)) && types[i] == a.t_ptr &&
                               vals[i] && *static_cast<void**>(vals[i]) == make_apple_noop_block()) {
                        ptr_slots[i] = nullptr;
                        vals[i] = &ptr_slots[i];
                    } else if ((masks.obj_mask & (1u << i)) && types[i] != a.t_ptr) {
                        void* ti = types[i];
                        id boxed = nullptr;
                        if (ti == a.t_s8) boxed = ns_number(*static_cast<std::int8_t*>(vals[i]) != 0);
                        else if (ti == a.t_u8) boxed = ns_number(*static_cast<std::uint8_t*>(vals[i]) != 0);
                        else if (ti == a.t_f64) boxed = ns_number(*static_cast<double*>(vals[i]));
                        else if (ti == a.t_f32) boxed = ns_number(static_cast<double>(*static_cast<float*>(vals[i])));
                        else boxed = ns_number(static_cast<long long>(read_num(i)));
                        ptr_slots[i] = boxed;
                        types[i] = a.t_ptr;
                        vals[i] = &ptr_slots[i];
                    }
                }
            }
        }
    }
    if (N >= 3) {
        static SEL s_ins = sel("insertObject:atIndex:");
        static SEL s_add = sel("addObject:");
        static SEL s_sub = sel("setObject:atIndexedSubscript:");
        static SEL s_vfk = sel("valueForKey:");
        static SEL s_vfkp = sel("valueForKeyPath:");
        if ((selector == s_ins || selector == s_add || selector == s_sub ||
             selector == s_vfk || selector == s_vfkp) &&
            (types[2] == a.t_ptr || types[2] == a.t_s64 || types[2] == a.t_u64) &&
            *static_cast<std::uintptr_t*>(vals[2]) == 0) {
            return 1;
        }
    }
    if (N == 4) {
        static SEL s_rep = sel("replaceObjectAtIndex:withObject:");
        if (selector == s_rep && types[3] == a.t_ptr && *static_cast<void**>(vals[3]) == nullptr) {
            return 1;
        }
        static SEL s_iwfa = sel("initWithFormat:arguments:");
        if (selector == s_iwfa && !in_varargs_flag()) {
            early_id = (types[2] == a.t_ptr) ? *static_cast<id*>(vals[2]) : nullptr;
            return 2;
        }
    }
    if (N == 6) {
        static SEL s_obs = sel("addObserver:selector:name:object:");
        if (selector == s_obs &&
            types[4] == a.t_ptr && *static_cast<void**>(vals[4]) == nullptr &&
            types[5] == a.t_ptr && *static_cast<void**>(vals[5]) == nullptr) {
            return 1;
        }
    }
    return 0;
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_ffi_dispatch(void* target, void* first_arg, SEL selector, bool local, void* local_imp, id local_self, Args... args) {
    const auto& a = ffi_detail::api();
    if (!a.prep_cif || !a.call) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    constexpr unsigned N = static_cast<unsigned>(2 + sizeof...(Args));
    void* types[N];
    void* vals[N];
    void* ptr_slots[N] = {};
    double dbl_slots[N] = {};
    float flt_slots[N] = {};
    types[0] = a.t_ptr;
    vals[0] = &first_arg;
    types[1] = a.t_ptr;
    vals[1] = &selector;
    unsigned idx = 2;
    (void)std::initializer_list<int>{(ffi_detail::bind_arg(a, local, args, types[idx], vals[idx], ptr_slots[idx]), ++idx, 0)...};

    if constexpr (sizeof...(Args) >= 1) {
        id early_id = nullptr;
        int prep = prepare_ffi_dispatch_args(a, N, selector, local, local_self, types, vals, ptr_slots, dbl_slots, flt_slots, early_id);
        if (prep == 2 && std::is_same_v<Ret, id>) {
            if constexpr (std::is_same_v<Ret, id>) return early_id;
        }
        if (prep == 1) {
            if constexpr (!std::is_void_v<Ret>) return Ret{};
            else return;
        }
    }

    if constexpr (!std::is_void_v<Ret>) {
        if constexpr (ffi_detail::is_abi_struct_v<Ret>) {
            if (local && local_imp) {
                Ret ret{};
                void* sret_p = &ret;
                void* s_types[N + 1];
                void* s_vals[N + 1];
                s_types[0] = a.t_ptr;
                s_vals[0] = &sret_p;
                s_types[1] = a.t_ptr;
                s_vals[1] = &local_self;
                s_types[2] = a.t_ptr;
                s_vals[2] = &selector;
                for (unsigned k = 2; k < N; ++k) {
                    s_types[k + 1] = types[k];
                    s_vals[k + 1] = vals[k];
                }
                ffi_detail::FfiCif scif{};
                if (a.prep_cif(&scif, 1 /* FFI_SYSV */, N + 1, a.t_void, s_types) == 0) {
                    a.call(&scif, local_imp, nullptr, s_vals);
                }
                return ret;
            }
        }
    }

    void* rtype = a.t_void;
    if constexpr (!std::is_void_v<Ret>) {
        if constexpr (ffi_detail::is_abi_struct_v<Ret>) {
            if (local && sizeof(Ret) == 16 && alignof(Ret) == 8) {
                rtype = ffi_detail::uint64_struct_type<2>(a);
            } else {
                rtype = ffi_detail::struct_ffi_type<std::decay_t<Ret>>(a);
            }
        } else {
            rtype = ffi_detail::scalar_type<Ret>(a);
        }
    }
    ffi_detail::FfiCif cif{};
    if (a.prep_cif(&cif, 1 /* FFI_SYSV */, N, rtype, types) != 0) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    alignas(16) unsigned char rbuf[128] = {};
    a.call(&cif, target, std::is_void_v<Ret> ? nullptr : static_cast<void*>(rbuf), vals);
    if constexpr (!std::is_void_v<Ret>) {
        if constexpr (std::is_integral_v<Ret> || std::is_enum_v<Ret>) {
            std::uint64_t rv = 0;
            __builtin_memcpy(&rv, rbuf, sizeof(rv));
            return static_cast<Ret>(rv);
        } else if constexpr (is_ftlc_block<std::decay_t<Ret>>::value) {
            id raw_blk = nullptr;
            __builtin_memcpy(&raw_blk, rbuf, sizeof(raw_blk));
            return std::decay_t<Ret>::from_abi(raw_blk);
        } else if constexpr (std::is_same_v<std::decay_t<Ret>, StrongId>) {
            id raw_obj = nullptr;
            __builtin_memcpy(&raw_obj, rbuf, sizeof(raw_obj));
            return StrongId(raw_obj);
        } else {
            Ret r{};
            __builtin_memcpy(&r, rbuf, sizeof(Ret));
            return r;
        }
    }
}

inline int imp_locality(void* imp) {
    // Returns: 2 = direct FTLC IMP (in main binary), 1 = local libffi closure (anonymous mmap), 0 = external framework IMP
    if (!imp) return 0;
    struct DlInfoLocal {
        const char* dli_fname;
        void* dli_fbase;
        const char* dli_sname;
        void* dli_saddr;
    };
    const auto& a = ffi_detail::api();
    static void* fn_dladdr = dlsym_default("dladdr");
    if (!fn_dladdr || !a.prep_cif || !a.call) return 0;
    auto call_dladdr = [&](const void* addr, DlInfoLocal* out) -> int {
        ffi_detail::FfiCif cif{};
        void* types[2] = { a.t_ptr, a.t_ptr };
        if (a.prep_cif(&cif, 1, 2, a.t_s32, types) != 0) return 0;
        void* p_addr = const_cast<void*>(addr);
        void* p_out = out;
        void* vals[2] = { &p_addr, &p_out };
        std::int32_t res = 0;
        a.call(&cif, fn_dladdr, &res, vals);
        return res;
    };
    static void* self_base = [&]() -> void* {
        DlInfoLocal info{};
        if (call_dladdr(reinterpret_cast<const void*>(&detail::slot_objc_msgSend), &info)) return info.dli_fbase;
        return nullptr;
    }();
    if (!self_base) return 0;
    DlInfoLocal info{};
    int ok = call_dladdr(imp, &info);
    if (ok == 0) return 1;
    return (info.dli_fbase == self_base) ? 2 : 0;
}

inline bool is_local_imp(void* imp) {
    return imp_locality(imp) != 0;
}

inline bool is_ftlc_abi_imp(void* imp) {
    return imp_locality(imp) == 2;
}

inline void* lookup_imp(id receiver, SEL selector) {
    if (!receiver || !selector) return nullptr;
    static auto get_cls = reinterpret_cast<Class (*)(id)>(
        static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
    Class cls = get_cls(receiver);
    if (!cls) return nullptr;
    const auto& a = ffi_detail::api();
    static void* fn_get_imp = dlsym_default("class_getMethodImplementation");
    if (!fn_get_imp || !a.prep_cif || !a.call) return nullptr;
    ffi_detail::FfiCif cif{};
    void* types[2] = { a.t_ptr, a.t_ptr };
    if (a.prep_cif(&cif, 1, 2, a.t_ptr, types) != 0) return nullptr;
    void* vals[2] = { &cls, &selector };
    void* imp = nullptr;
    a.call(&cif, fn_get_imp, &imp, vals);
    return imp;
}

inline bool resolve_msg_forward(id receiver, SEL& selector, void*& imp, bool try_is_getter) {
    static void* fwd_imp = dlsym_default("_objc_msgForward");
    if (!fwd_imp || imp != fwd_imp) return true;
    static id ns_null_inst = []() -> id {
        Class c = get_class("NSNull");
        return c ? msg_send_ffi_dispatch<id>(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target)),
            c, sel("null"), false, nullptr, c) : nullptr;
    }();
    if (ns_null_inst && receiver == ns_null_inst) return false;
    if (try_is_getter) {
        const char* sn = sel_name(selector);
        if (sn && sn[0] >= 'a' && sn[0] <= 'z') {
            char buf[128];
            buf[0] = 'i';
            buf[1] = 's';
            buf[2] = static_cast<char>(sn[0] - 'a' + 'A');
            std::size_t k = 1;
            while (sn[k] && k + 2 < sizeof(buf) - 1) {
                buf[k + 2] = sn[k];
                ++k;
            }
            buf[k + 2] = '\0';
            SEL alt = sel(buf);
            void* alt_imp = lookup_imp(receiver, alt);
            if (alt_imp && alt_imp != fwd_imp) {
                selector = alt;
                imp = alt_imp;
            }
        }
    }
    return true;
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_ffi(id receiver, SEL selector, Args... args) {
    if (!receiver) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    void* imp = lookup_imp(receiver, selector);
    if (!imp || !resolve_msg_forward(receiver, selector, imp,
                                     sizeof...(Args) == 0 && !std::is_void_v<Ret> && (std::is_integral_v<Ret> || std::is_same_v<Ret, bool>))) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    bool local = is_ftlc_abi_imp(imp);
    void* target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
    return msg_send_ffi_dispatch<Ret>(target, receiver, selector, local, imp, receiver, args...);
}

inline Class class_get_superclass(Class cls) {
    if (!cls) return nullptr;
    auto fn = reinterpret_cast<Class (*)(Class)>(
        static_cast<std::uintptr_t>(detail::slot_class_getSuperclass.target));
    return fn(cls);
}

#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
inline Class& synth_super_ceil() {
    return *reinterpret_cast<Class*>(::ftlc_objc_synth_super_ceil());
}
#else
inline Class& synth_super_ceil() {
    static thread_local Class c = nullptr;
    return c;
}
#endif

inline bool is_synth_imp(void* imp);

inline void* lookup_super_imp(id receiver, Class& current_cls, SEL selector, Class* out_sup_cls = nullptr) {
    if (current_cls) {
        auto ogc = reinterpret_cast<Class (*)(id)>(static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
        auto is_meta = reinterpret_cast<bool (*)(Class)>(static_cast<std::uintptr_t>(detail::slot_class_isMetaClass.target));
        if (is_meta(ogc(receiver))) {
            current_cls = ogc(reinterpret_cast<id>(current_cls));
        }
    }
    const auto& a = ffi_detail::api();
    static void* fn_get_imp = dlsym_default("class_getMethodImplementation");
    Class sup_cls = class_get_superclass(current_cls);
    if (out_sup_cls) *out_sup_cls = sup_cls;
    void* imp = nullptr;
    if (fn_get_imp && sup_cls && a.prep_cif && a.call) {
        ffi_detail::FfiCif c2{};
        void* t2[2] = { a.t_ptr, a.t_ptr };
        if (a.prep_cif(&c2, 1, 2, a.t_ptr, t2) == 0) {
            void* v2[2] = { &sup_cls, &selector };
            a.call(&c2, fn_get_imp, &imp, v2);
        }
    }
    return imp;
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_super(id receiver, Class current_cls, SEL selector, Args... args) {
    if (!receiver) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    Class sup_cls = nullptr;
    void* imp = lookup_super_imp(receiver, current_cls, selector, &sup_cls);
    objc_super sup{receiver, current_cls};
    bool local = is_ftlc_abi_imp(imp);
    if constexpr (sizeof...(Args) == 0 && std::is_same_v<Ret, id>) {
        static SEL s_init = sel("init");
        if (!local && selector == s_init) {
            static Class c_view = get_class("NSView");
            static SEL s_kind = sel("isKindOfClass:");
            static SEL s_iwf = sel("initWithFrame:");
            if (c_view && msg_send_ffi<signed char>(receiver, s_kind, c_view) &&
                is_local_imp(lookup_imp(receiver, s_iwf))) {
                struct _FtlcZeroRect { double x, y, w, h; };
                return msg_send_ffi<id>(receiver, s_iwf, _FtlcZeroRect{0, 0, 0, 0});
            }
        }
    }
    const bool synth_sup = local && sup_cls && is_synth_imp(imp);
    if (synth_sup) synth_super_ceil() = sup_cls;
    struct SynthCeilGuard {
        bool active;
        ~SynthCeilGuard() { if (active) synth_super_ceil() = nullptr; }
    } _scg{synth_sup};
    void* target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_objc_msgSendSuper2.target));
    return msg_send_ffi_dispatch<Ret>(target, &sup, selector, local, imp, receiver, args...);
}

inline bool should_skip_empty_xpc_proxy(id receiver, SEL selector) {
    static SEL s_rop = sel("remoteObjectProxy");
    static SEL s_rope = sel("remoteObjectProxyWithErrorHandler:");
    if (!receiver || (selector != s_rop && selector != s_rope)) return false;
    static Class c_xpc = get_class("NSXPCConnection");
    static SEL s_kind = sel("isKindOfClass:");
    static SEL s_iface = sel("remoteObjectInterface");
    static SEL s_proto = sel("protocol");
    static auto copy_md = reinterpret_cast<void* (*)(Protocol, signed char, signed char, unsigned int*)>(
        dlsym_default("protocol_copyMethodDescriptionList"));
    if (c_xpc && copy_md && msg_send_ffi<signed char>(receiver, s_kind, c_xpc)) {
        id iface = msg_send_ffi<id>(receiver, s_iface);
        Protocol pr = iface ? msg_send_ffi<id>(iface, s_proto) : nullptr;
        unsigned int cnt = 0;
        if (pr) {
            static auto sys_free = reinterpret_cast<void (*)(void*)>(dlsym_default("free"));
            if (void* lst = copy_md(pr, 1, 1, &cnt)) { if (sys_free) sys_free(lst); }
        }
        return cnt == 0;
    }
    return false;
}

inline bool should_skip_empty_xpc_iface(id receiver, SEL selector) {
    static SEL s_sc = sel("setClasses:forSelector:argumentIndex:ofReply:");
    static SEL s_si = sel("setInterface:forSelector:argumentIndex:ofReply:");
    if (selector != s_sc && selector != s_si) return false;
    static Class c_xpci = get_class("NSXPCInterface");
    static SEL s_kind = sel("isKindOfClass:");
    static SEL s_proto = sel("protocol");
    static auto copy_md = reinterpret_cast<void* (*)(Protocol, signed char, signed char, unsigned int*)>(
        dlsym_default("protocol_copyMethodDescriptionList"));
    if (c_xpci && copy_md && msg_send_ffi<signed char>(receiver, s_kind, c_xpci)) {
        Protocol pr = msg_send_ffi<id>(receiver, s_proto);
        unsigned int cnt = 0;
        if (pr) {
            static auto sys_free = reinterpret_cast<void (*)(void*)>(dlsym_default("free"));
            if (void* lst = copy_md(pr, 1, 1, &cnt)) { if (sys_free) sys_free(lst); }
        }
        return cnt == 0;
    }
    return false;
}

template <typename A0, typename... Rest>
inline const A0& pack_arg0(const A0& a0, const Rest&...) {
    return a0;
}

template <typename A0, typename A1, typename... Rest>
inline const A1& pack_arg1(const A0&, const A1& a1, const Rest&...) {
    return a1;
}

template <typename Ret = id, typename... Args>
inline Ret msg_send_raw(id receiver, SEL selector, Args... args) {
    if (!receiver) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    if constexpr (std::is_same_v<Ret, id>) {
        if (should_skip_empty_xpc_proxy(receiver, selector)) return nullptr;
    }
    if constexpr (std::is_void_v<Ret> && sizeof...(Args) == 4) {
        if (should_skip_empty_xpc_iface(receiver, selector)) return;
    }
    if constexpr (sizeof...(Args) == 2) {
        static SEL s_ins = sel("insertObject:atIndex:");
        static SEL s_sok = sel("setObject:forKey:");
        if (selector == s_ins || selector == s_sok) {
            const auto& a0 = pack_arg0(args...);
            if constexpr (std::is_pointer_v<std::decay_t<decltype(a0)>> || std::is_same_v<std::decay_t<decltype(a0)>, std::nullptr_t>) {
                if (!a0) { if constexpr (!std::is_void_v<Ret>) return Ret{}; else return; }
            }
            if (selector == s_sok) {
                const auto& a1 = pack_arg1(args...);
                if constexpr (std::is_pointer_v<std::decay_t<decltype(a1)>> || std::is_same_v<std::decay_t<decltype(a1)>, std::nullptr_t>) {
                    if (!a1) { if constexpr (!std::is_void_v<Ret>) return Ret{}; else return; }
                }
            }
        }
    }
    if constexpr (sizeof...(Args) == 1) {
        static SEL s_add = sel("addObject:");
        static SEL s_st = sel("setTitle:");
        if (selector == s_add || selector == s_st) {
            const auto& a0 = pack_arg0(args...);
            if constexpr (std::is_pointer_v<std::decay_t<decltype(a0)>> || std::is_same_v<std::decay_t<decltype(a0)>, std::nullptr_t>) {
                if (!a0) { if constexpr (!std::is_void_v<Ret>) return Ret{}; else return; }
            }
        }
    }
    if constexpr (std::is_same_v<Ret, id> && sizeof...(Args) == 0) {
        static SEL s_oe = sel("objectEnumerator");
        if (selector == s_oe) {
            static SEL s_resp = sel("respondsToSelector:");
            static SEL s_next = sel("nextObject");
            if (!msg_send_ffi<signed char>(receiver, s_resp, s_oe) &&
                msg_send_ffi<signed char>(receiver, s_resp, s_next)) {
                return receiver;
            }
        }
    }
    if constexpr (std::is_same_v<Ret, id> && sizeof...(Args) == 1) {
        static SEL s_aba = sel("arrayByAddingObject:");
        if (selector == s_aba) {
            const auto& a0 = pack_arg0(args...);
            if constexpr (std::is_pointer_v<std::decay_t<decltype(a0)>> || std::is_same_v<std::decay_t<decltype(a0)>, std::nullptr_t>) {
                if (!a0) return receiver;
            }
        }
    }
    void* imp = lookup_imp(receiver, selector);
    if (!imp || !resolve_msg_forward(receiver, selector, imp,
                                     sizeof...(Args) == 0 && !std::is_void_v<Ret> && (std::is_integral_v<Ret> || std::is_same_v<Ret, bool>))) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    bool local = is_ftlc_abi_imp(imp);
    void* target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_objc_msgSend.target));
    return msg_send_ffi_dispatch<Ret>(target, receiver, selector, local, imp, receiver, args...);
}

template <typename H>
inline bool try_apple_block_collection_op(id receiver, SEL selector, const H& h);

template <typename Ret = id, typename... Holders>
inline Ret msg_send_held(id receiver, SEL selector, const Holders&... holders) {
    bool local = true;
    if constexpr ((Holders::is_blk || ...)) {
        local = is_local_imp(lookup_imp(receiver, selector));
        if constexpr (std::is_void_v<Ret> && sizeof...(Holders) == 1) {
            if (!local && try_apple_block_collection_op(receiver, selector, holders...)) {
                return;
            }
        }
    }
    return msg_send_raw<Ret>(receiver, selector, holders.abi_arg(local)...);
}

template <typename Ret = id, typename... Args>
inline Ret msg_send(id receiver, SEL selector, Args... args) {
    if constexpr ((is_plain_msg_arg_v<Args> && ...)) {
        return msg_send_raw<Ret>(receiver, selector, args...);
    } else {
        return msg_send_held<Ret>(receiver, selector, hold_msg_arg(std::move(args))...);
    }
}

template <typename Ret = id, typename... Args>
[[gnu::always_inline]] inline Ret msg_send(const void* receiver, SEL selector, Args... args) {
    return msg_send<Ret>(const_cast<id>(receiver), selector, args...);
}

template <typename Ret = id, typename... Args>
[[gnu::always_inline]] inline Ret msg_send(const StrongId& receiver, SEL selector, Args... args) {
    return msg_send<Ret>(receiver.p, selector, args...);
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

template <typename T>
inline std::uint64_t va_slot(T v);

inline std::uint64_t invoke_apple_block_u64(void* blk, unsigned nargs, std::uint64_t a0 = 0, std::uint64_t a1 = 0) {
    if (!blk) return 0;
    auto* hdr = static_cast<BlockHeader*>(blk);
    const auto& a = ffi_detail::api();
    if (!hdr->invoke || !a.prep_cif || !a.call) return 0;
    void* types[3] = { a.t_ptr, a.t_u64, a.t_u64 };
    void* vals[3] = { &blk, &a0, &a1 };
    ffi_detail::FfiCif cif{};
    if (a.prep_cif(&cif, 1, 1 + (nargs <= 2 ? nargs : 2), a.t_u64, types) != 0) return 0;
    std::uint64_t rv = 0;
    a.call(&cif, hdr->invoke, &rv, vals);
    return rv;
}

template <typename R, typename... Args>
struct Block<R(Args...)> {
    using sig_type = R(Args...);
    static constexpr std::uint64_t kMagic = 0x46544c43424c4b31ULL;
    std::uint64_t magic_ = kMagic;
    void* invoke_imp_ = nullptr;
    void* manage_imp_ = nullptr;
    void* fn_ptr_ = nullptr;

    __attribute__((noinline)) static void __invoke_impl(void* fn_p, void* args_p, void* ret_p) {
        auto& f = *static_cast<std::function<R(Args...)>*>(fn_p);
        if constexpr (sizeof...(Args) == 0) {
            if constexpr (std::is_void_v<R>) {
                f();
            } else {
                *static_cast<R*>(ret_p) = f();
            }
        } else {
            auto& ptrs = *static_cast<std::tuple<std::remove_reference_t<Args>*...>*>(args_p);
            auto apply = [&]<std::size_t... I>(std::index_sequence<I...>) {
                if constexpr (std::is_void_v<R>) {
                    f(static_cast<Args>(*std::get<I>(ptrs))...);
                } else {
                    *static_cast<R*>(ret_p) = f(static_cast<Args>(*std::get<I>(ptrs))...);
                }
            };
            apply(std::index_sequence_for<Args...>{});
        }
    }

    __attribute__((noinline)) static void* __manage_impl(void* fn_p, int op) {
        auto* f = static_cast<std::function<R(Args...)>*>(fn_p);
        if (op == 0) return f ? new std::function<R(Args...)>(*f) : nullptr;
        delete f;
        return nullptr;
    }

    __attribute__((noinline)) static void* __invoke_np() {
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;
        std::uint64_t _v = _ftlc_cb;
        if (_v == 1ULL) { __invoke_impl(reinterpret_cast<void*>(_v), reinterpret_cast<void*>(_v), reinterpret_cast<void*>(_v)); }
        if (_v == 2ULL) { __invoke_impl(reinterpret_cast<void*>(_v), reinterpret_cast<void*>(_v), reinterpret_cast<void*>(_v)); }
        return nullptr;
    }

    __attribute__((noinline)) static void* __manage_np() {
        volatile std::uint64_t _ftlc_cb = 0x424354414E434C54ULL;
        std::uint64_t _v = _ftlc_cb;
        volatile std::uint64_t _ftlc_sink = 0;
        if (_v == 1ULL) { _ftlc_sink = reinterpret_cast<std::uint64_t>(__manage_impl(reinterpret_cast<void*>(_v), static_cast<int>(_v))); }
        if (_v == 2ULL) { _ftlc_sink = reinterpret_cast<std::uint64_t>(__manage_impl(reinterpret_cast<void*>(_v), static_cast<int>(_v))); }
        (void)_ftlc_sink;
        return nullptr;
    }

    void reset() {
        if (fn_ptr_ && manage_imp_) {
            reinterpret_cast<void* (*)(void*, int)>(manage_imp_)(fn_ptr_, 1);
        }
        invoke_imp_ = nullptr;
        manage_imp_ = nullptr;
        fn_ptr_ = nullptr;
    }

    void set_local_fn(std::function<R(Args...)> f) {
        reset();
        if (f) {
            fn_ptr_ = new std::function<R(Args...)>(std::move(f));
            invoke_imp_ = __invoke_np();
            manage_imp_ = __manage_np();
        }
    }

    void copy_from(const Block& o) {
        if (this == &o) return;
        reset();
        if (o.fn_ptr_ && o.manage_imp_) {
            fn_ptr_ = reinterpret_cast<void* (*)(void*, int)>(o.manage_imp_)(o.fn_ptr_, 0);
            invoke_imp_ = o.invoke_imp_;
            manage_imp_ = o.manage_imp_;
        }
    }

    void init_from_abi(const void* raw) {
        if (!raw || raw == make_apple_noop_block()) {
            reset();
            return;
        }
        const auto addr = reinterpret_cast<std::uintptr_t>(raw);
        if ((addr & 7ULL) == 0 && (addr & (1ULL << 63)) == 0 &&
            *static_cast<const std::uint64_t*>(raw) == kMagic) {
            copy_from(*static_cast<const Block*>(raw));
            return;
        }
        if (void* p = unwrap_ns_value_ptr(const_cast<id>(raw))) {
            const auto* b = static_cast<const Block*>(p);
            if (b->magic_ == kMagic) {
                copy_from(*b);
                return;
            }
        }
        if constexpr ((std::is_void_v<R> || std::is_pointer_v<R> || std::is_integral_v<R> || std::is_enum_v<R>) &&
                      sizeof...(Args) <= 2 &&
                      ((std::is_pointer_v<Args> || std::is_integral_v<Args> || std::is_enum_v<Args>) && ...)) {
            static Class c_nsblock = get_class("NSBlock");
            static SEL s_kind = sel("isKindOfClass:");
            if (c_nsblock && msg_send_ffi<signed char>(const_cast<id>(raw), s_kind, c_nsblock)) {
                void* copied = block_copy(const_cast<void*>(raw));
                set_local_fn([copied](Args... a) -> R {
                    std::uint64_t u[4] = { va_slot(a)..., 0, 0 };
                    std::uint64_t r = invoke_apple_block_u64(copied, static_cast<unsigned>(sizeof...(Args)), u[0], u[1]);
                    if constexpr (!std::is_void_v<R>) {
                        if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(static_cast<std::uintptr_t>(r));
                        else return static_cast<R>(r);
                    }
                });
                return;
            }
        }
        reset();
    }

    static Block from_abi(const void* raw) {
        Block b;
        b.init_from_abi(raw);
        return b;
    }

    Block() = default;
    Block(std::nullptr_t) {}
    ~Block() { reset(); }
    Block(const Block& o) {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) copy_from(o);
    }
    Block(Block&& o) noexcept {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) {
            invoke_imp_ = o.invoke_imp_;
            manage_imp_ = o.manage_imp_;
            fn_ptr_ = o.fn_ptr_;
            o.invoke_imp_ = nullptr;
            o.manage_imp_ = nullptr;
            o.fn_ptr_ = nullptr;
        }
    }
    Block& operator=(const Block& o) {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) copy_from(o); else reset();
        return *this;
    }
    Block& operator=(Block&& o) noexcept {
        if (this == &o) return *this;
        reset();
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(&o);
        if (p) {
            invoke_imp_ = o.invoke_imp_;
            manage_imp_ = o.manage_imp_;
            fn_ptr_ = o.fn_ptr_;
            o.invoke_imp_ = nullptr;
            o.manage_imp_ = nullptr;
            o.fn_ptr_ = nullptr;
        }
        return *this;
    }
    Block& operator=(std::nullptr_t) { reset(); return *this; }

    Block(id raw) {
        init_from_abi(raw);
    }
    Block& operator=(id raw) {
        init_from_abi(raw);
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
        } else if constexpr (std::is_pointer_v<R> && !std::is_const_v<std::remove_pointer_t<R>> &&
                             !std::is_convertible_v<F, std::function<R(Args...)>>) {
            set_local_fn([g = std::forward<F>(f)](Args... a) mutable -> R {
                auto _res = g(std::forward<Args>(a)...);
                if constexpr (std::is_pointer_v<decltype(_res)>) return const_cast<R>(_res);
                else return nullptr;
            });
        } else if constexpr (std::is_convertible_v<F, std::function<R(Args...)>>) {
            set_local_fn(std::forward<F>(f));
        }
    }

    operator id() const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        if (!p || !fn_ptr_) return nullptr;
        return ns_value_ptr(new Block(*this));
    }

    explicit operator bool() const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return p && fn_ptr_ != nullptr;
    }
    bool operator==(std::nullptr_t) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return !p || fn_ptr_ == nullptr;
    }
    bool operator!=(std::nullptr_t) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        return p && fn_ptr_ != nullptr;
    }

    R operator()(Args... args) const {
        volatile std::uintptr_t p = reinterpret_cast<std::uintptr_t>(this);
        if (!p || !fn_ptr_ || !invoke_imp_) {
            if constexpr (!std::is_void_v<R>) return R{};
            else return;
        }
        void* args_p = nullptr;
        if constexpr (sizeof...(Args) > 0) {
            std::tuple<std::remove_reference_t<Args>*...> ptrs(&args...);
            args_p = &ptrs;
            if constexpr (std::is_void_v<R>) {
                reinterpret_cast<void (*)(void*, void*, void*)>(invoke_imp_)(fn_ptr_, args_p, nullptr);
            } else {
                R res{};
                reinterpret_cast<void (*)(void*, void*, void*)>(invoke_imp_)(fn_ptr_, args_p, &res);
                return res;
            }
        } else {
            if constexpr (std::is_void_v<R>) {
                reinterpret_cast<void (*)(void*, void*, void*)>(invoke_imp_)(fn_ptr_, nullptr, nullptr);
            } else {
                R res{};
                reinterpret_cast<void (*)(void*, void*, void*)>(invoke_imp_)(fn_ptr_, nullptr, &res);
                return res;
            }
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

template <typename B>
inline B block_from_abi(id raw) {
    if constexpr (is_ftlc_block<std::decay_t<B>>::value) {
        return std::decay_t<B>::from_abi(raw);
    } else {
        return static_cast<B>(raw);
    }
}

template <typename B>
inline id block_to_abi(const B& b) {
    if constexpr (is_ftlc_block<std::decay_t<B>>::value) {
        return static_cast<id>(b);
    } else {
        return reinterpret_cast<id>(b);
    }
}

template <typename... Args>
inline id invoke_id_block(id raw, Args... args) {
    if (!raw) return nullptr;
    auto b = Block<id(Args...)>::from_abi(raw);
    return b ? b(args...) : nullptr;
}

inline id fast_enumerator(id col);

template <typename Sig>
struct EnumBlkRunner {
    static void run_objs(id, const Block<Sig>&) {}
    static void run_dict(id, const Block<Sig>&) {}
};
template <typename R, typename P0, typename P1, typename P2>
struct EnumBlkRunner<R(P0, P1, P2)> {
    static void run_objs(id col, const Block<R(P0, P1, P2)>& blk) {
        if constexpr (std::is_integral_v<std::decay_t<P1>> && std::is_pointer_v<std::decay_t<P2>> &&
                      std::is_constructible_v<P0, id>) {
            if (!col || !blk) return;
            static SEL s_next = sel("nextObject");
            std::size_t idx = 0;
            signed char stop = 0;
            for (id en = fast_enumerator(col), item = nullptr;
                 (item = msg_send_ffi<id>(en, s_next)) != nullptr; ++idx) {
                blk(static_cast<P0>(item), static_cast<P1>(idx), reinterpret_cast<P2>(&stop));
                if (stop) break;
            }
        }
    }
    static void run_dict(id col, const Block<R(P0, P1, P2)>& blk) {
        if constexpr (!std::is_integral_v<std::decay_t<P1>> && std::is_pointer_v<std::decay_t<P2>> &&
                      std::is_constructible_v<P0, id> && std::is_constructible_v<P1, id>) {
            if (!col || !blk) return;
            static SEL s_next = sel("nextObject");
            static SEL s_ofk = sel("objectForKey:");
            signed char stop = 0;
            for (id en = fast_enumerator(col), key = nullptr;
                 (key = msg_send_ffi<id>(en, s_next)) != nullptr; ) {
                id val = msg_send_ffi<id>(col, s_ofk, key);
                blk(static_cast<P0>(key), static_cast<P1>(val), reinterpret_cast<P2>(&stop));
                if (stop) break;
            }
        }
    }
};
template <typename R, typename P0, typename P1>
struct EnumBlkRunner<R(P0, P1)> {
    static void run_objs(id col, const Block<R(P0, P1)>& blk) {
        if constexpr (std::is_pointer_v<std::decay_t<P1>> && std::is_constructible_v<P0, id>) {
            if (!col || !blk) return;
            static SEL s_next = sel("nextObject");
            signed char stop = 0;
            for (id en = fast_enumerator(col), item = nullptr;
                 (item = msg_send_ffi<id>(en, s_next)) != nullptr; ) {
                blk(static_cast<P0>(item), reinterpret_cast<P1>(&stop));
                if (stop) break;
            }
        }
    }
    static void run_dict(id, const Block<R(P0, P1)>&) {}
};

template <typename H>
inline bool try_apple_block_collection_op(id receiver, SEL selector, const H& h) {
    if constexpr (H::is_blk) {
        if (!receiver) return true;
        static SEL s_eo = sel("enumerateObjectsUsingBlock:");
        static SEL s_eko = sel("enumerateKeysAndObjectsUsingBlock:");
        if (selector == s_eo) {
            using BlkT = std::decay_t<decltype(h.val)>;
            EnumBlkRunner<typename BlkT::sig_type>::run_objs(receiver, h.val);
            return true;
        }
        if (selector == s_eko) {
            using BlkT = std::decay_t<decltype(h.val)>;
            EnumBlkRunner<typename BlkT::sig_type>::run_dict(receiver, h.val);
            return true;
        }
    }
    return false;
}

// Objective-C block message sends (e.g. [block copy], [block autorelease], [block release])
template <typename Ret = id, typename Sig>
inline auto msg_send(const Block<Sig>& block, SEL s) {
    if constexpr (std::is_same_v<Ret, void>) {
        (void)s;
        return;
    } else if constexpr (std::is_same_v<Ret, id>) {
        id v = static_cast<id>(block);
        static SEL s_copy = sel("copy");
        static SEL s_mcopy = sel("mutableCopy");
        static SEL s_ret = sel("retain");
        if (v && (s == s_copy || s == s_mcopy || s == s_ret)) _objc_retain(v);
        return v;
    } else {
        (void)s;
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
              !std::is_same_v<std::decay_t<F>, StrongId> &&
              !is_ftlc_block<std::decay_t<F>>::value &&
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

inline id fast_enumerator(id c) {
    if (!c) return nullptr;
    static SEL s_ke = sel("keyEnumerator");
    static SEL s_oe = sel("objectEnumerator");
    static SEL s_resp = sel("respondsToSelector:");
    static SEL s_next = sel("nextObject");
    if (msg_send_ffi<signed char>(c, s_resp, s_ke)) return msg_send_ffi<id>(c, s_ke);
    if (msg_send_ffi<signed char>(c, s_resp, s_oe)) return msg_send_ffi<id>(c, s_oe);
    if (msg_send_ffi<signed char>(c, s_resp, s_next)) return c;
    return nullptr;
}

inline id retain_autorelease(id obj) {
    if (!obj) return nullptr;
    _objc_retain(obj);
    static SEL s_ar = sel("autorelease");
    return msg_send<id>(obj, s_ar);
}

inline id subscript_get(id receiver, id key) {
    if (!receiver) return nullptr;
    static SEL s_sub = sel("objectForKeyedSubscript:");
    static SEL s_resp = sel("respondsToSelector:");
    if (!msg_send<signed char>(receiver, s_resp, s_sub)) return nullptr;
    return retain_autorelease(msg_send<id>(receiver, s_sub, key));
}
inline id subscript_get(id receiver, unsigned long idx) {
    if (!receiver) return nullptr;
    static SEL s_sub = sel("objectAtIndexedSubscript:");
    static SEL s_resp = sel("respondsToSelector:");
    if (!msg_send<signed char>(receiver, s_resp, s_sub)) return nullptr;
    return retain_autorelease(msg_send<id>(receiver, s_sub, idx));
}
inline id subscript_get(id receiver, long idx) {
    return subscript_get(receiver, static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, int idx) {
    return subscript_get(receiver, static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, unsigned int idx) {
    return subscript_get(receiver, static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, long long idx) {
    return subscript_get(receiver, static_cast<unsigned long>(idx));
}
inline id subscript_get(id receiver, unsigned long long idx) {
    return subscript_get(receiver, static_cast<unsigned long>(idx));
}

template <typename T>
inline std::uint64_t va_slot(T v) {
    if constexpr (std::is_same_v<std::decay_t<T>, StrongId>) {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(v.p));
    } else if constexpr (std::is_same_v<std::decay_t<T>, AnyVoidPtr>) {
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

inline id format_varargs_nsstring(id receiver, SEL selector, id fixed, std::uint64_t* slots, const bool* is_int, std::size_t nargs, bool is_void_ret) {
    if (fixed && nargs > 0) {
        const char* fstr = msg_send<const char*>(fixed, sel("UTF8String"));
        if (fstr) {
            std::size_t idx = 0;
            for (const char* p = fstr; *p && idx < nargs; ++p) {
                if (*p != '%') continue;
                ++p;
                if (*p == '%') continue;
                while (*p && (*p == '-' || *p == '+' || *p == ' ' || *p == '#' || *p == '0' ||
                              (*p >= '0' && *p <= '9') || *p == '.' || *p == '*' ||
                              *p == 'h' || *p == 'l' || *p == 'q' || *p == 'z' || *p == 't' || *p == 'j')) {
                    if (*p == '*') ++idx;
                    ++p;
                }
                if (!*p) break;
                if (*p == '@' && idx < nargs) {
                    if (is_int[idx] || (slots[idx] != 0 && slots[idx] < 0x100000000ULL)) {
                        slots[idx] = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
                            msg_send<id>(get_class("NSNumber"), sel("numberWithLong:"), static_cast<long>(slots[idx]))));
                    } else if (slots[idx] >= 0xFFFF000000000000ULL) {
                        slots[idx] = 0;
                    }
                }
                ++idx;
            }
        }
    }
    if (is_void_ret) {
        id alloced = msg_send<id>(get_class("NSString"), sel("alloc"));
        in_varargs_flag() = true;
        id formatted = msg_send<id>(alloced, sel("initWithFormat:arguments:"), fixed, reinterpret_cast<char*>(slots));
        in_varargs_flag() = false;
        if (receiver && formatted) msg_send<void>(receiver, sel("appendString:"), formatted);
        return nullptr;
    }
    static SEL s_iwf = sel("initWithFormat:");
    if (selector == s_iwf) {
        in_varargs_flag() = true;
        id r = msg_send<id>(receiver, sel("initWithFormat:arguments:"), fixed, reinterpret_cast<char*>(slots));
        in_varargs_flag() = false;
        return r;
    }
    id alloced = msg_send<id>(receiver, sel("alloc"));
    in_varargs_flag() = true;
    id r = msg_send<id>(alloced, sel("initWithFormat:arguments:"), fixed, reinterpret_cast<char*>(slots));
    in_varargs_flag() = false;
    return r;
}

template <typename Ret = id, typename Fixed, typename... Args>
inline Ret msg_send_varargs(id receiver, SEL selector, Fixed fixed, Args... args) {
    std::uint64_t slots[(sizeof...(Args) > 0 ? sizeof...(Args) : 1) + 8] = { va_slot(args)... };
    const bool is_int[(sizeof...(Args) > 0 ? sizeof...(Args) : 1)] = {
        (std::is_integral_v<std::decay_t<Args>> || std::is_enum_v<std::decay_t<Args>>)...
    };
    id fix_id = nullptr;
    if constexpr (std::is_same_v<std::decay_t<Fixed>, id> || std::is_same_v<std::decay_t<Fixed>, StrongId> || std::is_pointer_v<std::decay_t<Fixed>>) {
        fix_id = reinterpret_cast<id>(static_cast<id>(fixed));
    }
    id res = format_varargs_nsstring(receiver, selector, fix_id, slots, is_int, sizeof...(Args), std::is_void_v<Ret>);
    if constexpr (!std::is_void_v<Ret>) {
        return reinterpret_cast<Ret>(res);
    }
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

template <typename Ret = id, typename... Args>
inline Ret msg_send_nil_term(id receiver, SEL selector, Args... args) {
    id raw[sizeof...(Args) > 0 ? sizeof...(Args) : 1] = { to_id(args)... };
    std::size_t n = 0;
    for (std::size_t i = 0; i < sizeof...(Args); ++i) {
        if (!raw[i]) break;
        ++n;
    }
    const char* sname = sel_name(selector);
    if (sname && (std::strcmp(sname, "dictionaryWithObjectsAndKeys:") == 0 ||
                  std::strcmp(sname, "initWithObjectsAndKeys:") == 0)) {
        const std::size_t pairs = n / 2;
        id vals[sizeof...(Args) > 1 ? sizeof...(Args) / 2 : 1] = {};
        id keys[sizeof...(Args) > 1 ? sizeof...(Args) / 2 : 1] = {};
        for (std::size_t i = 0; i < pairs; ++i) {
            vals[i] = raw[2 * i];
            keys[i] = raw[2 * i + 1];
        }
        SEL target = (sname[0] == 'i') ? sel("initWithObjects:forKeys:count:")
                                       : sel("dictionaryWithObjects:forKeys:count:");
        return msg_send<Ret>(receiver, target, vals, keys, static_cast<unsigned long>(pairs));
    }
    SEL target = (sname && sname[0] == 'i') ? sel("initWithObjects:count:")
                 : (sname && sname[0] == 's') ? sel("setWithObjects:count:")
                 : (sname && sname[0] == 'o') ? sel("orderedSetWithObjects:count:")
                 : sel("arrayWithObjects:count:");
    return msg_send<Ret>(receiver, target, raw, static_cast<unsigned long>(n));
}

inline id _objc_retain(id obj) {
    if (!obj) return nullptr;
    auto ogc = reinterpret_cast<Class (*)(id)>(static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
    if (!ogc(obj)) return obj;
    auto fn = reinterpret_cast<id (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_retain.target));
    return fn(obj);
}

inline void _objc_release(id obj) {
    if (!obj) return;
    auto ogc = reinterpret_cast<Class (*)(id)>(static_cast<std::uintptr_t>(detail::slot_object_getClass.target));
    if (!ogc(obj)) return;
    auto fn = reinterpret_cast<void (*)(id)>(static_cast<std::uintptr_t>(detail::slot_objc_release.target));
    fn(obj);
}

template <typename T>
inline int retain_capture(const T& v) {
    if constexpr (std::is_same_v<std::decay_t<T>, StrongId>) {
        if (v.p) _objc_retain(v.p);
    } else if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        if (v) _objc_retain(const_cast<void*>(static_cast<const void*>(v)));
    }
    return 0;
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

inline void add_protocol(Class cls, const char* proto_name) {
    if (!cls || !proto_name) return;
    static auto fn = reinterpret_cast<signed char (*)(Class, Protocol)>(dlsym_default("class_addProtocol"));
    if (!fn) return;
    if (Protocol p = get_protocol(proto_name)) fn(cls, p);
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

// Shared table-driven synthesized @property and KVC ivar getter/setter dispatch.
enum class SynthGetKind : std::uint8_t {
    None = 0,
    U64,
    I32,
    U32,
    I16,
    U16,
    I8,
    U8,
    F64,
    F32,
    Struct,
};

enum class SynthSetKind : std::uint8_t {
    None = 0,
    StrongId,
    CopyId,
    U64,
    I32,
    I16,
    I8,
    Bool,
    F64,
    F32,
    Struct,
};

struct SynthPropEntry {
    const char* getter_sel;
    const char* setter_sel;
    void* (*base_fn)(const void*);
    void (*copy_fn)(void*, const void*);
    std::uint32_t offset;
    std::uint32_t size;
    SynthGetKind get_kind;
    SynthSetKind set_kind;
};

struct SynthTableSlot {
    Class cls = nullptr;
    SEL sel = nullptr;
    void* (*base_fn)(const void*) = nullptr;
    void (*copy_fn)(void*, const void*) = nullptr;
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
};

struct SynthPropTable {
    SynthTableSlot* slots = nullptr;
    std::size_t cap = 0;
    std::size_t count = 0;
};

#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
inline SynthPropTable& synth_prop_table() {
    return *reinterpret_cast<SynthPropTable*>(::ftlc_objc_synth_prop_table());
}
#else
inline SynthPropTable& synth_prop_table() {
    static SynthPropTable t{};
    return t;
}
#endif

inline std::size_t synth_slot_hash(Class cls, SEL s) noexcept {
    const std::uint64_t a = reinterpret_cast<std::uintptr_t>(cls);
    const std::uint64_t b = reinterpret_cast<std::uintptr_t>(s);
    const std::uint64_t h = (a * 0x9e3779b97f4a7c15ULL) ^ (b * 0xbf58476d1ce4e5b9ULL);
    return static_cast<std::size_t>(h ^ (h >> 32));
}

inline void synth_table_insert(Class cls, SEL s, void* (*base_fn)(const void*),
                               void (*copy_fn)(void*, const void*),
                               std::uint32_t offset, std::uint32_t size) {
    auto& t = synth_prop_table();
    if ((t.count + 1) * 2 > t.cap) {
        const std::size_t new_cap = t.cap ? (t.cap * 2) : 4096;
        auto* ns = new SynthTableSlot[new_cap]{};
        const std::size_t mask = new_cap - 1;
        for (std::size_t i = 0; i < t.cap; ++i) {
            if (!t.slots[i].cls) continue;
            std::size_t idx = synth_slot_hash(t.slots[i].cls, t.slots[i].sel) & mask;
            while (ns[idx].cls) idx = (idx + 1) & mask;
            ns[idx] = t.slots[i];
        }
        delete[] t.slots;
        t.slots = ns;
        t.cap = new_cap;
    }
    const std::size_t mask = t.cap - 1;
    std::size_t idx = synth_slot_hash(cls, s) & mask;
    while (t.slots[idx].cls) {
        if (t.slots[idx].cls == cls && t.slots[idx].sel == s) {
            t.slots[idx].base_fn = base_fn;
            t.slots[idx].copy_fn = copy_fn;
            t.slots[idx].offset = offset;
            t.slots[idx].size = size;
            return;
        }
        idx = (idx + 1) & mask;
    }
    t.slots[idx] = SynthTableSlot{cls, s, base_fn, copy_fn, offset, size};
    ++t.count;
}

[[gnu::noinline]] inline const SynthTableSlot* synth_find_slot(id self, SEL _cmd, void*& out_ptr) {
    Class ceil = synth_super_ceil();
    if (ceil) synth_super_ceil() = nullptr;
    if (!self || !_cmd) return nullptr;
    const auto& t = synth_prop_table();
    if (!t.cap) return nullptr;
    const std::size_t mask = t.cap - 1;
    for (Class c = ceil ? ceil : object_get_class(self); c; c = class_get_superclass(c)) {
        std::size_t idx = synth_slot_hash(c, _cmd) & mask;
        for (;;) {
            const SynthTableSlot& sl = t.slots[idx];
            if (!sl.cls) break;
            if (sl.cls == c && sl.sel == _cmd) {
                void* base = sl.base_fn(self);
                out_ptr = base ? static_cast<void*>(static_cast<char*>(base) + sl.offset) : nullptr;
                return &sl;
            }
            idx = (idx + 1) & mask;
        }
    }
    return nullptr;
}

extern "C" [[gnu::noinline]] inline std::uint64_t __ftlc_synth_get_u64(id self, SEL _cmd) {
    void* p = nullptr;
    std::uint64_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_u64, __ftlc_synth_get_u64(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::int32_t __ftlc_synth_get_i32(id self, SEL _cmd) {
    void* p = nullptr;
    std::int32_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_i32, __ftlc_synth_get_i32(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::uint32_t __ftlc_synth_get_u32(id self, SEL _cmd) {
    void* p = nullptr;
    std::uint32_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_u32, __ftlc_synth_get_u32(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::int16_t __ftlc_synth_get_i16(id self, SEL _cmd) {
    void* p = nullptr;
    std::int16_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_i16, __ftlc_synth_get_i16(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::uint16_t __ftlc_synth_get_u16(id self, SEL _cmd) {
    void* p = nullptr;
    std::uint16_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_u16, __ftlc_synth_get_u16(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::int8_t __ftlc_synth_get_i8(id self, SEL _cmd) {
    void* p = nullptr;
    std::int8_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_i8, __ftlc_synth_get_i8(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline std::uint8_t __ftlc_synth_get_u8(id self, SEL _cmd) {
    void* p = nullptr;
    std::uint8_t v = 0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_u8, __ftlc_synth_get_u8(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline double __ftlc_synth_get_f64(id self, SEL _cmd) {
    void* p = nullptr;
    double v = 0.0;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_f64, __ftlc_synth_get_f64(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline float __ftlc_synth_get_f32(id self, SEL _cmd) {
    void* p = nullptr;
    float v = 0.0f;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(&v, p, sizeof(v));
    return v;
}
FTLC_NATIVE_PTR_INLINE_CALL(__ftlc_np_synth_get_f32, __ftlc_synth_get_f32(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_get_struct(void* sret, id self, SEL _cmd) {
    void* p = nullptr;
    const SynthTableSlot* sl = synth_find_slot(self, _cmd, p);
    if (!sl || !p || !sret) return;
    if (sl->copy_fn) sl->copy_fn(sret, p);
    else __builtin_memcpy(sret, p, sl->size);
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_get_struct, __ftlc_synth_get_struct(reinterpret_cast<void*>(_v), reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_strong(id self, SEL _cmd, id val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) store_strong(&static_cast<StrongId*>(p)->p, val);
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_strong, __ftlc_synth_set_strong(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), reinterpret_cast<id>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_copy(id self, SEL _cmd, id val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) store_copy(&static_cast<StrongId*>(p)->p, val);
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_copy, __ftlc_synth_set_copy(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), reinterpret_cast<id>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_u64(id self, SEL _cmd, std::uint64_t val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_u64, __ftlc_synth_set_u64(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<std::uint64_t>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_i32(id self, SEL _cmd, std::uint32_t val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_i32, __ftlc_synth_set_i32(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<std::uint32_t>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_i16(id self, SEL _cmd, std::uint16_t val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_i16, __ftlc_synth_set_i16(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<std::uint16_t>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_i8(id self, SEL _cmd, std::uint8_t val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_i8, __ftlc_synth_set_i8(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<std::uint8_t>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_bool(id self, SEL _cmd, bool val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) *static_cast<bool*>(p) = val;
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_bool, __ftlc_synth_set_bool(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<bool>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_f64(id self, SEL _cmd, double val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_f64, __ftlc_synth_set_f64(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<double>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_f32(id self, SEL _cmd, float val) {
    void* p = nullptr;
    if (synth_find_slot(self, _cmd, p) && p) __builtin_memcpy(p, &val, sizeof(val));
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_f32, __ftlc_synth_set_f32(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), static_cast<float>(_v)))

extern "C" [[gnu::noinline]] inline void __ftlc_synth_set_struct(id self, SEL _cmd, const void* src) {
    void* p = nullptr;
    const SynthTableSlot* sl = synth_find_slot(self, _cmd, p);
    if (!sl || !p || !src) return;
    if (sl->copy_fn) sl->copy_fn(p, src);
    else __builtin_memcpy(p, src, sl->size);
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_synth_set_struct, __ftlc_synth_set_struct(reinterpret_cast<id>(_v), reinterpret_cast<SEL>(_v), reinterpret_cast<const void*>(_v)))

inline void* synth_getter_imp(SynthGetKind k) {
    switch (k) {
        case SynthGetKind::U64: return __ftlc_np_synth_get_u64();
        case SynthGetKind::I32: return __ftlc_np_synth_get_i32();
        case SynthGetKind::U32: return __ftlc_np_synth_get_u32();
        case SynthGetKind::I16: return __ftlc_np_synth_get_i16();
        case SynthGetKind::U16: return __ftlc_np_synth_get_u16();
        case SynthGetKind::I8: return __ftlc_np_synth_get_i8();
        case SynthGetKind::U8: return __ftlc_np_synth_get_u8();
        case SynthGetKind::F64: return __ftlc_np_synth_get_f64();
        case SynthGetKind::F32: return __ftlc_np_synth_get_f32();
        case SynthGetKind::Struct: return __ftlc_np_synth_get_struct();
        default: return nullptr;
    }
}

inline void* synth_setter_imp(SynthSetKind k) {
    switch (k) {
        case SynthSetKind::StrongId: return __ftlc_np_synth_set_strong();
        case SynthSetKind::CopyId: return __ftlc_np_synth_set_copy();
        case SynthSetKind::U64: return __ftlc_np_synth_set_u64();
        case SynthSetKind::I32: return __ftlc_np_synth_set_i32();
        case SynthSetKind::I16: return __ftlc_np_synth_set_i16();
        case SynthSetKind::I8: return __ftlc_np_synth_set_i8();
        case SynthSetKind::Bool: return __ftlc_np_synth_set_bool();
        case SynthSetKind::F64: return __ftlc_np_synth_set_f64();
        case SynthSetKind::F32: return __ftlc_np_synth_set_f32();
        case SynthSetKind::Struct: return __ftlc_np_synth_set_struct();
        default: return nullptr;
    }
}

inline bool is_synth_imp(void* imp) {
    if (!imp) return false;
    static void* const kImps[] = {
        __ftlc_np_synth_get_u64(), __ftlc_np_synth_get_i32(), __ftlc_np_synth_get_u32(),
        __ftlc_np_synth_get_i16(), __ftlc_np_synth_get_u16(), __ftlc_np_synth_get_i8(),
        __ftlc_np_synth_get_u8(), __ftlc_np_synth_get_f64(), __ftlc_np_synth_get_f32(),
        __ftlc_np_synth_get_struct(),
        __ftlc_np_synth_set_strong(), __ftlc_np_synth_set_copy(), __ftlc_np_synth_set_u64(),
        __ftlc_np_synth_set_i32(), __ftlc_np_synth_set_i16(), __ftlc_np_synth_set_i8(),
        __ftlc_np_synth_set_bool(), __ftlc_np_synth_set_f64(), __ftlc_np_synth_set_f32(),
        __ftlc_np_synth_set_struct(),
    };
    for (void* p : kImps) {
        if (p == imp) return true;
    }
    return false;
}

template <typename F>
inline void synth_copy_assign(void* d, const void* s) {
    *static_cast<F*>(d) = *static_cast<const F*>(s);
}

template <typename FieldT, bool IsCopy>
constexpr SynthPropEntry make_synth_prop(const char* getter_sel, const char* setter_sel,
                                         void* (*base_fn)(const void*), std::uint32_t offset) {
    using RawT = std::remove_reference_t<FieldT>;
    using F = std::remove_cv_t<RawT>;
    if constexpr (std::is_array_v<F>) {
        return SynthPropEntry{nullptr, nullptr, nullptr, nullptr, 0, 0, SynthGetKind::None, SynthSetKind::None};
    } else {
        const char* eff_set = std::is_const_v<RawT> ? nullptr : setter_sel;
        void (*copy_fn)(void*, const void*) = nullptr;
        SynthGetKind gk = SynthGetKind::None;
        SynthSetKind sk = SynthSetKind::None;
        if constexpr (std::is_same_v<F, StrongId>) {
            gk = SynthGetKind::U64;
            sk = IsCopy ? SynthSetKind::CopyId : SynthSetKind::StrongId;
        } else if constexpr (std::is_same_v<F, AnyVoidPtr> || std::is_pointer_v<F>) {
            gk = SynthGetKind::U64;
            sk = SynthSetKind::U64;
        } else if constexpr (std::is_same_v<F, bool>) {
            gk = SynthGetKind::U8;
            sk = SynthSetKind::Bool;
        } else if constexpr (std::is_same_v<F, float>) {
            gk = SynthGetKind::F32;
            sk = SynthSetKind::F32;
        } else if constexpr (std::is_same_v<F, double>) {
            gk = SynthGetKind::F64;
            sk = SynthSetKind::F64;
        } else if constexpr (std::is_enum_v<F>) {
            using U = std::underlying_type_t<F>;
            if constexpr (sizeof(U) == 1) { gk = std::is_signed_v<U> ? SynthGetKind::I8 : SynthGetKind::U8; sk = SynthSetKind::I8; }
            else if constexpr (sizeof(U) == 2) { gk = std::is_signed_v<U> ? SynthGetKind::I16 : SynthGetKind::U16; sk = SynthSetKind::I16; }
            else if constexpr (sizeof(U) == 4) { gk = std::is_signed_v<U> ? SynthGetKind::I32 : SynthGetKind::U32; sk = SynthSetKind::I32; }
            else { gk = SynthGetKind::U64; sk = SynthSetKind::U64; }
        } else if constexpr (std::is_integral_v<F>) {
            if constexpr (sizeof(F) == 1) { gk = std::is_signed_v<F> ? SynthGetKind::I8 : SynthGetKind::U8; sk = SynthSetKind::I8; }
            else if constexpr (sizeof(F) == 2) { gk = std::is_signed_v<F> ? SynthGetKind::I16 : SynthGetKind::U16; sk = SynthSetKind::I16; }
            else if constexpr (sizeof(F) == 4) { gk = std::is_signed_v<F> ? SynthGetKind::I32 : SynthGetKind::U32; sk = SynthSetKind::I32; }
            else { gk = SynthGetKind::U64; sk = SynthSetKind::U64; }
        } else if constexpr (std::is_class_v<F> || std::is_union_v<F>) {
            gk = SynthGetKind::Struct;
            sk = SynthSetKind::Struct;
            if constexpr (!std::is_trivially_copyable_v<F>) {
                if constexpr (!std::is_const_v<RawT> && std::is_copy_assignable_v<F>) {
                    copy_fn = &synth_copy_assign<F>;
                } else {
                    eff_set = nullptr;
                }
            }
        }
        return SynthPropEntry{getter_sel, eff_set, base_fn, copy_fn, offset, static_cast<std::uint32_t>(sizeof(F)), gk, sk};
    }
}

inline void register_synth_props(Class cls, const SynthPropEntry* entries, std::size_t count) {
    if (!cls || !entries || count == 0) return;
    auto add_fn = reinterpret_cast<signed char (*)(Class, SEL, void*, const char*)>(
        static_cast<std::uintptr_t>(detail::slot_class_addMethod.target));
    for (std::size_t i = 0; i < count; ++i) {
        const auto& e = entries[i];
        if (!e.base_fn) continue;
        if (e.getter_sel && e.get_kind != SynthGetKind::None) {
            if (void* imp = synth_getter_imp(e.get_kind)) {
                SEL gs = sel(e.getter_sel);
                if (add_fn(cls, gs, imp, "@@:") != 0) {
                    synth_table_insert(cls, gs, e.base_fn, e.copy_fn, e.offset, e.size);
                }
            }
        }
        if (e.setter_sel && e.set_kind != SynthSetKind::None) {
            if (void* imp = synth_setter_imp(e.set_kind)) {
                SEL ss = sel(e.setter_sel);
                if (add_fn(cls, ss, imp, "@@:") != 0) {
                    synth_table_insert(cls, ss, e.base_fn, e.copy_fn, e.offset, e.size);
                }
            }
        }
    }
}

#define FTLC_SYNTH_PROP(get_s, set_s, base_fn, ivp, fld, is_cpy) \
    ::ftlc_objc::make_synth_prop<decltype((ivp)->fld), is_cpy>( \
        get_s, set_s, base_fn, \
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&reinterpret_cast<const volatile char&>((ivp)->fld)) - 0x1000ULL))

#define FTLC_SYNTH_PROP_CX(get_s, set_s, base_fn, IvStruct, fld, is_cpy) \
    ::ftlc_objc::make_synth_prop<decltype(std::declval<IvStruct>().fld), is_cpy>( \
        get_s, set_s, base_fn, static_cast<std::uint32_t>(__builtin_offsetof(IvStruct, fld)))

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
    if (!s) s = "";
    static Class cls = get_class("NSString");
    static SEL s_alloc = sel("alloc");
    static SEL s_init = sel("initWithUTF8String:");
    return msg_send<id>(msg_send<id>(cls, s_alloc), s_init, s);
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
    if (!receiver || !key) return;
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

// Direct Class / SEL lookups (avoids 100k+ static local variables / lambdas / guards in large projects).
#define FTLC_CLASS(name_literal) (::ftlc_objc::get_class(name_literal))
#define FTLC_SEL(name_literal)   (::ftlc_objc::sel(name_literal))

#endif  // FTLC_OBJC_HPP
