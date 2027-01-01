#pragma once

#include "ftlc_objc.hpp"
#include "swift_rt.hpp"

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <unordered_map>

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
    template <typename _T>
    requires (!std::is_same_v<std::decay_t<_T>, ObjCObject> && !std::is_base_of_v<ObjCObject, std::decay_t<_T>> &&
              !std::is_same_v<std::decay_t<_T>, ::swiftrt::Any> && !std::is_same_v<std::decay_t<_T>, ::ftlc_objc::id> &&
              !std::is_same_v<std::decay_t<_T>, std::nullptr_t> && !std::is_same_v<std::decay_t<_T>, std::nullopt_t> &&
              !::swiftrt::is_optional_v<std::decay_t<_T>> && !std::is_arithmetic_v<std::decay_t<_T>> &&
              !std::is_same_v<std::decay_t<_T>, std::string> && !requires { typename std::decay_t<_T>::_is_ftlc_dot; })
    ObjCObject& operator=(const _T&) { raw = nullptr; return *this; }
    template <typename _A0, typename _A1, typename... _As>
    ObjCObject(const _A0&, const _A1&, const _As&...) : raw(nullptr) {}
    operator ::ftlc_objc::id() const { return raw; }
    void _copy_nsdata_bytes(std::vector<std::uint8_t>& out) const {
        if (raw) {
            static ::ftlc_objc::SEL s_len = ::ftlc_objc::sel("length");
            static ::ftlc_objc::SEL s_bytes = ::ftlc_objc::sel("bytes");
            const unsigned long n = ::ftlc_objc::msg_send<unsigned long>(raw, s_len);
            const auto* p = static_cast<const std::uint8_t*>(::ftlc_objc::msg_send<const void*>(raw, s_bytes));
            if (p && n > 0) out.assign(p, p + n);
        }
    }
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
    static inline const char* round = "round";
    static inline const char* butt = "butt";
    static inline const char* square = "square";
    static inline const char* miter = "miter";
    static inline const char* bevel = "bevel";
    static inline const char* evenOdd = "even-odd";
    static inline const char* nonZero = "non-zero";
    static inline const char* rotateZ = "transform.rotation.z";
    static inline const char* resize = "resize";
    static inline const char* resizeAspect = "resizeAspect";
    static inline const char* resizeAspectFill = "resizeAspectFill";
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
    static const NSStringName heic;
    static const NSStringName featureSettings;
    static const NSStringName localOnly;
    static const NSStringName traits;
    static const NSStringName weight;
    static const NSStringName quickTimeMetadataKeyContentIdentifier;
    static const NSStringName resize;
    static const NSStringName resizeAspect;
    static const NSStringName resizeAspectFill;
    static const NSStringName both;
    static const NSStringName forwards;
    static const NSStringName backwards;
    static const NSStringName removed;
    static const NSStringName commonKeyArtwork;
    static const NSStringName commonKeyTitle;
    static const NSStringName commonKeyArtist;
    static const NSStringName blinn;
    static const NSStringName width;
    static const NSStringName internalInconsistencyException;
    static const NSStringName IDInlineTextBoldAttributeName;
    static const NSStringName IDInlineTextItalicAttributeName;
    static const NSStringName topLeft;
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
inline const NSStringName NSStringName::heic{"public.heic"};
inline const NSStringName NSStringName::featureSettings{"NSFontFeatureSettingsAttribute"};
inline const NSStringName NSStringName::localOnly{"UIPasteboardOptionLocalOnly"};
inline const NSStringName NSStringName::traits{"NSFontTraitsAttribute"};
inline const NSStringName NSStringName::weight{"NSFontWeightTrait"};
inline const NSStringName NSStringName::quickTimeMetadataKeyContentIdentifier{"com.apple.quicktime.content.identifier"};
inline const NSStringName NSStringName::resize{"resize"};
inline const NSStringName NSStringName::resizeAspect{"resizeAspect"};
inline const NSStringName NSStringName::resizeAspectFill{"resizeAspectFill"};
inline const NSStringName NSStringName::both{"both"};
inline const NSStringName NSStringName::forwards{"forwards"};
inline const NSStringName NSStringName::backwards{"backwards"};
inline const NSStringName NSStringName::removed{"removed"};
inline const NSStringName NSStringName::commonKeyArtwork{"artwork"};
inline const NSStringName NSStringName::commonKeyTitle{"title"};
inline const NSStringName NSStringName::commonKeyArtist{"artist"};
inline const NSStringName NSStringName::blinn{"SCNLightingModelBlinn"};
inline const NSStringName NSStringName::width{"NSFontWidthTrait"};
inline const NSStringName NSStringName::internalInconsistencyException{"NSInternalInconsistencyException"};
inline const NSStringName NSStringName::IDInlineTextBoldAttributeName{"IDInlineTextBoldAttributeName"};
inline const NSStringName NSStringName::IDInlineTextItalicAttributeName{"IDInlineTextItalicAttributeName"};
inline const NSStringName NSStringName::topLeft{"topLeft"};
inline ::ftlc_objc::id to_objc(const ::swiftrt::EmptyInit&) { return nullptr; }
inline ::ftlc_objc::id to_objc(const NSStringName& n) { return to_objc(n.rawValue); }
inline ::ftlc_objc::id to_objc(const ::swiftrt::Data& d) {
    static ::ftlc_objc::Class cls = ::ftlc_objc::get_class("NSData");
    static ::ftlc_objc::SEL s_dwb = ::ftlc_objc::sel("dataWithBytes:length:");
    return ::ftlc_objc::msg_send<::ftlc_objc::id>(cls, s_dwb,
        static_cast<const void*>(d.bytes.data()), static_cast<unsigned long>(d.bytes.size()));
}

template <typename T>
requires (!std::is_base_of_v<ObjCObject, std::decay_t<T>> &&
          !std::is_same_v<std::decay_t<T>, std::string> &&
          !std::is_same_v<std::decay_t<T>, ::swiftrt::Array<std::string>> &&
          !std::is_same_v<std::decay_t<T>, ::swiftrt::Data> &&
          !std::is_same_v<std::decay_t<T>, ::swiftrt::Any> &&
          !std::is_same_v<std::decay_t<T>, std::nullptr_t> &&
          !std::is_same_v<std::decay_t<T>, std::nullopt_t> &&
          !std::is_arithmetic_v<std::decay_t<T>> &&
          !std::is_pointer_v<std::decay_t<T>> &&
          !::swiftrt::is_optional_v<std::decay_t<T>>)
inline auto to_objc(const T& v) {
    using D = std::decay_t<T>;
    if constexpr (std::is_enum_v<D>) {
        return static_cast<long>(v);
    } else if constexpr (requires { &D::operator(); }) {
        return static_cast<::ftlc_objc::id>(::ftlc_objc::make_apple_noop_block());
    } else if constexpr (std::is_trivially_copyable_v<D> &&
                         (requires { v.origin; v.size; } || requires { v.width; v.height; } ||
                          requires { v.x; v.y; } || requires { v.location; v.length; } ||
                          requires { v.top; v.left; v.bottom; v.right; } ||
                          (std::is_aggregate_v<D> && std::is_standard_layout_v<D> && !std::is_empty_v<D> &&
                           !requires { v.raw; } && !requires { v.rawValue; } && !requires { v.lowerBound; } &&
                           !requires { typename D::_is_ftlc_dot; }))) {
        return v;
    } else if constexpr (requires { v.raw; }) {
        return static_cast<::ftlc_objc::id>(v.raw);
    } else if constexpr (requires { v.rawValue; }) {
        return to_objc(v.rawValue);
    } else if constexpr (!std::is_aggregate_v<D> && std::is_class_v<D> && !std::is_default_constructible_v<D> &&
                         !requires { typename D::_is_ftlc_dot; } && !requires { v.lowerBound; }) {
        return static_cast<::ftlc_objc::id>(::ftlc_objc::make_apple_noop_block());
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
    } else if constexpr (!std::is_same_v<T, std::string> &&
                         requires(T a) { typename T::value_type; a.append(std::declval<typename T::value_type>()); }) {
        T out;
        if (!v) return out;
        static ::ftlc_objc::SEL s_count = ::ftlc_objc::sel("count");
        static ::ftlc_objc::SEL s_at = ::ftlc_objc::sel("objectAtIndex:");
        const unsigned long n = ::ftlc_objc::msg_send<unsigned long>(v, s_count);
        for (unsigned long i = 0; i < n; ++i) {
            ::ftlc_objc::id elem = ::ftlc_objc::msg_send<::ftlc_objc::id>(v, s_at, i);
            out.append(from_objc<typename T::value_type>(elem));
        }
        return out;
    } else if constexpr (std::is_same_v<T, ::swiftrt::Data>) {
        ::swiftrt::Data out;
        if (v) {
            static ::ftlc_objc::SEL s_len = ::ftlc_objc::sel("length");
            static ::ftlc_objc::SEL s_bytes = ::ftlc_objc::sel("bytes");
            const unsigned long n = ::ftlc_objc::msg_send<unsigned long>(v, s_len);
            const auto* p = static_cast<const std::uint8_t*>(::ftlc_objc::msg_send<const void*>(v, s_bytes));
            if (p && n > 0) out.bytes.assign(p, p + n);
        }
        return out;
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

struct ReGuard {
    ::ftlc_objc::id& r;
    ::ftlc_objc::id prev;
    ~ReGuard() { r = prev; }
};

inline void*& swift_instance_slot(std::size_t type_hash, void* obj) {
    struct Key {
        std::size_t tag;
        void* obj;
        bool operator==(const Key&) const = default;
    };
    struct Hash {
        std::size_t operator()(const Key& k) const noexcept {
            return (k.tag * 0x9e3779b97f4a7c15ULL) ^ reinterpret_cast<std::uintptr_t>(k.obj);
        }
    };
    static std::mutex mu;
    static std::unordered_map<Key, void*, Hash> map;
    std::lock_guard<std::mutex> lk(mu);
    return map[Key{type_hash, obj}];
}

template <typename T>
inline T& swift_instance(::ftlc_objc::id obj, std::size_t th = 0) {
    if (!th) {
        static char _tag;
        th = reinterpret_cast<std::size_t>(&_tag);
    }
    void*& ptr = swift_instance_slot(th, obj);
    if (!ptr) {
        if constexpr (std::is_constructible_v<T, ::ftlc_objc::id>) {
            ptr = new T(obj);
        } else {
            ptr = new T();
        }
    }
    return *static_cast<T*>(ptr);
}

template <typename F, typename V>
inline void set_swift_prop(F& field, V val) {
    using DF = std::decay_t<F>;
    using DV = std::decay_t<V>;
    if constexpr (requires { field.has_value(); field.reset(); }) {
        using Inner = typename DF::value_type;
        if constexpr (std::is_pointer_v<DV>) {
            if (!val) { field.reset(); return; }
        }
        constexpr bool inner_ok = std::is_base_of_v<ObjCObject, Inner> ||
                                  requires { typename Inner::_has_any_ctor; } ||
                                  std::is_same_v<Inner, ::ftlc_objc::id> ||
                                  std::is_same_v<Inner, std::string> ||
                                  std::is_arithmetic_v<Inner> || std::is_enum_v<Inner>;
        if constexpr (inner_ok) {
            if constexpr (std::is_constructible_v<Inner, V>) field.emplace(val);
            else if constexpr (std::is_assignable_v<F&, V>) field = val;
            else if constexpr (std::is_same_v<DV, ::ftlc_objc::id> || std::is_arithmetic_v<Inner> || std::is_enum_v<Inner>) field.emplace(from_objc<Inner>(val));
        }
    } else {
        constexpr bool df_ok = std::is_base_of_v<ObjCObject, DF> ||
                               requires { typename DF::_has_any_ctor; } ||
                               (std::is_same_v<DF, DV> && std::is_class_v<DF>) ||
                               std::is_same_v<DF, ::ftlc_objc::id> ||
                               std::is_same_v<DF, std::string> ||
                               std::is_arithmetic_v<DF> || std::is_enum_v<DF>;
        if constexpr (df_ok) {
            if constexpr (std::is_constructible_v<DF, V>) field = DF(val);
            else if constexpr (std::is_assignable_v<F&, V>) field = val;
            else if constexpr (std::is_same_v<DV, ::ftlc_objc::id> || std::is_arithmetic_v<DF> || std::is_enum_v<DF>) field = from_objc<DF>(val);
        }
    }
}

template <typename Ret, typename F>
inline Ret get_swift_prop(const F& field) {
    if constexpr (std::is_class_v<std::decay_t<Ret>> && std::is_convertible_v<F, Ret>) {
        return static_cast<Ret>(field);
    } else {
        auto v = to_objc(field);
        if constexpr (std::is_convertible_v<decltype(v), Ret>) return static_cast<Ret>(v);
        else return Ret{};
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
