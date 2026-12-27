#pragma once

#include "ftlc_objc.hpp"
#include "swift_rt.hpp"

#include <cstdint>
#include <type_traits>

// Automatic Swift <-> Objective-C value/object marshaling for stlc.
namespace ftlc_bridge {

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
inline long to_objc(int v) { return static_cast<long>(v); }
inline unsigned long to_objc(std::uint64_t v) { return static_cast<unsigned long>(v); }
inline double to_objc(double v) { return v; }
inline float to_objc(float v) { return v; }
inline signed char to_objc(bool v) { return static_cast<signed char>(v ? 1 : 0); }
inline ::ftlc_objc::id to_objc(::ftlc_objc::id v) { return v; }

// --- Obj-C -> Swift marshaling ---

template <typename T>
inline T from_objc(::ftlc_objc::id v) {
    if constexpr (std::is_same_v<T, std::string>) {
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
inline T from_objc(double v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(float v) { return static_cast<T>(v); }

template <typename T>
inline T from_objc(signed char v) { return static_cast<T>(v != 0); }

template <typename T>
inline T from_objc(bool v) { return static_cast<T>(v); }

// Base wrapper for bridged Objective-C class instances used from Swift.
struct ObjCObject {
    ::ftlc_objc::id raw = nullptr;
    ObjCObject() = default;
    explicit ObjCObject(::ftlc_objc::id r) : raw(r) {}
    explicit operator bool() const { return raw != nullptr; }
};

inline ::ftlc_objc::id to_objc(const ObjCObject& o) { return o.raw; }

}  // namespace ftlc_bridge
