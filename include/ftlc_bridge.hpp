#pragma once

#include "ftlc_objc.hpp"
#include "swift_rt.hpp"

#include <cstdint>
#include <optional>
#include <type_traits>

// Automatic Swift <-> Objective-C value/object marshaling for stlc.
namespace ftlc_bridge {

struct ObjCObject;

// --- Swift -> Obj-C marshaling ---

inline ::ftlc_objc::id to_objc(const std::string& s) {
    return ::ftlc_objc::ns_string(s.c_str());
}

inline ::ftlc_objc::id to_objc(const char* s) {
    return ::ftlc_objc::ns_string(s ? s : "");
}

inline ::ftlc_objc::id to_objc(const ::swiftrt::Array<std::string>& arr) {
    static ::ftlc_objc::Class cls = ::ftlc_objc::get_class("NSMutableArray");
    static ::ftlc_objc::SEL s_arr = ::ftlc_objc::sel("arrayWithCapacity:");
    static ::ftlc_objc::SEL s_add = ::ftlc_objc::sel("addObject:");
    ::ftlc_objc::id m = ::ftlc_objc::msg_send<::ftlc_objc::id>(
        cls, s_arr, static_cast<unsigned long>(arr.size()));
    for (std::size_t i = 0; i < arr.size(); ++i) {
        ::ftlc_objc::msg_send<void>(m, s_add, to_objc(arr[i]));
    }
    return m;
}

inline long to_objc(std::int64_t v) { return static_cast<long>(v); }
template <typename _L> requires (std::is_same_v<_L, long> && !std::is_same_v<long, std::int64_t>)
inline long to_objc(_L v) { return v; }
template <typename _LL> requires (std::is_same_v<_LL, long long> && !std::is_same_v<long long, std::int64_t>)
inline long to_objc(_LL v) { return static_cast<long>(v); }
inline long to_objc(int v) { return static_cast<long>(v); }
inline long to_objc(short v) { return static_cast<long>(v); }
inline long to_objc(signed char v) { return static_cast<long>(v); }
inline unsigned long to_objc(std::uint64_t v) { return static_cast<unsigned long>(v); }
template <typename _UL> requires (std::is_same_v<_UL, unsigned long> && !std::is_same_v<unsigned long, std::uint64_t>)
inline unsigned long to_objc(_UL v) { return v; }
template <typename _ULL> requires (std::is_same_v<_ULL, unsigned long long> && !std::is_same_v<unsigned long long, std::uint64_t>)
inline unsigned long to_objc(_ULL v) { return static_cast<unsigned long>(v); }
inline unsigned long to_objc(unsigned int v) { return static_cast<unsigned long>(v); }
inline unsigned long to_objc(unsigned short v) { return static_cast<unsigned long>(v); }
inline unsigned long to_objc(unsigned char v) { return static_cast<unsigned long>(v); }
inline double to_objc(double v) { return v; }
inline float to_objc(float v) { return v; }
inline signed char to_objc(bool v) { return static_cast<signed char>(v ? 1 : 0); }
inline ::ftlc_objc::id to_objc(::ftlc_objc::id v) { return v; }
inline ::ftlc_objc::id to_objc(std::nullptr_t) { return nullptr; }
inline ::ftlc_objc::id to_objc(std::nullopt_t) { return nullptr; }
inline ::ftlc_objc::id to_objc(const ::swiftrt::Any&) { return nullptr; }

// Base wrapper for bridged Objective-C class instances used from Swift.
struct ObjCObject {
    using _has_any_ctor = void;
    mutable ::ftlc_objc::id raw = nullptr;
    ObjCObject() = default;
    ObjCObject(::ftlc_objc::id r) : raw(r) {}
    ObjCObject(std::nullptr_t) : raw(nullptr) {}
    ObjCObject(std::nullopt_t) : raw(nullptr) {}
    template <typename _SwAny> requires std::is_same_v<std::decay_t<_SwAny>, ::swiftrt::Any>
    ObjCObject(const _SwAny&) : raw(nullptr) {}
    template <typename _T>
    requires (!std::is_same_v<std::decay_t<_T>, ObjCObject> && !std::is_base_of_v<ObjCObject, std::decay_t<_T>> &&
              !std::is_same_v<std::decay_t<_T>, ::swiftrt::Any> && !std::is_same_v<std::decay_t<_T>, ::ftlc_objc::id> &&
              !std::is_same_v<std::decay_t<_T>, std::nullptr_t> && !std::is_same_v<std::decay_t<_T>, std::nullopt_t> &&
              !::swiftrt::is_optional_v<std::decay_t<_T>>)
    explicit ObjCObject(const _T&) : raw(nullptr) {}
    template <typename _A0, typename _A1, typename... _As>
    ObjCObject(const _A0&, const _A1&, const _As&...) : raw(nullptr) {}
    operator ::ftlc_objc::id() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    bool operator==(const ObjCObject& o) const { return raw == o.raw; }
    bool operator!=(const ObjCObject& o) const { return raw != o.raw; }
    bool operator==(std::nullptr_t) const { return raw == nullptr; }
    bool operator!=(std::nullptr_t) const { return raw != nullptr; }
    bool operator==(std::nullopt_t) const { return raw == nullptr; }
    bool operator!=(std::nullopt_t) const { return raw != nullptr; }
    ObjCObject copy() const {
        return ObjCObject(raw ? ::ftlc_objc::msg_send<::ftlc_objc::id>(raw, ::ftlc_objc::sel("copy")) : nullptr);
    }
    ObjCObject mutableCopy() const {
        return ObjCObject(raw ? ::ftlc_objc::msg_send<::ftlc_objc::id>(raw, ::ftlc_objc::sel("mutableCopy")) : nullptr);
    }
    template <typename... _A>
    ::ftlc_objc::id perform(const _A&...) const { return nullptr; }
};

inline ::ftlc_objc::id to_objc(const ObjCObject& o) { return o.raw; }

template <typename T>
inline void bind_self(T& inst, ::ftlc_objc::id self) {
    if constexpr (requires { inst.raw = self; }) inst.raw = self;
}

template <typename Ret>
struct AnyBlock : ObjCObject {
    using _is_any_block = void;
    using ObjCObject::ObjCObject;
    template <typename... Args>
    Ret operator()(Args&&...) const {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
    }
};

// Swift RawRepresentable NSString-backed extensible enum wrapper
// (NSAttributedString.Key, NSNotification.Name, NSPasteboard.PasteboardType, NSAppearance.Name, etc.)
struct NSStringName {
    std::string rawValue{};
    NSStringName() = default;
    NSStringName(std::string s) : rawValue(std::move(s)) {}
    NSStringName(const char* s) : rawValue(s ? s : "") {}
    NSStringName(::ftlc_objc::id r) {
        if (r) {
            static ::ftlc_objc::SEL s_utf8 = ::ftlc_objc::sel("UTF8String");
            const char* p = ::ftlc_objc::msg_send<const char*>(r, s_utf8);
            if (p) rawValue = p;
        }
    }
    NSStringName(const ::swiftrt::Any&) {}
    template <typename _D> requires requires { typename std::decay_t<_D>::_is_ftlc_dot; }
    NSStringName(const _D&) {}
    operator ::ftlc_objc::id() const { return to_objc(rawValue); }
    operator std::string() const { return rawValue; }
    operator std::string_view() const { return rawValue; }
    static const NSStringName h264;
    static const NSStringName hevc;
    static const NSStringName jpeg;
    static const NSStringName documentType;
    static const NSStringName calibratedRGB;
    static const NSStringName deviceRGB;
    static const NSStringName sRGB;
    static const NSStringName genericRGB;
    std::string takeUnretainedValue() const { return rawValue; }
    bool operator==(const NSStringName& o) const { return rawValue == o.rawValue; }
    bool operator!=(const NSStringName& o) const { return rawValue != o.rawValue; }
    bool operator==(const std::string& o) const { return rawValue == o; }
    bool operator!=(const std::string& o) const { return rawValue != o; }
    friend bool operator==(const std::string& a, const NSStringName& b) { return a == b.rawValue; }
    friend bool operator!=(const std::string& a, const NSStringName& b) { return a != b.rawValue; }
    std::string operator+(const NSStringName& o) const { return rawValue + o.rawValue; }
    std::string operator+(const std::string& o) const { return rawValue + o; }
    friend std::string operator+(const std::string& a, const NSStringName& b) { return a + b.rawValue; }
    bool operator<(const NSStringName& o) const { return rawValue < o.rawValue; }
};
inline const NSStringName NSStringName::h264{"avc1"};
inline const NSStringName NSStringName::hevc{"hvc1"};
inline const NSStringName NSStringName::jpeg{"jpeg"};
inline const NSStringName NSStringName::documentType{"DocumentType"};
inline const NSStringName NSStringName::calibratedRGB{"NSCalibratedRGBColorSpace"};
inline const NSStringName NSStringName::deviceRGB{"NSDeviceRGBColorSpace"};
inline const NSStringName NSStringName::sRGB{"kCGColorSpaceSRGB"};
inline const NSStringName NSStringName::genericRGB{"NSGenericRGBColorSpace"};
inline ::ftlc_objc::id to_objc(const ::swiftrt::EmptyInit&) { return nullptr; }
inline ::ftlc_objc::id to_objc(const NSStringName& n) { return to_objc(n.rawValue); }

template <typename T>
requires (!std::is_base_of_v<ObjCObject, std::decay_t<T>> &&
          !std::is_same_v<std::decay_t<T>, std::string> &&
          !std::is_same_v<std::decay_t<T>, ::swiftrt::Array<std::string>> &&
          !std::is_same_v<std::decay_t<T>, ::swiftrt::Any> &&
          !std::is_same_v<std::decay_t<T>, std::nullptr_t> &&
          !std::is_same_v<std::decay_t<T>, std::nullopt_t> &&
          !std::is_arithmetic_v<std::decay_t<T>> &&
          !std::is_pointer_v<std::decay_t<T>> &&
          !::swiftrt::is_optional_v<std::decay_t<T>>)
inline auto to_objc(const T& v) {
    if constexpr (std::is_enum_v<std::decay_t<T>>) {
        return static_cast<long>(v);
    } else if constexpr (std::is_trivially_copyable_v<std::decay_t<T>> &&
                         (requires { v.origin; v.size; } || requires { v.width; v.height; } ||
                          requires { v.x; v.y; } || requires { v.location; v.length; } ||
                          requires { v.top; v.left; v.bottom; v.right; } ||
                          (std::is_standard_layout_v<std::decay_t<T>> && !std::is_empty_v<std::decay_t<T>> &&
                           !requires { v.raw; } && !requires { v.rawValue; } && !requires { v.lowerBound; } &&
                           !requires { typename std::decay_t<T>::_is_ftlc_dot; }))) {
        return v;
    } else if constexpr (requires { v.raw; }) {
        return static_cast<::ftlc_objc::id>(v.raw);
    } else if constexpr (requires { v.rawValue; }) {
        return to_objc(v.rawValue);
    } else {
        return static_cast<::ftlc_objc::id>(nullptr);
    }
}

template <typename T>
inline auto to_objc(const std::optional<T>& o) {
    if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) {
        return o.has_value() ? to_objc(*o) : static_cast<decltype(to_objc(*o))>(0);
    } else {
        using R = decltype(to_objc(*o));
        if constexpr (std::is_void_v<R>) {
            return static_cast<::ftlc_objc::id>(nullptr);
        } else if constexpr (std::is_pointer_v<R>) {
            return o.has_value() ? to_objc(*o) : static_cast<R>(nullptr);
        } else {
            return o.has_value() ? to_objc(*o) : R{};
        }
    }
}

// --- Obj-C -> Swift marshaling ---

template <typename T>
inline T from_objc(::ftlc_objc::id v) {
    if constexpr (std::is_same_v<T, ::ftlc_objc::id>) {
        return v;
    } else if constexpr (std::is_same_v<T, std::string>) {
        if (!v) return std::string("");
        static ::ftlc_objc::SEL s_utf8 = ::ftlc_objc::sel("UTF8String");
        const char* p = ::ftlc_objc::msg_send<const char*>(v, s_utf8);
        return std::string(p ? p : "");
    } else if constexpr (std::is_same_v<T, ::swiftrt::Array<std::string>>) {
        ::swiftrt::Array<std::string> out;
        if (!v) return out;
        static ::ftlc_objc::SEL s_count = ::ftlc_objc::sel("count");
        static ::ftlc_objc::SEL s_at = ::ftlc_objc::sel("objectAtIndex:");
        const unsigned long n = ::ftlc_objc::msg_send<unsigned long>(v, s_count);
        for (unsigned long i = 0; i < n; ++i) {
            ::ftlc_objc::id elem = ::ftlc_objc::msg_send<::ftlc_objc::id>(v, s_at, i);
            out.append(from_objc<std::string>(elem));
        }
        return out;
    } else if constexpr (std::is_same_v<T, ::swiftrt::Data>) {
        return ::swiftrt::Data{};
    } else if constexpr (std::is_same_v<T, ::swiftrt::Dict<std::string, std::string>>) {
        return ::swiftrt::Dict<std::string, std::string>{};
    } else if constexpr (requires { typename T::value_type; std::declval<T>().has_value(); }) {
        if (!v) return std::nullopt;
        return from_objc<typename T::value_type>(v);
    } else if constexpr (std::is_constructible_v<T, ::ftlc_objc::id>) {
        return T(v);
    } else if constexpr (std::is_default_constructible_v<T>) {
        return T{};
    } else {
        return static_cast<T>(v);
    }
}

template <typename T>
inline T from_objc(long v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(unsigned long v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(int v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(unsigned int v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(short v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(unsigned short v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(double v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(float v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(signed char v) { return static_cast<T>(v != 0); }

template <typename T>
inline T from_objc(bool v) { return static_cast<T>(v); }

template <typename T, typename U>
requires (!std::is_arithmetic_v<std::decay_t<U>> && !std::is_same_v<std::decay_t<U>, ::ftlc_objc::id>)
inline T from_objc(const U& v) {
    if constexpr (std::is_same_v<T, std::decay_t<U>> || std::is_convertible_v<U, T>) {
        return static_cast<T>(v);
    } else {
        return T{};
    }
}

}  // namespace ftlc_bridge

inline std::string operator+(const std::string& a, ::ftlc_objc::id b) {
    if (!b) return a;
    const char* p = ::ftlc_objc::msg_send<const char*>(b, ::ftlc_objc::sel("UTF8String"));
    return p ? (a + p) : a;
}
inline std::string operator+(::ftlc_objc::id a, const std::string& b) {
    if (!a) return b;
    const char* p = ::ftlc_objc::msg_send<const char*>(a, ::ftlc_objc::sel("UTF8String"));
    return p ? (std::string(p) + b) : b;
}
inline bool operator==(const std::string& a, ::ftlc_objc::id b) {
    if (!b) return false;
    const char* p = ::ftlc_objc::msg_send<const char*>(b, ::ftlc_objc::sel("UTF8String"));
    return p ? (a == p) : false;
}
inline bool operator!=(const std::string& a, ::ftlc_objc::id b) { return !(a == b); }
inline bool operator==(::ftlc_objc::id a, const std::string& b) { return b == a; }
inline bool operator!=(::ftlc_objc::id a, const std::string& b) { return !(b == a); }
template <typename _N> requires std::is_same_v<std::decay_t<_N>, std::nullopt_t>
inline bool operator==(const std::string& s, _N) { return s.empty(); }
template <typename _N> requires std::is_same_v<std::decay_t<_N>, std::nullopt_t>
inline bool operator!=(const std::string& s, _N) { return !s.empty(); }
template <typename _N> requires std::is_same_v<std::decay_t<_N>, std::nullopt_t>
inline bool operator==(_N, const std::string& s) { return s.empty(); }
template <typename _N> requires std::is_same_v<std::decay_t<_N>, std::nullopt_t>
inline bool operator!=(_N, const std::string& s) { return !s.empty(); }
