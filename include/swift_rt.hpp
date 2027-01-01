#pragma once

#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <initializer_list>
#include <map>
#include <mach-o/dyld.h>
#include <os/lock.h>
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/mount.h>
#ifndef MNT_IGNORE_OWNERSHIP
#define MNT_IGNORE_OWNERSHIP 0x00200000
#endif
#ifndef MFSTYPENAMELEN
#define MFSTYPENAMELEN 16
#endif
#include <sysexits.h>
#include <unistd.h>
#ifndef _CS_DARWIN_USER_TEMP_DIR
#define _CS_DARWIN_USER_TEMP_DIR 65537
#endif
#ifndef KERN_SUCCESS
#define KERN_SUCCESS 0
#endif
#ifndef ETOOMANYREFS
inline constexpr int ETOOMANYREFS = 59;
#endif
#ifndef EUSERS
inline constexpr int EUSERS = 68;
#endif
#ifndef EREMOTE
inline constexpr int EREMOTE = 71;
#endif
#ifndef O_CLOFORK
inline constexpr int O_CLOFORK = 0x200000;
#endif
struct swiftrt_fsid {
    std::int32_t val[2] = {0, 0};
    swiftrt_fsid() = default;
    template <typename T>
        requires (!std::is_same_v<std::decay_t<T>, swiftrt_fsid>)
    swiftrt_fsid(const T&) {}
    operator std::tuple<std::int32_t, std::int32_t>() const { return {val[0], val[1]}; }
};
using fsid_t = swiftrt_fsid;
#include <memory>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// Generic C++23 runtime backing Swift stdlib / Foundation / SystemPackage / Darwin
// constructs emitted by swift2ftlc so FTLC compiles Swift code with zero swiftc.

namespace swiftrt {

struct Any;
struct _DotTag {};
struct _FnTag {};
struct _RefTag {};

struct AnyError : std::runtime_error {
    std::string localizedDescription;
    AnyError() : std::runtime_error("Swift error"), localizedDescription("Swift error") {}
    explicit AnyError(const std::string& msg) : std::runtime_error(msg), localizedDescription(msg) {}
    AnyError(const std::exception& e) : std::runtime_error(e.what()), localizedDescription(e.what()) {}
    template <typename E>
    requires (!std::is_base_of_v<AnyError, std::decay_t<E>> && !std::is_base_of_v<std::exception, std::decay_t<E>> &&
              !std::is_same_v<std::decay_t<E>, std::string> && !std::is_same_v<std::decay_t<E>, const char*> &&
              !std::is_same_v<std::decay_t<E>, Any> && !std::is_same_v<std::decay_t<E>, void*> &&
              !requires { typename std::decay_t<E>::value_type; } &&
              !requires(const std::decay_t<E>& _m) { _m.entries; } &&
              !requires(const std::decay_t<E>& _m) { _m.items; })
    AnyError(const E&) : std::runtime_error("Swift error"), localizedDescription("Swift error") {}
    template <typename E> AnyError(const std::optional<E>&) : std::runtime_error("Swift error"), localizedDescription("Swift error") {}
    bool operator==(const AnyError&) const { return true; }
    bool operator!=(const AnyError&) const { return false; }
};

template <typename A, typename B>
inline bool field_eq(const A& a, const B& b) {
    if constexpr (requires { a == b; }) {
        return a == b;
    } else if constexpr (std::is_trivially_copyable_v<A> && sizeof(A) == sizeof(B)) {
        return std::memcmp(&a, &b, sizeof(A)) == 0;
    } else {
        return true;
    }
}

template <typename F>
struct Defer {
    F fn;
    explicit Defer(F f) : fn(std::move(f)) {}
    ~Defer() { fn(); }
    Defer(const Defer&) = delete;
    Defer& operator=(const Defer&) = delete;
};

struct EmptyInit;
struct Any;

struct IndicesProp {
    std::size_t n = 0;
    std::size_t start = 0;
    struct Iter {
        std::size_t i;
        std::size_t operator*() const { return i; }
        Iter& operator++() { ++i; return *this; }
        bool operator!=(const Iter& o) const { return i != o.i; }
        bool operator==(const Iter& o) const { return i == o.i; }
    };
    Iter begin() const { return Iter{start}; }
    Iter end() const { return Iter{n}; }
    IndicesProp dropFirst(std::size_t k = 1) const {
        std::size_t ns = start + k;
        return IndicesProp{n, ns > n ? n : ns};
    }
    bool contains(std::int64_t i) const { return i >= static_cast<std::int64_t>(start) && static_cast<std::size_t>(i) < n; }
    template <typename Pred>
    requires (!std::is_integral_v<std::decay_t<Pred>> && std::is_invocable_v<Pred, std::size_t>)
    bool contains(Pred&& pred) const {
        for (std::size_t i = start; i < n; ++i) if (pred(i)) return true;
        return false;
    }
    template <typename X>
    requires (!std::is_integral_v<std::decay_t<X>> && !std::is_invocable_v<X, std::size_t>)
    bool contains(const X&) const { return false; }
    template <typename F>
    void forEach(F&& f) const {
        for (std::size_t i = start; i < n; ++i) f(i);
    }
    template <typename Pred>
    auto filter(Pred&& pred) const;
    template <typename F>
    auto compactMap(F&& f) const;
    template <typename Pred>
    std::optional<std::size_t> max(Pred&& p) const {
        if (start >= n) return std::nullopt;
        std::size_t best = start;
        for (std::size_t i = start + 1; i < n; ++i) {
            if (p(best, i)) best = i;
        }
        return best;
    }
    template <typename Pred>
    std::optional<std::size_t> min(Pred&& p) const {
        if (start >= n) return std::nullopt;
        std::size_t best = start;
        for (std::size_t i = start + 1; i < n; ++i) {
            if (p(i, best)) best = i;
        }
        return best;
    }
    auto reversed() const;
};

template <typename> struct _is_std_tuple : std::false_type {};
template <typename... _Ts> struct _is_std_tuple<std::tuple<_Ts...>> : std::true_type {};
template <typename T> struct Ref;
template <typename> struct _is_ref : std::false_type {};
template <typename _T> struct _is_ref<Ref<_T>> : std::true_type {};
template <typename T> using tag_t = T;
template <typename T> inline constexpr bool is_ref_v = __is_base_of(_RefTag, __remove_cvref(T));
template <typename T> inline constexpr bool is_shared_ptr_v = false;
template <typename T> inline constexpr bool is_shared_ptr_v<std::shared_ptr<T>> = true;

struct NullOptVal {
    constexpr NullOptVal() noexcept = default;
    constexpr NullOptVal(std::nullopt_t) noexcept {}
    constexpr operator std::nullopt_t() const noexcept { return std::nullopt; }
    template <typename T> requires (!__is_base_of(_FnTag, T)) constexpr operator std::optional<T>() const noexcept { return std::nullopt; }
};

template <typename T>
struct Array {
    using __ftl_lazy_members = void;
    using value_type = T;
    using Index = std::size_t;
    std::vector<T> items;

    Array() = default;
    Array(std::initializer_list<T> init) : items(init) {}
    template <typename F>
    requires (!std::is_same_v<std::decay_t<F>, Array> && !std::is_integral_v<std::decay_t<F>> && !std::is_convertible_v<F, T>)
    Array(std::int64_t cap, F&& fn) {
        if (cap > 0) items.resize(static_cast<std::size_t>(cap));
        std::int64_t init_cnt = 0;
        struct _Buf { T* baseAddress; std::int64_t count; T& operator[](std::size_t i) const { return baseAddress[i]; } };
        _Buf buf{items.empty() ? nullptr : items.data(), cap > 0 ? cap : 0};
        if constexpr (std::is_invocable_v<F, _Buf&, std::int64_t&>) fn(buf, init_cnt);
        if (init_cnt >= 0 && static_cast<std::size_t>(init_cnt) <= items.size()) items.resize(static_cast<std::size_t>(init_cnt));
    }
    template <typename _U = T> requires std::is_default_constructible_v<_U>
    Array(const Array<NullOptVal>& a) : items(a.items.size()) {}
    template <typename... _A> static Array create(_A&&...) { return Array{}; }
    template <typename Pred>
    void removeFirst(Pred&& pred) {
        if constexpr (std::is_integral_v<std::decay_t<Pred>>) {
            std::size_t k = static_cast<std::size_t>(pred);
            if (k >= items.size()) items.clear();
            else items.erase(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(k));
        } else {
            for (auto it = items.begin(); it != items.end(); ++it) {
                if (pred(*it)) { items.erase(it); return; }
            }
        }
    }
    template <typename F>
    void forEach(F&& f) const {
        for (const auto& x : items) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<F, decltype(x.first), decltype(x.second)>) f(x.first, x.second);
                else if constexpr (std::is_invocable_v<F, decltype(x)>) f(x);
            } else if constexpr (std::is_invocable_v<F, decltype(x)>) {
                f(x);
            }
        }
    }
    using OptT = std::conditional_t<std::is_same_v<std::remove_cv_t<T>, std::nullopt_t> || std::is_reference_v<T> || std::is_void_v<T>, Any, std::remove_cv_t<T>>;
    std::optional<OptT> popLast() {
        if (items.empty()) return std::nullopt;
        T v = std::move(items.back());
        items.pop_back();
        return std::optional<OptT>(std::move(v));
    }
    std::optional<OptT> randomElement() const {
        if (items.empty()) return std::nullopt;
        return std::optional<OptT>(items[0]);
    }
    Array<T> shuffled() const { return *this; }
    template <typename _O, typename _P>
    bool elementsEqual(const _O& other, _P&& pred) const {
        std::size_t n = items.size();
        if constexpr (requires { other.items; }) {
            if (n != other.items.size()) return false;
            for (std::size_t i = 0; i < n; ++i) if (!pred(items[i], other.items[i])) return false;
            return true;
        }
        return false;
    }
    template <typename _O>
    bool elementsEqual(const _O& other) const {
        if constexpr (requires { other.items; }) return items == other.items;
        return false;
    }
    template <typename Pred>
    void removeAll(Pred&& pred) {
        if constexpr (std::is_invocable_v<Pred, const T&>) {
            if constexpr (!std::is_void_v<decltype(pred(std::declval<const T&>()))>) {
                items.erase(std::remove_if(items.begin(), items.end(), std::forward<Pred>(pred)), items.end());
            }
        }
    }
    template <typename _IS>
        requires requires(const _IS& is) { is._idxs; }
    void remove(const _IS& is) {
        auto idxs = is._idxs.items;
        std::sort(idxs.rbegin(), idxs.rend());
        for (auto i : idxs) {
            if (i >= 0 && static_cast<std::size_t>(i) < items.size()) {
                items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }
    template <typename U = T> requires std::is_same_v<U, char>
    operator char*() { return items.data(); }
    template <typename U = T> requires std::is_same_v<U, char>
    operator const char*() const { return items.data(); }
    template <typename U = T> requires std::is_same_v<U, char>
    operator const unsigned char*() const { return reinterpret_cast<const unsigned char*>(items.data()); }
    template <typename U = T> requires (!requires(const U& _x) { _x.raw; })
    operator void*() { return static_cast<void*>(items.data()); }
    template <typename U = T> requires (!requires(const U& _x) { _x.raw; })
    operator const void*() const { return static_cast<const void*>(items.data()); }
    template <typename U = T> requires std::is_same_v<U, std::optional<UnsafeMutableRawPointer>>
    operator void**() { return reinterpret_cast<void**>(items.data()); }
    template <typename U = T> requires std::is_same_v<U, std::optional<UnsafeMutableRawPointer>>
    operator void* const*() const { return reinterpret_cast<void* const*>(items.data()); }
    template <typename U = T>
        requires (std::is_same_v<U, T> && std::is_trivially_copyable_v<U> && !std::is_same_v<U, char> && !requires(const U& _x) { _x.raw; })
    operator U*() { return items.data(); }
    template <typename U = T>
        requires (std::is_same_v<U, Any> || std::is_integral_v<U> || std::is_enum_v<U> || __is_base_of(_DotTag, U))
    operator unsigned long() const {
        unsigned long acc = 0;
        if constexpr (std::is_integral_v<U> || std::is_enum_v<U>) {
            for (const auto& x : items) acc |= static_cast<unsigned long>(x);
        }
        return acc;
    }
    template <typename U = T>
        requires (std::is_same_v<U, Any> || std::is_integral_v<U> || std::is_enum_v<U> || __is_base_of(_DotTag, U))
    operator long() const {
        return static_cast<long>(static_cast<unsigned long>(*this));
    }
    bool operator==(const Array& o) const {
        if (items.size() != o.items.size()) return false;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (!field_eq(items[i], o.items[i])) return false;
        }
        return true;
    }
    bool operator!=(const Array& o) const { return !(*this == o); }
    template <typename U> requires (!std::is_same_v<U, T>)
    bool operator==(const Array<U>& o) const {
        if (items.size() != o.items.size()) return false;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (!field_eq(items[i], o.items[i])) return false;
        }
        return true;
    }
    template <typename U> requires (!std::is_same_v<U, T>)
    bool operator!=(const Array<U>& o) const { return !(*this == o); }
    template <typename U>
    bool contains(U&& v) const {
        if constexpr (std::is_convertible_v<std::decay_t<U>, T> || requires(const T& x) { x == v; }) {
            for (const auto& x : items) if (x == v) return true;
            return false;
        } else if constexpr (requires(const T& x) { v(x); }) {
            for (const auto& x : items) if (v(x)) return true;
            return false;
        } else {
            return false;
        }
    }
    IndicesProp indices() const { return IndicesProp{items.size()}; }
    struct Iterator {
        using __ftl_lazy_members = void;
        const Array* arr;
        std::size_t idx = 0;
        std::optional<OptT> next() {
            if (!arr || idx >= arr->items.size()) return std::nullopt;
            return std::optional<OptT>(arr->items[idx++]);
        }
    };
    Iterator makeIterator() const { return Iterator{this, 0}; }
    struct FirstProp {
        using __ftl_lazy_members = void;
        using first_prop_value_type = T;
        const Array* arr;
        operator std::optional<OptT>() const {
            if (!arr || arr->items.empty()) return std::nullopt;
            return std::optional<OptT>(arr->items.front());
        }
        bool operator==(const T& v) const {
            return arr && !arr->items.empty() && arr->items.front() == v;
        }
        bool operator!=(const T& v) const { return !(*this == v); }
        T operator*() const { return arr->items.front(); }
        operator T() const { return (arr && !arr->items.empty()) ? arr->items.front() : T{}; }
        bool starts_with(const std::string& pfx) const requires std::is_same_v<T, std::string> {
            return arr && !arr->items.empty() && arr->items.front().rfind(pfx, 0) == 0;
        }
        std::optional<OptT> operator()() const { return static_cast<std::optional<OptT>>(*this); }
        template <typename Pred>
        std::optional<OptT> operator()(Pred&& p) const {
            if (!arr) return std::nullopt;
            if constexpr (std::is_invocable_v<Pred, const T&>) {
                for (const auto& x : arr->items) if (p(x)) return std::optional<OptT>(x);
            }
            return std::nullopt;
        }
        template <typename A0, typename A1, typename... Rest>
        std::optional<OptT> operator()(A0&&, A1&&, Rest&&...) const {
            return static_cast<std::optional<OptT>>(*this);
        }
    };
    FirstProp first{this};
    struct LastProp {
        using __ftl_lazy_members = void;
        using first_prop_value_type = T;
        const Array* arr;
        operator std::optional<OptT>() const {
            if (!arr || arr->items.empty()) return std::nullopt;
            return std::optional<OptT>(arr->items.back());
        }
        T operator*() const { return arr->items.back(); }
        operator T() const { return (arr && !arr->items.empty()) ? arr->items.back() : T{}; }
        std::optional<OptT> operator()() const { return static_cast<std::optional<OptT>>(*this); }
        template <typename Pred>
        std::optional<OptT> operator()(Pred&& p) const {
            if (!arr) return std::nullopt;
            for (std::size_t i = arr->items.size(); i > 0; --i) {
                if (p(arr->items[i - 1])) return std::optional<OptT>(arr->items[i - 1]);
            }
            return std::nullopt;
        }
        bool operator==(const T& o) const { return arr && !arr->items.empty() && arr->items.back() == o; }
        friend bool operator==(const T& o, const LastProp& p) { return p == o; }
    };
    LastProp last{this};
    Array<std::pair<std::int64_t, T>> enumerated() const {
        Array<std::pair<std::int64_t, T>> out;
        out.items.reserve(items.size());
        for (std::size_t i = 0; i < items.size(); ++i) out.items.emplace_back(static_cast<std::int64_t>(i), items[i]);
        return out;
    }
    explicit Array(std::vector<T> v) : items(std::move(v)) {}
    template <typename F>
        requires std::is_invocable_v<F, UnsafeMutableBufferPointer<T>&, std::int64_t&>
    Array(std::size_t cap, F&& init) {
        items.resize(cap);
        UnsafeMutableBufferPointer<T> buf{items.data(), static_cast<std::int64_t>(cap)};
        std::int64_t initialized = 0;
        init(buf, initialized);
        if (initialized >= 0 && static_cast<std::size_t>(initialized) <= items.size()) {
            items.resize(static_cast<std::size_t>(initialized));
        }
    }
    template <typename F>
        requires (!std::is_invocable_v<F, UnsafeMutableBufferPointer<T>&, std::int64_t&> &&
                  requires(F f, T* p, std::int64_t& n) { f(p, n); })
    Array(std::size_t cap, F&& init) {
        items.resize(cap);
        std::int64_t initialized = 0;
        init(items.data(), initialized);
        if (initialized >= 0 && static_cast<std::size_t>(initialized) <= items.size()) {
            items.resize(static_cast<std::size_t>(initialized));
        }
    }
    template <typename U>
    Array(const Array<U>& a) requires (!std::is_same_v<U, T>) {
        if constexpr (requires(const U& x) { static_cast<T>(x); }) {
            items.reserve(a.items.size());
            for (const auto& x : a.items) items.push_back(static_cast<T>(x));
        }
    }
    template <typename R>
    Array(const R& r) requires (requires { r->items; } && !std::is_same_v<std::decay_t<R>, Array>) {
        if (r) {
            if constexpr (requires { static_cast<T>(r->items[0]); }) {
                items.reserve(r->items.size());
                for (const auto& x : r->items) items.push_back(static_cast<T>(x));
            }
        }
    }
    template <typename U>
    explicit Array(const U* p) requires std::is_same_v<U, char> {
        if constexpr (std::is_constructible_v<T, char>) {
            if (p) for (const char* q = p; *q; ++q) items.push_back(T(*q));
        }
    }
    template <typename _F> requires (!std::is_same_v<std::decay_t<_F>, T> && !std::is_arithmetic_v<std::decay_t<_F>>)
    Array(std::size_t, _F&&) {}
    explicit Array(const void*) {}
    template <typename _U = T> requires (!std::is_same_v<_U, Any>) Array(const Array<Any>&) {}
    template <typename _Id> requires std::is_same_v<std::decay_t<_Id>, void*> Array(_Id) {}
    template <typename P>
    explicit Array(const P& p) requires requires { p.ptr; } {}
    template <typename S>
    Array(const S& s) requires requires { s.base.items; } : items(s.base.items.begin(), s.base.items.end()) {}
    template <typename S>
    Array(const S& s) requires requires { typename std::decay_t<S>::_is_swiftrt_set; } {
        if constexpr (std::is_constructible_v<T, decltype(*s.items.begin())>) {
            items.assign(s.items.begin(), s.items.end());
        }
    }
    template <typename S>
    explicit Array(const S& s)
        requires (requires(const S& c) { c.begin(); c.end(); } &&
                  !requires { s.items; } && !requires { s.base.items; } &&
                  !std::is_same_v<std::decay_t<S>, Array> &&
                  !std::is_same_v<std::decay_t<S>, std::string> &&
                  !std::is_same_v<std::decay_t<S>, Any>) {
        using _El = std::decay_t<decltype(*std::declval<const S&>().begin())>;
        if constexpr (std::is_same_v<_El, T> || (std::is_arithmetic_v<T> && std::is_arithmetic_v<_El>)) {
            for (const auto& _x : s) items.push_back(static_cast<T>(_x));
        }
    }
    template <typename _U = T> requires std::is_same_v<_U, char>
    explicit Array(const std::string& s) : items(s.begin(), s.end()) {}
    template <typename _U = T> requires std::is_same_v<_U, char>
    operator std::string() const { return std::string(items.begin(), items.end()); }
    std::string formattedList(const std::string& sep = "and") const {
        std::string r;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i) r += ", ";
            if constexpr (std::is_same_v<T, std::string>) r += items[i];
        }
        (void)sep;
        return r;
    }

    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
    std::size_t size() const { return items.size(); }
    bool empty() const { return items.empty(); }
    T& operator[](std::size_t i) { return items[i]; }
    const T& operator[](std::size_t i) const { return items[i]; }
    template <typename _Any> requires std::is_same_v<std::decay_t<_Any>, Any>
    T& operator[](const _Any&) { if (items.empty()) items.emplace_back(); return items[0]; }
    template <typename _Any> requires std::is_same_v<std::decay_t<_Any>, Any>
    const T& operator[](const _Any&) const { static const T _d{}; return items.empty() ? _d : items[0]; }
    template <typename R>
        requires (!std::is_arithmetic_v<R> && !std::is_same_v<std::decay_t<R>, Any>)
    Array operator[](const R&) const { return *this; }
    Array reversed() const {
        Array r = *this;
        for (std::size_t i = 0, n = r.items.size(); i < n / 2; ++i) {
            T tmp = std::move(r.items[i]);
            r.items[i] = std::move(r.items[n - 1 - i]);
            r.items[n - 1 - i] = std::move(tmp);
        }
        return r;
    }
    void append(const T& v) { items.push_back(v); }
    void append(std::nullopt_t) {}
    template <typename U>
        requires (!std::is_same_v<std::decay_t<U>, T> && !std::is_convertible_v<U, T> &&
                  std::is_constructible_v<T, U> && !requires(const U& s) { s.begin(); s.end(); })
    void append(U&& v) { items.push_back(T(std::forward<U>(v))); }
    template <typename Seq>
        requires (requires(const Seq& s) { s.begin(); s.end(); } &&
                  !std::is_same_v<std::decay_t<Seq>, T> && !std::is_convertible_v<Seq, T>)
    void append(const Seq& s) {
        for (const auto& x : s) items.push_back(static_cast<T>(x));
    }
    void reserveCapacity(std::size_t n) { items.reserve(n); }
    Array suffix(std::size_t k) const {
        if (k >= items.size()) return *this;
        return Array(std::vector<T>(items.end() - static_cast<std::ptrdiff_t>(k), items.end()));
    }
    template <typename R>
    void removeSubrange(const R& r) {
        std::size_t lo = static_cast<std::size_t>(r.lowerBound);
        std::size_t hi = static_cast<std::size_t>(r.upperBound);
        if (lo > items.size()) lo = items.size();
        if (hi > items.size() || hi < lo) hi = items.size();
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(lo),
                    items.begin() + static_cast<std::ptrdiff_t>(hi));
    }
    template <typename Pred>
    bool anySatisfies(Pred&& p) const {
        for (const auto& x : items) if (p(x)) return true;
        return false;
    }
    std::optional<OptT> max() const {
        if (items.empty()) return std::nullopt;
        if constexpr (requires(const T& a, const T& b) { a < b; }) {
            const T* best = &items[0];
            for (std::size_t i = 1; i < items.size(); ++i) if (*best < items[i]) best = &items[i];
            return std::optional<OptT>(*best);
        } else {
            return std::optional<OptT>(items[0]);
        }
    }
    template <typename Pred>
    std::optional<OptT> max(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        const T* best = &items[0];
        for (std::size_t i = 1; i < items.size(); ++i) if (p(*best, items[i])) best = &items[i];
        return std::optional<OptT>(*best);
    }
    std::optional<OptT> min() const {
        if (items.empty()) return std::nullopt;
        if constexpr (requires(const T& a, const T& b) { a < b; }) {
            const T* best = &items[0];
            for (std::size_t i = 1; i < items.size(); ++i) if (items[i] < *best) best = &items[i];
            return std::optional<OptT>(*best);
        } else {
            return std::optional<OptT>(items[0]);
        }
    }
    template <typename Pred>
    std::optional<OptT> min(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        const T* best = &items[0];
        for (std::size_t i = 1; i < items.size(); ++i) if (p(items[i], *best)) best = &items[i];
        return std::optional<OptT>(*best);
    }
    Array dropFirst(std::size_t k = 1) const {
        if (k >= items.size()) return Array{};
        return Array(std::vector<T>(items.begin() + static_cast<std::ptrdiff_t>(k), items.end()));
    }
    std::optional<OptT> popFirst() {
        if (items.empty()) return std::nullopt;
        T v = std::move(items.front());
        items.erase(items.begin());
        return std::optional<OptT>(std::move(v));
    }
    T removeFirst() {
        if (items.empty()) return T{};
        T v = std::move(items.front());
        items.erase(items.begin());
        return v;
    }
    T removeLast() {
        if (items.empty()) return T{};
        T v = std::move(items.back());
        items.pop_back();
        return v;
    }
    std::optional<std::int64_t> lastIndex(const T& v) const {
        for (std::size_t i = items.size(); i > 0; --i) {
            if (items[i - 1] == v) return static_cast<std::int64_t>(i - 1);
        }
        return std::nullopt;
    }
    T remove(std::int64_t idx) {
        if constexpr (!std::is_void_v<T>) {
            if (idx >= 0 && static_cast<std::size_t>(idx) < items.size()) {
                T val = std::move(items[static_cast<std::size_t>(idx)]);
                items.erase(items.begin() + idx);
                return val;
            }
            return T{};
        }
    }
    void removeAll(bool = false) { items.clear(); }
    template <typename F>
    void forEach(F&& f) const {
        for (const auto& x : items) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<F, decltype(x.first), decltype(x.second)>) f(x.first, x.second);
                else if constexpr (std::is_invocable_v<F, const T&>) f(x);
            } else if constexpr (std::is_invocable_v<F, const T&>) f(x);
            else if constexpr (requires { std::tuple_size<T>::value; }) std::apply(f, x);
        }
    }
    void swapAt(std::size_t i, std::size_t j) {
        if (i < items.size() && j < items.size()) std::swap(items[i], items[j]);
    }
    void append(T&& v) { items.push_back(std::move(v)); }
    void insert(const T& v, std::size_t idx) {
        if (idx > items.size()) idx = items.size();
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(idx), v);
    }
    void insert(const EmptyInit&, std::size_t idx) { insert(T{}, idx); }
    void insert(const Array<T>& elems, std::size_t idx) {
        if (idx > items.size()) idx = items.size();
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(idx), elems.items.begin(), elems.items.end());
    }
    template <typename _IS>
    requires (!std::is_convertible_v<_IS, std::size_t> && !std::is_same_v<std::decay_t<_IS>, T> &&
              requires(const _IS& s) { s.firstIndex(); })
    void remove(const _IS&) {}
    template <typename U>
    requires (!std::is_integral_v<std::decay_t<U>> && !std::is_same_v<std::decay_t<U>, Any> &&
              !requires(const U& s) { s.firstIndex(); } && std::is_same_v<std::decay_t<U>, T>)
    void remove(const U& v) {
        if constexpr (requires(const T& a, const U& b) { a == b; }) {
            for (auto it = items.begin(); it != items.end(); ++it) {
                if (*it == v) { items.erase(it); return; }
            }
        }
    }
    operator unsigned int() const requires __is_base_of(_DotTag, T) { return 0U; }
    template <typename U>
    void removeObject(const U&) {}
    template <typename Pred>
    bool allSatisfy(Pred&& p) const {
        for (const auto& x : items) {
            if constexpr (!std::is_void_v<decltype(p(x))>) {
                if (!p(x)) return false;
            }
        }
        return true;
    }
    template <typename Pred>
    Array sorted(Pred&& p) const {
        Array r = *this;
        if constexpr (requires(const T& a, const T& b) { { p(a, b) } -> std::convertible_to<bool>; }) {
            for (std::size_t i = 1; i < r.items.size(); ++i) {
                T key = std::move(r.items[i]);
                std::size_t j = i;
                while (j > 0 && p(key, r.items[j - 1])) { r.items[j] = std::move(r.items[j - 1]); --j; }
                r.items[j] = std::move(key);
            }
        }
        return r;
    }
    void sort() {
        if constexpr (requires(const T& a, const T& b) { { a < b } -> std::convertible_to<bool>; }) {
            for (std::size_t i = 1; i < items.size(); ++i) {
                T key = std::move(items[i]);
                std::size_t j = i;
                while (j > 0 && key < items[j - 1]) { items[j] = std::move(items[j - 1]); --j; }
                items[j] = std::move(key);
            }
        }
    }
    template <typename Pred>
    void sort(Pred&& p) {
        if constexpr (requires(const T& a, const T& b) { { p(a, b) } -> std::convertible_to<bool>; }) {
            for (std::size_t i = 1; i < items.size(); ++i) {
                T key = std::move(items[i]);
                std::size_t j = i;
                while (j > 0 && p(key, items[j - 1])) { items[j] = std::move(items[j - 1]); --j; }
                items[j] = std::move(key);
            }
        }
    }
    T* baseAddress() { return items.data(); }
    const T* baseAddress() const { return items.data(); }
    template <typename Fn>
    auto withUnsafeBufferPointer(Fn&& fn) const {
        return fn(UnsafeBufferPointer<T>{items.data(), static_cast<std::int64_t>(items.size())});
    }
    template <typename Fn>
    auto withUnsafeMutableBufferPointer(Fn&& fn) {
        struct _MBuf {
            T* baseAddress;
            std::int64_t count;
            T* begin() const { return baseAddress; }
            T* end() const { return baseAddress ? baseAddress + count : nullptr; }
            T& operator[](std::size_t i) const { return baseAddress[i]; }
        };
        return fn(_MBuf{items.data(), static_cast<std::int64_t>(items.size())});
    }
    template <typename Fn>
    auto withUnsafeBytes(Fn&& fn) const {
        struct _RBuf {
            const void* baseAddress;
            std::int64_t count;
            std::uint8_t operator[](std::size_t i) const { return static_cast<const std::uint8_t*>(baseAddress)[i]; }
            template <typename _T = std::int32_t> _T load(const Any& = {}) const {
                _T _v{};
                if (baseAddress && count >= static_cast<std::int64_t>(sizeof(_T))) std::memcpy(&_v, baseAddress, sizeof(_T));
                return _v;
            }
            template <typename _T = std::int32_t> _T load(std::size_t off, const Any& = {}) const {
                _T _v{};
                if (baseAddress && off + sizeof(_T) <= static_cast<std::size_t>(count)) std::memcpy(&_v, static_cast<const char*>(baseAddress) + off, sizeof(_T));
                return _v;
            }
        };
        return fn(_RBuf{items.data(), static_cast<std::int64_t>(items.size() * sizeof(T))});
    }
    template <typename Fn>
    auto withUnsafeMutableBytes(Fn&& fn) {
        struct _MRBuf {
            void* baseAddress;
            std::int64_t count;
            std::uint8_t& operator[](std::size_t i) const { return static_cast<std::uint8_t*>(baseAddress)[i]; }
        };
        return fn(_MRBuf{items.data(), static_cast<std::int64_t>(items.size() * sizeof(T))});
    }
    template <typename Pred>
    void removeAll(Pred&& p) {
        items.erase(std::remove_if(items.begin(), items.end(), std::forward<Pred>(p)), items.end());
    }
    Array sorted() const {
        Array r = *this;
        std::sort(r.items.begin(), r.items.end());
        return r;
    }
    template <typename Pred>
    Array filter(Pred&& p) const {
        Array r;
        for (const auto& x : items) {
            if constexpr (std::is_invocable_v<Pred, const T&>) { if (p(x)) r.items.push_back(x); }
            else if constexpr (requires { std::tuple_size<T>::value; }) { if (std::apply(p, x)) r.items.push_back(x); }
        }
        return r;
    }
    template <typename F>
    auto map(F&& f) const {
        if constexpr (std::is_invocable_v<F, const T&>) {
            using R = std::decay_t<decltype(f(std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { f(x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(f(x));
                return out;
            }
        } else if constexpr (requires { std::tuple_size<T>::value; }) {
            using R = std::decay_t<decltype(std::apply(f, std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { std::apply(f, x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(std::apply(f, x));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    }
    template <typename F>
    auto compactMap(F&& f) const {
        if constexpr (std::is_invocable_v<F, const T&>) {
            using Opt = std::decay_t<decltype(f(std::declval<const T&>()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*f(std::declval<const T&>()))>;
                Array<R> out;
                for (const auto& x : items) {
                    auto o = f(x);
                    if (o.has_value()) out.items.push_back(*o);
                }
                return out;
            } else {
                Array<Opt> out;
                for (const auto& x : items) out.items.push_back(f(x));
                return out;
            }
        } else if constexpr (requires { std::tuple_size<T>::value; }) {
            using Opt = std::decay_t<decltype(std::apply(f, std::declval<const T&>()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*std::apply(f, std::declval<const T&>()))>;
                Array<R> out;
                for (const auto& x : items) {
                    auto o = std::apply(f, x);
                    if (o.has_value()) out.items.push_back(*o);
                }
                return out;
            } else {
                Array<Opt> out;
                for (const auto& x : items) out.items.push_back(std::apply(f, x));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    }
    template <typename Acc, typename F>
    Acc reduce(Acc acc, F&& f) const {
        for (const auto& x : items) acc = f(acc, x);
        return acc;
    }
    template <typename F>
    auto flatMap(F&& f) const {
        using Sub = std::decay_t<decltype(f(items[0]))>;
        if constexpr (requires(Sub s) { s.items; }) {
            using E = typename Sub::value_type;
            Array<E> out;
            for (const auto& x : items) {
                auto sub = f(x);
                for (const auto& y : sub.items) out.items.push_back(y);
            }
            return out;
        } else {
            Array<Sub> out;
            for (const auto& x : items) out.items.push_back(f(x));
            return out;
        }
    }
    bool lexicographicallyPrecedes(const Array& o) const {
        return std::lexicographical_compare(items.begin(), items.end(), o.items.begin(), o.items.end());
    }
    bool operator<(const Array& o) const { return items < o.items; }
    template <typename F>
    auto withUnsafeBufferPointer(F&& f) const {
        return f(*this);
    }
    Array operator+(const Array& o) const {
        Array r = *this;
        r.items.insert(r.items.end(), o.items.begin(), o.items.end());
        return r;
    }
    template <typename U>
        requires (!std::is_same_v<T, U> && std::is_convertible_v<T, U> &&
                  ((_is_std_tuple<T>::value && !_is_std_tuple<U>::value) ||
                   (_is_ref<T>::value && !_is_ref<U>::value) ||
                   !std::is_convertible_v<U, T>))
    Array<U> operator+(const Array<U>& o) const {
        Array<U> r;
        r.items.reserve(items.size() + o.items.size());
        for (const auto& x : items) r.items.push_back(static_cast<U>(x));
        for (const auto& x : o.items) r.items.push_back(x);
        return r;
    }
    Array& operator+=(const Array& o) {
        items.insert(items.end(), o.items.begin(), o.items.end());
        return *this;
    }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any>
    Array operator+(const _A&) const { return *this; }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any>
    friend Array operator+(const _A&, const Array& o) { return o; }
    std::optional<OptT> lookup(std::size_t i) const {
        return i < items.size() ? std::optional<OptT>(items[i]) : std::nullopt;
    }
    template <typename S>
    Array split(const S&) const { return *this; }
    std::string joined(const std::string& sep = "") const requires std::is_same_v<T, std::string> {
        std::string out;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i) out += sep;
            out += items[i];
        }
        return out;
    }
    void reverse() {
        for (std::size_t i = 0, n = items.size(); i < n / 2; ++i) {
            T tmp = std::move(items[i]);
            items[i] = std::move(items[n - 1 - i]);
            items[n - 1 - i] = std::move(tmp);
        }
    }
    void shuffle() {
        for (std::size_t i = items.size(); i > 1; --i) {
            std::size_t j = static_cast<std::size_t>(std::rand()) % i;
            T tmp = std::move(items[i - 1]);
            items[i - 1] = std::move(items[j]);
            items[j] = std::move(tmp);
        }
    }
    template <typename Pred>
    requires std::is_invocable_v<Pred, const T&>
    std::optional<std::size_t> firstIndex(Pred&& pred) const {
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (pred(items[i])) return i;
        }
        return std::nullopt;
    }
    template <typename V>
    requires (!std::is_invocable_v<V, const T&> && requires(const T& a, const V& b) { a == b; })
    std::optional<std::size_t> firstIndex(const V& val) const {
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i] == val) return i;
        }
        return std::nullopt;
    }
    Array<T> difference(const Array<T>&) const { return {}; }
    template <typename _U = T> requires std::is_same_v<_U, Any>
    bool operator==(const std::string&) const { return false; }
    template <typename _U = T> requires std::is_same_v<_U, Any>
    bool operator!=(const std::string&) const { return true; }
};
template <typename _N, typename _F> requires (std::is_integral_v<_N> && !std::is_arithmetic_v<std::decay_t<_F>>)
Array(_N, _F&&) -> Array<Any>;

template <typename K>
struct DictLess {
    bool operator()(const K& a, const K& b) const {
        if constexpr (requires { a < b; }) {
            return a < b;
        } else if constexpr (requires { a.rawValue < b.rawValue; }) {
            return a.rawValue < b.rawValue;
        } else {
            return false;
        }
    }
};

template <typename K, typename V>
struct Dict {
    using __ftl_lazy_members = void;
    using Key = K;
    using Value = V;
    std::map<K, V, DictLess<K>> items;

    Dict() = default;
    Dict(const EmptyInit&) {}
    Dict(const void*) {}
    Dict(std::initializer_list<std::pair<const K, V>> init) : items(init) {}
    template <typename K2, typename V2>
    Dict(const Dict<K2, V2>&) {}

    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
    std::size_t size() const { return items.size(); }
    bool empty() const { return items.empty(); }

    V& operator[](const K& key) { return items[key]; }
    template <typename _D>
    V& operator[](const K& key, const _D& def) {
        auto [it, inserted] = items.try_emplace(key, static_cast<V>(def));
        return it->second;
    }
    template <typename _D>
    V operator[](const K& key, const _D& def) const {
        auto it = items.find(key);
        return it != items.end() ? it->second : static_cast<V>(def);
    }
    void removeAll(bool = false) { items.clear(); }
    template <typename Pred>
    std::optional<std::pair<K, V>> max(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        auto best = items.begin();
        for (auto it = std::next(items.begin()); it != items.end(); ++it) {
            if constexpr (std::is_invocable_v<Pred, const std::pair<const K, V>&, const std::pair<const K, V>&>) {
                if (p(*best, *it)) best = it;
            } else if constexpr (std::is_invocable_v<Pred, const Entry&, const Entry&>) {
                if (p(Entry{best->first, best->second}, Entry{it->first, it->second})) best = it;
            }
        }
        return std::pair<K, V>{best->first, best->second};
    }
    template <typename Pred>
    std::optional<std::pair<K, V>> min(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        auto best = items.begin();
        for (auto it = std::next(items.begin()); it != items.end(); ++it) {
            if constexpr (std::is_invocable_v<Pred, const std::pair<const K, V>&, const std::pair<const K, V>&>) {
                if (p(*it, *best)) best = it;
            } else if constexpr (std::is_invocable_v<Pred, const Entry&, const Entry&>) {
                if (p(Entry{it->first, it->second}, Entry{best->first, best->second})) best = it;
            }
        }
        return std::pair<K, V>{best->first, best->second};
    }
    template <typename F>
    void forEach(F&& f) const {
        for (const auto& kv : items) {
            if constexpr (std::is_invocable_v<F, const K&, const V&>) f(kv.first, kv.second);
            else f(kv);
        }
    }
    template <typename Pred>
    Dict filter(Pred&& p) const {
        Dict out;
        for (const auto& [k, v] : items) {
            bool keep = false;
            if constexpr (std::is_invocable_v<Pred, const K&, const V&>) keep = p(k, v);
            else if constexpr (std::is_invocable_v<Pred, const std::pair<const K, V>&>) keep = p(std::pair<const K, V>{k, v});
            else keep = p(Entry{k, v});
            if (keep) out.items.emplace(k, v);
        }
        return out;
    }
    template <typename F>
    auto compactMap(F&& f) const {
        if constexpr (std::is_invocable_v<F, const K&, const V&>) {
            using Opt = std::decay_t<decltype(f(std::declval<const K&>(), std::declval<const V&>()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*f(std::declval<const K&>(), std::declval<const V&>()))>;
                Array<R> out;
                for (const auto& [k, v] : items) { auto o = f(k, v); if (o.has_value()) out.items.push_back(*o); }
                return out;
            } else {
                Array<Opt> out;
                for (const auto& [k, v] : items) out.items.push_back(f(k, v));
                return out;
            }
        } else if constexpr (std::is_invocable_v<F, const Entry&>) {
            using Opt = std::decay_t<decltype(f(std::declval<const Entry&>()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*f(std::declval<const Entry&>()))>;
                Array<R> out;
                for (const auto& [k, v] : items) { auto o = f(Entry{k, v}); if (o.has_value()) out.items.push_back(*o); }
                return out;
            } else {
                Array<Opt> out;
                for (const auto& [k, v] : items) out.items.push_back(f(Entry{k, v}));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    }
    std::optional<V> operator[](const K& key) const { return lookup(key); }
    template <typename _K2>
        requires (!std::is_convertible_v<_K2, K>)
    std::optional<V> operator[](const _K2&) const { return std::nullopt; }
    template <typename _P>
        requires (std::is_same_v<K, std::string> && std::is_pointer_v<std::decay_t<_P>> && !std::is_convertible_v<_P, std::string>)
    V& operator[](_P) { return items[std::string{}]; }
    operator const void*() const { return nullptr; }
    template <typename Combine>
    void merge(const Dict& other, Combine&& combine) {
        for (const auto& [k, v] : other.items) {
            auto it = items.find(k);
            if (it == items.end()) items[k] = v;
            else if constexpr (!std::is_void_v<decltype(combine(it->second, v))>) items[k] = combine(it->second, v);
        }
    }
    template <typename Combine>
    Dict merging(const Dict& other, Combine&& combine) const {
        Dict r = *this;
        for (const auto& [k, v] : other.items) {
            auto it = r.items.find(k);
            if (it == r.items.end()) r.items[k] = v;
            else if constexpr (!std::is_void_v<decltype(combine(it->second, v))>) it->second = combine(it->second, v);
        }
        return r;
    }

    std::optional<V> lookup(const K& key) const {
        auto it = items.find(key);
        if (it == items.end()) return std::nullopt;
        return std::optional<V>(it->second);
    }
    template <typename _K>
    auto value(const _K& key) const {
        if constexpr (std::is_convertible_v<_K, K>) return lookup(static_cast<K>(key));
        else if constexpr (std::is_same_v<V, Any>) return Any{};
        else return std::optional<V>(std::nullopt);
    }
    std::optional<V> removeValue(const K& key) {
        auto it = items.find(key);
        if (it == items.end()) return std::nullopt;
        V val = std::move(it->second);
        items.erase(it);
        return std::optional<V>(std::move(val));
    }
    template <typename _K> requires (!std::is_same_v<std::decay_t<_K>, K>)
    std::optional<V> removeValue(const _K& key) {
        if constexpr (std::is_convertible_v<_K, K>) return removeValue(static_cast<K>(key));
        else if constexpr (std::is_constructible_v<K, _K>) return removeValue(K(key));
        else return std::nullopt;
    }
    std::optional<V> updateValue(const V& val, const K& key) {
        auto it = items.find(key);
        if (it != items.end()) {
            V old = std::move(it->second);
            it->second = val;
            return std::optional<V>(std::move(old));
        }
        items.emplace(key, val);
        return std::nullopt;
    }
    template <typename _V, typename _K>
    std::optional<V> updateValue(const _V& val, const _K& key) {
        if constexpr (std::is_convertible_v<_V, V> && std::is_convertible_v<_K, K>) {
            return updateValue(static_cast<V>(val), static_cast<K>(key));
        } else {
            return std::nullopt;
        }
    }
    struct DictIterator {
        std::vector<std::pair<K, V>> snap;
        std::size_t idx = 0;
        std::optional<std::pair<K, V>> next() {
            if (idx >= snap.size()) return std::nullopt;
            return snap[idx++];
        }
    };
    DictIterator makeIterator() const {
        DictIterator it;
        it.snap.reserve(items.size());
        for (const auto& [k, v] : items) it.snap.emplace_back(k, v);
        return it;
    }

    struct Entry {
        K key;
        V value;
    };
    template <typename Pred>
    Array<Entry> sorted(Pred&& p) const {
        Array<Entry> r;
        for (const auto& [k, v] : items) r.items.push_back(Entry{k, v});
        if constexpr (std::is_invocable_v<Pred, const Entry&, const Entry&>) {
            if constexpr (std::is_convertible_v<std::invoke_result_t<Pred, const Entry&, const Entry&>, bool>) {
                std::sort(r.items.begin(), r.items.end(), std::forward<Pred>(p));
            }
        }
        return r;
    }

    struct ValuesProp {
        using __ftl_lazy_members = void;
        using value_type = V;
        const Dict* d;
        struct Iter {
            using __ftl_lazy_members = void;
            typename std::map<K, V, DictLess<K>>::const_iterator it;
            const V& operator*() const { return it->second; }
            Iter& operator++() { ++it; return *this; }
            bool operator!=(const Iter& o) const { return it != o.it; }
        };
        Iter begin() const { return Iter{d->items.begin()}; }
        Iter end() const { return Iter{d->items.end()}; }
        bool contains(const K& k) const { return d && d->items.find(k) != d->items.end(); }
        operator Array<V>() const {
            Array<V> out;
            if (d) for (const auto& [k, v] : d->items) out.items.push_back(v);
            return out;
        }
        template <typename Pred>
        Array<V> sorted(Pred&& p) const {
            return static_cast<Array<V>>(*this).sorted(std::forward<Pred>(p));
        }
        template <typename F>
        auto flatMap(F&& f) const {
            return static_cast<Array<V>>(*this).flatMap(std::forward<F>(f));
        }
        template <typename Pred>
        Array<V> filter(Pred&& p) const {
            Array<V> out;
            if (d) for (const auto& [_, v] : d->items) if (p(v)) out.items.push_back(v);
            return out;
        }
        template <typename Fn>
        auto compactMap(Fn&& fn) const {
            using Raw = std::decay_t<decltype(fn(std::declval<const V&>()))>;
            if constexpr (requires(Raw r) { r.has_value(); *r; }) {
                using U = std::decay_t<decltype(*std::declval<Raw>())>;
                Array<U> out;
                if (d) for (const auto& [_, v] : d->items) { auto r = fn(v); if (r.has_value()) out.items.push_back(*r); }
                return out;
            } else {
                Array<Raw> out;
                if (d) for (const auto& [_, v] : d->items) out.items.push_back(fn(v));
                return out;
            }
        }
        std::size_t size() const { return d ? d->items.size() : 0; }
        bool empty() const { return !d || d->items.empty(); }
        template <typename Fn>
        auto map(Fn&& fn) const {
            using U = std::decay_t<decltype(fn(std::declval<const V&>()))>;
            Array<U> out;
            if (d) for (const auto& [_, v] : d->items) out.items.push_back(fn(v));
            return out;
        }
        std::optional<V> min() const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->second;
            for (const auto& [_, v] : d->items) if constexpr (requires { v < best; }) { if (v < best) best = v; }
            return best;
        }
        std::optional<V> max() const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->second;
            for (const auto& [_, v] : d->items) if constexpr (requires { best < v; }) { if (best < v) best = v; }
            return best;
        }
        template <typename Cmp>
        std::optional<V> min(Cmp&& cmp) const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->second;
            for (const auto& [_, v] : d->items) if (cmp(v, best)) best = v;
            return best;
        }
        template <typename Cmp>
        std::optional<V> max(Cmp&& cmp) const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->second;
            for (const auto& [_, v] : d->items) if (cmp(best, v)) best = v;
            return best;
        }
    };
    ValuesProp values{this};
    struct KeysProp {
        using __ftl_lazy_members = void;
        using value_type = K;
        const Dict* d;
        struct Iter {
            using __ftl_lazy_members = void;
            typename std::map<K, V, DictLess<K>>::const_iterator it;
            const K& operator*() const { return it->first; }
            Iter& operator++() { ++it; return *this; }
            bool operator!=(const Iter& o) const { return it != o.it; }
        };
        Iter begin() const { return Iter{d->items.begin()}; }
        Iter end() const { return Iter{d->items.end()}; }
        bool contains(const K& k) const { return d && d->items.find(k) != d->items.end(); }
        bool operator==(const KeysProp& o) const {
            if (!d || !o.d) return d == o.d;
            if (d->items.size() != o.d->items.size()) return false;
            auto it1 = d->items.begin(), it2 = o.d->items.begin();
            for (; it1 != d->items.end(); ++it1, ++it2) if (!(it1->first == it2->first)) return false;
            return true;
        }
        bool operator!=(const KeysProp& o) const { return !(*this == o); }
        std::size_t size() const { return d ? d->items.size() : 0; }
        bool empty() const { return !d || d->items.empty(); }
        template <typename Pred>
        Array<K> sorted(Pred&& p) const {
            Array<K> out;
            if (d) {
                for (const auto& [k, _] : d->items) out.append(k);
                std::sort(out.items.begin(), out.items.end(), std::forward<Pred>(p));
            }
            return out;
        }
        Array<K> sorted() const {
            Array<K> out;
            if (d) for (const auto& [k, _] : d->items) out.append(k);
            return out;
        }
        template <typename Pred>
        Array<K> filter(Pred&& p) const {
            Array<K> out;
            if (d) for (const auto& [k, _] : d->items) if (p(k)) out.items.push_back(k);
            return out;
        }
        template <typename Fn>
        auto map(Fn&& fn) const {
            using U = std::decay_t<decltype(fn(std::declval<const K&>()))>;
            Array<U> out;
            if (d) for (const auto& [k, _] : d->items) out.items.push_back(fn(k));
            return out;
        }
        template <typename Fn>
        auto compactMap(Fn&& fn) const {
            using Raw = std::decay_t<decltype(fn(std::declval<const K&>()))>;
            if constexpr (requires(Raw r) { r.has_value(); *r; }) {
                using U = std::decay_t<decltype(*std::declval<Raw>())>;
                Array<U> out;
                if (d) for (const auto& [k, _] : d->items) { auto r = fn(k); if (r.has_value()) out.items.push_back(*r); }
                return out;
            } else {
                Array<Raw> out;
                if (d) for (const auto& [k, _] : d->items) out.items.push_back(fn(k));
                return out;
            }
        }
        std::optional<K> min() const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->first;
            for (const auto& [k, _] : d->items) if constexpr (requires { k < best; }) { if (k < best) best = k; }
            return best;
        }
        std::optional<K> max() const {
            if (!d || d->items.empty()) return std::nullopt;
            auto best = d->items.begin()->first;
            for (const auto& [k, _] : d->items) if constexpr (requires { best < k; }) { if (best < k) best = k; }
            return best;
        }
        operator Array<K>() const {
            Array<K> out;
            if (d) for (const auto& [k, v] : d->items) out.items.push_back(k);
            return out;
        }
    };
    KeysProp keys{this};

    template <typename F>
    auto compactMapValues(F&& f) const {
        using OptR = std::decay_t<decltype(f(std::declval<const V&>()))>;
        if constexpr (is_optional_v<OptR>) {
            using R = typename OptR::value_type;
            Dict<K, R> out;
            for (const auto& [k, v] : items) {
                auto r = f(v);
                if (r.has_value()) out.items[k] = std::move(*r);
            }
            return out;
        } else {
            Dict<K, OptR> out;
            for (const auto& [k, v] : items) out.items[k] = f(v);
            return out;
        }
    }
    template <typename F>
    auto mapValues(F&& f) const {
        using R = std::decay_t<decltype(f(std::declval<const V&>()))>;
        Dict<K, R> out;
        for (const auto& [k, v] : items) out.items[k] = f(v);
        return out;
    }

    bool operator==(const Dict& o) const { return items == o.items; }
};

template <typename K, typename V>
inline void dict_assign(Dict<K, V>& d, const K& k, const std::optional<V>& v) {
    if (v.has_value()) d.items[k] = *v;
    else d.items.erase(k);
}
template <typename K, typename V>
inline void dict_assign(Dict<K, V>& d, const K& k, std::nullopt_t) {
    d.items.erase(k);
}
template <typename K, typename V, typename U>
inline void dict_assign(Dict<K, V>& d, const K& k, const U& v) {
    if constexpr (std::is_assignable_v<V&, const U&>) d.items[k] = v;
}
template <typename C, typename K, typename U>
inline void dict_assign(C& c, const K& k, const U& v) {
    if constexpr (requires { c[k] = v; }) c[k] = v;
}
template <typename C, typename K, typename U>
inline void dict_assign(const C& c, const K& k, const U& v) {
    if constexpr (requires { c[k] = v; }) c[k] = v;
}

// Dict factory with string-friendly conversion
inline Dict<std::string, std::string> make_dict(
    std::initializer_list<std::pair<std::string, std::string>> entries) {
    Dict<std::string, std::string> d;
    for (const auto& [k, v] : entries) d.items[k] = v;
    return d;
}
template <typename K, typename V>
inline Dict<K, V> make_dict(std::initializer_list<std::pair<K, V>> entries) {
    Dict<K, V> d;
    for (const auto& [k, v] : entries) d.items[k] = v;
    return d;
}

template <typename K, typename V>
Dict<K, V> make_dict_typed(std::initializer_list<std::pair<K, V>> entries) {
    Dict<K, V> d;
    for (const auto& [k, v] : entries) d.items[k] = v;
    return d;
}
template <typename K, typename V, typename... Ps>
Dict<K, V> make_dict_typed_v(Ps&&... ps) {
    Dict<K, V> d;
    auto add = [&](auto&& p) {
        using PK = std::decay_t<decltype(p.first)>;
        using PV = std::decay_t<decltype(p.second)>;
        K kk = [&]() -> K {
            if constexpr (std::is_same_v<PK, K>) return p.first;
            else if constexpr (std::is_convertible_v<PK, K>) return static_cast<K>(p.first);
            else if constexpr (std::is_constructible_v<K, PK>) return K(p.first);
            else return K{};
        }();
        V vv = [&]() -> V {
            if constexpr (std::is_same_v<PV, V>) return p.second;
            else if constexpr (std::is_convertible_v<PV, V>) return static_cast<V>(p.second);
            else if constexpr (std::is_constructible_v<V, PV>) return V(p.second);
            else return V{};
        }();
        d.items[std::move(kk)] = std::move(vv);
    };
    (add(std::forward<Ps>(ps)), ...);
    return d;
}
template <typename K, typename V>
    requires std::is_same_v<K, char>
Dict<char, V> make_dict_typed(std::initializer_list<std::pair<std::string, V>> entries) {
    Dict<char, V> d;
    for (const auto& [k, v] : entries) d.items[k.empty() ? '\0' : k[0]] = v;
    return d;
}
template <typename K, typename V>
Dict<K, V> dict_from_pairs(const Array<std::tuple<K, V>>& pairs) {
    Dict<K, V> d;
    for (const auto& p : pairs.items) d.items[std::get<0>(p)] = std::get<1>(p);
    return d;
}
inline Dict<Any, Any> dict_from_pairs(const Array<Any>&) { return {}; }

template <typename T>
Array<T> make_array(std::initializer_list<T> init) {
    return Array<T>(init);
}
Array(const std::string&) -> Array<char>;
Array() -> Array<Any>;

template <typename Ret = void, typename F>
inline auto static_eval(F&& f) {
    if constexpr (std::is_void_v<Ret>) {
        try {
            return f();
        } catch (...) {
            return decltype(f()){};
        }
    } else if constexpr (std::is_void_v<decltype(f())>) {
        try {
            f();
        } catch (...) {}
        return Ret{};
    } else {
        try {
            if constexpr (requires { static_cast<Ret>(f()); }) return static_cast<Ret>(f());
            else { (void)f(); return Ret{}; }
        } catch (...) {
            return Ret{};
        }
    }
}

// String helpers (single unified if-constexpr template -> never ambiguous!)
template <typename T>
inline std::string to_string(const T& v) {
    using D = std::decay_t<T>;
    if constexpr (std::is_same_v<D, std::string>) return v;
    else if constexpr (std::is_same_v<D, const char*> || std::is_same_v<D, char*>) return v ? std::string(v) : std::string();
    else if constexpr (std::is_same_v<D, char>) return std::string(1, v);
    else if constexpr (std::is_same_v<D, bool>) return v ? "true" : "false";
    else if constexpr (std::is_arithmetic_v<D>) return std::to_string(v);
    else if constexpr (std::is_base_of_v<std::exception, D>) return v.what();
    else if constexpr (std::is_convertible_v<D, std::string>) return static_cast<std::string>(v);
    else return "";
}
struct _CStr {
    const char* p;
    operator const char*() const { return p; }
    operator const unsigned char*() const { return reinterpret_cast<const unsigned char*>(p); }
    operator const signed char*() const { return reinterpret_cast<const signed char*>(p); }
    operator const void*() const { return p; }
};
inline _CStr cstr(const std::string& s) { return _CStr{s.c_str()}; }
inline _CStr cstr(const char* s) { return _CStr{s ? s : ""}; }
template <typename T>
inline decltype(auto) c_arg(T&& v) {
    if constexpr (std::is_same_v<std::decay_t<T>, std::string>) return v.c_str();
    else if constexpr (std::is_same_v<std::decay_t<T>, signed char*> || std::is_same_v<std::decay_t<T>, const signed char*>) return reinterpret_cast<const char*>(v);
    else if constexpr (std::is_same_v<std::decay_t<T>, Any>) return "";
    else if constexpr (is_optional_v<std::decay_t<T>>) {
        if constexpr (std::is_pointer_v<typename std::decay_t<T>::value_type>) return v.value_or(nullptr);
        else if constexpr (requires(const typename std::decay_t<T>::value_type& x) { x.raw; }) return v ? v->raw : nullptr;
        else if constexpr (requires(const typename std::decay_t<T>::value_type& x) { x.ptr; }) return v ? v->ptr : nullptr;
        else return std::forward<T>(v);
    }
    else return std::forward<T>(v);
}
inline std::string uppercased(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
inline std::string uppercased(char c) {
    return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
}
template <typename T>
inline const char* cstr(const T& v) {
    if constexpr (std::is_convertible_v<T, const char*>) return static_cast<const char*>(v);
    else return "";
}
template <typename U, typename... _A>
inline void write_string(const std::string& s, const U& dest, _A&&...) {
    std::string p;
    if constexpr (std::is_same_v<std::decay_t<U>, std::string>) p = dest;
    else if constexpr (requires { dest.path.s; }) p = dest.path.s;
    if (!p.empty()) {
        if (FILE* f = std::fopen(p.c_str(), "wb")) {
            std::fwrite(s.data(), 1, s.size(), f);
            std::fclose(f);
        }
    }
}
template <typename D, typename U, typename... _A>
requires (!__is_same(__remove_cvref(D), std::string))
inline void write_string(const D& d, const U& dest, _A&&...) {
    if constexpr (requires { d.bytes; }) {
        std::string p;
        if constexpr (__is_same(__remove_cvref(U), std::string)) p = dest;
        else if constexpr (requires { dest.path.s; }) p = dest.path.s;
        if (!p.empty()) {
            if (FILE* f = std::fopen(p.c_str(), "wb")) {
                if (!d.bytes.empty()) std::fwrite(d.bytes.data(), 1, d.bytes.size(), f);
                std::fclose(f);
            }
        }
    } else if constexpr (requires { d.write(dest); }) {
        d.write(dest);
    }
}
template <typename F>
inline std::string drop_while(const std::string& s, F&& pred) {
    std::size_t i = 0;
    while (i < s.size() && pred(s[i])) ++i;
    return s.substr(i);
}
template <typename T, typename F>
inline Array<T> drop_while(const Array<T>& a, F&& pred) {
    std::size_t i = 0;
    while (i < a.items.size() && pred(a.items[i])) ++i;
    Array<T> out;
    out.items.assign(a.items.begin() + static_cast<std::ptrdiff_t>(i), a.items.end());
    return out;
}
inline unsigned char _first_ch(char c) { return static_cast<unsigned char>(c); }
inline unsigned char _first_ch(const std::string& s) { return s.empty() ? 0 : static_cast<unsigned char>(s[0]); }
template <typename _C> inline unsigned char _first_ch(const _C&) { return 0; }
template <typename C> inline bool char_is_whitespace(const C& c) { auto u = _first_ch(c); return u == ' ' || u == '\t' || u == '\n' || u == '\r' || u == '\f' || u == '\v'; }
template <typename C> inline bool char_is_newline(const C& c) { auto u = _first_ch(c); return u == '\n' || u == '\r'; }
template <typename C> inline bool char_is_letter(const C& c) { return std::isalpha(_first_ch(c)) != 0; }
template <typename C> inline bool char_is_number(const C& c) { return std::isdigit(_first_ch(c)) != 0; }
template <typename C> inline bool char_is_ascii(const C& c) { return _first_ch(c) < 128; }
template <typename C> inline bool char_is_hex_digit(const C& c) { return std::isxdigit(_first_ch(c)) != 0; }
template <typename C> inline bool char_is_uppercase(const C& c) { return std::isupper(_first_ch(c)) != 0; }
template <typename C> inline bool char_is_lowercase(const C& c) { return std::islower(_first_ch(c)) != 0; }
template <typename C> inline std::optional<std::uint8_t> char_ascii_value(const C& c) { auto u = _first_ch(c); return u < 128 ? std::optional<std::uint8_t>(u) : std::nullopt; }
template <typename C> inline std::optional<std::int64_t> char_whole_number_value(const C& c) { auto u = _first_ch(c); return (u >= '0' && u <= '9') ? std::optional<std::int64_t>(u - '0') : std::nullopt; }

inline std::string string_from_cstr(const char* p) {
    return p ? std::string(p) : std::string();
}
template <typename _Id>
inline ::ftlc_objc::id unwrap_id(const _Id& r) {
    if constexpr (is_optional_v<std::decay_t<_Id>>) return r.value_or(nullptr);
    else return r;
}
template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any>
inline std::string string_from_cstr(const _A&) { return std::string(); }
template <typename _E>
inline std::string string_from_cstr(const Array<_E>& a) {
    std::string out;
    for (const auto& c : a.items) { if (c == 0) break; out.push_back(static_cast<char>(c)); }
    return out;
}
template <typename _N> requires std::is_arithmetic_v<std::decay_t<_N>>
inline std::string string_from_cstr(_N) { return std::string(); }
template <typename _P>
    requires (std::is_same_v<std::decay_t<_P>, signed char*> || std::is_same_v<std::decay_t<_P>, const signed char*> ||
              std::is_same_v<std::decay_t<_P>, unsigned char*> || std::is_same_v<std::decay_t<_P>, const unsigned char*>)
inline std::string string_from_cstr(_P p) {
    return p ? std::string(reinterpret_cast<const char*>(p)) : std::string();
}
template <typename _P>
    requires (!std::is_pointer_v<std::decay_t<_P>> && !std::is_same_v<std::decay_t<_P>, std::string> &&
              (requires(const _P& x) { x.ptr; } || requires(const _P& x) { x.p; }))
inline std::string string_from_cstr(const _P& x) {
    if constexpr (requires { x.ptr; }) return x.ptr ? std::string(reinterpret_cast<const char*>(x.ptr)) : std::string();
    else return x.p ? std::string(reinterpret_cast<const char*>(x.p)) : std::string();
}

inline std::optional<std::string> opt_from_cstr(const char* p) {
    if (!p) return std::nullopt;
    return std::string(p);
}

struct _StrPart {
    const char* ptr = nullptr;
    std::size_t len = 0;
    std::string owned;
    _StrPart(const char* s) : ptr(s ? s : ""), len(s ? std::char_traits<char>::length(s) : 0) {}
    _StrPart(std::string_view s) : ptr(s.data()), len(s.size()) {}
    _StrPart(const std::string& s) : ptr(s.data()), len(s.size()) {}
    _StrPart(std::string&& s) : owned(std::move(s)) {}
    template <typename T>
    _StrPart(const T& x) : owned(to_string(x)) {}
};

inline std::string str_concat_parts(std::initializer_list<_StrPart> parts) {
    std::size_t n = 0;
    for (const auto& p : parts) n += p.ptr ? p.len : p.owned.size();
    std::string out;
    out.reserve(n);
    for (const auto& p : parts) {
        if (p.ptr) out.append(p.ptr, p.len);
        else out.append(p.owned);
    }
    return out;
}

template <typename... Args>
inline std::string str_concat(const Args&... args) {
    std::string out;
    (out.append(to_string(args)), ...);
    return out;
}

inline std::string prefix(const std::string& s, std::size_t n) {
    return s.substr(0, n);
}
template <typename T>
inline Array<T> prefix(const Array<T>& a, std::size_t n) {
    Array<T> out;
    std::size_t lim = n < a.items.size() ? n : a.items.size();
    out.items.assign(a.items.begin(), a.items.begin() + static_cast<std::ptrdiff_t>(lim));
    return out;
}
template <typename T, typename Pred>
requires (!std::is_arithmetic_v<std::decay_t<Pred>>)
inline Array<T> prefix(const Array<T>& a, Pred&& pred) {
    Array<T> out;
    for (const auto& x : a.items) {
        if (!pred(x)) break;
        out.items.push_back(x);
    }
    return out;
}
template <typename C, typename Arg>
requires (!std::is_same_v<std::decay_t<C>, std::string> && !requires(const C& x) { x.items; })
inline auto prefix(const C& c, Arg&& arg) {
    if constexpr (std::is_arithmetic_v<std::decay_t<Arg>>) {
        std::size_t n = static_cast<std::size_t>(arg);
        if constexpr (requires { c.bytes; }) {
            Array<std::uint8_t> out;
            std::size_t lim = n < c.bytes.size() ? n : c.bytes.size();
            out.items.assign(c.bytes.begin(), c.bytes.begin() + static_cast<std::ptrdiff_t>(lim));
            return out;
        } else {
            return c;
        }
    } else {
        if constexpr (requires { c.bytes; }) {
            Array<std::uint8_t> out;
            for (std::uint8_t b : c.bytes) {
                if (!arg(b)) break;
                out.items.push_back(b);
            }
            return out;
        } else {
            return c;
        }
    }
}

inline std::string trim_ws(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r')) ++a;
    std::size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\n' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}
template <typename _S> requires std::is_same_v<std::decay_t<_S>, std::optional<std::string>>
inline std::string trim_ws(const _S& s) {
    return s ? trim_ws(*s) : std::string{};
}
template <typename C, typename E, typename I>
inline decltype(auto) insert_at(C&& c, E&& elem, I idx) {
    using D = std::decay_t<C>;
    if constexpr (std::is_lvalue_reference_v<C>) {
        if constexpr (std::is_same_v<D, std::string>) {
            std::size_t pos = static_cast<std::size_t>(idx);
            if (pos > c.size()) pos = c.size();
            if constexpr (std::is_same_v<std::decay_t<E>, char>) c.insert(pos, 1, elem);
            else c.insert(pos, elem);
        } else if constexpr (requires { c.items; }) {
            std::size_t pos = static_cast<std::size_t>(idx);
            if (pos > c.items.size()) pos = c.items.size();
            if constexpr (requires { elem.items; } && !std::is_same_v<std::decay_t<E>, typename D::value_type>) {
                for (std::size_t _i = elem.items.size(); _i-- > 0; ) {
                    if constexpr (std::is_constructible_v<typename D::value_type, decltype(elem.items[_i])>) {
                        c.items.insert(c.items.begin() + static_cast<std::ptrdiff_t>(pos), static_cast<typename D::value_type>(elem.items[_i]));
                    }
                }
            } else if constexpr (std::is_constructible_v<typename D::value_type, E>) {
                c.items.insert(c.items.begin() + static_cast<std::ptrdiff_t>(pos), static_cast<typename D::value_type>(std::forward<E>(elem)));
            }
        } else if constexpr (requires { c.insert(std::forward<E>(elem), idx); }) {
            return c.insert(std::forward<E>(elem), idx);
        }
    }
}
template <typename C, typename I>
inline auto remove_at(C&& c, I idx) {
    using D = std::decay_t<C>;
    if constexpr (std::is_same_v<D, std::string>) {
        std::size_t pos = static_cast<std::size_t>(idx);
        char ch = (pos < c.size()) ? c[pos] : '\0';
        if constexpr (std::is_lvalue_reference_v<C>) { if (pos < c.size()) c.erase(pos, 1); }
        return ch;
    } else if constexpr (requires { c.items; c.items.size(); c.items[0]; } && std::is_arithmetic_v<__remove_cvref(I)>) {
        if constexpr (!std::is_void_v<std::decay_t<decltype(c.items[0])>>) {
            std::size_t pos = static_cast<std::size_t>(idx);
            if (pos < c.items.size()) {
                auto v = c.items[pos];
                if constexpr (std::is_lvalue_reference_v<C>) { c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(pos)); }
                return v;
            }
            if constexpr (std::is_default_constructible_v<typename D::value_type>) return typename D::value_type{};
            else return c.items.front();
        } else {
            return Any{};
        }
    } else if constexpr (requires { c.remove(idx); }) {
        return c.remove(idx);
    } else {
        return Any{};
    }
}
template <typename C, typename P>
inline bool contains_where(const C& c, P&& pred) {
    using D = std::decay_t<C>;
    if constexpr (is_optional_v<D>) {
        if (!c.has_value()) return false;
        return contains_where(*c, std::forward<P>(pred));
    } else if constexpr (std::is_same_v<D, std::string>) {
        for (char ch : c) {
            if constexpr (std::is_invocable_v<P, char>) { if (pred(ch)) return true; }
            else if constexpr (std::is_invocable_v<P, UnicodeScalar>) { if (pred(UnicodeScalar(static_cast<std::uint32_t>(static_cast<unsigned char>(ch))))) return true; }
        }
        return false;
    } else if constexpr (requires { c.items; }) {
        for (const auto& x : c.items) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<P, decltype(x.first), decltype(x.second)>) {
                    if (pred(x.first, x.second)) return true;
                } else if constexpr (std::is_invocable_v<P, decltype(x)>) {
                    if (pred(x)) return true;
                }
            } else if constexpr (std::is_invocable_v<P, decltype(x)>) {
                if (pred(x)) return true;
            }
        }
        return false;
    } else if constexpr (requires { c.contains(pred); }) {
        return c.contains(std::forward<P>(pred));
    } else {
        return false;
    }
}
inline bool parse_bool(bool b) { return b; }
inline std::optional<char> to_opt_char(const std::optional<char>& c) { return c; }
inline std::optional<char> to_opt_char(char c) { return c; }
inline std::optional<char> to_opt_char(std::nullopt_t) { return std::nullopt; }
inline std::optional<char> to_opt_char(const std::optional<std::string>& s) { return (s && !s->empty()) ? std::optional<char>((*s)[0]) : std::nullopt; }
inline std::optional<char> to_opt_char(const std::string& s) { return !s.empty() ? std::optional<char>(s[0]) : std::nullopt; }
template <typename _T> inline std::optional<char> to_opt_char(const _T&) { return std::nullopt; }
inline std::optional<bool> parse_bool(const std::string& s) {
    if (s == "true") return true;
    if (s == "false") return false;
    return std::nullopt;
}
template <typename _T> inline bool parse_bool(const _T& x) { return static_cast<bool>(x); }
template <typename X>
inline void toggle(X&& x) {
    if constexpr (requires { x.toggle(); }) x.toggle();
    else if constexpr (std::is_same_v<std::decay_t<X>, bool> && std::is_lvalue_reference_v<X>) x = !x;
}
template <typename T, typename U>
inline T unsafeDowncast(const U& x, const std::type_identity<T>& = {}) {
    if constexpr (std::is_convertible_v<U, T>) return static_cast<T>(x);
    else if constexpr (requires { x.raw; } && std::is_constructible_v<T, decltype(x.raw)>) return T(x.raw);
    else return T{};
}
template <typename T, typename U, typename _Meta>
inline T unsafeDowncast(const U& x, const _Meta&) {
    if constexpr (std::is_convertible_v<U, T>) return static_cast<T>(x);
    else return T{};
}

inline std::string lowercased(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}
template <typename _S> requires std::is_same_v<std::decay_t<_S>, std::optional<std::string>>
inline std::string lowercased(const _S& s) {
    return s ? lowercased(*s) : std::string{};
}
inline std::string lowercased(char c) {
    return std::string(1, (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
}

template <typename C>
inline decltype(auto) count(const C& c) {
    if constexpr (__is_same(C, std::string)) return static_cast<std::int64_t>(c.size());
    else if constexpr (__is_same(C, Any)) return static_cast<std::int64_t>(0);
    else if constexpr (requires { c.bytes; }) return static_cast<std::int64_t>(c.bytes.size());
    else if constexpr (requires { c.lowerBound; c.upperBound; }) return c.upperBound > c.lowerBound ? static_cast<std::int64_t>(c.upperBound - c.lowerBound) : static_cast<std::int64_t>(0);
    else if constexpr (requires { c.size(); }) return static_cast<std::int64_t>(c.size());
    else if constexpr (requires { c.length(); }) return static_cast<std::int64_t>(c.length());
    else if constexpr (requires { c.count(); }) {
        if constexpr (!std::is_arithmetic_v<__remove_cvref(decltype(c.count()))>) return c.count();
        else return static_cast<std::int64_t>(c.count());
    }
    else if constexpr (requires { c.count; }) {
        if constexpr (std::is_arithmetic_v<__remove_cvref(decltype(c.count))>) return static_cast<std::int64_t>(c.count);
        else return (c.count);
    }
    else return static_cast<std::int64_t>(0);
}
template <typename L, typename R>
inline void iuo_assign(L& lhs, R&& rhs) {
    using DR = std::decay_t<R>;
    if constexpr (is_optional_v<DR>) {
        if (rhs.has_value()) lhs = static_cast<L>(*rhs);
        else lhs = L{};
    } else {
        lhs = std::forward<R>(rhs);
    }
}
template <typename C, typename F>
inline auto opt_flat_map(const C& c, F&& f) {
    if constexpr (is_optional_v<std::decay_t<C>>) {
        using R = std::decay_t<decltype(f(*c))>;
        if constexpr (is_optional_v<R>) {
            return c.has_value() ? f(*c) : R{std::nullopt};
        } else {
            return c.has_value() ? std::optional<R>(f(*c)) : std::optional<R>(std::nullopt);
        }
    } else if constexpr (std::is_same_v<std::decay_t<C>, Any>) {
        if constexpr (std::is_invocable_v<F, const Any&>) {
            using R = std::decay_t<decltype(f(c))>;
            if constexpr (is_optional_v<R>) return R{std::nullopt};
            else return std::optional<R>(std::nullopt);
        } else {
            return std::optional<Any>(std::nullopt);
        }
    } else {
        return std::optional<Any>(std::nullopt);
    }
}

template <typename C>
inline bool is_empty(const C& c) {
    if constexpr (__is_same(C, Any)) return true;
    else if constexpr (requires { c.empty(); }) return c.empty();
    else if constexpr (requires { c.isEmpty(); }) return c.isEmpty();
    else if constexpr (requires { c.isEmpty; }) return static_cast<bool>(c.isEmpty);
    else if constexpr (requires { c.items; }) return c.items.empty();
    else if constexpr (requires { c.bytes; }) return c.bytes.empty();
    else if constexpr (requires { c.size(); }) return c.size() == 0;
    else if constexpr (requires { c.count(); }) return c.count() == 0;
    else if constexpr (requires { c.count; }) return c.count == 0;
    else return true;
}
template <typename Acc, typename F>
inline Acc reduce(const std::string& s, Acc acc, F&& f) {
    for (unsigned char c : s) acc = f(acc, c);
    return acc;
}
template <typename T, typename Acc, typename F>
inline auto reduce(const Array<T>& a, Acc acc, F&& f) {
    using A2 = std::conditional_t<
        std::is_same_v<Acc, int>, std::int64_t,
        std::conditional_t<__is_base_of(_DotTag, Acc) && std::is_convertible_v<Acc, T>, T, Acc>>;
    A2 r = static_cast<A2>(acc);
    for (const auto& x : a.items) {
        if constexpr (std::is_void_v<decltype(f(r, x))>) f(r, x);
        else r = f(r, x);
    }
    return r;
}
template <typename C, typename Acc, typename F>
requires (!std::is_same_v<std::decay_t<C>, std::string> && requires(const C& c) { c.begin(); c.end(); })
inline auto reduce(const C& c, Acc acc, F&& f) {
    using A2 = std::conditional_t<std::is_same_v<Acc, int>, std::int64_t, Acc>;
    A2 r = static_cast<A2>(acc);
    for (const auto& x : c) {
        if constexpr (std::is_void_v<decltype(f(r, x))>) f(r, x);
        else r = f(r, x);
    }
    return r;
}
template <typename C, typename Acc, typename F>
requires (!std::is_same_v<std::decay_t<C>, std::string> && !requires(const C& c) { c.begin(); c.end(); })
inline Acc reduce(const C&, Acc acc, F&&) {
    return acc;
}
template <typename Acc, typename F>
inline Acc reduce_into(const std::string& s, Acc acc, F&& f) {
    for (unsigned char c : s) f(acc, c);
    return acc;
}
template <typename T, typename Acc, typename F>
inline Acc reduce_into(const Array<T>& a, Acc acc, F&& f) {
    for (const auto& x : a.items) f(acc, x);
    return acc;
}
template <typename C, typename Acc, typename F>
requires (!std::is_same_v<std::decay_t<C>, std::string> && requires(const C& c) { c.begin(); c.end(); })
inline Acc reduce_into(const C& c, Acc acc, F&& f) {
    for (const auto& x : c) f(acc, x);
    return acc;
}
template <typename C, typename Acc, typename F>
requires (!std::is_same_v<std::decay_t<C>, std::string> && !requires(const C& c) { c.begin(); c.end(); })
inline Acc reduce_into(const C&, Acc acc, F&&) {
    return acc;
}

// Generic .map(...) over Optional, C-string (nullable pointer), Dict, and Array
template <typename F>
auto map(const std::string& s, F&& fn) {
    using R = std::decay_t<decltype(fn(std::string(1, ' ')))>;
    if constexpr (std::is_void_v<R>) {
        for (char c : s) fn(std::string(1, c));
    } else {
        Array<R> out;
        out.items.reserve(s.size());
        for (char c : s) out.items.push_back(fn(std::string(1, c)));
        return out;
    }
}
template <typename R>
struct _MapAnyResult {
    static constexpr bool _is_map_any = true;
    using value_type = R;
    _MapAnyResult() = default;
    _MapAnyResult(std::nullopt_t) {}
    _MapAnyResult(const R&) {}
    R operator*() const { return R{}; }
    R operator[](std::size_t) const { return R{}; }
    operator std::optional<R>() const { return std::nullopt; }
    operator Array<R>() const { return Array<R>{}; }
    template <typename U> requires (!std::is_same_v<U, R>) operator Array<U>() const { return Array<U>{}; }
    template <typename U> requires (!std::is_same_v<U, R>) operator std::optional<U>() const { return std::nullopt; }
    operator Any() const { return Any{}; }
    auto begin() const { return static_cast<const R*>(nullptr); }
    auto end() const { return static_cast<const R*>(nullptr); }
    bool has_value() const { return false; }
};
template <typename F>
inline auto map(const Any& a, F&& f) {
    if constexpr (std::is_invocable_v<F, const Any&>) {
        using R = std::decay_t<decltype(f(a))>;
        if constexpr (!std::is_void_v<R> && !std::is_arithmetic_v<R> && !std::is_same_v<R, std::string>) {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
            return _MapAnyResult<R>{};
#else
            return Array<R>{};
#endif
        }
        else return Array<Any>{};
    } else {
        return Array<Any>{};
    }
}
template <typename T, typename F>
auto opt_map(const std::optional<T>& opt, F&& fn) {
    using R = std::decay_t<decltype(fn(*opt))>;
    if constexpr (std::is_void_v<R>) {
        if (opt.has_value()) fn(*opt);
        return std::optional<int>(std::nullopt);
    } else {
        if (!opt.has_value()) return std::optional<R>(std::nullopt);
        return std::optional<R>(fn(*opt));
    }
}
template <typename F>
auto opt_map(const Any& a, F&& fn) {
    using R = std::decay_t<decltype(fn(a))>;
    if constexpr (std::is_void_v<R>) return std::optional<int>(std::nullopt);
    else return std::optional<R>(std::nullopt);
}
template <typename C, typename F>
inline auto map(const Ref<C>& r, F&& f) {
    if constexpr (requires { r->items; } || requires { r->begin(); r->end(); }) return r ? map(*r, std::forward<F>(f)) : map(C{}, std::forward<F>(f));
    else return opt_map(r ? std::optional<C>(*r) : std::optional<C>(std::nullopt), std::forward<F>(f));
}
template <typename T, typename F>
    requires (!is_optional_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, Any>)
auto opt_map(const T& v, F&& fn) {
    if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        using R = std::decay_t<decltype(fn(v))>;
        if constexpr (std::is_void_v<R>) {
            if (v) fn(v);
            return std::optional<int>(std::nullopt);
        } else {
            if (!v) return std::optional<R>(std::nullopt);
            return std::optional<R>(fn(v));
        }
    } else if constexpr ((!std::is_same_v<std::decay_t<T>, std::string> && (requires { v.begin(); v.end(); } || requires { v.items; })) || requires { v.get(); }) {
        return map(v, std::forward<F>(fn));
    } else {
        using R = std::decay_t<decltype(fn(v))>;
        if constexpr (std::is_void_v<R>) {
            fn(v);
            return std::optional<int>(std::nullopt);
        } else {
            return std::optional<R>(fn(v));
        }
    }
}
inline std::optional<std::uint8_t> first_utf8_byte(const std::string& s) {
    if (s.empty()) return std::nullopt;
    return static_cast<std::uint8_t>(static_cast<unsigned char>(s[0]));
}
template <typename Prop, typename F>
requires requires(const Prop& p) { p.arr; typename Prop::first_prop_value_type; }
inline auto map(const Prop& p, F&& fn) {
    using T = typename Prop::first_prop_value_type;
    return map(static_cast<std::optional<T>>(p), std::forward<F>(fn));
}
template <typename T, typename F>
    requires (requires(const T& o) { o.raw; } && !requires(const T& o) { o.items; } && !requires(const T& o) { o.begin(); o.end(); })
auto map(const T& obj, F&& fn) {
    using R = std::decay_t<decltype(fn(obj))>;
    if constexpr (std::is_void_v<R>) {
        if (obj.raw) fn(obj);
    } else {
        if (!obj.raw) return std::optional<R>(std::nullopt);
        return std::optional<R>(fn(obj));
    }
}
template <typename T, typename F>
auto map(const std::optional<T>& opt, F&& fn) {
    using R = std::decay_t<decltype(fn(*opt))>;
    if constexpr (std::is_void_v<R>) {
        if (opt.has_value()) fn(*opt);
    } else {
        if (!opt.has_value()) return std::optional<R>(std::nullopt);
        return std::optional<R>(fn(*opt));
    }
}

template <typename F>
auto map(const char* ptr, F&& fn) {
    using R = std::decay_t<decltype(fn(ptr))>;
    if (!ptr) return std::optional<R>(std::nullopt);
    return std::optional<R>(fn(ptr));
}

template <typename K, typename V, typename F>
auto map(const Dict<K, V>& dict, F&& fn) {
    if constexpr (std::is_invocable_v<F, const K&, const V&>) {
        using R = std::decay_t<decltype(fn(std::declval<const K&>(), std::declval<const V&>()))>;
        Array<R> out;
        out.items.reserve(dict.size());
        for (const auto& [k, v] : dict.items) {
            out.items.push_back(fn(k, v));
        }
        return out;
    } else if constexpr (std::is_invocable_v<F, const std::pair<const K, V>&>) {
        using Pair = std::pair<const K, V>;
        using R = std::decay_t<decltype(fn(std::declval<const Pair&>()))>;
        Array<R> out;
        out.items.reserve(dict.size());
        for (const auto& kv : dict.items) {
            out.items.push_back(fn(kv));
        }
        return out;
    } else if constexpr (std::is_invocable_v<F>) {
        using R = std::decay_t<decltype(fn())>;
        Array<R> out;
        out.items.reserve(dict.size());
        for (std::size_t i = 0; i < dict.items.size(); ++i) {
            out.items.push_back(fn());
        }
        return out;
    } else {
        return Array<int>{};
    }
}

template <typename A, typename B, typename F>
auto map(const std::vector<std::pair<A, B>>& v, F&& fn) {
    using R = decltype(fn(std::declval<const A&>(), std::declval<const B&>()));
    Array<R> out;
    out.items.reserve(v.size());
    for (const auto& [a, b] : v) out.items.push_back(fn(a, b));
    return out;
}
template <typename T, typename F>
auto map(const Ref<T>& r, F&& fn) {
    using R = std::decay_t<decltype(fn(*r))>;
    if constexpr (std::is_void_v<R>) {
        if (r) fn(*r);
    } else {
        if (!r) return std::optional<R>(std::nullopt);
        return std::optional<R>(fn(*r));
    }
}
template <typename F>
auto map(const std::string& s, F&& fn) {
    if constexpr (std::is_invocable_v<F, char>) {
        using R = std::decay_t<decltype(fn('a'))>;
        Array<R> out;
        out.items.reserve(s.size());
        for (char c : s) out.items.push_back(fn(c));
        return out;
    } else if constexpr (std::is_invocable_v<F, const std::string&>) {
        using R = std::decay_t<decltype(fn(s))>;
        Array<R> out;
        out.items.reserve(s.size());
        for (char c : s) out.items.push_back(fn(std::string(1, c)));
        return out;
    } else {
        return Array<int>{};
    }
}
template <typename C, typename F>
    requires (requires(const C& c) { c.items.begin(); c.items.end(); })
auto map(const C& arr, F&& fn) {
    using El = std::decay_t<decltype(*arr.items.begin())>;
    if constexpr (requires { std::tuple_size<El>::value; } &&
                  requires(const El& el) { std::apply(fn, el); }) {
        using R = std::decay_t<decltype(std::apply(fn, std::declval<const El&>()))>;
        Array<R> out;
        out.items.reserve(arr.items.size());
        for (const auto& el : arr.items) out.items.push_back(std::apply(fn, el));
        return out;
    } else if constexpr (std::is_invocable_v<F, const El&>) {
        using R = std::decay_t<decltype(fn(std::declval<const El&>()))>;
        if constexpr (std::is_void_v<R>) {
            for (const auto& el : arr.items) fn(el);
            return Array<std::tuple<>>{};
        } else {
            Array<R> out;
            out.items.reserve(arr.items.size());
            for (const auto& el : arr.items) out.items.push_back(fn(el));
            return out;
        }
    } else {
        return Array<int>{};
    }
}

template <typename T>
Array<T> sorted(Array<T> arr) {
    if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, std::string>) {
        std::sort(arr.items.begin(), arr.items.end());
    }
    return arr;
}
template <typename T>
Array<T> sorted(const Set<T>& s) {
    Array<T> arr(s.items);
    if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, std::string>) {
        std::sort(arr.items.begin(), arr.items.end());
    }
    return arr;
}
template <typename C>
    requires requires(const C& c) { c.d; }
auto sorted(const C& keys_prop) {
    using K = std::decay_t<decltype(keys_prop.d->items.begin()->first)>;
    Array<K> arr;
    if (keys_prop.d) {
        for (const auto& [k, _] : keys_prop.d->items) arr.items.push_back(k);
    }
    if constexpr (std::is_arithmetic_v<K> || std::is_same_v<K, std::string>) {
        std::sort(arr.items.begin(), arr.items.end());
    }
    return arr;
}

inline std::string joined(const Array<std::string>& arr, const std::string& sep = "") {
    std::string out;
    for (std::size_t i = 0; i < arr.items.size(); ++i) {
        if (i > 0) out += sep;
        out += arr.items[i];
    }
    return out;
}
template <typename T>
inline Array<T> joined(const Array<Array<T>>& arr) {
    Array<T> out;
    for (const auto& sub : arr.items) {
        out.items.insert(out.items.end(), sub.items.begin(), sub.items.end());
    }
    return out;
}
template <typename C>
requires (requires(const C& c) { c.begin(); c.end(); } &&
          requires(const C& c) { (*c.begin()).items; } &&
          !requires(const C& c) { c.items; })
inline auto joined(const C& c) {
    using Inner = std::decay_t<decltype(*c.begin())>;
    Inner out;
    for (const auto& sub : c) {
        out.items.insert(out.items.end(), sub.items.begin(), sub.items.end());
    }
    return out;
}
template <typename T>
inline Array<T> joined(const Array<Array<T>>& arr, const Array<T>& sep) {
    Array<T> out;
    for (std::size_t i = 0; i < arr.items.size(); ++i) {
        if (i > 0) out.items.insert(out.items.end(), sep.items.begin(), sep.items.end());
        out.items.insert(out.items.end(), arr.items[i].items.begin(), arr.items[i].items.end());
    }
    return out;
}
template <typename T, typename Sep>
    requires (!std::is_same_v<T, std::string> && !requires(const T& x) { x.items; } && std::is_same_v<std::decay_t<Sep>, std::string>)
inline std::string joined(const Array<T>& arr, const Sep& sep) {
    std::string out;
    for (std::size_t i = 0; i < arr.items.size(); ++i) {
        if (i) out += sep;
        out += to_string(arr.items[i]);
    }
    return out;
}
template <typename T, typename Sep>
    requires (!std::is_same_v<T, std::string> && !requires(const T& x) { x.items; } && !std::is_same_v<std::decay_t<Sep>, std::string>)
inline T joined(const Array<T>& arr, const Sep&) {
    return arr.items.empty() ? T{} : arr.items.front();
}

struct Any;

// Nil coalescing (??) with lazy RHS — single unified template
template <typename T> struct Ref;
template <typename T, typename F>
inline auto nil_coalesce(const T& val, F&& rhs_fn) {
    using D = __remove_cvref(T);
    if constexpr (requires { D::_is_map_any; }) {
        return rhs_fn();
    } else if constexpr (__is_base_of(_RefTag, D)) {
        using E = __remove_cvref(decltype(*val));
        if (val) return *val;
        using R = __remove_cvref(decltype(rhs_fn()));
        if constexpr (std::is_convertible_v<R, E> || std::is_constructible_v<E, R>) {
            return static_cast<E>(rhs_fn());
        } else {
            return E{};
        }
    } else if constexpr (is_optional_v<D>) {
        using E = typename D::value_type;
        using R = __remove_cvref(decltype(rhs_fn()));
        if constexpr (__is_void(R)) {
            return val.has_value() ? *val : E{};
        } else if constexpr (__is_same(E, Any) && !__is_same(R, Any) && !__is_same(R, std::nullopt_t) && !__is_base_of(_DotTag, R)) {
            if constexpr (__is_pointer(R)) {
                return val.has_value() ? static_cast<R>(nullptr) : rhs_fn();
            } else if constexpr (std::is_constructible_v<R, const Any&> || std::is_convertible_v<const Any&, R>) {
                if (val.has_value()) return static_cast<R>(*val);
                return rhs_fn();
            } else {
                return val.has_value() ? R{} : rhs_fn();
            }
        } else if constexpr (__is_same(R, std::optional<E>)) {
            if (val.has_value()) return val;
            return rhs_fn();
        } else if constexpr (std::is_invocable_v<R> && std::is_convertible_v<std::invoke_result_t<R>, E>) {
            if (val.has_value()) return *val;
            return static_cast<E>(rhs_fn()());
        } else if constexpr (std::is_convertible_v<R, E> || std::is_constructible_v<E, R>) {
            if (val.has_value()) return *val;
            return static_cast<E>(rhs_fn());
        } else {
            if constexpr (__is_void(R) || __is_void(E)) {
                if (!val.has_value()) {
                    if constexpr (__is_void(R)) rhs_fn();
                }
                return Any{};
            } else {
                if (val.has_value()) return Any(*val);
                return Any(rhs_fn());
            }
        }
    } else if constexpr (requires(const D& p) { p.arr; typename D::first_prop_value_type; }) {
        using E = typename D::first_prop_value_type;
        return nil_coalesce(static_cast<std::optional<E>>(val), std::forward<F>(rhs_fn));
    } else {
        return val;
    }
}
template <typename T, typename V>
inline auto nil_coalesce_val(const T& val, const V& rhs) {
    using D = __remove_cvref(T);
    if constexpr (__is_base_of(_RefTag, D)) {
        using E = __remove_cvref(decltype(*val));
        if (val) return *val;
        if constexpr (std::is_convertible_v<V, E> || std::is_constructible_v<E, V>) return static_cast<E>(rhs);
        else return E{};
    } else if constexpr (is_optional_v<D>) {
        using E = typename D::value_type;
        using R = __remove_cvref(V);
        if constexpr (__is_same(E, Any) && !__is_same(R, Any) && !__is_same(R, std::nullopt_t) && !__is_base_of(_DotTag, R)) {
            if constexpr (__is_pointer(R)) return val.has_value() ? static_cast<R>(nullptr) : rhs;
            else if constexpr (std::is_constructible_v<R, const Any&> || std::is_convertible_v<const Any&, R>) return val.has_value() ? static_cast<R>(*val) : rhs;
            else return val.has_value() ? R{} : rhs;
        } else if constexpr (__is_same(R, std::optional<E>)) {
            return val.has_value() ? val : rhs;
        } else if constexpr (std::is_convertible_v<R, E> || std::is_constructible_v<E, R>) {
            return val.has_value() ? *val : static_cast<E>(rhs);
        } else {
            return val.has_value() ? Any(*val) : Any(rhs);
        }
    } else if constexpr (requires(const D& p) { p.arr; typename D::first_prop_value_type; }) {
        using E = typename D::first_prop_value_type;
        return nil_coalesce_val(static_cast<std::optional<E>>(val), rhs);
    } else {
        return val;
    }
}

template <typename C, typename Pred>
auto last_where(const C& c, Pred&& pred) -> std::optional<typename C::value_type> {
    for (std::size_t i = c.size(); i > 0; --i) {
        const auto& el = c[i - 1];
        if constexpr (requires { get<0>(el); get<1>(el); }) {
            if constexpr (std::is_invocable_v<Pred, decltype(get<0>(el)), decltype(get<1>(el))>) {
                if (pred(get<0>(el), get<1>(el))) return el;
            } else if constexpr (std::is_invocable_v<Pred, decltype(el)>) {
                if (pred(el)) return el;
            }
        } else if constexpr (std::is_invocable_v<Pred, decltype(el)>) {
            if (pred(el)) return el;
        }
    }
    return std::nullopt;
}

template <typename F, typename T> struct _fn_tuple_invocable : std::false_type {};
template <typename F, typename... Ts> struct _fn_tuple_invocable<F, std::tuple<Ts...>> : std::is_invocable<F, Ts...> {};
template <typename F, typename... Args> struct _fn_any_tuple_invocable : std::false_type {};
template <typename F, typename A0> struct _fn_any_tuple_invocable<F, A0> : _fn_tuple_invocable<F, std::decay_t<A0>> {};
template <typename F>
struct _fn_any_tuple_invocable<F, Any> : std::bool_constant<
    std::is_invocable_v<F, Any, Any> || std::is_invocable_v<F, Any, Any, Any> ||
    std::is_invocable_v<F, Any, Any, Any, Any> || std::is_invocable_v<F, Any, Any, Any, Any, Any> ||
    std::is_invocable_v<F, Any, Any, Any, Any, Any, Any> || std::is_invocable_v<F, Any, Any, Any, Any, Any, Any, Any>> {};
template <typename F, typename... Args> struct _fn_empty_arg_invocable : std::false_type {};
template <typename F, typename A0>
struct _fn_empty_arg_invocable<F, A0> : std::bool_constant<
    (std::is_empty_v<std::decay_t<A0>> || requires(const std::decay_t<A0>& x) { x._ftlc_enum_tag; }) &&
    !std::is_same_v<std::decay_t<A0>, Any> && std::is_invocable_v<F>> {};

struct _FnBase {
    struct _Box {
        int rc = 1;
        void (*del)(_Box*) noexcept = nullptr;
    };
    _Box* _box = nullptr;
    alignas(8) unsigned char _sbo[32]{};
    _FnBase() noexcept = default;
    _FnBase(const _FnBase& o) noexcept : _box(o._box) {
        if (_box) __atomic_add_fetch(&_box->rc, 1, __ATOMIC_RELAXED);
        else std::memcpy(_sbo, o._sbo, 32);
    }
    _FnBase(_FnBase&& o) noexcept : _box(o._box) {
        if (_box) o._box = nullptr;
        else std::memcpy(_sbo, o._sbo, 32);
    }
    ~_FnBase() noexcept {
        if (_box && __atomic_sub_fetch(&_box->rc, 1, __ATOMIC_ACQ_REL) == 0) _box->del(_box);
    }
    _FnBase& operator=(const _FnBase& o) noexcept {
        if (this != &o) {
            if (o._box) __atomic_add_fetch(&o._box->rc, 1, __ATOMIC_RELAXED);
            if (_box && __atomic_sub_fetch(&_box->rc, 1, __ATOMIC_ACQ_REL) == 0) _box->del(_box);
            _box = o._box;
            if (!_box) std::memcpy(_sbo, o._sbo, 32);
        }
        return *this;
    }
    _FnBase& operator=(_FnBase&& o) noexcept {
        if (this != &o) {
            if (_box && __atomic_sub_fetch(&_box->rc, 1, __ATOMIC_ACQ_REL) == 0) _box->del(_box);
            _box = o._box;
            if (_box) o._box = nullptr;
            else std::memcpy(_sbo, o._sbo, 32);
        }
        return *this;
    }
    void* _data_ptr() const noexcept {
        return _box ? static_cast<void*>(_box) : static_cast<void*>(const_cast<unsigned char*>(_sbo));
    }
};

template <typename G, typename Ret, typename... Args>
struct _FnModel : _FnBase::_Box {
    G g;
    template <typename U>
    explicit _FnModel(U&& x) : _FnBase::_Box{1, &_del}, g(std::forward<U>(x)) {}
    static void _del(_FnBase::_Box* b) noexcept { delete static_cast<_FnModel*>(b); }
    static Ret _call(void* p, Args... a) {
        if constexpr (__is_void(Ret)) static_cast<_FnModel*>(p)->g(std::forward<Args>(a)...);
        else return static_cast<_FnModel*>(p)->g(std::forward<Args>(a)...);
    }
};

template <typename Sig> struct Fn;
template <typename Ret, typename... Args>
struct Fn<Ret(Args...)> : _FnTag, _FnBase {
    using __ftl_lazy_members = void;
    inline static constexpr bool _is_swiftrt_fn = true;
    Ret (*_inv)(void*, Args...) = nullptr;
    Fn() noexcept = default;
    Fn(const Fn&) noexcept = default;
    Fn(Fn&& o) noexcept : _FnBase(std::move(o)), _inv(o._inv) { o._inv = nullptr; }
    ~Fn() noexcept = default;
    Fn& operator=(const Fn&) noexcept = default;
    Fn& operator=(Fn&& o) noexcept {
        _FnBase::operator=(std::move(o));
        _inv = o._inv;
        o._inv = nullptr;
        return *this;
    }
    template <typename DG>
    static Ret _sbo_call(void* p, Args... a) {
        if constexpr (__is_void(Ret)) (*static_cast<DG*>(p))(std::forward<Args>(a)...);
        else return (*static_cast<DG*>(p))(std::forward<Args>(a)...);
    }
    template <typename G>
    void _set(G&& g) {
        using DG = std::decay_t<G>;
        if constexpr (sizeof(DG) <= 32 && alignof(DG) <= 8 && std::is_trivially_copyable_v<DG>) {
            _box = nullptr;
            DG dg = std::forward<G>(g);
            std::memcpy(_sbo, &dg, sizeof(DG));
            _inv = &_sbo_call<DG>;
        } else {
            using M = _FnModel<DG, Ret, Args...>;
            _box = new M(std::forward<G>(g));
            _inv = &M::_call;
        }
    }
    Fn(std::nullptr_t) noexcept {}
    Fn(std::nullopt_t) noexcept {}
    Fn(const Any&) noexcept {}
    template <typename _B> requires requires { typename std::decay_t<_B>::_is_any_block; }
    Fn(const _B&) noexcept {}
    template <typename _B> requires (requires(const _B& b) { b.raw; } && !requires { typename std::decay_t<_B>::_is_any_block; })
    explicit Fn(const _B&) noexcept {}
    template <typename F>
    requires (!__is_same(__remove_cvref(F), Fn) && !__is_same(__remove_cvref(F), Any) &&
              !__is_same(__remove_cvref(F), std::nullptr_t) && !__is_same(__remove_cvref(F), std::nullopt_t) &&
              ((!__is_void(Ret) && sizeof...(Args) == 0 && std::is_convertible_v<F, Ret>) ||
               (!__is_arithmetic(__remove_cvref(F)) && !__is_same(__remove_cvref(F), std::string))) &&
              !__is_base_of(_DotTag, __remove_cvref(F)) &&
              !requires(const __remove_cvref(F)& _b) { _b.raw; } &&
              (sizeof...(Args) != 1 || std::is_invocable_v<F, Args...> || _fn_any_tuple_invocable<F, Args...>::value || _fn_empty_arg_invocable<F, Args...>::value || !std::is_invocable_v<F, const Any&, const Any&>) &&
              (sizeof...(Args) != 2 || std::is_invocable_v<F, Args...> || !std::is_invocable_v<F, const Any&>) &&
              (sizeof...(Args) != 2 || std::is_invocable_v<F, Args...> || !std::is_invocable_v<F, const Any&, const Any&, const Any&>) &&
              (sizeof...(Args) != 0 || std::is_invocable_v<F> || !std::is_invocable_v<F, const Any&>) &&
              (sizeof...(Args) == 0 || std::is_invocable_v<F, Args...> || _fn_empty_arg_invocable<F, Args...>::value || !std::is_invocable_v<F>) &&
              (!std::is_invocable_v<F, Args...> || __is_void(Ret) ||
               __is_same(Ret, std::tuple<>) ||
               std::is_convertible_v<std::invoke_result_t<F, Args...>, Ret> ||
               std::is_constructible_v<Ret, std::invoke_result_t<F, Args...>> ||
               (requires { typename Ret::value_type; } && !__is_same(Ret, std::string) &&
                std::is_convertible_v<std::invoke_result_t<F, Args...>, typename Ret::value_type>)))
    Fn(F&& f) {
        if constexpr (std::is_invocable_v<F, Args...>) {
            if constexpr (__is_void(Ret) || __is_same(std::invoke_result_t<F, Args...>, Ret)) {
                _set(std::forward<F>(f));
            } else {
                _set([ff = std::forward<F>(f)](Args... a) mutable -> Ret {
                    if constexpr (std::is_convertible_v<std::invoke_result_t<F, Args...>, Ret> ||
                                  std::is_constructible_v<Ret, std::invoke_result_t<F, Args...>>) {
                        return static_cast<Ret>(ff(std::forward<Args>(a)...));
                    } else if constexpr (__is_same(Ret, std::tuple<>)) {
                        ff(std::forward<Args>(a)...);
                        return std::tuple<>{};
                    } else if constexpr (requires { typename Ret::value_type; } && !__is_same(Ret, std::string) &&
                                         std::is_convertible_v<std::invoke_result_t<F, Args...>, typename Ret::value_type>) {
                        Ret r;
                        r.items.push_back(static_cast<typename Ret::value_type>(ff(std::forward<Args>(a)...)));
                        return r;
                    } else {
                        return Ret{};
                    }
                });
            }
        } else if constexpr (_fn_empty_arg_invocable<F, Args...>::value) {
            _set([ff = std::forward<F>(f)](Args...) mutable -> Ret {
                if constexpr (__is_void(Ret)) { ff(); }
                else if constexpr (std::is_convertible_v<std::invoke_result_t<F>, Ret>) { return static_cast<Ret>(ff()); }
                else { ff(); return Ret{}; }
            });
        } else if constexpr (_fn_any_tuple_invocable<F, Args...>::value) {
            _set([ff = std::forward<F>(f)](Args... a) mutable -> Ret {
                auto _call_any = [&](auto&& _arg) -> Ret {
                    using _AD = __remove_cvref(decltype(_arg));
                    if constexpr (__is_same(_AD, Any)) {
                        if constexpr (std::is_invocable_v<F, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}); }
                            else if constexpr (std::is_convertible_v<std::invoke_result_t<F, Any, Any>, Ret>) { return static_cast<Ret>(ff(Any{}, Any{})); }
                            else { ff(Any{}, Any{}); return Ret{}; }
                        } else if constexpr (std::is_invocable_v<F, Any, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}, Any{}); }
                            else { ff(Any{}, Any{}, Any{}); return Ret{}; }
                        } else if constexpr (std::is_invocable_v<F, Any, Any, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}, Any{}, Any{}); }
                            else { ff(Any{}, Any{}, Any{}, Any{}); return Ret{}; }
                        } else if constexpr (std::is_invocable_v<F, Any, Any, Any, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}, Any{}, Any{}, Any{}); }
                            else { ff(Any{}, Any{}, Any{}, Any{}, Any{}); return Ret{}; }
                        } else if constexpr (std::is_invocable_v<F, Any, Any, Any, Any, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}, Any{}, Any{}, Any{}, Any{}); }
                            else { ff(Any{}, Any{}, Any{}, Any{}, Any{}, Any{}); return Ret{}; }
                        } else if constexpr (std::is_invocable_v<F, Any, Any, Any, Any, Any, Any, Any>) {
                            if constexpr (__is_void(Ret)) { ff(Any{}, Any{}, Any{}, Any{}, Any{}, Any{}, Any{}); }
                            else { ff(Any{}, Any{}, Any{}, Any{}, Any{}, Any{}, Any{}); return Ret{}; }
                        } else {
                            if constexpr (!__is_void(Ret)) return Ret{};
                        }
                    } else {
                        if constexpr (__is_void(Ret)) {
                            std::apply(ff, _arg);
                        } else if constexpr (std::is_convertible_v<decltype(std::apply(ff, _arg)), Ret> ||
                                             std::is_constructible_v<Ret, decltype(std::apply(ff, _arg))>) {
                            return static_cast<Ret>(std::apply(ff, _arg));
                        } else {
                            std::apply(ff, _arg);
                            return Ret{};
                        }
                    }
                };
                return _call_any(std::forward<Args>(a)...);
            });
        } else if constexpr (sizeof...(Args) == 0 && !__is_void(Ret) && std::is_convertible_v<F, Ret>) {
            _set([val = static_cast<Ret>(std::forward<F>(f))]() -> Ret { return val; });
        }
    }
    Ret operator()(Args... a) const {
        if (_inv) return _inv(_data_ptr(), std::forward<Args>(a)...);
        if constexpr (!__is_void(Ret)) return Ret{};
    }
    template <typename... UArgs>
    requires (sizeof...(UArgs) == sizeof...(Args) &&
              ((__is_same(__remove_cvref(UArgs), std::nullptr_t) || __is_same(__remove_cvref(UArgs), void*) ||
                __is_same(__remove_cvref(UArgs), std::optional<Any>) || __is_same(__remove_cvref(UArgs), Any) ||
                (__is_pointer(__remove_cvref(UArgs)) && !__is_same(__remove_cvref(UArgs), const char*) && !__is_same(__remove_cvref(UArgs), char*))) || ...))
    Ret operator()(UArgs&&... a) const {
        auto conv = []<typename Target, typename Src>(Src&& s) -> Target {
            if constexpr (std::is_convertible_v<Src, Target>) return static_cast<Target>(std::forward<Src>(s));
            else if constexpr (__is_pointer(__remove_cvref(Src)) && !__is_void(std::remove_pointer_t<__remove_cvref(Src)>) &&
                               std::is_convertible_v<std::remove_pointer_t<__remove_cvref(Src)>, Target>) {
                return s ? static_cast<Target>(*s) : Target{};
            }
            else if constexpr (is_optional_v<__remove_cvref(Target)>) return std::nullopt;
            else if constexpr (std::is_default_constructible_v<Target>) return Target{};
            else return *static_cast<Target*>(nullptr);
        };
        if (_inv) return _inv(_data_ptr(), conv.template operator()<Args>(std::forward<UArgs>(a))...);
        if constexpr (!__is_void(Ret)) return Ret{};
    }
    explicit operator bool() const noexcept { return _inv != nullptr; }
    operator Any() const noexcept { return Any{}; }
    bool operator==(std::nullptr_t) const noexcept { return _inv == nullptr; }
    bool operator!=(std::nullptr_t) const noexcept { return _inv != nullptr; }
    bool operator==(std::nullopt_t) const noexcept { return _inv == nullptr; }
    bool operator!=(std::nullopt_t) const noexcept { return _inv != nullptr; }
};

inline std::string make_string() { return ""; }
#define _SWIFTRT_NESTED_SET(NAME, PM, FM) \
template <typename _R, typename _V> inline void _set_##NAME(_R&& _r, _V&& _v) { \
    if constexpr (requires { _r.PM().set_##FM(_v); }) { _r.PM().set_##FM(_v); } \
    else if constexpr (requires { _r.PM.set_##FM(_v); }) { _r.PM.set_##FM(_v); } \
    else if constexpr (requires { _r.PM->set_##FM(_v); }) { _r.PM->set_##FM(_v); } \
    else if constexpr (requires { _r.set_##PM(_r.PM()); _r.PM().FM = _v; }) { auto _t = _r.PM(); _t.FM = _v; _r.set_##PM(_t); } \
    else if constexpr (requires { _r.PM->FM = _v; }) { _r.PM->FM = _v; } \
    else if constexpr (requires { _r.PM.FM = _v; }) { _r.PM.FM = _v; } \
    else if constexpr (requires { _r.PM().FM = _v; }) { _r.PM().FM = _v; } \
} \
template <typename _R, typename _V> inline void _add_##NAME(_R&& _r, _V&& _v) { \
    if constexpr (requires { _r.set_##PM(_r.PM()); _r.PM().FM += _v; }) { auto _t = _r.PM(); _t.FM += _v; _r.set_##PM(_t); } \
    else if constexpr (requires { _r.PM.FM += _v; }) { _r.PM.FM += _v; } \
    else if constexpr (requires { _r.PM().FM += _v; }) { _r.PM().FM += _v; } \
} \
template <typename _R, typename _V> inline void _sub_##NAME(_R&& _r, _V&& _v) { \
    if constexpr (requires { _r.set_##PM(_r.PM()); _r.PM().FM -= _v; }) { auto _t = _r.PM(); _t.FM -= _v; _r.set_##PM(_t); } \
    else if constexpr (requires { _r.PM.FM -= _v; }) { _r.PM.FM -= _v; } \
    else if constexpr (requires { _r.PM().FM -= _v; }) { _r.PM().FM -= _v; } \
}
_SWIFTRT_NESTED_SET(origin_x, origin, x)
_SWIFTRT_NESTED_SET(origin_y, origin, y)
_SWIFTRT_NESTED_SET(size_width, size, width)
_SWIFTRT_NESTED_SET(size_height, size, height)
#undef _SWIFTRT_NESTED_SET
inline std::string make_string(const std::string& s) { return s; }
inline std::string make_string(const std::string&, const std::string& def, const std::string&) { return def; }
template <typename... A>
inline std::string make_string(const std::string& first, const A&...) { return first; }
template <typename T, typename... A>
inline std::string make_string(const T& first, const A&...) { return to_string(first); }

template <typename T>
struct Ref : std::shared_ptr<T>, _RefTag {
    using _has_any_ctor = void;
    using std::shared_ptr<T>::shared_ptr;
    Ref() = default;
    Ref(std::nullopt_t) : std::shared_ptr<T>(nullptr) {}
    Ref(const std::shared_ptr<T>& p) : std::shared_ptr<T>(p) {}
    Ref(std::shared_ptr<T>&& p) : std::shared_ptr<T>(std::move(p)) {}
    template <typename U>
    requires (!std::is_same_v<std::decay_t<U>, Ref> && !std::is_same_v<std::decay_t<U>, std::nullopt_t> &&
              !std::is_same_v<std::decay_t<U>, std::nullptr_t> && !std::is_same_v<std::decay_t<U>, std::shared_ptr<T>>)
    Ref(U&& v) {
        if constexpr (std::is_constructible_v<T, U>) {
            this->reset(new T(std::forward<U>(v)));
        }
    }
    Ref& operator=(std::nullopt_t) { this->reset(); return *this; }
    Ref& operator=(std::nullptr_t) { this->reset(); return *this; }
    Ref& operator|=(const Ref&) { return *this; }
    Ref& operator&=(const Ref&) { return *this; }
    Ref operator|(const Ref&) const { return *this; }
    Ref operator&(const Ref&) const { return *this; }
    Ref operator~() const { return *this; }
    template <typename... _A>
    decltype(auto) operator()(_A&&... args) const requires requires(const T& fn, _A&&... a) { fn(std::forward<_A>(a)...); } {
        if (*this) return (**this)(std::forward<_A>(args)...);
        using _R = decltype((**this)(std::forward<_A>(args)...));
        if constexpr (!std::is_void_v<_R>) return _R{};
    }
    template <typename _K>
    decltype(auto) operator[](_K&& k) const requires requires(const T& o, _K&& kk) { o[std::forward<_K>(kk)]; } {
        return (**this)[std::forward<_K>(k)];
    }
    template <typename... _A> bool enqueue(_A&&...) const { return false; }
    template <typename _U> requires (std::is_same_v<_U, T> && requires { typename _U::_is_swiftrt_set; })
    bool operator!=(const _U&) const { return false; }
    bool operator!=(const T& v) const requires (std::is_arithmetic_v<T> || std::is_enum_v<T>) { return *this ? (**this != v) : true; }
    auto begin() const requires requires(const T& o) { o.begin(); } {
        if (*this) return (**this).begin();
        static T _empty{};
        return _empty.begin();
    }
    auto end() const requires requires(const T& o) { o.end(); } {
        if (*this) return (**this).end();
        static T _empty{};
        return _empty.end();
    }
    operator T() const { return *this ? **this : T{}; }
    bool operator==(std::nullopt_t) const { return !static_cast<bool>(*this); }
    bool operator!=(std::nullopt_t) const { return static_cast<bool>(*this); }
    friend bool operator==(const Ref& a, const void* b) requires (!std::is_pointer_v<T>) {
        if (!a) return b == nullptr;
        if constexpr (requires { a->raw; }) return static_cast<const void*>(a->raw) == b;
        else return static_cast<const void*>(a.get()) == b;
    }
    friend bool operator!=(const Ref& a, const void* b) requires (!std::is_pointer_v<T>) { return !(a == b); }
    friend bool operator==(const void* b, const Ref& a) requires (!std::is_pointer_v<T>) { return a == b; }
    friend bool operator!=(const void* b, const Ref& a) requires (!std::is_pointer_v<T>) { return !(a == b); }
    template <typename U>
    requires requires(const U& u) { u.raw; }
    friend bool operator==(const Ref& a, const U& b) { return a == static_cast<const void*>(b.raw); }
    template <typename U>
    requires requires(const U& u) { u.raw; }
    friend bool operator!=(const Ref& a, const U& b) { return !(a == b); }
    template <typename U>
    requires requires(const U& u) { u.raw; }
    friend bool operator==(const U& b, const Ref& a) { return a == b; }
    template <typename U>
    requires requires(const U& u) { u.raw; }
    friend bool operator!=(const U& b, const Ref& a) { return !(a == b); }
};

template <typename Elem>
inline Array<Elem> make_array_typed(const Elem& x0) {
    Array<Elem> a;
    a.append(x0);
    return a;
}
template <typename Elem, typename... Ts>
inline Array<Elem> make_array_typed(Ts&&... xs) {
    Array<Elem> a;
    a.reserveCapacity(sizeof...(Ts));
    (a.append(construct_or_default<Elem>(std::forward<Ts>(xs))), ...);
    return a;
}

template <typename... Ps>
inline auto make_dict_v(Ps&&... ps) {
    if constexpr (sizeof...(Ps) == 0) {
        return Dict<std::string, Any>{};
    } else if constexpr (requires { typename std::common_type_t<typename std::decay_t<Ps>::first_type...>;
                                    typename std::common_type_t<typename std::decay_t<Ps>::second_type...>; }) {
        using K = std::common_type_t<typename std::decay_t<Ps>::first_type...>;
        using V = std::common_type_t<typename std::decay_t<Ps>::second_type...>;
        Dict<K, V> d;
        ((d.items[static_cast<K>(ps.first)] = static_cast<V>(ps.second)), ...);
        return d;
    } else if constexpr (requires { typename std::common_type_t<typename std::decay_t<Ps>::first_type...>; }) {
        using K = std::common_type_t<typename std::decay_t<Ps>::first_type...>;
        Dict<K, Any> d;
        ((d.items[static_cast<K>(ps.first)] = Any(ps.second)), ...);
        return d;
    } else {
        Dict<Any, Any> d;
        ((d.items[Any(ps.first)] = Any(ps.second)), ...);
        return d;
    }
}

template <typename E>
inline std::string error_description(const E& e) {
    if constexpr (requires { e.localizedDescription(); }) return e.localizedDescription();
    else if constexpr (requires { e.localizedDescription; }) return e.localizedDescription;
    else if constexpr (std::is_base_of_v<std::exception, std::decay_t<E>>) return std::string(e.what());
    else return "";
}

template <typename C, typename V>
inline bool set_contains(const C& c, const V& v) {
    if constexpr (std::is_integral_v<std::decay_t<C>>) {
        return (c & static_cast<C>(v)) != 0;
    } else if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        if constexpr (std::is_same_v<std::decay_t<V>, std::string>) return c.find(v) != std::string::npos;
        else if constexpr (std::is_convertible_v<V, char>) return c.find(static_cast<char>(v)) != std::string::npos;
        else return false;
    } else if constexpr (requires { c.contains(v); }) {
        return static_cast<bool>(c.contains(v));
    } else if constexpr (requires { c.lowerBound; c.upperBound; }) {
        return static_cast<decltype(c.lowerBound)>(v) >= c.lowerBound &&
               static_cast<decltype(c.upperBound)>(v) <= c.upperBound;
    } else {
        return false;
    }
}

template <typename CS>
inline std::string trim_leading(const std::string& s, const CS& cs) {
    std::size_t i = 0;
    while (i < s.size()) {
        bool drop = false;
        if constexpr (requires { cs.contains(s[i]); }) drop = cs.contains(s[i]);
        else drop = (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r');
        if (!drop) break;
        ++i;
    }
    return s.substr(i);
}

template <typename L, typename R>
inline auto make_range_pair(L&& lo, R&& hi) {
    if constexpr (std::is_integral_v<std::decay_t<L>> && std::is_integral_v<std::decay_t<R>>) {
        return Range<std::int64_t>{static_cast<std::int64_t>(lo), static_cast<std::int64_t>(hi)};
    } else if constexpr (std::is_convertible_v<R, std::decay_t<L>> || std::is_constructible_v<std::decay_t<L>, R>) {
        using T = std::decay_t<L>;
        return Range<T>{std::forward<L>(lo), static_cast<T>(std::forward<R>(hi))};
    } else {
        return Range<std::int64_t>{0, 0};
    }
}
template <typename R>
inline auto make_range(const R& r) {
    if constexpr (requires { r.location; r.length; }) {
        return std::optional<Range<std::int64_t>>(Range<std::int64_t>{
            static_cast<std::int64_t>(r.location), static_cast<std::int64_t>(r.location + r.length)});
    } else if constexpr (requires { r.lowerBound; r.upperBound; }) {
        return Range<std::int64_t>{static_cast<std::int64_t>(r.lowerBound), static_cast<std::int64_t>(r.upperBound)};
    } else {
        return Range<std::int64_t>{0, 0};
    }
}

template <typename C>
inline auto to_array(const C& c) {
    if constexpr (requires { typename C::value_type; c.begin(); c.end(); }) {
        using E = typename C::value_type;
        Array<E> out;
        for (const auto& x : c) out.append(x);
        return out;
    } else if constexpr (requires { c.begin(); c.end(); }) {
        using E = std::decay_t<decltype(*c.begin())>;
        Array<E> out;
        for (const auto& x : c) out.append(x);
        return out;
    } else {
        return Array<int>{};
    }
}

template <typename CS>
inline std::optional<Range<std::size_t>> range_of_char(const std::string& s, const CS& cs) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        if constexpr (requires { cs.contains(s[i]); }) {
            if (cs.contains(s[i])) return Range<std::size_t>{i, i + 1};
        }
    }
    return std::nullopt;
}
struct _NSRangeResult {
    std::uint64_t location = 0x7fffffffffffffffULL;
    std::uint64_t length = 0;
};
template <typename S, typename CS>
requires (!std::is_same_v<std::decay_t<S>, std::string> && requires(const S& s) { s.raw; })
inline _NSRangeResult range_of_char(const S&, const CS&) {
    return _NSRangeResult{};
}
inline std::string pad_str(std::string s, std::size_t len, const std::string& pad, std::size_t start = 0) {
    if (s.size() >= len) return s.substr(0, len);
    if (pad.empty()) return s;
    std::size_t idx = start % pad.size();
    while (s.size() < len) {
        s.push_back(pad[idx]);
        idx = (idx + 1) % pad.size();
    }
    return s;
}
template <typename S, typename Sub, typename... Rest>
inline auto range_of(const S& s, const Sub& sub, const Rest&... rest) {
    if constexpr (std::is_same_v<std::decay_t<S>, std::string>) {
        if constexpr (std::is_convertible_v<Sub, std::string>) {
            std::string nd(sub);
            auto pos = s.find(nd);
            if (pos == std::string::npos) return std::optional<Range<std::size_t>>(std::nullopt);
            return std::optional<Range<std::size_t>>(Range<std::size_t>{pos, pos + nd.size()});
        } else {
            return std::optional<Range<std::size_t>>(std::nullopt);
        }
    } else if constexpr (requires { s.range(sub, rest...); }) {
        return s.range(sub, rest...);
    } else {
        return std::optional<Range<std::size_t>>(std::nullopt);
    }
}

template <typename C>
inline auto remove_last(C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        char ch = c.empty() ? '\0' : c.back();
        if (!c.empty()) c.pop_back();
        return ch;
    } else if constexpr (requires { c.removeLast(); }) {
        return c.removeLast();
    } else if constexpr (requires { c.items.pop_back(); }) {
        auto v = c.items.back();
        c.items.pop_back();
        return v;
    }
}
template <typename C>
inline auto remove_last(const C& c) {
    C copy = c;
    return remove_last(copy);
}

template <typename T>
inline bool is_nil(const T& v) {
    using D = __remove_cvref(T);
    if constexpr (__is_same(D, std::nullopt_t) || __is_same(D, std::nullptr_t)) return true;
    else if constexpr (__is_pointer(D)) return v == nullptr;
    else if constexpr (is_optional_v<D>) return !v.has_value();
    else if constexpr (requires { v.has_value(); }) return !v.has_value();
    else if constexpr (requires { v.raw; }) return v.raw == nullptr;
    else if constexpr (__is_base_of(_FnTag, D)) return !static_cast<bool>(v);
    else if constexpr (__is_same(D, Any)) return v == std::nullopt;
    else if constexpr (requires { static_cast<bool>(v); v.operator->(); }) return !static_cast<bool>(v);
    else return false;
}

template <typename T>
inline decltype(auto) to_opt(const T& v) {
    using D = __remove_cvref(T);
    if constexpr (__is_same(D, Any) || __is_same(D, std::nullopt_t) || __is_same(D, std::in_place_t)) {
        return std::optional<Any>(std::nullopt);
    } else if constexpr (__is_base_of(_RefTag, D)) {
        using E = __remove_cvref(decltype(*v));
        return v ? std::optional<E>(*v) : std::optional<E>(std::nullopt);
    } else if constexpr (is_optional_v<D>) {
        if constexpr (__is_base_of(_RefTag, typename D::value_type)) {
            using E = __remove_cvref(decltype(**v));
            return (v.has_value() && *v) ? std::optional<E>(**v) : std::optional<E>(std::nullopt);
        } else {
            return (v);
        }
    } else if constexpr (requires { v.use_count(); *v; }) {
        using E = __remove_cvref(decltype(*v));
        return v ? std::optional<E>(*v) : std::optional<E>(std::nullopt);
    } else if constexpr (requires { typename D::first_prop_value_type; }) {
        return static_cast<std::optional<typename D::first_prop_value_type>>(v);
    } else {
        if (is_nil(v)) return std::optional<D>(std::nullopt);
        return std::optional<D>(v);
    }
}

template <typename A, typename B>
inline bool ref_eq(const A& a, const B& b) {
    using DA = std::decay_t<A>;
    using DB = std::decay_t<B>;
    if constexpr (std::is_same_v<DA, std::nullopt_t> || std::is_same_v<DA, std::nullptr_t>) return is_nil(b);
    else if constexpr (std::is_same_v<DB, std::nullopt_t> || std::is_same_v<DB, std::nullptr_t>) return is_nil(a);
    else if constexpr (is_optional_v<DA> && is_optional_v<DB>) return (!a.has_value() && !b.has_value()) || (a.has_value() && b.has_value() && ref_eq(*a, *b));
    else if constexpr (is_optional_v<DA>) return a.has_value() && ref_eq(*a, b);
    else if constexpr (is_optional_v<DB>) return b.has_value() && ref_eq(a, *b);
    else if constexpr (requires { a.raw; b.raw; }) return a.raw == b.raw;
    else if constexpr (std::is_pointer_v<DA> && std::is_pointer_v<DB>) return a == b;
    else if constexpr (requires { a.get(); b.get(); }) return a.get() == b.get();
    else if constexpr (__is_same(DA, DB)) return reinterpret_cast<const void*>(&a) == reinterpret_cast<const void*>(&b);
    else return reinterpret_cast<const void*>(&a) == reinterpret_cast<const void*>(&b);
}

template <typename T, typename F>
inline decltype(auto) pipe_apply(T&& v, F&& f) {
    if constexpr (requires { std::forward<F>(f)(std::forward<T>(v)); }) {
        return std::forward<F>(f)(std::forward<T>(v));
    } else {
        return Any{};
    }
}

template <typename T>
inline decltype(auto) deref_if_ptr(T&& v) {
    using D = __remove_cvref(T);
    if constexpr (__is_base_of(_RefTag, D)) {
        using E = __remove_cvref(decltype(*v));
        if constexpr (std::is_const_v<std::remove_reference_t<T>>) {
            static const E empty{};
            return v ? *v : empty;
        } else {
            if (!v) v.reset(new E{});
            return *v;
        }
    } else if constexpr (requires { v.use_count(); *v; }) {
        using E = __remove_cvref(decltype(*v));
        if constexpr (std::is_const_v<std::remove_reference_t<T>>) {
            static const E empty{};
            return v ? *v : empty;
        } else {
            if (!v) v = std::make_shared<E>();
            return *v;
        }
    } else {
        return std::forward<T>(v);
    }
}

template <typename C, typename V>
inline auto set_insert(C& c, const V& v) {
    if constexpr (std::is_integral_v<std::decay_t<C>>) {
        c |= static_cast<C>(v);
        return std::pair<bool, bool>{true, true};
    } else if constexpr (requires { c.insert(v); }) {
        if constexpr (std::is_void_v<decltype(c.insert(v))>) { c.insert(v); return std::pair<bool, bool>{true, true}; }
        else return c.insert(v);
    } else {
        return std::pair<bool, bool>{true, true};
    }
}
template <typename C, typename V>
inline auto set_insert(const C& c, const V& v) {
    if constexpr (requires { c.insert(v); }) {
        if constexpr (std::is_void_v<decltype(c.insert(v))>) { c.insert(v); return std::pair<bool, bool>{true, true}; }
        else return c.insert(v);
    } else {
        return std::pair<bool, bool>{true, true};
    }
}

template <typename I, typename E>
requires std::is_integral_v<I>
inline bool operator==(I lhs, const Array<E>& rhs) {
    I mask = 0;
    for (const auto& el : rhs.items) mask |= static_cast<I>(el);
    return lhs == mask;
}
template <typename I, typename E>
requires std::is_integral_v<I>
inline bool operator!=(I lhs, const Array<E>& rhs) {
    return !(lhs == rhs);
}

template <typename Elem, typename... Vs>
inline Array<Elem> make_variadic_array(const Vs&... vs) {
    Array<Elem> a;
    (a.append(static_cast<Elem>(vs)), ...);
    return a;
}

template <typename T> struct unwrap_opt { using type = T; };
template <typename T> struct unwrap_opt<std::optional<T>> { using type = T; };
template <typename... Ts>
inline auto make_array_v(Ts&&... xs) {
    if constexpr (sizeof...(Ts) == 0) {
        return Array<Any>{};
    } else if constexpr (requires { typename std::common_type_t<std::decay_t<Ts>...>; }) {
        using C0 = std::common_type_t<std::decay_t<Ts>...>;
        using C = std::conditional_t<std::is_same_v<C0, std::nullopt_t>, NullOptVal, C0>;
        Array<C> a;
        (a.append(static_cast<C>(std::forward<Ts>(xs))), ...);
        return a;
    } else if constexpr (requires { typename std::common_type_t<typename unwrap_opt<std::decay_t<Ts>>::type...>; }) {
        using C = std::optional<std::common_type_t<typename unwrap_opt<std::decay_t<Ts>>::type...>>;
        Array<C> a;
        (a.append(C(std::forward<Ts>(xs))), ...);
        return a;
    } else {
        Array<Any> a;
        (a.append(Any(std::forward<Ts>(xs))), ...);
        return a;
    }
}

template <typename Elem, typename V>
inline Array<Elem> make_repeating_array(const V& val, std::size_t count) {
    Array<Elem> a;
    a.reserveCapacity(count);
    for (std::size_t i = 0; i < count; ++i) a.append(static_cast<Elem>(val));
    return a;
}
template <typename V>
inline Array<std::decay_t<V>> make_repeating_array_deduced(const V& val, std::size_t count) {
    Array<std::decay_t<V>> a;
    a.reserveCapacity(count);
    for (std::size_t i = 0; i < count; ++i) a.items.push_back(val);
    return a;
}
template <typename T>
inline T make_c_struct() { return T{}; }
inline bool bool_value(bool b) { return b; }
template <typename T>
inline bool bool_value(const T& x) {
    if constexpr (requires { x.boolValue(); }) return static_cast<bool>(x.boolValue());
    else if constexpr (requires { x.boolValue; }) return static_cast<bool>(x.boolValue);
    else if constexpr (std::is_convertible_v<T, bool>) return static_cast<bool>(x);
    else return false;
}
template <typename T>
inline std::optional<T> parse_int_radix(const std::string& s, int radix) {
    if (s.empty() || radix < 2 || radix > 36) return std::nullopt;
    char* end = nullptr;
    if constexpr (std::is_unsigned_v<T>) {
        unsigned long long v = std::strtoull(s.c_str(), &end, radix);
        if (end == s.c_str() || *end != '\0') return std::nullopt;
        return static_cast<T>(v);
    } else {
        long long v = std::strtoll(s.c_str(), &end, radix);
        if (end == s.c_str() || *end != '\0') return std::nullopt;
        return static_cast<T>(v);
    }
}
inline std::optional<std::size_t> last_index(const std::string& s, char ch) {
    auto p = s.rfind(ch);
    return p == std::string::npos ? std::nullopt : std::optional<std::size_t>(p);
}
inline std::optional<std::size_t> last_index(const std::string& s, const std::string& ch) {
    if (ch.empty()) return std::nullopt;
    auto p = s.rfind(ch);
    return p == std::string::npos ? std::nullopt : std::optional<std::size_t>(p);
}
template <typename S, typename F>
inline std::optional<std::size_t> last_index(const S& s, F&& pred) requires (std::is_same_v<std::decay_t<S>, std::string> && requires(char c) { pred(c); }) {
    for (std::size_t i = s.size(); i > 0; --i) {
        if (pred(s[i - 1])) return i - 1;
    }
    return std::nullopt;
}
template <typename C, typename T>
inline std::optional<std::size_t> last_index(const C& c, T&& v) requires requires { c.items; } {
    for (std::size_t i = c.items.size(); i > 0; --i) {
        if constexpr (requires { v(c.items[i - 1]); }) {
            if (v(c.items[i - 1])) return i - 1;
        } else if constexpr (requires { c.items[i - 1] == v; }) {
            if (c.items[i - 1] == v) return i - 1;
        }
    }
    return std::nullopt;
}

template <typename Pred>
inline auto IndicesProp::filter(Pred&& pred) const {
    Array<std::size_t> out;
    for (std::size_t i = 0; i < n; ++i) if (pred(i)) out.items.push_back(i);
    return out;
}
template <typename F>
inline auto IndicesProp::compactMap(F&& f) const {
    using R0 = std::decay_t<decltype(f(std::size_t{0}))>;
    if constexpr (is_optional_v<R0>) {
        Array<typename R0::value_type> out;
        for (std::size_t i = start; i < n; ++i) {
            auto r = f(i);
            if (r.has_value()) out.items.push_back(std::move(*r));
        }
        return out;
    } else {
        Array<R0> out;
        for (std::size_t i = start; i < n; ++i) out.items.push_back(f(i));
        return out;
    }
}
inline auto IndicesProp::reversed() const {
    Array<std::size_t> out;
    out.items.reserve(n > start ? n - start : 0);
    for (std::size_t i = n; i > start; --i) out.items.push_back(i - 1);
    return out;
}

template <typename A, typename B>
struct CondDot : _DotTag {
    using _is_ftlc_dot = void;
    bool cond;
    A a;
    B b;
    template <typename _T>
        requires (std::is_convertible_v<A, _T> && std::is_convertible_v<B, _T> && !__is_base_of(_FnTag, std::decay_t<_T>))
    operator _T() const { return cond ? static_cast<_T>(a) : static_cast<_T>(b); }
    template <typename _T>
        requires (std::is_convertible_v<A, _T> && std::is_convertible_v<B, _T> && !__is_base_of(_FnTag, std::decay_t<_T>))
    operator std::optional<_T>() const { return cond ? static_cast<_T>(a) : static_cast<_T>(b); }
    template <typename _L>
    friend bool operator==(const _L& l, const CondDot& r) { return r.cond ? (l == r.a) : (l == r.b); }
    template <typename _L>
    friend bool operator!=(const _L& l, const CondDot& r) { return !(l == r); }
};
template <typename A, typename B>
inline CondDot<std::decay_t<A>, std::decay_t<B>> cond_dot(bool c, A&& a, B&& b) {
    return CondDot<std::decay_t<A>, std::decay_t<B>>{{}, c, std::forward<A>(a), std::forward<B>(b)};
}
template <typename Elem, typename C>
inline Array<Elem> to_array_typed(const C& c) {
    Array<Elem> out;
    if constexpr (requires { c.bytes; }) {
        out.items.reserve(c.bytes.size());
        for (auto b : c.bytes) out.items.push_back(static_cast<Elem>(b));
    } else if constexpr (requires { c.begin(); c.end(); }) {
        for (const auto& x : c) out.items.push_back(static_cast<Elem>(x));
    }
    return out;
}
template <typename C, typename Pred>
inline bool all_satisfy(const C& c, Pred&& pred) {
    if constexpr (requires { c.begin(); c.end(); }) {
        for (const auto& x : c) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<Pred, decltype(x.first), decltype(x.second)>) {
                    if constexpr (!std::is_void_v<decltype(pred(x.first, x.second))>) {
                        if (!pred(x.first, x.second)) return false;
                    }
                } else {
                    if constexpr (!std::is_void_v<decltype(pred(x))>) {
                        if (!pred(x)) return false;
                    }
                }
            } else {
                if constexpr (std::is_invocable_v<Pred, decltype(x)>) {
                    if constexpr (!std::is_void_v<decltype(pred(x))>) {
                        if (!pred(x)) return false;
                    }
                }
            }
        }
    }
    return true;
}

template <typename FnT, typename... Args>
inline auto opt_call(const std::optional<FnT>& opt, Args&&... args) {
    if constexpr (requires { (*opt)(std::forward<Args>(args)...); }) {
        using R = decltype((*opt)(std::forward<Args>(args)...));
        if constexpr (std::is_void_v<R>) {
            if (opt.has_value()) (*opt)(std::forward<Args>(args)...);
        } else if constexpr (requires(std::decay_t<R> r) { r.has_value(); *r; }) {
            if (!opt.has_value()) return std::decay_t<R>(std::nullopt);
            return (*opt)(std::forward<Args>(args)...);
        } else {
            if (!opt.has_value()) return std::optional<R>(std::nullopt);
            return std::optional<R>((*opt)(std::forward<Args>(args)...));
        }
    } else {
        return Any{};
    }
}
template <typename FnT, typename... Args>
inline auto opt_call(const FnT& fn, Args&&... args) {
    if constexpr (requires { fn(std::forward<Args>(args)...); }) {
        return fn(std::forward<Args>(args)...);
    } else {
        return Any{};
    }
}

template <typename T>
inline decltype(auto) raw_value(T&& v) {
    if constexpr (requires { v.rawValue(); }) return v.rawValue();
    else if constexpr (requires { &v.rawValue; }) return (v.rawValue);
    else if constexpr (requires { v.rawValue; }) return auto(v.rawValue);
    else if constexpr (std::is_enum_v<std::decay_t<T>>) return static_cast<std::int64_t>(v);
    else if constexpr (std::is_same_v<std::decay_t<T>, void*>) return std::string{};
    else return std::forward<T>(v);
}
template <typename T>
inline std::string debug_desc(const T& v) {
    if constexpr (requires { v.d(); }) return to_string(v.d());
    else if constexpr (requires { v.d; }) return to_string(v.d);
    else if constexpr (requires { v.has_value(); }) return v.has_value() ? to_string(*v) : std::string("(nil)");
    else return to_string(v);
}
struct OptionalType {
    inline static constexpr std::nullopt_t none = std::nullopt;
    template <typename... _A> static Any create(_A&&...) { return Any{}; }
};

// Optional type trait
template <typename> inline constexpr bool is_optional_v = false;
template <typename T> inline constexpr bool is_optional_v<std::optional<T>> = true;
template <typename T> using unwrap_opt_t = typename unwrap_opt<T>::type;
inline Array<Any> add_objc_arrays(const void*, const void*) { return {}; }
template <typename A, typename B>
inline auto add_objc_arrays(const A& a, const B& b) {
    if constexpr (std::is_pointer_v<std::decay_t<A>> || std::is_pointer_v<std::decay_t<B>>) {
        return Array<Any>{};
    } else {
        return a + b;
    }
}

template <typename C>
inline void reserve_capacity(C& c, std::size_t n) {
    if constexpr (requires { c.reserve(n); }) c.reserve(n);
    else if constexpr (requires { c.reserveCapacity(n); }) c.reserveCapacity(n);
}

template <typename T, typename P>
inline T* bind_memory(P p, std::size_t = 0) {
    if constexpr (std::is_pointer_v<std::decay_t<P>>) {
        return reinterpret_cast<T*>(const_cast<void*>(static_cast<const void*>(p)));
    } else if constexpr (requires { p.ptr; }) {
        return reinterpret_cast<T*>(const_cast<void*>(static_cast<const void*>(p.ptr)));
    } else {
        return nullptr;
    }
}

// Optional chaining (?.) — single unified template (eliminates 8-candidate overload resolution)
template <typename T, typename F>
auto opt_chain(const T& val, F&& fn) {
    using D = __remove_cvref(T);
    if constexpr (__is_same(D, Any) || __is_same(D, std::optional<Any>)) {
        return Any{};
    } else if constexpr (__is_base_of(_RefTag, D)) {
        using E = __remove_cvref(decltype(*val));
        using Raw = __remove_cvref(decltype(fn(const_cast<E&>(*val))));
        if constexpr (__is_void(Raw)) {
            if (val) fn(const_cast<E&>(*val));
        } else if constexpr (__is_same(Raw, Any)) {
            return Any{};
        } else if constexpr (requires(Raw x) { x.has_value(); *x; }) {
            if (!val) return Raw(std::nullopt);
            return fn(const_cast<E&>(*val));
        } else {
            if (!val) return std::optional<Raw>(std::nullopt);
            return std::optional<Raw>(fn(const_cast<E&>(*val)));
        }
    } else if constexpr (__is_same(D, std::optional<void*>)) {
        if constexpr (requires { fn(*val); }) {
            using Raw = __remove_cvref(decltype(fn(*val)));
            if constexpr (__is_void(Raw)) { if (val.has_value()) fn(*val); }
            else if constexpr (requires(Raw r) { r.has_value(); *r; }) { return val.has_value() ? fn(*val) : Raw(std::nullopt); }
            else { return val.has_value() ? std::optional<Raw>(fn(*val)) : std::optional<Raw>(std::nullopt); }
        } else {
            return std::optional<Any>(std::nullopt);
        }
    } else if constexpr (__is_same(D, void*)) {
        if constexpr (requires { fn(val); }) {
            using Raw = __remove_cvref(decltype(fn(val)));
            if constexpr (__is_void(Raw)) { if (val) fn(val); }
            else if constexpr (requires(Raw r) { r.has_value(); *r; }) { return val ? fn(val) : Raw(std::nullopt); }
            else { return val ? std::optional<Raw>(fn(val)) : std::optional<Raw>(std::nullopt); }
        } else {
            return Any{};
        }
    } else if constexpr (is_optional_v<D>) {
        if constexpr (__is_base_of(_RefTag, typename D::value_type)) {
            using E = __remove_cvref(decltype(**val));
            using Raw = __remove_cvref(decltype(fn(const_cast<E&>(**val))));
            if constexpr (__is_void(Raw)) {
                if (val.has_value() && *val) fn(const_cast<E&>(**val));
            } else if constexpr (__is_same(Raw, Any)) {
                return Any{};
            } else if constexpr (requires(Raw r) { r.has_value(); *r; } && !requires { Raw::_is_map_any; }) {
                if (!val.has_value() || !*val) return Raw(std::nullopt);
                return fn(const_cast<E&>(**val));
            } else if constexpr (__is_pointer(Raw)) {
                if (!val.has_value() || !*val) return static_cast<Raw>(nullptr);
                return fn(const_cast<E&>(**val));
            } else if constexpr (requires { Raw::_is_map_any; }) {
                return std::optional<typename Raw::value_type>(std::nullopt);
            } else {
                if (!val.has_value() || !*val) return std::optional<Raw>(std::nullopt);
                return std::optional<Raw>(fn(const_cast<E&>(**val)));
            }
        } else {
            using E = typename D::value_type;
            auto& ref = const_cast<E&>(*val);
            using Raw = __remove_cvref(decltype(fn(ref)));
            if constexpr (__is_void(Raw)) {
                if (val.has_value()) fn(ref);
            } else if constexpr (__is_same(Raw, Any)) {
                return Any{};
            } else if constexpr (requires(Raw r) { r.has_value(); *r; } && !requires { Raw::_is_map_any; }) {
                if (!val.has_value()) return Raw(std::nullopt);
                return fn(ref);
            } else if constexpr (__is_pointer(Raw)) {
                if (!val.has_value()) return static_cast<Raw>(nullptr);
                return fn(ref);
            } else if constexpr (requires { Raw::_is_map_any; }) {
                return std::optional<typename Raw::value_type>(std::nullopt);
            } else {
                if (!val.has_value()) return std::optional<Raw>(std::nullopt);
                return std::optional<Raw>(fn(ref));
            }
        }
    } else if constexpr (requires { val.arr; }) {
        using E = typename std::remove_pointer_t<decltype(val.arr)>::value_type;
        return opt_chain(static_cast<std::optional<E>>(val), std::forward<F>(fn));
    } else {
        auto& ref = const_cast<T&>(val);
        using Raw = __remove_cvref(decltype(fn(ref)));
        if constexpr (__is_void(Raw)) {
            fn(ref);
        } else if constexpr (requires(Raw r) { r.has_value(); *r; }) {
            return fn(ref);
        } else {
            return std::optional<Raw>(fn(ref));
        }
    }
}

// Optional subscript (?[k])
template <typename K, typename V, typename KeyArg>
std::optional<V> opt_subscript(const std::optional<Dict<K, V>>& opt, const KeyArg& key) {
    if (!opt.has_value()) return std::nullopt;
    if constexpr (std::is_constructible_v<K, KeyArg>) return opt->lookup(K(key));
    else return std::nullopt;
}

template <typename K, typename V, typename KeyArg>
std::optional<V> opt_subscript(const Dict<K, V>& dict, const KeyArg& key) {
    if constexpr (std::is_constructible_v<K, KeyArg>) return dict.lookup(K(key));
    else return std::nullopt;
}

template <typename T, typename Idx>
requires std::is_integral_v<std::decay_t<Idx>>
std::optional<T> opt_subscript(const std::optional<Array<T>>& opt, Idx idx) {
    if (!opt.has_value()) return std::nullopt;
    auto i = static_cast<std::size_t>(idx);
    if (i >= opt->items.size()) return std::nullopt;
    return opt->items[i];
}

template <typename D, typename KeyArg>
requires (!requires { typename D::key_type; } && requires(const D& d, const KeyArg& k) { d[k]; })
std::optional<Any> opt_subscript(const D& dict, const KeyArg& key) {
    auto v = dict[key];
    if constexpr (requires { static_cast<void*>(v); }) {
        if (!static_cast<void*>(v)) return std::nullopt;
    }
    return Any(v);
}

template <typename D, typename KeyArg>
requires (!requires { typename D::key_type; } && requires(const D& d, const KeyArg& k) { d[k]; })
std::optional<Any> opt_subscript(const std::optional<D>& opt, const KeyArg& key) {
    if (!opt.has_value()) return std::nullopt;
    return opt_subscript(*opt, key);
}
template <typename KeyArg>
inline std::optional<std::string> opt_subscript(const std::optional<std::string>& opt, const KeyArg&) {
    if (!opt.has_value()) return std::nullopt;
    return *opt;
}
template <typename C, typename KeyArg>
requires (!requires(const C& c, const KeyArg& k) { c[k]; } && !std::is_same_v<std::decay_t<C>, std::string>)
inline std::optional<Any> opt_subscript(const std::optional<C>&, const KeyArg&) {
    return std::nullopt;
}

// Type cast (as?)
template <typename Target, typename Src>
std::optional<Target> as_opt(const Src& v) {
    if constexpr (is_optional_v<Src>) {
        if (!v.has_value()) return std::nullopt;
        using Inner = typename Src::value_type;
        if constexpr (__is_same(Target, std::string) && requires { v->items; }) {
            return std::nullopt;
        } else if constexpr (__is_convertible(Inner, Target)) {
            Target _r = static_cast<Target>(*v);
            return std::optional<Target>(std::move(_r));
        } else if constexpr (__is_constructible(Target, Inner)) {
            return std::optional<Target>(Target(*v));
        } else {
            return std::nullopt;
        }
    } else if constexpr (is_optional_v<Target>) {
        return std::optional<Target>(as_opt<typename Target::value_type>(v));
    } else {
        if constexpr (__is_same(Target, std::string) && requires { v.items; }) {
            return std::nullopt;
        } else if constexpr (__is_same(Target, std::string) && requires { v.operator std::string(); }) {
            return std::optional<std::string>(v.operator std::string());
        } else if constexpr (__is_convertible(Src, Target)) {
            Target _r = static_cast<Target>(v);
            return std::optional<Target>(std::move(_r));
        } else if constexpr (__is_constructible(Target, Src)) {
            if constexpr (requires { v.dict; v.key; }) return std::nullopt;
            else { Target _r(v); return std::optional<Target>(std::move(_r)); }
        } else {
            return std::nullopt;
        }
    }
}

template <typename Target, typename Src>
Target as_force(const Src& v) {
    if constexpr (__is_same(Src, Target)) {
        return v;
    } else if constexpr (__is_convertible(Src, Target)) {
        return static_cast<Target>(v);
    } else if constexpr (__is_constructible(Target, Src)) {
        return Target(v);
    } else if constexpr (is_optional_v<Src>) {
        if (v.has_value()) return as_force<Target>(*v);
        if constexpr (__is_constructible(Target)) return Target{};
        else return *reinterpret_cast<const Target*>(0);
    } else if constexpr (__is_constructible(Target)) {
        return Target{};
    } else {
        return static_cast<Target>(v);
    }
}

template <typename _I>
inline Any opt_subscript(void*, const _I&) { return Any{}; }

template <typename T> struct is_std_optional : std::false_type {};
template <typename T> struct is_std_optional<std::optional<T>> : std::true_type {};

template <typename F>
auto try_opt(F&& fn) {
    using R = std::decay_t<decltype(fn())>;
    if constexpr (std::is_void_v<R>) {
        try { fn(); } catch (...) {}
        return Any{};
    } else if constexpr (std::is_same_v<R, Any>) {
        try { return fn(); } catch (...) { return Any{}; }
    } else if constexpr (is_std_optional<R>::value) {
        try {
            return fn();
        } catch (...) {
            return R(std::nullopt);
        }
    } else {
        try {
            return std::optional<R>(fn());
        } catch (...) {
            return std::optional<R>(std::nullopt);
        }
    }
}

// Regex support for Swift #/.../# literals and String.ranges(of:)
struct Regex {
    std::string pattern;
    std::regex compiled;

    explicit Regex(const char* pat)
        : pattern(pat ? pat : ""), compiled(pattern, std::regex::ECMAScript) {}
    explicit Regex(std::string pat)
        : pattern(std::move(pat)), compiled(pattern, std::regex::ECMAScript) {}
};

inline Array<std::pair<std::size_t, std::size_t>> ranges_of(const std::string& s,
                                                            const Regex& re) {
    Array<std::pair<std::size_t, std::size_t>> out;
    std::smatch m;
    auto it = s.cbegin();
    std::size_t offset = 0;
    while (std::regex_search(it, s.cend(), m, re.compiled)) {
        const std::size_t start = offset + static_cast<std::size_t>(m.position(0));
        const std::size_t len = static_cast<std::size_t>(m.length(0));
        out.items.emplace_back(start, start + len);
        if (len == 0) break;
        it += m.position(0) + m.length(0);
        offset = start + len;
    }
    return out;
}
template <typename C, typename A>
requires (!std::is_same_v<std::decay_t<C>, std::string> && requires(const C& c, const A& a) { c.ranges(a); })
inline decltype(auto) ranges_of(const C& c, const A& a) { return c.ranges(a); }

// SystemPackage.FilePath
struct FilePath {
    struct Component {
        std::string str;
        Component() = default;
        explicit Component(std::string s) : str(std::move(s)) {}
    };
    std::string path;
    std::string string;
    bool isRelative = false;

    FilePath() = default;
    explicit FilePath(std::string p)
        : path(p), string(p), isRelative(!p.empty() && p[0] != '/') {}
    explicit FilePath(const char* p)
        : path(p ? p : ""), string(p ? p : ""), isRelative(p && p[0] != '\0' && p[0] != '/') {}

    FilePath pushing(const FilePath& other) const {
        if (path.empty()) return other;
        if (other.path.empty()) return *this;
        return FilePath(path + "/" + other.path);
    }
    FilePath pushing(const std::string& other) const {
        return pushing(FilePath(other));
    }
    FilePath lexicallyNormalized() const { return *this; }

    FilePath appending(const Component& c) const {
        return FilePath(path.empty() ? c.str : (path + "/" + c.str));
    }
    FilePath appending(const std::string& c) const {
        return FilePath(path.empty() ? c : (path + "/" + c));
    }
    FilePath resolve(const std::optional<std::string>& env, const FilePath& fallback) const {
        return env ? FilePath(*env) : fallback;
    }
    FilePath resolve(const std::string& p) const { return FilePath(p); }
    FilePath resolve(const FilePath& p) const { return p; }
    FilePath resolve(const std::optional<std::string>& p) const { return p ? FilePath(*p) : *this; }

    FilePath removingLastComponent() const {
        std::size_t pos = path.find_last_of('/');
        if (pos == std::string::npos) return FilePath("");
        if (pos == 0) return FilePath("/");
        return FilePath(path.substr(0, pos));
    }

    std::string lastComponent() const {
        std::size_t pos = path.find_last_of('/');
        return (pos == std::string::npos) ? path : path.substr(pos + 1);
    }

    std::string extension() const {
        const std::string lc = lastComponent();
        std::size_t dot = lc.find_last_of('.');
        if (dot == std::string::npos || dot == 0) return "";
        return lc.substr(dot + 1);
    }
};

// Foundation.Bundle
struct Bundle {
    std::string bundle_path;
    std::optional<std::string> executablePath;
    std::optional<std::string> resourcePath;
    std::optional<std::string> bundleIdentifier;
    std::optional<Dict<std::string, std::string>> infoDictionary;
    Bundle() = default;
    explicit Bundle(const std::string& p) : bundle_path(p) {}
    template <typename U> requires requires(const U& u) { u.path; }
    explicit Bundle(const U& u) : bundle_path(std::string(u.path)) {}
    static const Bundle main;
    std::string bundlePath() const { return bundle_path; }
    std::string bundleURL() const { return bundle_path; }
    Array<std::string> preferredLocalizations() const { return Array<std::string>({"en"}); }
    Array<std::string> localizations() const { return Array<std::string>({"en"}); }
    template <typename... A> std::optional<std::string> path(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<Any> url(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<Any> object(A&&...) const { return std::nullopt; }
    template <typename... A> std::string localizedString(const std::string& k, A&&...) const { return k; }
    template <typename... A> std::optional<Any> image(A&&...) const { return std::nullopt; }

    static std::optional<Bundle> appBundle(const FilePath& executablePath) {
        FilePath resolved = executablePath;
        char* rp = ::realpath(executablePath.path.c_str(), nullptr);
        if (rp) {
            resolved = FilePath(rp);
            std::free(rp);
        }
        FilePath bp = resolved.removingLastComponent()
                          .removingLastComponent()
                          .removingLastComponent();
        if (bp.extension() != "app") return std::nullopt;
        Bundle b;
        b.bundle_path = bp.path;
        b.infoDictionary = loadInfoPlist(bp.path + "/Contents/Info.plist");
        return b;
    }

    static std::optional<Dict<std::string, std::string>> loadInfoPlist(const std::string& plist) {
        FILE* f = std::fopen(plist.c_str(), "rb");
        if (!f) return std::nullopt;
        std::string text;
        char buf[1024];
        while (const std::size_t n = std::fread(buf, 1, sizeof(buf), f)) {
            text.append(buf, n);
        }
        std::fclose(f);
        Dict<std::string, std::string> dict;
        std::size_t pos = 0;
        while ((pos = text.find("<key>", pos)) != std::string::npos) {
            const std::size_t k1 = text.find("</key>", pos + 5);
            if (k1 == std::string::npos) break;
            const std::string key = text.substr(pos + 5, k1 - (pos + 5));
            const std::size_t s0 = text.find("<string>", k1);
            if (s0 != std::string::npos && s0 < text.find("<key>", k1)) {
                const std::size_t s1 = text.find("</string>", s0 + 8);
                if (s1 != std::string::npos) {
                    dict.items[key] = text.substr(s0 + 8, s1 - (s0 + 8));
                }
            }
            pos = k1 + 6;
        }
        return dict;
    }
};

// Swift.CommandLine
struct CommandLine {
    inline static Array<std::string> arguments{};
    struct ExecutablePathProp {
        FilePath to_fp() const {
            std::uint32_t sz = 0;
            _NSGetExecutablePath(nullptr, &sz);
            std::string buf(sz, '\0');
            if (_NSGetExecutablePath(buf.data(), &sz) != 0) {
                std::fprintf(stderr, "unexpected: failed to get executable path\n");
                std::exit(1);
            }
            const std::size_t nul = buf.find('\0');
            if (nul != std::string::npos) buf.resize(nul);
            return FilePath(std::move(buf));
        }
        operator FilePath() const { return to_fp(); }
        FilePath removingLastComponent() const { return to_fp().removingLastComponent(); }
    };

    inline static constexpr ExecutablePathProp executablePath{};
};

// Swift stdlib / Foundation / Apple / SwiftPM core runtime types
struct DispatchTimeInterval {
    std::int64_t nanoseconds = 0;
    static DispatchTimeInterval seconds(std::int64_t s) { return {s * 1000000000LL}; }
    static DispatchTimeInterval milliseconds(std::int64_t ms) { return {ms * 1000000LL}; }
    static DispatchTimeInterval microseconds(std::int64_t us) { return {us * 1000LL}; }
    static DispatchTimeInterval nanoseconds_(std::int64_t ns) { return {ns}; }
};

struct Duration {
    std::int64_t nanoseconds = 0;
    Duration() = default;
    Duration(std::int64_t ns) : nanoseconds(ns) {}
    Duration(DispatchTimeInterval d) : nanoseconds(d.nanoseconds) {}
    static Duration seconds(double s) { return Duration{static_cast<std::int64_t>(s * 1e9)}; }
    static Duration milliseconds(std::int64_t ms) { return Duration{ms * 1000000LL}; }
    static Duration microseconds(std::int64_t us) { return Duration{us * 1000LL}; }
    static Duration nanoseconds_(std::int64_t ns) { return Duration{ns}; }
};

inline DispatchTimeInterval seconds(std::int64_t s) { return DispatchTimeInterval::seconds(s); }
inline DispatchTimeInterval milliseconds(std::int64_t ms) { return DispatchTimeInterval::milliseconds(ms); }

struct ObjCBool {
    char boolValue = 0;
    ObjCBool() = default;
    ObjCBool(bool v) : boolValue(v ? 1 : 0) {}
};

struct UnsafeMutableRawBufferPointer {
    void* baseAddress = nullptr;
    std::size_t count = 0;
    std::uint8_t& operator[](std::size_t i) const { return static_cast<std::uint8_t*>(baseAddress)[i]; }
    std::uint8_t* begin() const { return static_cast<std::uint8_t*>(baseAddress); }
    std::uint8_t* end() const { return baseAddress ? static_cast<std::uint8_t*>(baseAddress) + count : nullptr; }
    static UnsafeMutableRawBufferPointer allocate(std::size_t n, std::size_t = 8) {
        return UnsafeMutableRawBufferPointer{std::malloc(n ? n : 1), n};
    }
};
struct UnsafeRawBufferPointer {
    const void* baseAddress = nullptr;
    std::size_t count = 0;
    std::uint8_t operator[](std::size_t i) const { return static_cast<const std::uint8_t*>(baseAddress)[i]; }
    const std::uint8_t* begin() const { return static_cast<const std::uint8_t*>(baseAddress); }
    const std::uint8_t* end() const { return baseAddress ? static_cast<const std::uint8_t*>(baseAddress) + count : nullptr; }
    template <typename T = char>
    struct Bound { const T* baseAddress = nullptr; };
    template <typename T>
    Bound<char> assumingMemoryBound(const T&) const {
        return Bound<char>{static_cast<const char*>(baseAddress)};
    }
    template <typename T = std::uint8_t>
    T loadUnaligned(std::size_t byteOffset = 0) const {
        T v{};
        if (baseAddress && byteOffset + sizeof(T) <= count) {
            std::memcpy(&v, static_cast<const std::uint8_t*>(baseAddress) + byteOffset, sizeof(T));
        }
        return v;
    }
    template <typename T = std::uint8_t>
    T loadUnaligned(std::size_t byteOffset, const Any&) const {
        return loadUnaligned<T>(byteOffset);
    }
    template <typename T = std::uint8_t>
    T load(std::size_t byteOffset = 0) const {
        return loadUnaligned<T>(byteOffset);
    }
    template <typename T = std::uint8_t, typename _Ty>
    T load(std::size_t byteOffset, const _Ty&) const {
        return loadUnaligned<T>(byteOffset);
    }
    template <typename T = std::uint8_t, typename _Ty>
    T load(const _Ty&) const {
        return loadUnaligned<T>(0);
    }
};
inline const Bundle Bundle::main{};

struct Data {
    using SubSequence = Data;
    using Index = std::int64_t;
    using Element = std::uint8_t;
    using Regions = Array<Data>;
    using ReadingOptions = std::uint64_t;
    using WritingOptions = std::uint64_t;
    using Base64DecodingOptions = std::uint64_t;
    using Base64EncodingOptions = std::uint64_t;
    std::vector<std::uint8_t> bytes;
    Data() = default;
    Data(const Data&) = default;
    Data(Data&&) = default;
    explicit Data(std::vector<std::uint8_t> b) : bytes(std::move(b)) {}
    template <typename U> requires std::is_integral_v<U>
    Data(const Array<U>& a) {
        bytes.reserve(a.items.size());
        for (const auto& x : a.items) bytes.push_back(static_cast<std::uint8_t>(x));
    }
    template <typename O> requires (!std::is_integral_v<std::decay_t<O>>)
    Data(const std::string& b64, const O&) : bytes(b64.begin(), b64.end()) {}
    template <typename P, typename D> Data(const P* ptr, std::size_t n, const D&) {
        if (ptr && n > 0) {
            const auto* bp = reinterpret_cast<const std::uint8_t*>(ptr);
            bytes.assign(bp, bp + n);
        }
    }
    Array<Data> split(std::uint8_t sep, std::size_t maxSplits = static_cast<std::size_t>(-1), bool omittingEmptySubsequences = true) const {
        Array<Data> out;
        std::size_t start = 0, splits = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (bytes[i] == sep && splits < maxSplits) {
                if (!omittingEmptySubsequences || i > start) {
                    out.items.emplace_back(std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(start), bytes.begin() + static_cast<std::ptrdiff_t>(i)));
                }
                start = i + 1;
                ++splits;
            }
        }
        if (!omittingEmptySubsequences || start < bytes.size()) {
            out.items.emplace_back(std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(start), bytes.end()));
        }
        return out;
    }
    explicit Data(const std::string& s) : bytes(s.begin(), s.end()) {}
    Data(const char* s) {
        if (s) {
            const auto n = std::strlen(s);
            bytes.assign(reinterpret_cast<const std::uint8_t*>(s), reinterpret_cast<const std::uint8_t*>(s) + n);
        }
    }
    explicit Data(std::size_t cap) { bytes.reserve(cap); }
    Data(const void*) {}
    template <typename _P, typename _N> requires std::is_integral_v<_N>
    Data(const _P* ptr, _N n) {
        if (ptr && n > 0) {
            const auto* bp = reinterpret_cast<const std::uint8_t*>(ptr);
            bytes.assign(bp, bp + static_cast<std::size_t>(n));
        }
    }
    template <typename T>
    explicit Data(const T& val, std::size_t n) requires (!std::is_pointer_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::string>) {
        const auto* bp = reinterpret_cast<const std::uint8_t*>(&val);
        bytes.assign(bp, bp + (n < sizeof(T) ? n : sizeof(T)));
    }
    template <typename U>
    explicit Data(const U&) requires (requires(U u) { u.path; } || requires(U u) { u.name; }) {}
    explicit Data(const UnsafeRawBufferPointer& b) {
        if (b.baseAddress && b.count > 0) {
            const auto* p = static_cast<const std::uint8_t*>(b.baseAddress);
            bytes.assign(p, p + b.count);
        }
    }
    explicit Data(const UnsafeMutableRawBufferPointer& b) {
        if (b.baseAddress && b.count > 0) {
            const auto* p = static_cast<const std::uint8_t*>(b.baseAddress);
            bytes.assign(p, p + b.count);
        }
    }
    void removeAll() { bytes.clear(); }
    template <typename _B>
        requires (!std::is_same_v<std::decay_t<_B>, Data> && !std::is_same_v<std::decay_t<_B>, UnsafeRawBufferPointer> &&
                  !std::is_same_v<std::decay_t<_B>, UnsafeMutableRawBufferPointer> &&
                  requires(const _B& b) { b.baseAddress; b.count; })
    explicit Data(const _B& b) {
        if (b.baseAddress && b.count > 0) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(b.baseAddress);
            using _BP = std::remove_cv_t<std::remove_pointer_t<decltype(b.baseAddress)>>;
            if constexpr (std::is_void_v<_BP>) {
                bytes.assign(p, p + b.count);
            } else {
                bytes.assign(p, p + b.count * sizeof(_BP));
            }
        }
    }
    template <typename _Ptr>
        requires (std::is_pointer_v<std::decay_t<_Ptr>> && !std::is_same_v<std::decay_t<_Ptr>, Data> &&
                  !std::is_same_v<std::decay_t<_Ptr>, const char*> && !std::is_same_v<std::decay_t<_Ptr>, char*>)
    explicit Data(_Ptr ptr) { (void)ptr; }
    template <typename _Ptr>
        requires std::is_pointer_v<std::decay_t<_Ptr>>
    explicit Data(const std::optional<_Ptr>& ptr) { (void)ptr; }
    template <typename _RawP, typename _Dealloc>
        requires requires(const _RawP& p) { p.ptr; }
    Data(const _RawP& p, std::size_t n, const _Dealloc&) {
        if (p.ptr && n > 0) {
            const auto* bp = reinterpret_cast<const std::uint8_t*>(p.ptr);
            bytes.assign(bp, bp + n);
        }
    }
    template <typename _Dealloc>
    Data(const void* ptr, std::size_t n, const _Dealloc&) {
        if (ptr && n > 0) {
            const auto* bp = reinterpret_cast<const std::uint8_t*>(ptr);
            bytes.assign(bp, bp + n);
        }
    }
    operator const void*() const { return bytes.empty() ? nullptr : bytes.data(); }
    template <typename O>
    Data(const O& o) requires (requires(const O& x) { x.raw; } && !requires(O u) { u.path; }) {
        if constexpr (requires { o._copy_nsdata_bytes(bytes); }) {
            o._copy_nsdata_bytes(bytes);
        }
    }
    std::size_t count() const { return bytes.size(); }
    bool empty() const { return bytes.empty(); }
    void append(int b) { bytes.push_back(static_cast<std::uint8_t>(b)); }
    template <typename P> requires std::is_arithmetic_v<std::decay_t<P>>
    void append(P v, std::size_t n) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        const std::size_t k = n < sizeof(P) ? n : sizeof(P);
        bytes.insert(bytes.end(), p, p + k);
    }
    template <typename P> requires std::is_arithmetic_v<std::decay_t<P>>
    void append(P v, std::size_t n) const { const_cast<Data*>(this)->append(v, n); }
    void append(const Data& o) { bytes.insert(bytes.end(), o.bytes.begin(), o.bytes.end()); }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any> void append(const _A&) {}
    void append(const UnsafeRawBufferPointer& p) { append(p.baseAddress, p.count); }
    void append(const UnsafeRawBufferPointer& p) const { const_cast<Data*>(this)->append(p); }
    template <typename T, typename R>
    requires requires(const R& rr) { rr.lowerBound; rr.upperBound; }
    void append(const T* p, const R& r) {
        if (!p) return;
        std::size_t lo = static_cast<std::size_t>(r.lowerBound);
        std::size_t hi = static_cast<std::size_t>(r.upperBound);
        if (hi > lo) {
            const auto* bp = reinterpret_cast<const std::uint8_t*>(p + lo);
            bytes.insert(bytes.end(), bp, bp + (hi - lo) * sizeof(T));
        }
    }
    void append(const void* p, std::size_t n) {
        if (p && n > 0) {
            const auto* bp = static_cast<const std::uint8_t*>(p);
            bytes.insert(bytes.end(), bp, bp + n);
        }
    }
    void append(const Data& o) const { const_cast<Data*>(this)->append(o); }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any> void append(const _A&) const {}
    Data& operator=(const Data&) = default;
    const Data& operator=(const Data& o) const { const_cast<Data*>(this)->bytes = o.bytes; return *this; }
    operator void*() const { return const_cast<void*>(static_cast<const void*>(bytes.data())); }
    bool isEmpty() const { return bytes.empty(); }
    template <typename Fn>
    auto withUnsafeBytes(Fn&& fn) const {
        UnsafeRawBufferPointer buf{bytes.data(), bytes.size()};
        return fn(buf);
    }
    template <typename Fn>
    auto withUnsafeMutableBytes(Fn&& fn) {
        UnsafeMutableRawBufferPointer buf{bytes.data(), static_cast<std::int64_t>(bytes.size())};
        return fn(buf);
    }
    std::string hexEncodedString() const {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string out;
        out.reserve(bytes.size() * 2);
        for (std::uint8_t b : bytes) { out.push_back(kHex[b >> 4]); out.push_back(kHex[b & 0xf]); }
        return out;
    }
    std::string base64EncodedString() const { return ""; }
    std::string lossyString() const { return std::string(bytes.begin(), bytes.end()); }
    template <typename... A> void write(A&&...) const {}
    friend Data operator+(const Data& a, const Data& b) {
        Data r = a;
        r.bytes.insert(r.bytes.end(), b.bytes.begin(), b.bytes.end());
        return r;
    }
    Data& operator+=(const Data& b) { append(b); return *this; }
    const Data& operator+=(const Data& b) const { const_cast<Data*>(this)->append(b); return *this; }
    template <typename R> void resetBytes(const R&) { std::fill(bytes.begin(), bytes.end(), 0); }
    void resetBytes() { std::fill(bytes.begin(), bytes.end(), 0); }
    Array<std::pair<std::int64_t, std::uint8_t>> enumerated() const {
        Array<std::pair<std::int64_t, std::uint8_t>> out;
        out.items.reserve(bytes.size());
        for (std::size_t i = 0; i < bytes.size(); ++i) out.items.emplace_back(static_cast<std::int64_t>(i), bytes[i]);
        return out;
    }
    Data dropFirst(std::size_t k = 1) const {
        if (k >= bytes.size()) return Data{};
        return Data(std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(k), bytes.end()));
    }
    template <typename R> void removeSubrange(const R& r) {
        std::size_t lo = static_cast<std::size_t>(r.lowerBound);
        std::size_t hi = static_cast<std::size_t>(r.upperBound);
        if (lo >= bytes.size() || lo >= hi) return;
        if (hi > bytes.size()) hi = bytes.size();
        bytes.erase(bytes.begin() + static_cast<std::ptrdiff_t>(lo), bytes.begin() + static_cast<std::ptrdiff_t>(hi));
    }
    template <typename _P> void copyBytes(_P* dst, std::size_t n) const {
        if (!dst || n == 0) return;
        std::size_t m = n < bytes.size() ? n : bytes.size();
        if (m > 0) std::memcpy(dst, bytes.data(), m);
    }
    template <typename _P> void copyBytes(_P* dst) const {
        if (dst && !bytes.empty()) std::memcpy(dst, bytes.data(), bytes.size());
    }
    template <typename _B> requires (!std::is_pointer_v<std::decay_t<_B>>)
    std::size_t copyBytes(const _B& buf) const {
        if constexpr (requires { buf.baseAddress; buf.count; }) {
            std::size_t m = std::min<std::size_t>(bytes.size(), static_cast<std::size_t>(buf.count));
            if (buf.baseAddress && m > 0) std::memcpy(const_cast<void*>(static_cast<const void*>(buf.baseAddress)), bytes.data(), m);
            return m;
        }
        return 0;
    }
    template <typename _B, typename _R> requires (!std::is_pointer_v<std::decay_t<_B>>)
    std::size_t copyBytes(const _B& buf, const _R& r) const {
        if constexpr (requires { buf.baseAddress; buf.count; r.lowerBound; r.upperBound; }) {
            std::size_t lo = static_cast<std::size_t>(r.lowerBound);
            std::size_t hi = static_cast<std::size_t>(r.upperBound);
            if (lo >= bytes.size() || hi <= lo) return 0;
            if (hi > bytes.size()) hi = bytes.size();
            std::size_t m = std::min<std::size_t>(hi - lo, static_cast<std::size_t>(buf.count));
            if (buf.baseAddress && m > 0) std::memcpy(const_cast<void*>(static_cast<const void*>(buf.baseAddress)), bytes.data() + lo, m);
            return m;
        }
        return 0;
    }
    template <typename _B>
        requires (!std::is_same_v<std::decay_t<_B>, Data> && !std::is_integral_v<std::decay_t<_B>> &&
                  requires(const _B& b) { b.baseAddress; b.count; })
    void append(const _B& b) {
        if (b.baseAddress && b.count > 0) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(b.baseAddress);
            bytes.insert(bytes.end(), p, p + b.count * sizeof(*b.baseAddress));
        }
    }
    template <typename _P, typename _R> void copyBytes(_P* dst, const _R&) const {
        if (dst && !bytes.empty()) std::memcpy(dst, bytes.data(), bytes.size());
    }
    std::uint8_t operator[](std::size_t i) const { return i < bytes.size() ? bytes[i] : 0; }
    std::uint8_t& operator[](std::size_t i) { if (i >= bytes.size()) bytes.resize(i + 1, 0); return bytes[i]; }
    Data subdata(std::size_t lo, std::size_t hi) const {
        if (lo >= bytes.size() || lo >= hi) return Data{};
        std::size_t end = std::min(hi, bytes.size());
        return Data(std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(lo),
                                              bytes.begin() + static_cast<std::ptrdiff_t>(end)));
    }
    template <typename R>
    Data subdata(const R& r) const {
        if constexpr (requires { r.lowerBound; r.upperBound; }) {
            return subdata(static_cast<std::size_t>(r.lowerBound), static_cast<std::size_t>(r.upperBound));
        } else if constexpr (requires { r.location; r.length; }) {
            return subdata(static_cast<std::size_t>(r.location), static_cast<std::size_t>(r.location + r.length));
        } else {
            return Data{};
        }
    }
    template <typename R> requires requires(R r) { r.lowerBound; r.upperBound; }
    Data operator[](const R& r) const { return subdata(r); }
    auto begin() const { return bytes.begin(); }
    auto end() const { return bytes.end(); }
    auto begin() { return bytes.begin(); }
    auto end() { return bytes.end(); }
    bool operator==(const Data& o) const { return bytes == o.bytes; }
    bool operator!=(const Data& o) const { return bytes != o.bytes; }
};
inline std::optional<std::string> string_from_data(const Data& d) {
    return std::string(d.bytes.begin(), d.bytes.end());
}
inline std::optional<std::string> string_from_data(const std::string& s) { return s; }
template <typename _A> requires std::is_same_v<std::decay_t<_A>, Any>
inline std::optional<std::string> string_from_data(const _A&) { return std::nullopt; }
template <typename _O> requires std::is_same_v<std::decay_t<_O>, std::optional<Any>>
inline std::optional<std::string> string_from_data(const _O&) { return std::nullopt; }

struct Date {
    double timeIntervalSince1970 = 0.0;
    double timeIntervalSinceReferenceDate = 0.0;
    Date() = default;
    explicit Date(double t) : timeIntervalSince1970(t), timeIntervalSinceReferenceDate(t) {}
    template <typename _O>
    requires (!std::is_same_v<std::decay_t<_O>, Date> && requires(const _O& o) { o.raw; })
    Date(const _O&) {}
    template <typename _A0, typename _A1>
    Date(const _A0&, const _A1&) {}
    static Date now() { return Date{}; }
    static double timeIntervalSinceReferenceDate_now() { return 0.0; }
    double timeIntervalSince(const Date& o) const { return timeIntervalSince1970 - o.timeIntervalSince1970; }
    double timeIntervalSinceNow() const { return 0.0; }
    Date addingTimeInterval(double s) const { return Date{timeIntervalSince1970 + s}; }
    bool operator==(const Date& o) const { return timeIntervalSince1970 == o.timeIntervalSince1970; }
    bool operator!=(const Date& o) const { return timeIntervalSince1970 != o.timeIntervalSince1970; }
    bool operator<(const Date& o) const { return timeIntervalSince1970 < o.timeIntervalSince1970; }
    bool operator<=(const Date& o) const { return timeIntervalSince1970 <= o.timeIntervalSince1970; }
    bool operator>(const Date& o) const { return timeIntervalSince1970 > o.timeIntervalSince1970; }
    bool operator>=(const Date& o) const { return timeIntervalSince1970 >= o.timeIntervalSince1970; }
    friend bool operator<(const void*, const Date&) { return false; }
    inline static const std::string currentYear = "2026";
    static const Date distantPast;
    static const Date distantFuture;
};
inline const Date Date::distantPast{-62135769600.0};
inline const Date Date::distantFuture{64092211200.0};

struct TimeZone {
    std::string identifier = "UTC";
    TimeZone() = default;
    explicit TimeZone(std::string id) : identifier(std::move(id)) {}
    explicit TimeZone(std::int64_t) : identifier("UTC") {}
    static TimeZone current() { return TimeZone{"UTC"}; }
    std::int64_t secondsFromGMT() const { return 0; }
    template <typename D> std::int64_t secondsFromGMT(const D&) const { return 0; }
    bool operator==(const TimeZone&) const = default;
};

struct Locale {
    struct Language {
        std::optional<std::string> languageCode = std::string("en");
    };
    struct Components {
        std::optional<std::string> identifier{};
        Components() = default;
        template <typename... _A> explicit Components(const _A&...) {}
    };
    std::string identifier = "en_US";
    Language language{};
    Locale() = default;
    explicit Locale(std::string id) : identifier(std::move(id)) {}
    explicit Locale(const Components& c) : identifier(c.identifier.value_or("en_US")) {}
    static Dict<std::string, std::string> components(const std::string&) { return {}; }
    static std::string identifier_fromComponents(const Dict<std::string, std::string>&) { return "en_US"; }
    static std::int64_t characterDirection(const std::string&) { return 0; }
    static const Locale current;
    inline static const Array<std::string> availableIdentifiers{"en_US"};
    static std::string canonicalIdentifier(const std::string& id) { return id; }
    static const Locale autoupdatingCurrent;
    inline static const Array<std::string> preferredLanguages{"en-US"};
    std::optional<std::string> localizedString(const std::string& code) const { return code; }
    bool operator==(const Locale&) const = default;
    friend bool operator==(void*, const Locale&) { return false; }
    friend bool operator!=(void*, const Locale&) { return true; }
    friend bool operator==(const Locale&, void*) { return false; }
    friend bool operator!=(const Locale&, void*) { return true; }
};
inline const Locale Locale::current{"en_US"};
inline const Locale Locale::autoupdatingCurrent{"en_US"};
using ComparisonResult = std::int32_t;
struct URLResourceValues {
    std::optional<bool> isDirectory{};
    std::optional<bool> isSymbolicLink{};
    std::optional<bool> isAliasFile{};
    std::optional<bool> isRegularFile{};
    std::optional<bool> isHidden{};
    std::optional<bool> isWritable{};
    std::optional<bool> isReadable{};
    std::optional<bool> isExecutable{};
    std::optional<bool> isPackage{};
    std::optional<bool> isVolume{};
    std::optional<std::int64_t> fileSize{};
    std::optional<std::int64_t> fileAllocatedSize{};
    std::optional<std::int64_t> totalFileSize{};
    std::optional<std::int64_t> totalFileAllocatedSize{};
    std::optional<Date> creationDate{};
    std::optional<Date> contentModificationDate{};
    std::optional<Date> contentAccessDate{};
    std::optional<std::string> path{};
    std::optional<std::string> name{};
    std::optional<std::string> localizedName{};
    std::optional<std::string> typeIdentifier{};
    std::optional<Any> volumeIdentifier{};
    std::optional<Any> fileResourceType{};
    std::optional<Any> contentType{};
    std::optional<Any> fileResourceIdentifier{};
    std::optional<bool> volumeSupportsCaseSensitiveNames{};
    std::optional<bool> volumeSupportsCasePreservedNames{};
};
struct URLResourceKey {
    std::string rawValue{};
    URLResourceKey() = default;
    URLResourceKey(std::string s) : rawValue(std::move(s)) {}
    inline static const URLResourceKey isDirectoryKey{"isDirectory"};
    inline static const URLResourceKey isSymbolicLinkKey{"isSymbolicLink"};
    inline static const URLResourceKey isRegularFileKey{"isRegularFile"};
    inline static const URLResourceKey isAliasFileKey{"isAliasFile"};
    inline static const URLResourceKey isHiddenKey{"isHidden"};
    inline static const URLResourceKey isWritableKey{"isWritable"};
    inline static const URLResourceKey isReadableKey{"isReadable"};
    inline static const URLResourceKey isExecutableKey{"isExecutable"};
    inline static const URLResourceKey isPackageKey{"isPackage"};
    inline static const URLResourceKey fileSizeKey{"fileSize"};
    inline static const URLResourceKey fileAllocatedSizeKey{"fileAllocatedSize"};
    inline static const URLResourceKey totalFileSizeKey{"totalFileSize"};
    inline static const URLResourceKey totalFileAllocatedSizeKey{"totalFileAllocatedSize"};
    inline static const URLResourceKey pathKey{"path"};
    inline static const URLResourceKey nameKey{"name"};
    inline static const URLResourceKey localizedNameKey{"localizedName"};
    inline static const URLResourceKey typeIdentifierKey{"typeIdentifier"};
    inline static const URLResourceKey creationDateKey{"creationDate"};
    inline static const URLResourceKey contentModificationDateKey{"contentModificationDate"};
    inline static const URLResourceKey contentAccessDateKey{"contentAccessDate"};
    bool operator==(const URLResourceKey&) const = default;
};
using UnsafeRawPointer = const void*;
struct UnsafeMutableRawPointer {
    void* ptr = nullptr;
    UnsafeMutableRawPointer() = default;
    UnsafeMutableRawPointer(void* p) : ptr(p) {}
    explicit UnsafeMutableRawPointer(const void* p) : ptr(const_cast<void*>(p)) {}
    UnsafeMutableRawPointer(std::nullptr_t) : ptr(nullptr) {}
    UnsafeMutableRawPointer(std::intptr_t bitPattern) : ptr(reinterpret_cast<void*>(bitPattern)) {}
    explicit UnsafeMutableRawPointer(std::uintptr_t bitPattern) : ptr(reinterpret_cast<void*>(bitPattern)) {}
    explicit UnsafeMutableRawPointer(int bitPattern) : ptr(reinterpret_cast<void*>(static_cast<std::intptr_t>(bitPattern))) {}
    operator void*() const { return ptr; }
    operator std::intptr_t() const { return reinterpret_cast<std::intptr_t>(ptr); }
    template <typename _P>
        requires (!std::is_same_v<_P, void>)
    operator _P*() const { return static_cast<_P*>(ptr); }
    explicit operator bool() const { return ptr != nullptr; }
    static UnsafeMutableRawPointer allocate(std::size_t byteCount, std::size_t = 1) {
        return UnsafeMutableRawPointer{std::calloc(byteCount ? byteCount : 1, 1)};
    }
    void deallocate() const { ::free(ptr); }
    UnsafeMutableRawPointer advanced(std::ptrdiff_t n) const {
        return UnsafeMutableRawPointer{ptr ? static_cast<char*>(ptr) + n : nullptr};
    }
    template <typename _V, typename _A = int>
    void storeBytes(const _V&, std::int64_t = 0, _A = {}) const {}
    UnsafeMutableRawPointer operator+(std::ptrdiff_t n) const { return advanced(n); }
    UnsafeMutableRawPointer operator-(std::ptrdiff_t n) const { return advanced(-n); }
    template <typename T = void>
    void* assumingMemoryBound(const T&) const { return ptr; }
    template <typename T = void>
    void* bindMemory(const T&, std::size_t = 1) const { return ptr; }
    template <typename P>
    void copyMemory(const P* src, std::size_t n) const { if (ptr && src && n) std::memcpy(ptr, src, n); }
    bool operator==(const UnsafeMutableRawPointer& o) const { return ptr == o.ptr; }
    bool operator!=(const UnsafeMutableRawPointer& o) const { return ptr != o.ptr; }
    bool operator==(std::nullptr_t) const { return ptr == nullptr; }
    bool operator!=(std::nullptr_t) const { return ptr != nullptr; }
};
template <typename K = Any, typename V = Any>
using KeyValuePairs = Dict<K, V>;
template <typename R = Any, typename V = Any>
struct KeyPath {
    std::function<V(const R&)> getter;
    KeyPath() = default;
    template <typename F>
        requires (!std::is_same_v<std::decay_t<F>, KeyPath>)
    KeyPath(F&& f) {
        if constexpr (requires(F g, const R& r) { g(r); }) {
            getter = [fn = std::forward<F>(f)](const R& r) -> V {
                if constexpr (std::is_convertible_v<decltype(fn(r)), V>) return static_cast<V>(fn(r));
                else return V{};
            };
        }
    }
    V operator()(const R& r) const { return getter ? getter(r) : V{}; }
};
template <typename R = Any, typename V = Any>
using WritableKeyPath = KeyPath<R, V>;
template <typename R = Any, typename V = Any>
using ReferenceWritableKeyPath = KeyPath<R, V>;
template <typename Root, typename KP>
inline auto keypath_get(const Root& r, const KP& kp) {
    if constexpr (requires { kp(r); }) return kp(r);
    else return Any{};
}
template <typename Root, typename KP, typename Val>
inline void keypath_set(Root&&, const KP&, Val&&) {}

struct UUID {
    std::string uuidString = "00000000-0000-0000-0000-000000000000";
    UUID() = default;
    explicit UUID(std::string s) : uuidString(std::move(s)) {}
    template <typename _T>
        requires (!std::is_same_v<std::decay_t<_T>, UUID> && !std::is_same_v<std::decay_t<_T>, std::string> && !std::is_convertible_v<_T, std::string>)
    explicit UUID(const _T&) {}
    bool operator==(const UUID& o) const { return uuidString == o.uuidString; }
    bool operator!=(const UUID& o) const { return uuidString != o.uuidString; }
    bool operator==(std::nullptr_t) const { return false; }
    bool operator!=(std::nullptr_t) const { return true; }
};

struct URL {
    struct BookmarkCreationOptions {
        std::uint64_t rawValue = 0;
        constexpr BookmarkCreationOptions(std::uint64_t v = 0) : rawValue(v) {}
        constexpr operator std::uint64_t() const { return rawValue; }
        static inline constexpr std::uint64_t minimalBookmark = 512, suitableForBookmarkFile = 1024;
    };
    struct PathProp {
        std::string s;
        PathProp() = default;
        PathProp(std::string v) : s(std::move(v)) {}
        std::string operator()(bool = true) const { return s; }
        operator std::string() const { return s; }
        bool ends_with(const std::string& suf) const { return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0; }
        bool starts_with(const std::string& pfx) const { return s.rfind(pfx, 0) == 0; }
        std::string dropFirst(std::size_t k = 1) const { return k >= s.size() ? "" : s.substr(k); }
        std::string operator+(const std::string& o) const { return s + o; }
        bool operator==(const PathProp& o) const { return s == o.s; }
        bool operator<(const PathProp& o) const { return s < o.s; }
    };
    PathProp path;
    std::string absoluteString;
    std::string pathExtension;
    std::string lastPathComponent;
    std::string relativePath;
    std::optional<std::string> scheme;
    std::optional<std::string> host;
    std::optional<std::string> query;
    std::optional<std::string> fragment;
    std::optional<std::string> user;
    std::optional<std::string> password;
    std::optional<std::int64_t> port;
    bool isFileURL = false;
    bool hasDirectoryPath = false;
    Array<std::string> pathComponents;
    URL() = default;
    explicit URL(std::string s) : path(s), absoluteString(std::move(s)) {}
    template <typename _U> requires (!std::is_same_v<std::decay_t<_U>, bool>)
    URL(std::string s, const _U&) : path(s), absoluteString(std::move(s)) {}
    template <typename B> requires std::is_same_v<std::decay_t<B>, bool>
    URL(std::string s, B) : path(s), absoluteString(std::move(s)) {}
    template <typename _A0, typename _A1, typename _A2, typename... _Rest>
    URL(const _A0&, const _A1&, const _A2&, const _Rest&...) {}
    URL standardizedFileURL() const { return *this; }
    URL absoluteURL() const { return *this; }
    bool checkResourceIsReachable() const { return !path.s.empty(); }
    static URL fileURLWithPath(const std::string& p) { return URL(p); }
    URL resolvingSymlinksInPath() const { return *this; }
    template <typename K>
    URLResourceValues resourceValues(const K&) const { return URLResourceValues{}; }
    URL appendingPathComponent(const std::string& c) const {
        return URL(path.s.empty() ? c : (path.s + "/" + c));
    }
    URL appendingPathComponent(const std::string& c, bool) const { return appendingPathComponent(c); }
    URL appendingPathComponents(const Array<std::string>& cs) const {
        URL u = *this;
        for (const auto& c : cs.items) u = u.appendingPathComponent(c);
        return u;
    }
    template <typename _V> void setResourceValues(const _V&) const {}
    void appendPathComponent(const std::string& c) { *this = appendingPathComponent(c); }
    URL deletingLastPathComponent() const {
        const auto pos = path.s.find_last_of('/');
        return URL(pos == std::string::npos ? "" : path.s.substr(0, pos));
    }
    URL deletingPathExtension() const {
        const auto sl = path.s.find_last_of('/');
        const auto dot = path.s.find_last_of('.');
        if (dot == std::string::npos || (sl != std::string::npos && dot < sl)) return *this;
        return URL(path.s.substr(0, dot));
    }
    URL appendingPathExtension(const std::string& ext) const {
        return URL(ext.empty() ? path.s : (path.s + "." + ext));
    }
    std::string lastPathComponent() const {
        const auto pos = path.s.find_last_of('/');
        return pos == std::string::npos ? path.s : path.s.substr(pos + 1);
    }
    Data dataRepresentation() const { return Data(absoluteString.empty() ? path.s : absoluteString); }
    bool operator==(const URL& o) const { return path == o.path; }
    bool operator<(const URL& o) const { return path < o.path; }
    const URL& operator*() const { return *this; }
    URL& operator*() { return *this; }
};

struct SearchPathDirectory {
    int rawValue = 0;
    inline static constexpr int applicationSupportDirectory = 14;
    inline static constexpr int desktopDirectory = 12;
    inline static constexpr int documentDirectory = 9;
    inline static constexpr int cachesDirectory = 13;
    inline static constexpr int libraryDirectory = 5;
    inline static constexpr int downloadsDirectory = 15;
    inline static constexpr int applicationDirectory = 1;
    inline static constexpr int developerDirectory = 3;
    inline static constexpr int userDirectory = 7;
    inline static constexpr int documentationDirectory = 8;
    inline static constexpr int autosavedInformationDirectory = 11;
    inline static constexpr int moviesDirectory = 17;
    inline static constexpr int musicDirectory = 18;
    inline static constexpr int picturesDirectory = 19;
    inline static constexpr int sharedPublicDirectory = 21;
    inline static constexpr int trashDirectory = 102;
    constexpr SearchPathDirectory() = default;
    constexpr SearchPathDirectory(int v) : rawValue(v) {}
};
struct SearchPathDomainMask {
    int rawValue = 0;
    inline static constexpr int userDomainMask = 1;
    inline static constexpr int localDomainMask = 2;
    inline static constexpr int networkDomainMask = 4;
    inline static constexpr int systemDomainMask = 8;
    inline static constexpr int allDomainsMask = 0x0ffff;
    constexpr SearchPathDomainMask() = default;
    constexpr SearchPathDomainMask(int v) : rawValue(v) {}
};
inline constexpr SearchPathDirectory applicationSupportDirectory{14};
inline constexpr SearchPathDomainMask userDomainMask{1};

struct FileManager {
    struct DirectoryEnumerationOptions {
        int rawValue = 0;
        DirectoryEnumerationOptions() = default;
        DirectoryEnumerationOptions(int v) : rawValue(v) {}
        DirectoryEnumerationOptions(std::initializer_list<DirectoryEnumerationOptions>) : rawValue(0) {}
        inline static const int skipsHiddenFiles = 1;
        inline static const int skipsSubdirectoryDescendants = 2;
        inline static const int skipsPackageDescendants = 4;
    };
    std::string currentDirectoryPath = ".";
    inline static FileManager* default_ptr() { static FileManager fm; return &fm; }
    Dict<std::string, Any> attributesOfFileSystem(const std::string&) const { return {}; }
    static bool fileExists(const std::string& p, ObjCBool* isDir = nullptr) {
        FILE* f = std::fopen(p.c_str(), "rb");
        if (!f) return false;
        std::fclose(f);
        if (isDir) isDir->boolValue = false;
        return true;
    }
    static bool fileExists(const std::string& p, ObjCBool& isDir) {
        return fileExists(p, &isDir);
    }
    template <typename _D = SearchPathDirectory, typename _M = SearchPathDomainMask>
    Array<URL> urls(const _D&, const _M&) const {
        return Array<URL>{URL("/tmp")};
    }
    template <typename U, typename K = Array<URLResourceKey>, typename O = int>
        requires (!std::is_same_v<std::decay_t<U>, std::string>)
    Array<URL> contentsOfDirectory(const U&, const K& = {}, const O& = 0) const { return {}; }
    Array<std::string> contentsOfDirectory(const std::string&) const { return {}; }
    template <typename... A> Array<URL> flatMapRegularFiles(A&&...) const { return {}; }
    template <typename... A> void createDirectory(A&&...) const {}
    template <typename... A> void removeItem(A&&...) const {}
    template <typename... A> void moveItem(A&&...) const {}
    template <typename... A> void copyItem(A&&...) const {}
    template <typename... A> void linkItem(A&&...) const {}
    template <typename... A> void createSymbolicLink(A&&...) const {}
    template <typename... A> std::string destinationOfSymbolicLink(A&&...) const { return ""; }
    template <typename... A> Dict<std::string, Any> attributesOfItem(A&&...) const { return {}; }
    template <typename... A> void setAttributes(A&&...) const {}
    template <typename... A> std::optional<Data> contents(A&&...) const { return std::nullopt; }
    template <typename... A> bool createFile(A&&...) const { return true; }
    template <typename... A> bool isReadableFile(A&&...) const { return true; }
    template <typename... A> bool isWritableFile(A&&...) const { return true; }
    template <typename... A> bool isExecutableFile(A&&...) const { return false; }
    template <typename... A> Any enumerator(A&&...) const { return {}; }
    template <typename... A> URL url(A&&...) const { return URL("/tmp"); }
    template <typename... A> Array<std::string> subpathsOfDirectory(A&&...) const { return {}; }
    template <typename... A> std::optional<URL> replaceItemAt(A&&...) const { return std::nullopt; }
    template <typename... A> bool replaceItem(A&&...) const { return true; }
    std::optional<std::string> applicationSupportDirectory() const { return std::string("/tmp"); }
    URL temporaryDirectory = URL("/tmp");
    URL homeDirectoryForCurrentUser = URL("/tmp");
    static FileManager default_;
};
inline FileManager FileManager::default_{};

struct ProcessInfo {
    Dict<std::string, std::string> environment{};
    std::string hostName = "localhost";
    std::string processName = "";
    std::int32_t processIdentifier = 0;
    std::int64_t processorCount = 8;
    std::int64_t activeProcessorCount = 8;
    std::uint64_t physicalMemory = 16ULL * 1024 * 1024 * 1024;
    double systemUptime = 0.0;
    struct _OSVer {
        std::int64_t majorVersion = 15, minorVersion = 0, patchVersion = 0;
        template <typename _T>
        requires (!std::is_same_v<std::decay_t<_T>, _OSVer> &&
                  requires(_T v) { v.majorVersion; v.minorVersion; v.patchVersion; })
        operator _T() const {
            _T v{};
            v.majorVersion = majorVersion;
            v.minorVersion = minorVersion;
            v.patchVersion = patchVersion;
            return v;
        }
    };
    _OSVer operatingSystemVersion{};
    Array<std::string> arguments{};
    template <typename... A> Any beginActivity(A&&...) const { return {}; }
    template <typename... A> void endActivity(A&&...) const {}
    static ProcessInfo processInfo;
};
inline ProcessInfo ProcessInfo::processInfo{};

struct Any {
    using _is_swiftrt_any = void;
    struct FirstHelper {
        using first_prop_value_type = Any;
        operator std::optional<Any>() const { return std::nullopt; }
        template <typename... Args> Any operator()(Args&&...) const { return Any{}; }
    bool operator!() const { return !static_cast<bool>(*this); }
    template <typename... Args> bool contains(Args&&...) const { return false; }
    template <typename... Args> bool starts_with(Args&&...) const { return false; }
    template <typename... Args> bool ends_with(Args&&...) const { return false; }
    template <typename... Args> Array<Any> matches(Args&&...) const { return {}; }
    template <typename... Args> std::optional<Any> firstMatch(Args&&...) const { return std::nullopt; }
    template <typename... Args> std::int64_t numberOfMatches(Args&&...) const { return 0; }
    struct _AnyNSR { std::size_t location = 0; std::size_t length = 0; };
    template <typename... Args> _AnyNSR range(Args&&...) const { return {}; }
    template <typename... Args> void close(Args&&...) const {}
    template <typename... Args> void enter(Args&&...) const {}
    template <typename... Args> void leave(Args&&...) const {}
    template <typename... Args> void notify(Args&&...) const {}
    template <typename... Args> void log(Args&&...) const {}
    template <typename U> void append(U&&) const {}
    };
    struct ConfigView {
        std::optional<std::string> commandName{};
        Array<Any> subcommands() const { return {}; }
    };
    ConfigView configuration{};
    std::optional<std::string> tmux{};
    std::optional<std::string> tmuxPane{};
    FirstHelper first{};
    std::uint8_t _any_tag = 0;
    std::int64_t _any_int = 0;
    double _any_flt = 0.0;
    std::string _any_str{};
    Any() = default;
    template <typename T> Any(const T& _v) {
        using _D = std::decay_t<T>;
        if constexpr (std::is_integral_v<_D> || std::is_enum_v<_D>) {
            _any_tag = 1;
            _any_int = static_cast<std::int64_t>(_v);
        } else if constexpr (std::is_floating_point_v<_D>) {
            _any_tag = 2;
            _any_flt = static_cast<double>(_v);
        } else if constexpr (std::is_same_v<_D, std::string>) {
            _any_tag = 3;
            _any_str = _v;
        } else if constexpr (std::is_same_v<_D, const char*> || std::is_same_v<_D, char*>) {
            _any_tag = 3;
            if (_v) _any_str = _v;
        }
    }
    template <typename A0, typename A1, typename... As> Any(const A0&, const A1&, const As&...) {}
    template <typename R, typename... As> Any(R (*)(As...)) {}
    template <typename T> requires (!std::is_same_v<std::decay_t<T>, Any>) Any& operator=(const T& _v) { *this = Any(_v); return *this; }
    template <typename T> requires (!std::is_same_v<std::decay_t<T>, Any>) const Any& operator=(const T&) const { return *this; }
    template <typename T> Any& operator+=(const T&) { return *this; }
    template <typename T> const Any& operator+=(const T&) const { return *this; }
    template <typename T> Any& operator-=(const T&) { return *this; }
    template <typename T> const Any& operator-=(const T&) const { return *this; }
    template <typename T> Any& operator*=(const T&) { return *this; }
    template <typename T> const Any& operator*=(const T&) const { return *this; }
    template <typename T> Any& operator/=(const T&) { return *this; }
    template <typename T> const Any& operator/=(const T&) const { return *this; }
    bool isEnabled() const { return false; }
    double lineHeight() const { return 0.0; }
    operator void*() const { return nullptr; }
    template <typename T> requires (!std::is_pointer_v<T> && !std::is_same_v<T, char> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !is_optional_v<std::decay_t<T>> && !requires { typename std::decay_t<T>::_has_any_ctor; } && std::is_default_constructible_v<T>) operator T() const {
        using _D = std::decay_t<T>;
        if constexpr (std::is_integral_v<_D> || std::is_enum_v<_D>) {
            if (_any_tag == 1) return static_cast<T>(_any_int);
        } else if constexpr (std::is_floating_point_v<_D>) {
            if (_any_tag == 2) return static_cast<T>(_any_flt);
            if (_any_tag == 1) return static_cast<T>(_any_int);
        } else if constexpr (std::is_same_v<_D, std::string>) {
            if (_any_tag == 3) return _any_str;
        }
        return T{};
    }
    template <typename _A, typename T> requires (std::is_same_v<std::decay_t<_A>, Any> && !std::is_base_of_v<Any, std::decay_t<T>> && !std::is_arithmetic_v<std::decay_t<T>> && !std::is_enum_v<std::decay_t<T>> && !is_optional_v<std::decay_t<T>> && !is_ref_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !std::is_same_v<std::decay_t<T>, std::string> && !__is_base_of(_DotTag, std::decay_t<T>)) friend bool operator==(const _A&, const T&) { return false; }
    template <typename T, typename _A> requires (std::is_same_v<std::decay_t<_A>, Any> && !std::is_base_of_v<Any, std::decay_t<T>> && !std::is_arithmetic_v<std::decay_t<T>> && !std::is_enum_v<std::decay_t<T>> && !is_optional_v<std::decay_t<T>> && !is_ref_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !std::is_same_v<std::decay_t<T>, std::string> && !__is_base_of(_DotTag, std::decay_t<T>)) friend bool operator==(const T&, const _A&) { return false; }
    template <typename _A, typename T> requires (std::is_same_v<std::decay_t<_A>, Any> && !std::is_base_of_v<Any, std::decay_t<T>> && !std::is_arithmetic_v<std::decay_t<T>> && !std::is_enum_v<std::decay_t<T>> && !is_optional_v<std::decay_t<T>> && !is_ref_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !std::is_same_v<std::decay_t<T>, std::string> && !__is_base_of(_DotTag, std::decay_t<T>)) friend bool operator!=(const _A&, const T&) { return true; }
    template <typename T, typename _A> requires (std::is_same_v<std::decay_t<_A>, Any> && !std::is_base_of_v<Any, std::decay_t<T>> && !std::is_arithmetic_v<std::decay_t<T>> && !std::is_enum_v<std::decay_t<T>> && !is_optional_v<std::decay_t<T>> && !is_ref_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !std::is_same_v<std::decay_t<T>, std::string> && !__is_base_of(_DotTag, std::decay_t<T>)) friend bool operator!=(const T&, const _A&) { return true; }
    friend bool operator==(const Any& a, const std::string& b) { return a._any_tag == 3 && a._any_str == b; }
    friend bool operator==(const std::string& a, const Any& b) { return b == a; }
    friend bool operator!=(const Any& a, const std::string& b) { return !(a == b); }
    friend bool operator!=(const std::string& a, const Any& b) { return !(b == a); }
    template <typename T> Any operator+(const T&) const { return Any{}; }
    friend double operator+(const Any&, const Any&) { return 0.0; }
    friend double operator-(const Any&, const Any&) { return 0.0; }
    friend double operator*(const Any&, const Any&) { return 0.0; }
    friend double operator/(const Any&, const Any&) { return 0.0; }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator+(T a, const Any&) { return static_cast<double>(a); }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator-(const Any&, T b) { return -static_cast<double>(b); }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator-(T a, const Any&) { return static_cast<double>(a); }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator*(const Any&, T) { return 0.0; }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator*(T, const Any&) { return 0.0; }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator/(const Any&, T) { return 0.0; }
    template <typename T> requires std::is_arithmetic_v<T> friend double operator/(T, const Any&) { return 0.0; }
    template <typename T> requires std::is_integral_v<T> friend std::int64_t operator%(const Any&, T) { return 0; }
    friend std::string operator+(const std::string& s, const Any&) { return s; }
    friend std::string operator+(const Any&, const std::string& s) { return s; }
    friend std::string operator+(const Any&, const char* s) { return s ? std::string(s) : std::string(); }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator<(const Any&, T) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator<(T, const Any&) { return false; }
    friend double hypot(const Any& a, const Any& b) { return std::hypot(static_cast<double>(a), static_cast<double>(b)); }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator<=(const Any&, T) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator<=(T, const Any&) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator>(const Any&, T) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator>(T, const Any&) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator>=(const Any&, T) { return false; }
    template <typename T> requires std::is_arithmetic_v<T> friend bool operator>=(T, const Any&) { return false; }
    template <typename... Args> Any operator()(Args&&...) const { return Any{}; }
    bool operator!() const { return !static_cast<bool>(*this); }
    Any operator-() const { return Any{}; }
    template <typename K> Any operator[](const K&) const { return Any{}; }
    template <typename K, typename D> Any operator[](const K&, const D&) const { return Any{}; }
    template <typename... Args> bool contains(Args&&...) const { return false; }
    template <typename... Args> bool starts_with(Args&&...) const { return false; }
    template <typename... Args> bool ends_with(Args&&...) const { return false; }
    template <typename... Args> Array<Any> matches(Args&&...) const { return {}; }
    template <typename... Args> std::optional<Any> firstMatch(Args&&...) const { return std::nullopt; }
    template <typename... Args> std::int64_t numberOfMatches(Args&&...) const { return 0; }
    struct _AnyNSR { std::size_t location = 0; std::size_t length = 0; };
    template <typename... Args> _AnyNSR range(Args&&...) const { return {}; }
    template <typename... Args> void close(Args&&...) const {}
    template <typename... Args> void enter(Args&&...) const {}
    template <typename... Args> void leave(Args&&...) const {}
    template <typename... Args> void notify(Args&&...) const {}
    template <typename... Args> void log(Args&&...) const {}
    template <typename U> void append(U&&) const {}
    template <typename... Args> Any insert(Args&&...) const { return Any{}; }
    template <typename... Args> Any remove(Args&&...) const { return Any{}; }
    template <typename... Args> Any removeValue(Args&&...) const { return Any{}; }
    template <typename... Args> void removeAll(Args&&...) const {}
    template <typename... Args> Any updateValue(Args&&...) const { return Any{}; }
    template <typename... Args> Any object(Args&&...) const { return Any{}; }
    template <typename... Args> void setObject(Args&&...) const {}
    template <typename... Args> void set(Args&&...) const {}
    template <typename... Args> Any init(Args&&...) const { return Any{}; }
    template <typename... Args> void removeObject(Args&&...) const {}
    template <typename... Args> Any filter(Args&&...) const { return Any{}; }
    template <typename... Args> Any map(Args&&...) const { return Any{}; }
    template <typename... Args> Any compactMap(Args&&...) const { return Any{}; }
    Any asTimingFunction() const { return {}; }
    bool operator==(const std::string&) const { return false; }
    bool operator!=(const std::string&) const { return true; }
    Any controller(auto&&...) const { return {}; }
    Any present(auto&&...) const { return {}; }
    Any phase(auto&&...) const { return {}; }
    int disposition = 0;
    static Any animationInterpolator() { return {}; }
    static Any interpolator() { return {}; }
    int pickerValueMapping = 0;
    int emojiFile = 0;
    void* destinationView = nullptr;
    bool destinationIsAvatar = false;
    Any position(auto&&...) const { return {}; }
    Any dismiss(auto&&...) const { return {}; }
    struct _PTCFn { template <typename... _A> int operator()(_A&&...) const { return 0; } } pickerTextColor{};
    bool canEnableBackup = false;
    bool backupEnabled = false;
    template <typename... Args> void encode(Args&&...) const {}
    template <typename... Args> void encodeIfPresent(Args&&...) const {}
    template <typename... Args> Any decode(Args&&...) const { return Any{}; }
    template <typename... Args> std::optional<Any> decodeIfPresent(Args&&...) const { return std::nullopt; }
    template <typename... Args> Any nestedContainer(Args&&...) const { return Any{}; }
    void cancel() const {}
    template <typename... Args> void resume(Args&&...) const {}
    void removeAllObjects() const {}
    void removeFromSuperview() const {}
    void reset() const {}
    template <typename... Args> void setFrameOrigin(Args&&...) const {}
    template <typename... Args> void setFrame(Args&&...) const {}
    Any copy() const { return *this; }
    bool isEmpty() const { return true; }
    Any takeRetainedValue() const { return *this; }
    Any takeUnretainedValue() const { return *this; }
    template <typename... Args> std::string stringByReplacingMatches(Args&&...) const { return ""; }
    Array<std::pair<std::int64_t, Any>> enumerated() const { return {}; }
    template <typename F> auto withLock(F&& f) const {
        Any dummy{};
        return f(dummy);
    }
    Array<Any> features{};
    const Any* begin() const { return nullptr; }
    const Any* end() const { return nullptr; }
    template <typename T> void add(const T&) const {}
    template <typename... _A> static Any decodeArray(_A&&...) { return Any{}; }
    bool operator==(const Any& o) const {
        if (_any_tag != o._any_tag) return false;
        if (_any_tag == 1) return _any_int == o._any_int;
        if (_any_tag == 2) return _any_flt == o._any_flt;
        if (_any_tag == 3) return _any_str == o._any_str;
        return true;
    }
    bool operator!=(const Any& o) const { return !(*this == o); }
    bool operator==(std::nullopt_t) const { return _any_tag == 0; }
    bool operator!=(std::nullopt_t) const { return _any_tag != 0; }
    friend bool operator==(std::nullopt_t, const Any& a) { return a._any_tag == 0; }
    friend bool operator!=(std::nullopt_t, const Any& a) { return a._any_tag != 0; }
    template <typename I> requires (std::is_integral_v<I> || std::is_floating_point_v<I> || std::is_enum_v<I>)
    friend bool operator==(const Any& a, I b) {
        if constexpr (std::is_integral_v<I> || std::is_enum_v<I>) return a._any_tag == 1 && a._any_int == static_cast<std::int64_t>(b);
        else return (a._any_tag == 2 && a._any_flt == static_cast<double>(b)) ||
                    (a._any_tag == 1 && static_cast<double>(a._any_int) == static_cast<double>(b));
    }
    template <typename I> requires (std::is_integral_v<I> || std::is_floating_point_v<I> || std::is_enum_v<I>)
    friend bool operator!=(const Any& a, I b) { return !(a == b); }
    template <typename I> requires (std::is_integral_v<I> || std::is_floating_point_v<I> || std::is_enum_v<I>)
    friend bool operator==(I a, const Any& b) { return b == a; }
    template <typename I> requires (std::is_integral_v<I> || std::is_floating_point_v<I> || std::is_enum_v<I>)
    friend bool operator!=(I a, const Any& b) { return !(b == a); }
    template <typename T> bool operator<(const T&) const { return false; }
    template <typename T> bool operator<=(const T&) const { return true; }
    template <typename T> bool operator>(const T&) const { return false; }
    template <typename T> bool operator>=(const T&) const { return true; }
};
inline std::optional<std::string> first_elem(const std::string& s) {
    if (s.empty()) return std::nullopt;
    return std::string(1, s.front());
}
template <typename C>
    requires (!std::is_same_v<std::decay_t<C>, std::string>)
inline decltype(auto) first_elem(const C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, Any>) return std::optional<Any>(std::nullopt);
    else if constexpr (requires { c.first(); }) return c.first();
    else if constexpr (requires { c.first; }) return (c.first);
    else if constexpr (requires { c.items.front(); }) {
        using El = std::decay_t<decltype(c.items.front())>;
        return c.items.empty() ? std::optional<El>(std::nullopt) : std::optional<El>(c.items.front());
    } else if constexpr (requires { c.items.begin(); }) {
        using El = std::decay_t<decltype(*c.items.begin())>;
        return c.items.empty() ? std::optional<El>(std::nullopt) : std::optional<El>(*c.items.begin());
    } else return std::optional<Any>(std::nullopt);
}

struct FileHandle {
    int fileDescriptor = -1;
    mutable Any readabilityHandler{};
    FileHandle() = default;
    explicit FileHandle(int fd) : fileDescriptor(fd) {}
    FileHandle(int fd, bool) : fileDescriptor(fd) {}
    template <typename T> FileHandle(const T&) : fileDescriptor(-1) {}
    static const FileHandle standardOutput;
    static const FileHandle standardError;
    static const FileHandle standardInput;
    static const FileHandle nullDevice;
    const FileHandle& operator()() const { return *this; }
    void write(const Data&) const {}
    template <typename T> void write(const T&) const {}
    std::uint64_t seekToEnd() const { return 0; }
    std::uint64_t seekToEndOfFile() const { return 0; }
    void seek(std::uint64_t) const {}
    void closeFile() const {}
    void close() const {}
    Data readDataToEndOfFile() const { return Data{}; }
    std::optional<Data> readToEnd() const { return Data{}; }
    Data readData(std::size_t) const { return Data{}; }
    std::optional<Data> read(std::size_t) const { return Data{}; }
};
inline const FileHandle FileHandle::standardOutput{1};
inline const FileHandle FileHandle::standardError{2};
inline const FileHandle FileHandle::standardInput{0};
inline const FileHandle FileHandle::nullDevice{-1};

struct NSLock {
    void lock() const {}
    void unlock() const {}
    template <typename F> auto withLock(F&& f) const { return f(); }
};
struct CharacterSet {
    int kind = 0;
    inline static const CharacterSet decimalDigits{1};
    inline static const CharacterSet whitespaces{2};
    inline static const CharacterSet whitespacesAndNewlines{3};
    inline static const CharacterSet alphanumerics{4};
    inline static const CharacterSet newlines{5};
    inline static const CharacterSet letters{6};
    inline static const CharacterSet punctuationCharacters{7};
    inline static const CharacterSet controlCharacters{8};
    inline static const CharacterSet illegalCharacters{9};
    template <typename... A> void remove(A&&...) {}
    template <typename... A> void remove(A&&...) const {}
    inline static const CharacterSet urlQueryAllowed{10};
    inline static const CharacterSet urlHostAllowed{11};
    inline static const CharacterSet urlPathAllowed{12};
    inline static const CharacterSet urlFragmentAllowed{13};
    inline static const CharacterSet urlUserAllowed{14};
    inline static const CharacterSet urlPasswordAllowed{15};
    inline static const CharacterSet uppercaseLetters{16};
    inline static const CharacterSet lowercaseLetters{17};
    inline static const CharacterSet capitalizedLetters{18};
    inline static const CharacterSet symbols{19};
    inline static const CharacterSet decomposables{20};
    inline static const CharacterSet nonBaseCharacters{21};
    inline static const CharacterSet urlPathAllowed{12};
    inline static const CharacterSet urlFragmentAllowed{13};
    CharacterSet() = default;
    explicit CharacterSet(int k) : kind(k) {}
    explicit CharacterSet(const std::string&) : kind(0) {}
    template <typename _R>
        requires requires(const _R& r) { r.lowerBound; r.upperBound; }
    explicit CharacterSet(const _R&) : kind(0) {}
    CharacterSet inverted() const { return CharacterSet{kind}; }
    CharacterSet union_(const CharacterSet&) const { return *this; }
    void formUnion(const CharacterSet&) {}
    bool contains(char c) const {
        if (kind == 1) return c >= '0' && c <= '9';
        if (kind == 2) return c == ' ' || c == '\t';
        if (kind == 3) return c == ' ' || c == '\t' || c == '\n' || c == '\r';
        if (kind == 5) return c == '\n' || c == '\r';
        return std::isalnum(static_cast<unsigned char>(c)) != 0;
    }
    bool contains(const std::string& s) const { return !s.empty() && contains(s[0]); }
    template <typename U>
    bool contains(const U& u) const requires requires { u.value; } { return contains(static_cast<char>(u.value)); }
};
struct DispatchQoS {
    int level = 0;
    operator int() const { return level; }
    inline static const DispatchQoS userInteractive{0};
    inline static const DispatchQoS userInitiated{1};
    inline static const DispatchQoS default_{2};
    inline static const DispatchQoS utility{3};
    inline static const DispatchQoS background{4};
};
struct DispatchQueue {
    std::string label;
    static DispatchQueue main;
    DispatchQueue() = default;
    explicit DispatchQueue(std::string l) : label(std::move(l)) {}
    template <typename... A> explicit DispatchQueue(std::string l, A&&...) : label(std::move(l)) {}
    static DispatchQueue global(DispatchQoS = DispatchQoS::default_) { return DispatchQueue{"global"}; }
    template <typename _Q> requires std::is_integral_v<_Q> static DispatchQueue global(_Q) { return DispatchQueue{"global"}; }
    template <typename F> void async(F&& f) const {
        static int depth = 0;
        if (depth >= 8) return;
        ++depth;
        struct Guard { ~Guard() { --depth; } } g;
        f();
    }
    template <typename G, typename F> void async(const G&, F&& f) const { async(std::forward<F>(f)); }
    template <typename G, typename Q, typename F> void async(const G&, const Q&, F&& f) const { async(std::forward<F>(f)); }
    template <typename G, typename Q, typename FL, typename F> void async(const G&, const Q&, const FL&, F&& f) const { async(std::forward<F>(f)); }
    template <typename T, typename F> void asyncAfter(const T&, F&&) const {}
    template <typename F> auto sync(F&& f) const -> decltype(f()) { return f(); }
    template <typename F> static void concurrentPerform(std::int64_t iterations, F&& f) {
        for (std::int64_t i = 0; i < iterations; ++i) f(i);
    }
    template <typename K, typename V> void setSpecific(const K&, const V&) const {}
    template <typename K> static Any getSpecific(const K&) { return {}; }
};
inline DispatchQueue DispatchQueue::main{"main"};
inline std::optional<Data> str_to_data(const std::string& s) {
    Data d;
    d.bytes.assign(reinterpret_cast<const std::uint8_t*>(s.data()),
                   reinterpret_cast<const std::uint8_t*>(s.data()) + s.size());
    return d;
}
template <typename _S>
requires (!__is_same(_S, std::string))
inline std::optional<Data> str_to_data(const _S& s) {
    if constexpr (__is_same(_S, Any)) return std::nullopt;
    else if constexpr (is_optional_v<_S>) return s ? str_to_data(*s) : std::nullopt;
    else if constexpr (__is_convertible(_S, std::string)) return str_to_data(static_cast<std::string>(s));
    else return std::nullopt;
}
struct OperationQueue {
    mutable std::string name;
    mutable int qualityOfService = 0;
    mutable std::int64_t maxConcurrentOperationCount = 1;
    static OperationQueue main() { return {}; }
    void addOperation(const std::function<void()>& f) const { if (f) f(); }
    void waitUntilAllOperationsAreFinished() const {}
};
struct DispatchTime {
    std::uint64_t uptimeNanoseconds = 0;
    static DispatchTime now() {
        return DispatchTime{static_cast<std::uint64_t>(std::time(nullptr)) * 1000000000ULL};
    }
    DispatchTime operator+(double) const { return *this; }
    DispatchTime operator+(const Any&) const { return *this; }
    template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
    DispatchTime operator+(const _D&) const { return *this; }
    bool operator<(const DispatchTime& o) const { return uptimeNanoseconds < o.uptimeNanoseconds; }
    bool operator<=(const DispatchTime& o) const { return uptimeNanoseconds <= o.uptimeNanoseconds; }
    bool operator>(const DispatchTime& o) const { return uptimeNanoseconds > o.uptimeNanoseconds; }
    bool operator>=(const DispatchTime& o) const { return uptimeNanoseconds >= o.uptimeNanoseconds; }
    bool operator==(const DispatchTime& o) const { return uptimeNanoseconds == o.uptimeNanoseconds; }
    bool operator!=(const DispatchTime& o) const { return uptimeNanoseconds != o.uptimeNanoseconds; }
};
inline DispatchTime now() { return DispatchTime::now(); }
struct DispatchTimeoutResult {
    int code = 0;
    bool operator==(int o) const { return code == o; }
    bool operator!=(int o) const { return code != o; }
    template <typename T> bool operator==(const T&) const { return false; }
    template <typename T> bool operator!=(const T&) const { return true; }
};
struct DispatchGroup {
    void enter() const {}
    void leave() const {}
    DispatchTimeoutResult wait() const { return DispatchTimeoutResult{0}; }
    DispatchTimeoutResult wait(DispatchTime) const { return DispatchTimeoutResult{0}; }
    template <typename... A> void notify(A&&...) const {}
};
inline constexpr int timedOut = 1;
struct UnicodeScalar {
    std::uint32_t value = 0;
    UnicodeScalar() = default;
    template <typename _I> requires (std::is_integral_v<_I> && !std::is_same_v<_I, bool>)
    UnicodeScalar(_I v) : value(static_cast<std::uint32_t>(static_cast<std::make_unsigned_t<_I>>(v))) {}
    explicit UnicodeScalar(double v) : value(static_cast<std::uint32_t>(v)) {}
    template <typename _T> explicit UnicodeScalar(const std::optional<_T>& o) : value(o.has_value() ? static_cast<std::uint32_t>(*o) : 0) {}
    UnicodeScalar(const char* s) : value((s && s[0]) ? static_cast<unsigned char>(s[0]) : 0) {}
    UnicodeScalar(const std::string& s) : value(s.empty() ? 0 : static_cast<unsigned char>(s[0])) {}
    template <typename _R> requires requires(const _R& r) { r.lowerBound; }
    UnicodeScalar(const _R& r) : value(static_cast<unsigned char>(r.lowerBound)) {}
    explicit operator char() const { return static_cast<char>(value); }
    operator std::uint32_t() const { return value; }
    bool isDigit() const { return value >= '0' && value <= '9'; }
    bool isHexDigit() const { return isDigit() || (value >= 'a' && value <= 'f') || (value >= 'A' && value <= 'F'); }
    static const UnicodeScalar VariationSelector;
    bool isLinebreak() const { return value == '\n' || value == '\r' || value == 0x000B || value == 0x000C; }
    bool isSpace() const {
        return value == 0x0009 || value == 0x0011 || value == 0x0012 || value == 0x0020 ||
               value == 0x0085 || value == 0x00A0 || value == 0x1680 ||
               (value >= 0x2000 && value <= 0x200A) ||
               value == 0x2028 || value == 0x2029 || value == 0x202F || value == 0x205F || value == 0x3000;
    }
    bool isSpaceOrLinebreak() const { return isSpace() || isLinebreak(); }
    bool operator==(UnicodeScalar o) const { return value == o.value; }
    bool operator==(char c) const { return value == static_cast<unsigned char>(c); }
    friend bool operator==(char c, UnicodeScalar u) { return u.value == static_cast<unsigned char>(c); }
    friend bool operator!=(char c, UnicodeScalar u) { return u.value != static_cast<unsigned char>(c); }
    bool operator==(const std::string& s) const { return s.size() == 1 && static_cast<unsigned char>(s[0]) == value; }
    bool operator!=(UnicodeScalar o) const { return value != o.value; }
    bool operator!=(char c) const { return value != static_cast<unsigned char>(c); }
    bool operator!=(const std::string& s) const { return !(*this == s); }
    struct Properties {
        struct GeneralCategory {
            int rawValue = 0;
            constexpr GeneralCategory() = default;
            constexpr GeneralCategory(int v) : rawValue(v) {}
            bool operator==(const GeneralCategory& o) const { return rawValue == o.rawValue; }
            bool operator!=(const GeneralCategory& o) const { return rawValue != o.rawValue; }
            template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
            bool operator==(const _D&) const { return false; }
            template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
            bool operator!=(const _D&) const { return true; }
        };
        bool isEmoji = false;
        bool isEmojiPresentation = false;
        bool isDefaultIgnorableCodePoint = false;
        bool isWhitespace = false;
        bool isAlphabetic = false;
        bool isUppercase = false;
        bool isLowercase = false;
        std::string name{};
        GeneralCategory generalCategory{};
    };
    Properties properties() const { return {}; }
    bool operator<(UnicodeScalar o) const { return value < o.value; }
};
inline const UnicodeScalar UnicodeScalar::VariationSelector{0xFE0F};
template <typename T>
inline Array<Array<T>> token_lines(const Array<T>& arr) {
    Array<Array<T>> res;
    Array<T> cur;
    for (const auto& tok : arr.items) {
        cur.items.push_back(tok);
        if constexpr (requires { tok.isLinebreak(); }) {
            if (tok.isLinebreak()) {
                res.items.push_back(std::move(cur));
                cur.items.clear();
            }
        }
    }
    if (!cur.items.empty()) res.items.push_back(std::move(cur));
    return res;
}
inline double CFAbsoluteTimeGetCurrent() {
    return static_cast<double>(std::time(nullptr));
}

struct DispatchSourceFileSystemObject {
    void cancel() const {}
    void resume() const {}
};

template <typename T = Any>
struct Mutex {
    mutable T value{};
    Mutex() = default;
    explicit Mutex(T v) : value(std::move(v)) {}
    template <typename F>
    auto withLock(F&& f) const { return f(value); }
};

template <typename Success = void, typename Failure = AnyError>
struct Task {
    Task() = default;
    template <typename F> explicit Task(F&&) {}
    template <typename... A> explicit Task(A&&...) {}
    Success value() const {
        if constexpr (!std::is_void_v<Success>) return Success{};
    }
    void cancel() const {}
    static constexpr bool isCancelled = false;
    static void sleep(Duration) {}
    static void sleep(std::uint64_t) {}
    static void yield() {}
    static void checkCancellation() {}
    template <typename F> requires std::is_invocable_v<F>
    static auto detached(F&& f) { return Task<std::invoke_result_t<F>>(std::forward<F>(f)); }
    template <typename P, typename F> requires std::is_invocable_v<F>
    static auto detached(P&&, F&& f) { return Task<std::invoke_result_t<F>>(std::forward<F>(f)); }
    template <typename... A> requires (sizeof...(A) == 0 || sizeof...(A) > 2)
    static Task detached(A&&...) { return {}; }
};
template <typename F> requires std::is_invocable_v<F>
Task(F&&) -> Task<std::invoke_result_t<F>>;

template <typename T = void>
struct AsyncStream {
    struct Continuation {
        using _is_async_stream_continuation = void;
        Continuation() = default;
        template <typename _C> requires (!std::is_same_v<std::decay_t<_C>, Continuation> && requires { typename std::decay_t<_C>::_is_async_stream_continuation; })
        Continuation(const _C&) {}
        void yield() const {}
        template <typename U> void yield(const U&) const {}
        void finish() const {}
    };
    AsyncStream() = default;
    template <typename U> requires (!std::is_same_v<U, T>)
    AsyncStream(const AsyncStream<U>&) {}
    template <typename F> requires (!requires(const F& f) { typename std::decay_t<F>::Continuation; })
    explicit AsyncStream(F&&) {}
    static std::pair<AsyncStream<T>, Continuation> makeStream() { return {}; }
};

struct ObjectIdentifier {
    std::uintptr_t value = 0;
    ObjectIdentifier() = default;
    explicit ObjectIdentifier(const void* p) : value(reinterpret_cast<std::uintptr_t>(p)) {}
    template <typename T>
        requires (!std::is_pointer_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, ObjectIdentifier>)
    explicit ObjectIdentifier(const T& x) : value(reinterpret_cast<std::uintptr_t>(&x)) {}
    bool operator==(const ObjectIdentifier& o) const { return value == o.value; }
    bool operator<(const ObjectIdentifier& o) const { return value < o.value; }
    std::string debugDescription() const { return "ObjectIdentifier"; }
};

struct CodingUserInfoKey {
    std::string rawValue;
    CodingUserInfoKey() = default;
    explicit CodingUserInfoKey(std::string r) : rawValue(std::move(r)) {}
    bool operator==(const CodingUserInfoKey& o) const { return rawValue == o.rawValue; }
    bool operator<(const CodingUserInfoKey& o) const { return rawValue < o.rawValue; }
};

struct JSONEncoder {
    struct OutputFormatting {
        int rawValue = 0;
        constexpr OutputFormatting() = default;
        constexpr OutputFormatting(int v) : rawValue(v) {}
        template <typename A> OutputFormatting(const Array<A>&) : rawValue(0) {}
        template <typename X> requires (!std::is_same_v<std::decay_t<X>, OutputFormatting> && !std::is_integral_v<std::decay_t<X>>) OutputFormatting(const X&) : rawValue(0) {}
        void insert(const OutputFormatting& o) { rawValue |= o.rawValue; }
        static const OutputFormatting prettyPrinted;
        static const OutputFormatting sortedKeys;
        static const OutputFormatting withoutEscapingSlashes;
    };
    mutable OutputFormatting outputFormatting{};
    enum class DateEncodingStrategy { deferredToDate, secondsSince1970, millisecondsSince1970, iso8601 };
    mutable DateEncodingStrategy dateEncodingStrategy = DateEncodingStrategy::deferredToDate;
    template <typename T> Data encode(const T&) const { return Data{}; }
};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::prettyPrinted{1};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::sortedKeys{2};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::withoutEscapingSlashes{4};
inline constexpr JSONEncoder::OutputFormatting prettyPrinted{1};
inline constexpr JSONEncoder::OutputFormatting sortedKeys{2};
inline constexpr JSONEncoder::OutputFormatting withoutEscapingSlashes{4};

struct JSONDecoder {
    enum class DateDecodingStrategy { deferredToDate, secondsSince1970, millisecondsSince1970, iso8601 };
    mutable DateDecodingStrategy dateDecodingStrategy = DateDecodingStrategy::deferredToDate;
    template <typename T = Any> T decode(const Data&) const { return T{}; }
    template <typename T = Any> T decode(const Any&, const Data&) const { return T{}; }
};

struct FilePermissions {
    std::uint16_t rawValue = 0;
    FilePermissions() = default;
    explicit FilePermissions(std::uint16_t v) : rawValue(v) {}
};

template <typename T>
struct Deque {
    std::vector<T> items;
    void append(const T& v) { items.push_back(v); }
    void append(std::nullopt_t) {}
    template <typename U>
        requires (!std::is_same_v<std::decay_t<U>, T> && !std::is_convertible_v<U, T> &&
                  std::is_constructible_v<T, U> && !requires(const U& s) { s.begin(); s.end(); })
    void append(U&& v) { items.push_back(T(std::forward<U>(v))); }
    template <typename Seq>
        requires (requires(const Seq& s) { s.begin(); s.end(); } &&
                  !std::is_same_v<std::decay_t<Seq>, T> && !std::is_convertible_v<Seq, T>)
    void append(const Seq& s) {
        for (const auto& x : s) items.push_back(static_cast<T>(x));
    }
    void reserveCapacity(std::size_t n) { items.reserve(n); }
    Array suffix(std::size_t k) const {
        if (k >= items.size()) return *this;
        return Array(std::vector<T>(items.end() - static_cast<std::ptrdiff_t>(k), items.end()));
    }
    template <typename R>
    void removeSubrange(const R& r) {
        std::size_t lo = static_cast<std::size_t>(r.lowerBound);
        std::size_t hi = static_cast<std::size_t>(r.upperBound);
        if (lo > items.size()) lo = items.size();
        if (hi > items.size() || hi < lo) hi = items.size();
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(lo),
                    items.begin() + static_cast<std::ptrdiff_t>(hi));
    }
    template <typename Pred>
    bool anySatisfies(Pred&& p) const {
        for (const auto& x : items) if (p(x)) return true;
        return false;
    }
    std::optional<OptT> max() const {
        if (items.empty()) return std::nullopt;
        if constexpr (requires(const T& a, const T& b) { a < b; }) {
            const T* best = &items[0];
            for (std::size_t i = 1; i < items.size(); ++i) if (*best < items[i]) best = &items[i];
            return std::optional<OptT>(*best);
        } else {
            return std::optional<OptT>(items[0]);
        }
    }
    template <typename Pred>
    std::optional<OptT> max(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        const T* best = &items[0];
        for (std::size_t i = 1; i < items.size(); ++i) if (p(*best, items[i])) best = &items[i];
        return std::optional<OptT>(*best);
    }
    std::optional<OptT> min() const {
        if (items.empty()) return std::nullopt;
        if constexpr (requires(const T& a, const T& b) { a < b; }) {
            const T* best = &items[0];
            for (std::size_t i = 1; i < items.size(); ++i) if (items[i] < *best) best = &items[i];
            return std::optional<OptT>(*best);
        } else {
            return std::optional<OptT>(items[0]);
        }
    }
    template <typename Pred>
    std::optional<OptT> min(Pred&& p) const {
        if (items.empty()) return std::nullopt;
        const T* best = &items[0];
        for (std::size_t i = 1; i < items.size(); ++i) if (p(items[i], *best)) best = &items[i];
        return std::optional<OptT>(*best);
    }
    Array dropFirst(std::size_t k = 1) const {
        if (k >= items.size()) return Array{};
        return Array(std::vector<T>(items.begin() + static_cast<std::ptrdiff_t>(k), items.end()));
    }
    std::optional<OptT> popFirst() {
        if (items.empty()) return std::nullopt;
        T v = std::move(items.front());
        items.erase(items.begin());
        return std::optional<OptT>(std::move(v));
    }
    T removeFirst() {
        if (items.empty()) return T{};
        T v = std::move(items.front());
        items.erase(items.begin());
        return v;
    }
    T removeLast() {
        if (items.empty()) return T{};
        T v = std::move(items.back());
        items.pop_back();
        return v;
    }
    std::optional<std::int64_t> lastIndex(const T& v) const {
        for (std::size_t i = items.size(); i > 0; --i) {
            if (items[i - 1] == v) return static_cast<std::int64_t>(i - 1);
        }
        return std::nullopt;
    }
    T remove(std::int64_t idx) {
        if constexpr (!std::is_void_v<T>) {
            if (idx >= 0 && static_cast<std::size_t>(idx) < items.size()) {
                T val = std::move(items[static_cast<std::size_t>(idx)]);
                items.erase(items.begin() + idx);
                return val;
            }
            return T{};
        }
    }
    void removeAll(bool = false) { items.clear(); }
    template <typename F>
    void forEach(F&& f) const {
        for (const auto& x : items) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<F, decltype(x.first), decltype(x.second)>) f(x.first, x.second);
                else if constexpr (std::is_invocable_v<F, const T&>) f(x);
            } else if constexpr (std::is_invocable_v<F, const T&>) f(x);
            else if constexpr (requires { std::tuple_size<T>::value; }) std::apply(f, x);
        }
    }
    std::size_t count() const { return items.size(); }
    bool isEmpty() const { return items.empty(); }
    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
};

#ifndef SWIFTRT_PURE_STDLIB
struct Logger {
    enum class Level { trace, debug, info, notice, warning, error, critical };
    using Metadata = Dict<std::string, std::string>;
    using Message = std::string;
    std::string label;
    Level logLevel = Level::info;
    Logger() = default;
    explicit Logger(std::string l) : label(std::move(l)) {}
    template <typename... Args> void trace(Args&&...) const {}
    template <typename... Args> void debug(Args&&...) const {}
    template <typename... Args> void info(Args&&...) const {}
    template <typename... Args> void notice(Args&&...) const {}
    template <typename... Args> void warning(Args&&...) const {}
    template <typename... Args> void error(Args&&...) const {}
    template <typename... Args> void critical(Args&&...) const {}
};

namespace os {
struct Logger {
    std::string subsystem;
    std::string category;
    Logger() = default;
    Logger(std::string s, std::string c) : subsystem(std::move(s)), category(std::move(c)) {}
    template <typename... Args> void debug(Args&&...) const {}
    template <typename... Args> void info(Args&&...) const {}
    template <typename... Args> void notice(Args&&...) const {}
    template <typename... Args> void error(Args&&...) const {}
    template <typename... Args> void fault(Args&&...) const {}
};
}  // namespace os

struct CommandConfiguration {
    std::string commandName;
    std::string abstract;
    std::string discussion;
    std::string version;
    CommandConfiguration() = default;
    template <typename... Args> explicit CommandConfiguration(Args&&...) {}
};
struct CommandGroup {
    CommandGroup() = default;
    template <typename... Args> explicit CommandGroup(Args&&...) {}
};

struct IPv4Address {
    std::uint32_t value = 0;
    IPv4Address() = default;
    explicit IPv4Address(std::uint32_t v) : value(v) {}
    explicit IPv4Address(const std::string&) {}
};

struct IPAddress {
    std::string value;
    IPAddress() = default;
    explicit IPAddress(std::string v) : value(std::move(v)) {}
};

struct NIOAny {};
struct ChannelHandlerContext {
    struct RemovalToken {};
};
struct Channel {};
struct SocketAddress {};
struct ByteBuffer {};
struct Index {};
struct FSType {};
struct Platform {};
struct CIDRv4 {
    CIDRv4() = default;
    template <typename... Args> explicit CIDRv4(Args&&...) {}
};
struct CIDRv6 {
    CIDRv6() = default;
    template <typename... Args> explicit CIDRv6(Args&&...) {}
};
template <typename Unit = Any>
struct Measurement {
    double value = 0.0;
    Unit unit{};
    Measurement() = default;
    Measurement(double v, Unit u = {}) : value(v), unit(u) {}
    Measurement converted(Unit) const { return *this; }
    static Measurement parse(const std::string&) { return {}; }
};
struct UnitInformationStorage {
    int unit = 0;
    operator std::string() const { return ""; }
    bool operator<(const UnitInformationStorage& o) const { return unit < o.unit; }
    static const UnitInformationStorage bytes, kibibytes, mebibytes, gibibytes, tebibytes, pebibytes, exbibytes;
    static const UnitInformationStorage kilobytes, megabytes, gigabytes, terabytes, petabytes, exabytes;
};
inline const UnitInformationStorage UnitInformationStorage::bytes{0};
inline const UnitInformationStorage UnitInformationStorage::kibibytes{1};
inline const UnitInformationStorage UnitInformationStorage::mebibytes{2};
inline const UnitInformationStorage UnitInformationStorage::gibibytes{3};
inline const UnitInformationStorage UnitInformationStorage::tebibytes{4};
inline const UnitInformationStorage UnitInformationStorage::pebibytes{5};
inline const UnitInformationStorage UnitInformationStorage::exbibytes{6};
inline const UnitInformationStorage UnitInformationStorage::kilobytes{7};
inline const UnitInformationStorage UnitInformationStorage::megabytes{8};
inline const UnitInformationStorage UnitInformationStorage::gigabytes{9};
inline const UnitInformationStorage UnitInformationStorage::terabytes{10};
inline const UnitInformationStorage UnitInformationStorage::petabytes{11};
inline const UnitInformationStorage UnitInformationStorage::exabytes{12};
inline Measurement<UnitInformationStorage> parse(const std::string&) { return {}; }
inline constexpr UnitInformationStorage bytes{};
inline constexpr UnitInformationStorage kibibytes{};
inline constexpr UnitInformationStorage mebibytes{};
inline constexpr UnitInformationStorage gibibytes{};
inline constexpr UnitInformationStorage tebibytes{};
inline constexpr UnitInformationStorage pebibytes{};
inline constexpr UnitInformationStorage exbibytes{};
inline constexpr UnitInformationStorage kilobytes{};
inline constexpr UnitInformationStorage megabytes{};
inline constexpr UnitInformationStorage gigabytes{};
inline constexpr UnitInformationStorage terabytes{};
inline constexpr UnitInformationStorage petabytes{};
inline constexpr UnitInformationStorage exabytes{};
struct RegistryInfo {};
struct VersionInfo {};
struct Kernel {};
struct MethodDescriptor {
    MethodDescriptor() = default;
    template <typename... Args> explicit MethodDescriptor(Args&&...) {}
};
struct XPCMessage {
    XPCMessage() = default;
    template <typename... Args> explicit XPCMessage(Args&&...) {}
    template <typename... Args> void set(Args&&...) const {}
    template <typename... Args> Data dataNoCopy(Args&&...) const { return {}; }
    template <typename... Args> std::optional<std::string> string(Args&&...) const { return std::nullopt; }
};
struct XPCServer {
    struct RouteHandler {};
};
struct XPCServerSession {};
struct XPCClient {
    XPCClient() = default;
    template <typename... Args> explicit XPCClient(Args&&...) {}
    template <typename... Args> XPCMessage send(Args&&...) const { return {}; }
};
struct XPCClientSession {};
struct XPCKeys {
    static const std::string id;
    static const std::string processId;
    static const std::string processConfig;
    static const std::string stdio;
};
inline const std::string XPCKeys::id = "id";
inline const std::string XPCKeys::processId = "processId";
inline const std::string XPCKeys::processConfig = "processConfig";
inline const std::string XPCKeys::stdio = "stdio";
struct POSIXError : AnyError {
    POSIXError() = default;
    template <typename... Args> explicit POSIXError(Args&&...) {}
    template <typename... Args> static POSIXError fromErrno(Args&&...) { return {}; }
};
inline constexpr int containerCreateProcess = 100;
inline constexpr int containerDelete = 101;
inline constexpr int containerStop = 105;
inline constexpr int containerBootstrap = 107;
inline constexpr int forceDelete = 106;
inline constexpr int stopOptions = 108;
inline constexpr int processIdentifier = 102;
inline constexpr int processConfig = 103;
inline constexpr int id = 109;
struct XPCRoute {};
struct InputStream {
    InputStream() = default;
    template <typename... A> InputStream(A&&...) {}
    void open() const {}
    void close() const {}
    std::int64_t read(const Array<std::uint8_t>&, std::int64_t) const { return 0; }
    std::int64_t read(std::uint8_t*, std::int64_t) const { return 0; }
};
struct OutputStream {};
template <typename T = std::uint8_t>
struct UnsafeMutableBufferPointer {
    T* baseAddress = nullptr;
    std::size_t count = 0;
    static UnsafeMutableBufferPointer allocate(std::int64_t n) {
        return {nullptr, static_cast<std::size_t>(n > 0 ? n : 0)};
    }
    void deallocate() const {}
};
template <typename T = std::uint8_t>
struct UnsafeBufferPointer {
    const T* baseAddress = nullptr;
    std::size_t count = 0;
    UnsafeBufferPointer() = default;
    template <typename _N> UnsafeBufferPointer(const T* p, _N c) : baseAddress(p), count(static_cast<std::size_t>(c)) {}
    template <typename _P, typename _N> requires (!__is_same(_P, T)) UnsafeBufferPointer(const _P* p, _N c) : baseAddress(static_cast<const T*>(static_cast<const void*>(p))), count(static_cast<std::size_t>(c)) {}
    template <typename _P, typename _N> UnsafeBufferPointer(const std::optional<_P*>& p, _N c) : baseAddress(p ? reinterpret_cast<const T*>(*p) : nullptr), count(static_cast<std::size_t>(c)) {}
    explicit UnsafeBufferPointer(const std::string& s) requires (std::is_same_v<T, std::uint8_t> || std::is_same_v<T, char>)
        : baseAddress(reinterpret_cast<const T*>(s.data())), count(s.size()) {}
    explicit UnsafeBufferPointer(const Array<T>& a) : baseAddress(a.items.data()), count(a.items.size()) {}
    template <typename _S> requires requires(const _S& s) { s.base; }
    explicit UnsafeBufferPointer(const _S&) {}
    const T* begin() const { return baseAddress; }
    const T* end() const { return baseAddress ? baseAddress + count : nullptr; }
    const T& operator[](std::size_t i) const { return baseAddress[i]; }
    template <typename _Seq>
    std::optional<Range<std::size_t>> firstRange(const _Seq& needle) const {
        if (!baseAddress || count == 0) return std::nullopt;
        std::vector<T> pat;
        if constexpr (requires { needle.bytes; }) { for (auto b : needle.bytes) pat.push_back(static_cast<T>(b)); }
        else if constexpr (requires { needle.items; }) { for (auto b : needle.items) pat.push_back(static_cast<T>(b)); }
        else if constexpr (requires { needle.begin(); needle.end(); }) { for (auto b : needle) pat.push_back(static_cast<T>(b)); }
        if (pat.empty()) return Range<std::size_t>{0, 0};
        if (pat.size() > count) return std::nullopt;
        for (std::size_t i = 0; i + pat.size() <= count; ++i) {
            bool ok = true;
            for (std::size_t j = 0; j < pat.size(); ++j) {
                if (baseAddress[i + j] != pat[j]) { ok = false; break; }
            }
            if (ok) return Range<std::size_t>{i, i + pat.size()};
        }
        return std::nullopt;
    }
};
template <typename _P, typename _N> UnsafeBufferPointer(const _P*, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename _P, typename _N> UnsafeBufferPointer(_P*, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename _P, typename _N> UnsafeBufferPointer(const std::optional<_P*>&, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename T> UnsafeBufferPointer(const Array<T>&) -> UnsafeBufferPointer<T>;
template <typename C> UnsafeBufferPointer(const Slice<C>&) -> UnsafeBufferPointer<std::uint8_t>;
UnsafeBufferPointer(const std::string&) -> UnsafeBufferPointer<std::uint8_t>;
UnsafeBufferPointer(const std::string&) -> UnsafeBufferPointer<std::uint8_t>;
template <typename T = std::uint8_t>
using UnsafeMutablePointer = T*;
template <typename T = std::uint8_t>
using UnsafePointer = const T*;
struct ImagesServiceXPCRoute {};
struct Pipe {
    FileHandle fileHandleForReading{};
    FileHandle fileHandleForWriting{};
};
namespace Foundation {
struct Process {
    mutable URL executableURL{};
    mutable Array<std::string> arguments{};
    mutable FileHandle standardOutput{};
    mutable FileHandle standardError{};
    mutable FileHandle standardInput{};
    void run() const {}
    void launch() const {}
    void waitUntilExit() const {}
    std::int32_t terminationStatus = 0;
};
using URL = swiftrt::URL;
using Data = swiftrt::Data;
using Date = swiftrt::Date;
using UUID = swiftrt::UUID;
using FileManager = swiftrt::FileManager;
using FileHandle = swiftrt::FileHandle;
}  // namespace Foundation
namespace SwiftProtobuf {
struct _NameMap {
    _NameMap() = default;
    template <typename... Args> explicit _NameMap(Args&&...) {}
};
struct UnknownStorage {
    bool operator==(const UnknownStorage&) const { return true; }
    bool operator!=(const UnknownStorage&) const { return false; }
};
}  // namespace SwiftProtobuf
struct AsyncLock {
    struct Context {};
};
struct AsyncSignalHandler {
    template <typename... Args> static int create(Args&&...) { return 0; }
};
struct Content {};
struct Authentication {};
struct ContentStore {};
struct HTTPClient {};
struct HTTP2ClientTransport {
    struct Posix {};
    struct WrappedChannel {};
};
struct LoggingSystem {
    template <typename F> static void bootstrap(F&&) {}
};
struct DateFormatter {
    mutable std::string dateFormat;
    mutable Locale locale;
    mutable std::string timeZone;
    std::string string(const Date&) const { return ""; }
};
struct LocalContentStore {};
struct RemoteContentStoreClient {};
struct SystemPlatform {};
struct Terminal {
    struct Size {
        std::uint16_t width = 80;
        std::uint16_t height = 24;
    };
    Terminal() = default;
    explicit Terminal(int) {}
    void setraw() const {}
    void reset() const {}
};
struct WriteEntry {};
struct ArchiveWriter {};
struct SHA256 {
    struct Digest {};
    void update(const Data&) {}
    Digest finalize() const { return {}; }
};
struct ProgressHandler {};
template <typename T = UInt32>
struct AddressAllocator {};
using xpc_connection_t = void*;
using xpc_endpoint_t = void*;
using xpc_object_t = void*;
using vmnet_network_ref = void*;
struct Interface {};
struct ExitStatus {};
struct Signal {};
struct DecodingError : AnyError {
    struct Context {};
};
struct VirtualMachineManager {};
struct VirtualMachineInstance {};
struct VZVirtualMachine {};
struct ContainerNetworkClient {
    struct NetworkClient {};
};
struct EXT4 {
    struct Formatter {};
    struct JournalConfig {};
};
struct Mount {};
namespace Logging {
using Logger = swiftrt::Logger;
}  // namespace Logging
struct Metadata {};
namespace Containerization {
struct Image {};
struct ImageStore {};
struct LinuxContainer {
    struct Configuration {};
};
struct LinuxProcess {};
struct LinuxProcessConfiguration {};
struct LinuxCapabilities {};
struct Kernel {};
struct Mount {};
struct Platform {};
}  // namespace Containerization
struct Hasher {
    std::int64_t h = 0;
    template <typename T> void combine(const T&) { h = (h * 31) ^ 0x9e3779b9; }
    std::int64_t finalize() const { return h; }
};
struct ContainerizationError : AnyError {
    ContainerizationError() = default;
    template <typename... Args> explicit ContainerizationError(Args&&...) {}
};
template <typename T = void, typename E = AnyError>
struct CheckedContinuation {
    CheckedContinuation() = default;
    template <typename T2, typename E2> CheckedContinuation(const CheckedContinuation<T2, E2>&) {}
    void resume() const {}
    template <typename U> void resume(const U&) const {}
};
inline std::int64_t max(std::int64_t a, int b) { return a > b ? a : b; }
inline std::uint64_t max(std::uint64_t a, int b) {
    return a > static_cast<std::uint64_t>(b) ? a : static_cast<std::uint64_t>(b);
}
template <typename A, typename B>
inline std::common_type_t<A, B> max(A a, B b) {
    using C = std::common_type_t<A, B>;
    return static_cast<C>(a) > static_cast<C>(b) ? static_cast<C>(a) : static_cast<C>(b);
}
template <typename A, typename B>
inline std::common_type_t<A, B> min(A a, B b) {
    using C = std::common_type_t<A, B>;
    return static_cast<C>(a) < static_cast<C>(b) ? static_cast<C>(a) : static_cast<C>(b);
}
struct TaskGroup {
    template <typename F> bool addTaskUnlessCancelled(F&&) const { return true; }
    template <typename F> void addTask(F&&) const {}
    void cancelAll() const {}
    std::optional<std::int32_t> next() const { return 0; }
};
template <typename... Args>
std::int32_t withThrowingTaskGroup(Args&&...) { return 0; }
template <typename T, typename F>
auto withExtendedLifetime(const T& x, F&& body) {
    return body(x);
}
inline constexpr int invalidArgument = 0;
inline constexpr int exists = 1;
inline constexpr int notFound = 2;
inline constexpr int internalError = 3;
inline constexpr int invalidState = 4;
inline constexpr int unauthorized = 401;
inline constexpr int forbidden = 403;
inline constexpr int utf8 = 4;
inline constexpr int whitespacesAndNewlines = 1;
inline constexpr Logger::Level info = Logger::Level::info;
namespace Swift {
using Error = AnyError;
using String = std::string;
using Character = char;
using StaticString = std::string;
using Double = double;
using Float = float;
using Int = std::int64_t;
using UInt64 = std::uint64_t;
template <typename A, typename B>
inline auto min(A a, B b) { return a < b ? a : static_cast<A>(b); }
template <typename A, typename B>
inline auto max(A a, B b) { return a > b ? a : static_cast<A>(b); }
template <typename S = Any, typename F = AnyError>
struct Result {};
}  // namespace Swift
struct MACAddress {
    std::string value;
    MACAddress() = default;
    explicit MACAddress(std::string v) : value(std::move(v)) {}
};
template <typename T = std::string>
struct Set {
    using _is_swiftrt_set = void;
    std::vector<T> items;
    Set() = default;
    Set(std::initializer_list<T> init) : items(init) {}
    explicit Set(const std::optional<T>& o) { if (o.has_value()) items.push_back(*o); }
    template <typename U>
    explicit Set(const std::optional<U>& o) { if (o.has_value()) items.push_back(static_cast<T>(*o)); }
    explicit Set(const Array<T>& a) : items(a.items) {}
    bool contains(const T& v) const {
        return std::find(items.begin(), items.end(), v) != items.end();
    }
    struct InsertResult { bool inserted; T memberAfterInsert; };
    InsertResult insert(const T& v) {
        if (!contains(v)) { items.push_back(v); return {true, v}; }
        return {false, v};
    }
    std::size_t count() const { return items.size(); }
    bool isEmpty() const { return items.empty(); }
    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
};
template <typename T> Set(std::initializer_list<T>) -> Set<T>;
template <typename T> Set(const Array<T>&) -> Set<T>;
struct DaemonPluginType {};
namespace ContainerizationOCI {
struct Descriptor {};
struct Platform {
    static const Platform current;
};
inline const Platform Platform::current{};
struct Mount {};
struct ImageConfig {};
struct Image {};
struct Index {};
struct Manifest {};
}  // namespace ContainerizationOCI
struct Encoder {};
struct Decoder {};
struct CodingKey {};
struct CodingKeys {};
template <typename K = CodingKey>
struct KeyedDecodingContainer {};
struct UnkeyedDecodingContainer {};
struct SingleValueDecodingContainer {};
template <typename K = CodingKey>
struct KeyedEncodingContainer {};
struct UnkeyedEncodingContainer {};
struct SingleValueEncodingContainer {};
struct DetailLevel {};
struct Descriptor {};
struct ConfigKey {};
struct ArrayValue {};
struct Sendable {};
struct Encodable {};
struct Decodable {
    using _has_any_ctor = void;
    Decodable() = default;
    Decodable(const Any&) {}
};
struct Codable {};
struct Equatable {};
struct Hashable {};
struct CustomStringConvertible {};
struct LocalizedError {};
struct Never {
    template <typename T> operator T() const { std::abort(); }
};
struct User {};
struct EventLoopGroup {};
template <typename T = void>
struct EventLoopFuture {};
template <typename T = ByteBuffer>
struct AddressedEnvelope {
    T data{};
    SocketAddress remoteAddress{};
};
template <typename T = ByteBuffer>
struct NIOAsyncChannelOutboundWriter {
    void write(const T&) const {}
};
struct CacheMode {};
struct SyncMode {};
struct OutputMode {};
struct ConfigSnapshotReader {};
namespace GRPCCore {
struct GRPCServer {};
template <typename Transport = Any>
struct GRPCClient {};
struct ServiceDescriptor {
    ServiceDescriptor() = default;
    template <typename... Args> explicit ServiceDescriptor(Args&&...) {}
};
using MethodDescriptor = swiftrt::MethodDescriptor;
}  // namespace GRPCCore
inline constexpr int unary = 0;
inline constexpr int bidirectionalStreaming = 1;
inline constexpr int clientStreaming = 2;
inline constexpr int serverStreaming = 3;
#endif  // SWIFTRT_PURE_STDLIB

struct _VoidVal {};
template <typename _F>
inline auto _capture_void(_F&& _f) {
    if constexpr (std::is_void_v<decltype(_f())>) {
        _f();
        return _VoidVal{};
    } else {
        return _f();
    }
}
template <typename _V>
inline decltype(auto) _return_void(_V&& _v) {
    if constexpr (std::is_same_v<std::decay_t<_V>, _VoidVal>) return;
    else return std::forward<_V>(_v);
}

inline std::optional<std::int64_t> parse_int(const std::string& s) {
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return std::nullopt;
    return static_cast<std::int64_t>(v);
}
template <typename T>
    requires (std::is_arithmetic_v<T> || std::is_enum_v<T> ||
              (std::is_convertible_v<T, std::int64_t> && !std::is_same_v<std::decay_t<T>, std::string>))
inline std::int64_t parse_int(T v) {
    return static_cast<std::int64_t>(v);
}
template <typename T>
    requires (!std::is_arithmetic_v<T> && !std::is_enum_v<T> && !std::is_same_v<std::decay_t<T>, std::string> &&
              requires(const T& x) { x.integerValue(); })
inline std::int64_t parse_int(const T& v) {
    return static_cast<std::int64_t>(v.integerValue());
}
inline std::int64_t parse_int(const void* p) {
    return static_cast<std::int64_t>(reinterpret_cast<std::intptr_t>(p));
}
template <typename Out>
inline std::optional<Out> parse_int_as(const std::string& s) {
    auto r = parse_int(s);
    if (!r.has_value()) return std::nullopt;
    return static_cast<Out>(*r);
}
template <typename Out>
inline std::optional<Out> parse_int_as(const char* s) {
    return s ? parse_int_as<Out>(std::string(s)) : std::nullopt;
}
template <typename Out, typename T>
requires (std::is_arithmetic_v<T> || std::is_enum_v<T> ||
          (std::is_convertible_v<T, std::int64_t> && !std::is_same_v<std::decay_t<T>, std::string>))
inline Out parse_int_as(T v) {
    return static_cast<Out>(v);
}
template <typename Out, typename T>
requires (!std::is_arithmetic_v<T> && !std::is_enum_v<T> && !std::is_convertible_v<T, std::int64_t> &&
          requires(const T& x) { x.id; })
inline Out parse_int_as(const T& v) {
    return static_cast<Out>(v.id);
}
template <typename Out>
inline Out parse_int_as(const void* p) {
    return static_cast<Out>(reinterpret_cast<std::uintptr_t>(p));
}
template <typename Out>
inline Out parse_int_as(const ObjectIdentifier& o) {
    return static_cast<Out>(o.value);
}
template <typename Out, typename _O>
    requires (!std::is_arithmetic_v<std::decay_t<_O>> && !std::is_pointer_v<std::decay_t<_O>> &&
              !std::is_same_v<std::decay_t<_O>, ObjectIdentifier> && requires(const _O& o) { o.value; })
inline Out parse_int_as(const _O& o) {
    return static_cast<Out>(o.value);
}
template <typename Out, typename _T>
inline Out parse_int_as(const std::optional<_T>& o) {
    return o.has_value() ? parse_int_as<Out>(*o) : Out{};
}
struct StringIndex {
    std::size_t idx = 0;
    constexpr StringIndex() = default;
    constexpr StringIndex(std::size_t i) : idx(i) {}
    constexpr StringIndex(std::int64_t i) : idx(static_cast<std::size_t>(i)) {}
    constexpr StringIndex(int i) : idx(static_cast<std::size_t>(i)) {}
    template <typename S> constexpr StringIndex(std::size_t i, const S&) : idx(i) {}
    template <typename S> constexpr StringIndex(std::int64_t i, const S&) : idx(static_cast<std::size_t>(i)) {}
    constexpr operator std::size_t() const { return idx; }
    constexpr operator std::int64_t() const { return static_cast<std::int64_t>(idx); }
};
template <typename F>
inline decltype(auto) with_c_string(const std::string& s, F&& f) {
    return f(s.c_str());
}
template <typename C, typename F>
inline decltype(auto) with_c_string(const C& c, F&& f) {
    if constexpr (requires { c.withCString(f); }) return c.withCString(f);
    else return f(to_string(c).c_str());
}
template <typename F>
inline std::string filter_seq(const std::string& s, F&& f) {
    std::string out;
    for (char ch : s) {
        if (f(ch)) out.push_back(ch);
    }
    return out;
}
template <typename C, typename F>
requires (!std::is_same_v<std::decay_t<C>, std::string>)
inline auto filter_seq(const C& c, F&& f) {
    if constexpr (requires { c.filter(f); }) {
        if constexpr (!std::is_void_v<decltype(c.filter(f))>) {
            return c.filter(f);
        } else if constexpr (requires { c.begin(); c.end(); }) {
            using El = std::decay_t<decltype(*c.begin())>;
            Array<El> out;
            for (const auto& x : c) if (f(x)) out.items.push_back(x);
            return out;
        } else {
            return c;
        }
    } else if constexpr (requires { c.begin(); c.end(); }) {
        if constexpr (requires { f(*c.begin()); }) {
            if constexpr (!std::is_void_v<decltype(f(*c.begin()))>) {
                using El = std::decay_t<decltype(*c.begin())>;
                Array<El> out;
                for (const auto& x : c) if (f(x)) out.items.push_back(x);
                return out;
            } else {
                return c;
            }
        } else {
            return c;
        }
    } else {
        return c;
    }
}
template <typename T, typename B>
inline T ptr_load(const B& b) {
    T out{};
    if constexpr (requires { b.baseAddress; }) {
        if (b.baseAddress) std::memcpy(&out, b.baseAddress, sizeof(T));
    } else if constexpr (std::is_pointer_v<std::decay_t<B>>) {
        if (b) std::memcpy(&out, b, sizeof(T));
    }
    return out;
}
template <typename C, typename F>
inline auto filter(const C& c, F&& f) {
    return filter_seq(c, std::forward<F>(f));
}
inline void** addr_if_val(std::optional<void*>& x) {
    if (!x) x.emplace(nullptr);
    return &*x;
}
inline const char* addr_if_val(const _CStr& s) { return static_cast<const char*>(s); }
inline const char* addr_if_val(const std::string& s) { return s.c_str(); }
template <typename T>
requires (requires(T& t) { t.raw; })
struct _OptObjPtr {
    std::optional<T>* p;
    operator std::optional<T>*() const { return p; }
    operator void**() const { static void* _d = nullptr; return &_d; }
};
template <typename T>
requires (requires(T& t) { t.raw; })
inline _OptObjPtr<T> addr_if_val(std::optional<T>& x) { return {&x}; }
template <typename T>
struct InoutArg {
    T& ref;
    operator T&() const { return ref; }
    operator T*() const { return &ref; }
    operator void*() const { return static_cast<void*>(&ref); }
};
template <typename T>
inline InoutArg<T> inout_arg(T& x) { return InoutArg<T>{x}; }
template <typename T>
inline T** addr_if_val(std::optional<UnsafeMutablePointer<T>>& x) {
    if (!x) x.emplace(nullptr);
    return &x->ptr;
}
template <typename T>
requires (requires(T& t) { t.raw; t.has_value(); })
inline T& addr_if_val(T& x) { return x; }
template <typename T>
requires (requires(const T& t) { t.raw; t.has_value(); })
inline const T& addr_if_val(const T& x) { return x; }
struct _AnyPtr {
    template <typename U> operator U*() const { return nullptr; }
    template <typename U> operator const U*() const { return nullptr; }
};
inline _AnyPtr addr_if_val(Any&) { return {}; }
inline _AnyPtr addr_if_val(const Any&) { return {}; }
template <typename T>
inline auto addr_if_val(T& x) {
    if constexpr (std::is_array_v<std::remove_reference_t<T>>) {
        return &x[0];
    } else if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        using P = std::remove_pointer_t<std::decay_t<T>>;
        if (!x) {
            if constexpr (!std::is_void_v<P> && !std::is_const_v<P>) {
                if constexpr (!std::is_const_v<T>) {
                    x = static_cast<P*>(std::calloc(1, 128));
                } else {
                    static alignas(16) unsigned char _dummy[128] = {};
                    return reinterpret_cast<P*>(_dummy);
                }
            }
        }
        return x;
    } else if constexpr (std::is_same_v<std::decay_t<T>, std::nullptr_t>) return x;
    else if constexpr (is_optional_v<std::decay_t<T>>) {
        if constexpr (std::is_pointer_v<typename std::decay_t<T>::value_type>) return x.value_or(nullptr);
        else if constexpr (requires { x->ptr; }) return x ? x->ptr : nullptr;
        else return &x;
    }
    else if constexpr (std::is_same_v<std::decay_t<T>, ObjCBool>) return &x.boolValue;
    else if constexpr (std::is_same_v<std::decay_t<T>, std::string>) return x.c_str();
    else if constexpr (requires { x.ptr; }) return x.ptr;
    else if constexpr (requires { x.items.data(); }) return x.items.data();
    else if constexpr (requires { x.bytes.data(); }) return x.bytes.data();
    else return &x;
}
template <typename T>
inline auto addr_if_val(const T& x) {
    if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        using P = std::remove_pointer_t<std::decay_t<T>>;
        if (!x) {
            if constexpr (!std::is_void_v<P> && !std::is_const_v<P>) {
                static alignas(16) unsigned char _dummy[128] = {};
                return reinterpret_cast<P*>(_dummy);
            }
        }
        return x;
    } else if constexpr (std::is_same_v<std::decay_t<T>, std::nullptr_t>) return x;
    else if constexpr (is_optional_v<std::decay_t<T>>) {
        if constexpr (std::is_pointer_v<typename std::decay_t<T>::value_type>) return x.value_or(nullptr);
        else if constexpr (requires { x->ptr; }) return x ? x->ptr : nullptr;
        else return &x;
    }
    else if constexpr (std::is_same_v<std::decay_t<T>, ObjCBool>) return &x.boolValue;
    else if constexpr (std::is_same_v<std::decay_t<T>, std::string>) return x.c_str();
    else if constexpr (requires { x.ptr; }) return x.ptr;
    else if constexpr (requires { x.items.data(); }) return x.items.data();
    else if constexpr (requires { x.bytes.data(); }) return x.bytes.data();
    else return &x;
}
inline std::optional<std::string> c_string(const std::string& s) { return s; }
template <typename T>
inline std::optional<std::string> c_string(const T& s) {
    if constexpr (std::is_same_v<std::decay_t<T>, std::string>) return s;
    else return std::string{};
}
template <typename T>
inline auto parse_double(const T& v) {
    if constexpr (std::is_arithmetic_v<std::decay_t<T>> || std::is_enum_v<std::decay_t<T>>) {
        return static_cast<double>(v);
    } else if constexpr (std::is_same_v<std::decay_t<T>, Any>) {
        return 0.0;
    } else if constexpr (std::is_convertible_v<T, std::string>) {
        std::string s = static_cast<std::string>(v);
        if (s.empty()) return std::optional<double>(std::nullopt);
        char* end = nullptr;
        double d = std::strtod(s.c_str(), &end);
        if (end && end != s.c_str() && *end == '\0') return std::optional<double>(d);
        return std::optional<double>(std::nullopt);
    } else if constexpr (requires { v.operator std::optional<std::string>(); }) {
        auto os = static_cast<std::optional<std::string>>(v);
        if (!os.has_value() || os->empty()) return std::optional<double>(std::nullopt);
        char* end = nullptr;
        double d = std::strtod(os->c_str(), &end);
        if (end && end != os->c_str() && *end == '\0') return std::optional<double>(d);
        return std::optional<double>(std::nullopt);
    } else {
        return 0.0;
    }
}
template <typename T>
inline auto parse_float(const T& v) {
    auto r = parse_double(v);
    if constexpr (std::is_same_v<decltype(r), std::optional<double>>) {
        return r.has_value() ? std::optional<float>(static_cast<float>(*r)) : std::optional<float>(std::nullopt);
    } else {
        return static_cast<float>(r);
    }
}
template <typename D, typename K>
inline void erase_key(D& d, const K& k) {
    if constexpr (requires { d.items.erase(k); }) {
        d.items.erase(k);
    } else if constexpr (requires { d.removeObject(k); }) {
        d.removeObject(k);
    } else if constexpr (requires { d.removeValue(k); }) {
        d.removeValue(k);
    }
}
template <typename D, typename K>
inline void erase_key(const D& d, const K& k) {
    if constexpr (requires { d.removeObject(k); }) {
        d.removeObject(k);
    } else if constexpr (requires { d.removeValue(k); }) {
        d.removeValue(k);
    }
}
template <typename T>
struct OverflowResult {
    T partialValue{};
    bool overflow = false;
    operator std::tuple<T, bool>() const { return {partialValue, overflow}; }
    template <typename _Tup> requires requires(_Tup t) { t.partialValue; t.overflow; }
    operator _Tup() const { return _Tup{partialValue, overflow}; }
};
template <typename A, typename B>
inline auto adding_reporting_overflow(A a, B b) {
    using R = decltype(a + b);
    R out{};
    bool ov = __builtin_add_overflow(static_cast<R>(a), static_cast<R>(b), &out);
    return OverflowResult<R>{out, ov};
}
template <typename A, typename B>
inline auto subtracting_reporting_overflow(A a, B b) {
    using R = decltype(a - b);
    R out{};
    bool ov = __builtin_sub_overflow(static_cast<R>(a), static_cast<R>(b), &out);
    return OverflowResult<R>{out, ov};
}
template <typename A, typename B>
inline auto multiplied_reporting_overflow(A a, B b) {
    using R = decltype(a * b);
    R out{};
    bool ov = __builtin_mul_overflow(static_cast<R>(a), static_cast<R>(b), &out);
    return OverflowResult<R>{out, ov};
}
template <typename T, typename U>
inline Array<T> slice_str(const Array<T>& a, const Range<U>& r) {
    Array<T> out;
    std::size_t lo = static_cast<std::size_t>(r.lowerBound > 0 ? r.lowerBound : 0);
    std::size_t hi = static_cast<std::size_t>(r.upperBound > 0 ? r.upperBound : 0);
    if (hi > a.items.size()) hi = a.items.size();
    if (hi > lo) out.items.assign(a.items.begin() + static_cast<std::ptrdiff_t>(lo),
                                  a.items.begin() + static_cast<std::ptrdiff_t>(hi));
    return out;
}
template <typename T>
inline Array<Any> slice_str(const Any&, const Range<T>&) { return {}; }
template <typename R>
inline std::optional<Range<std::size_t>> nsrange_to_opt_range(const R& r, const std::string& s) {
    if constexpr (requires { r.location; r.length; }) {
        if (r.location == static_cast<decltype(r.location)>(-1) || static_cast<std::size_t>(r.location) > s.size()) return std::nullopt;
        std::size_t lo = static_cast<std::size_t>(r.location);
        std::size_t hi = std::min(s.size(), lo + static_cast<std::size_t>(r.length));
        return Range<std::size_t>{lo, hi};
    } else {
        return std::nullopt;
    }
}
inline std::string slice_str(const std::string& s, std::size_t a, std::size_t b) {
    if (a >= s.size() || b <= a) return "";
    return s.substr(a, b - a);
}
template <typename T>
inline std::string slice_str(const std::string& s, const Range<T>& r) {
    return slice_str(s, static_cast<std::size_t>(r.lowerBound), static_cast<std::size_t>(r.upperBound));
}
template <typename T>
inline std::string slice_str(const char* s, const Range<T>& r) {
    return s ? slice_str(std::string(s), static_cast<std::size_t>(r.lowerBound), static_cast<std::size_t>(r.upperBound)) : "";
}
template <typename T>
inline std::string slice_str(const URL::PathProp& p, const Range<T>& r) {
    return slice_str(p.s, r);
}
template <typename S, typename T>
inline Slice<S> slice_str(const Slice<S>& s, const Range<T>&) {
    return s;
}
template <typename P, typename V>
inline void ptr_initialize(P p, const V& v) {
    if constexpr (std::is_pointer_v<std::decay_t<P>>) {
        if (p) *p = static_cast<std::remove_pointer_t<std::decay_t<P>>>(v);
    } else if constexpr (requires { p.initialize(v); }) {
        p.initialize(v);
    }
}
template <typename T, typename U>
requires (!std::is_same_v<T, char> && !std::is_same_v<T, const char>)
inline Array<T> slice_str(const T* p, const Range<U>& r) {
    Array<T> out;
    if (!p) return out;
    std::size_t lo = static_cast<std::size_t>(r.lowerBound);
    std::size_t hi = static_cast<std::size_t>(r.upperBound);
    if (hi > lo) out.items.assign(p + lo, p + hi);
    return out;
}
template <typename C, typename T>
inline auto slice_str(const C& c, const Range<T>& r) {
    if constexpr (requires { c.baseAddress; c.count; }) {
        if constexpr (std::is_void_v<std::remove_pointer_t<std::decay_t<decltype(c.baseAddress)>>>) {
            std::size_t lo = static_cast<std::size_t>(r.lowerBound);
            std::size_t hi = static_cast<std::size_t>(r.upperBound);
            std::size_t lim = static_cast<std::size_t>(c.count > 0 ? c.count : 0);
            if (hi > lim) hi = lim;
            const void* base = c.baseAddress ? static_cast<const void*>(static_cast<const std::uint8_t*>(c.baseAddress) + lo) : nullptr;
            return UnsafeRawBufferPointer{base, static_cast<std::int64_t>(hi > lo ? hi - lo : 0)};
        } else {
            using E = std::decay_t<decltype(*c.baseAddress)>;
            Array<E> out;
            if (!c.baseAddress) return out;
            std::size_t lo = static_cast<std::size_t>(r.lowerBound);
            std::size_t hi = static_cast<std::size_t>(r.upperBound);
            std::size_t lim = static_cast<std::size_t>(c.count > 0 ? c.count : 0);
            if (hi > lim) hi = lim;
            if (hi > lo) out.items.assign(c.baseAddress + lo, c.baseAddress + hi);
            return out;
        }
    } else if constexpr (requires { c[r]; }) {
        return c[r];
    } else if constexpr (requires { c[Range<std::int64_t>{static_cast<std::int64_t>(r.lowerBound), static_cast<std::int64_t>(r.upperBound)}]; }) {
        return c[Range<std::int64_t>{static_cast<std::int64_t>(r.lowerBound), static_cast<std::int64_t>(r.upperBound)}];
    } else if constexpr (requires { c.count(); c[static_cast<std::int64_t>(0)]; }) {
        using E = std::decay_t<decltype(c[static_cast<std::int64_t>(0)])>;
        Array<E> out;
        std::int64_t lo = static_cast<std::int64_t>(r.lowerBound > 0 ? r.lowerBound : 0);
        std::int64_t hi = static_cast<std::int64_t>(r.upperBound > 0 ? r.upperBound : 0);
        std::int64_t n = static_cast<std::int64_t>(c.count());
        if (hi > n) hi = n;
        for (std::int64_t i = lo; i < hi; ++i) out.append(c[i]);
        return out;
    } else {
        return Slice<C>{c};
    }
}
template <typename R>
requires requires(const R& r) { r.location; r.length; }
inline std::string slice_str(const std::string& s, const R& r) {
    std::size_t loc = static_cast<std::size_t>(r.location);
    std::size_t len = static_cast<std::size_t>(r.length);
    if (loc >= s.size()) return "";
    return s.substr(loc, len);
}
template <typename T, typename I>
requires std::is_integral_v<std::decay_t<I>>
inline T slice_str(const Array<T>& a, I i) {
    return a[static_cast<std::size_t>(i)];
}
inline std::string replacing_occurrences(std::string s, const std::string& of, const std::string& with) {
    if (of.empty()) return s;
    std::size_t pos = 0;
    while ((pos = s.find(of, pos)) != std::string::npos) {
        s.replace(pos, of.size(), with);
        pos += with.size();
    }
    return s;
}
inline std::optional<std::string> replacing_occurrences(const std::optional<std::string>& s, const std::string& of, const std::string& with) {
    if (!s.has_value()) return std::nullopt;
    return replacing_occurrences(*s, of, with);
}
template <typename _A, typename _O, typename _W>
requires std::is_same_v<std::decay_t<_A>, Any>
inline std::string replacing_occurrences(const _A&, const _O&, const _W&) { return {}; }
template <typename _S, typename _O, typename _W>
requires (!std::is_same_v<std::decay_t<_S>, std::string> && !std::is_same_v<std::decay_t<_S>, std::optional<std::string>> && !std::is_same_v<std::decay_t<_S>, Any>)
inline std::string replacing_occurrences(const _S&, const _O&, const _W&) { return {}; }
template <typename D, typename K, typename V>
inline void assign_subscript(D& d, const K& k, const std::optional<V>& v) {
    if constexpr (std::is_assignable_v<decltype(d[k]), const std::optional<V>&>) {
        d[k] = v;
    } else {
        if (v.has_value()) d[k] = *v;
        else erase_key(d, k);
    }
}
template <typename D, typename K, typename V>
inline void assign_subscript(D& d, const K& k, const V& v) {
    if constexpr (requires { d[k] = v; }) d[k] = v;
    else if constexpr (std::is_const_v<D> && requires { const_cast<std::remove_const_t<D>&>(d)[k] = v; })
        const_cast<std::remove_const_t<D>&>(d)[k] = v;
}
inline Array<std::size_t> drop_last(const IndicesProp& p, std::size_t k = 1) {
    Array<std::size_t> out;
    if (p.n > k) for (std::size_t i = 0; i < p.n - k; ++i) out.items.push_back(i);
    return out;
}
inline Any drop_last(const Any&, std::size_t = 1) { return Any{}; }
inline std::string drop_last(const std::string& s, std::size_t k = 1) {
    return k >= s.size() ? "" : s.substr(0, s.size() - k);
}
template <typename T>
inline Array<T> drop_last(const Array<T>& a, std::size_t k = 1) {
    if (k >= a.items.size()) return Array<T>{};
    return Array<T>(std::vector<T>(a.items.begin(), a.items.end() - static_cast<std::ptrdiff_t>(k)));
}
inline Array<std::string> split_str(const std::string& s, const std::string& sep) {
    Array<std::string> out;
    if (sep.empty()) { out.items.push_back(s); return out; }
    std::size_t pos = 0, next;
    while ((next = s.find(sep, pos)) != std::string::npos) {
        out.items.push_back(s.substr(pos, next - pos));
        pos = next + sep.size();
    }
    out.items.push_back(s.substr(pos));
    return out;
}
template <typename _O> requires is_optional_v<std::decay_t<_O>>
inline Array<std::string> split_str(const _O& s, const std::string& sep) {
    return s.has_value() ? split_str(*s, sep) : Array<std::string>{};
}
template <typename _S>
inline Array<std::string> split_str(const Any&, const _S&) { return {}; }
inline Array<std::string> split_str(const std::string& s, const CharacterSet& cs) {
    Array<std::string> out;
    std::string cur;
    for (unsigned char c : s) {
        if (cs.contains(c)) {
            out.items.push_back(std::move(cur));
            cur.clear();
        } else {
            cur.push_back(static_cast<char>(c));
        }
    }
    out.items.push_back(std::move(cur));
    return out;
}
template <typename _D>
requires __is_base_of(_DotTag, std::decay_t<_D>)
inline Array<std::string> split_str(const std::string& s, const _D& d) {
    return split_str(s, static_cast<CharacterSet>(d));
}
template <typename CS>
requires (!std::is_same_v<std::decay_t<CS>, std::string> && !std::is_same_v<std::decay_t<CS>, CharacterSet> &&
          requires(const CS& cs) { cs.raw; })
inline Array<std::string> split_str(const std::string& s, const CS&) {
    Array<std::string> out;
    out.items.push_back(s);
    return out;
}
template <typename C>
inline auto last_elem(const C& c) {
    if constexpr (requires { c.items; }) {
        using E = std::decay_t<decltype(c.items.back())>;
        if (c.items.empty()) return std::optional<E>{};
        return std::optional<E>(c.items.back());
    } else if constexpr (requires { c.last(); }) {
        return c.last();
    } else if constexpr (requires { c.end(); c.begin(); }) {
        using E = std::decay_t<decltype(*c.begin())>;
        if (c.begin() == c.end()) return std::optional<E>{};
        auto it = c.begin();
        auto prev = it;
        while (it != c.end()) { prev = it; ++it; }
        return std::optional<E>(*prev);
    } else {
        return std::optional<Any>{};
    }
}
inline std::optional<std::string> last_elem(const std::string& s) {
    return s.empty() ? std::nullopt : std::optional<std::string>(std::string(1, s.back()));
}
template <typename C>
requires (!requires(const C& x) { x.last(); })
inline auto last_elem(const C& c) -> decltype(c.last) { return c.last; }
template <typename C>
requires (requires(const C& x) { x.last(); })
inline auto last_elem(const C& c) { return c.last(); }
template <typename P, typename N>
inline auto ptr_advanced(P p, N n) {
    if constexpr (std::is_pointer_v<std::decay_t<P>>) return p + static_cast<std::ptrdiff_t>(n);
    else if constexpr (requires { p.advanced(n); }) return p.advanced(static_cast<std::ptrdiff_t>(n));
    else return p;
}
struct CGEventFlags {
    std::uint64_t rawValue = 0;
    constexpr CGEventFlags() = default;
    constexpr CGEventFlags(std::uint64_t v) : rawValue(v) {}
    constexpr CGEventFlags(std::int64_t v) : rawValue(static_cast<std::uint64_t>(v)) {}
    constexpr CGEventFlags(int v) : rawValue(static_cast<std::uint64_t>(v)) {}
    template <typename A> CGEventFlags(const Array<A>&) : rawValue(0) {}
    constexpr operator std::uint64_t() const { return rawValue; }
    constexpr bool isEmpty() const { return rawValue == 0; }
    constexpr bool contains(CGEventFlags o) const { return (rawValue & o.rawValue) == o.rawValue; }
    constexpr bool isDisjoint(CGEventFlags o) const { return (rawValue & o.rawValue) == 0; }
    void insert(CGEventFlags o) { rawValue |= o.rawValue; }
    void remove(CGEventFlags o) { rawValue &= ~o.rawValue; }
    constexpr CGEventFlags union_(CGEventFlags o) const { return CGEventFlags{rawValue | o.rawValue}; }
    constexpr CGEventFlags intersection(CGEventFlags o) const { return CGEventFlags{rawValue & o.rawValue}; }
    constexpr CGEventFlags operator|(CGEventFlags o) const { return CGEventFlags{rawValue | o.rawValue}; }
    constexpr CGEventFlags operator&(CGEventFlags o) const { return CGEventFlags{rawValue & o.rawValue}; }
    constexpr bool operator==(const CGEventFlags& o) const { return rawValue == o.rawValue; }
    constexpr bool operator!=(const CGEventFlags& o) const { return rawValue != o.rawValue; }
    template <typename A> bool operator==(const Array<A>& o) const { return *this == CGEventFlags(o); }
    template <typename A> bool operator!=(const Array<A>& o) const { return !(*this == CGEventFlags(o)); }
    inline static constexpr std::uint64_t maskAlphaShift = (1ULL << 16);
    inline static constexpr std::uint64_t maskShift = (1ULL << 17);
    inline static constexpr std::uint64_t maskControl = (1ULL << 18);
    inline static constexpr std::uint64_t maskAlternate = (1ULL << 19);
    inline static constexpr std::uint64_t maskCommand = (1ULL << 20);
    inline static constexpr std::uint64_t maskHelp = (1ULL << 22);
    inline static constexpr std::uint64_t maskSecondaryFn = (1ULL << 23);
    inline static constexpr std::uint64_t maskNumericPad = (1ULL << 21);
    inline static constexpr std::uint64_t maskNonCoalesced = (1ULL << 8);
};
inline std::string read_file_url(const URL& u) {
    FILE* f = std::fopen(u.path.s.c_str(), "rb");
    if (!f) return "";
    std::string s;
    char buf[4096];
    std::size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    std::fclose(f);
    return s;
}
inline std::string drop_first(const std::string& s, std::size_t k = 1) {
    return k >= s.size() ? std::string{} : s.substr(k);
}
template <typename C>
inline auto drop_first(const C& c, std::size_t k = 1) {
    if constexpr (requires { c.dropFirst(k); }) return c.dropFirst(k);
    else return c;
}
template <typename A, typename B>
inline auto swift_mod(A a, B b) {
    if constexpr (std::is_floating_point_v<A> || std::is_floating_point_v<B>) {
        return std::fmod(static_cast<double>(a), static_cast<double>(b));
    } else {
        return a % b;
    }
}
template <typename T, typename... A>
inline T construct_or_default(A&&... a) {
    if constexpr (std::is_constructible_v<T, A...>) return T(std::forward<A>(a)...);
    else return T{};
}
template <typename F>
inline decltype(auto) call_or_val(F&& f) {
    if constexpr (requires { f(); }) return f();
    else return std::forward<F>(f);
}
template <typename C, typename F>
inline auto compact_map(const C& c, F&& f) {
    if constexpr (is_optional_v<std::decay_t<C>>) {
        using El = typename std::decay_t<C>::value_type;
        if constexpr (std::is_invocable_v<F, const El&>) {
            using R = std::decay_t<decltype(f(*c))>;
            if constexpr (is_optional_v<R>) {
                return c.has_value() ? f(*c) : R(std::nullopt);
            } else if constexpr (!std::is_void_v<R>) {
                return c.has_value() ? std::optional<R>(f(*c)) : std::optional<R>(std::nullopt);
            } else {
                if (c.has_value()) f(*c);
            }
        } else {
            return std::optional<Any>(std::nullopt);
        }
    } else if constexpr (requires { c.begin(); c.end(); }) {
        using El = std::decay_t<decltype(*c.begin())>;
        if constexpr (requires { (*c.begin()).first; (*c.begin()).second; }) {
            if constexpr (std::is_invocable_v<F, decltype((*c.begin()).first), decltype((*c.begin()).second)>) {
                using Opt = std::decay_t<decltype(f((*c.begin()).first, (*c.begin()).second))>;
                if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                    using R = std::decay_t<decltype(*f((*c.begin()).first, (*c.begin()).second))>;
                    Array<R> out;
                    for (const auto& x : c) { auto o = f(x.first, x.second); if (o.has_value()) out.items.push_back(*o); }
                    return out;
                } else {
                    return Array<Any>{};
                }
            } else if constexpr (std::is_invocable_v<F, const El&>) {
                using Opt = std::decay_t<decltype(f(*c.begin()))>;
                if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                    using R = std::decay_t<decltype(*f(*c.begin()))>;
                    Array<R> out;
                    for (const auto& x : c) { auto o = f(x); if (o.has_value()) out.items.push_back(*o); }
                    return out;
                } else {
                    return Array<Any>{};
                }
            } else {
                return Array<Any>{};
            }
        } else if constexpr (std::is_invocable_v<F, const El&>) {
            using Opt = std::decay_t<decltype(f(*c.begin()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*f(*c.begin()))>;
                Array<R> out;
                for (const auto& x : c) { auto o = f(x); if (o.has_value()) out.items.push_back(*o); }
                return out;
            } else if constexpr (!std::is_void_v<Opt>) {
                Array<Opt> out;
                for (const auto& x : c) out.items.push_back(f(x));
                return out;
            } else {
                return Array<Any>{};
            }
        } else if constexpr (requires { std::tuple_size<El>::value; }) {
            using Opt = std::decay_t<decltype(std::apply(f, *c.begin()))>;
            if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                using R = std::decay_t<decltype(*std::apply(f, *c.begin()))>;
                Array<R> out;
                for (const auto& x : c) { auto o = std::apply(f, x); if (o.has_value()) out.items.push_back(*o); }
                return out;
            } else {
                return Array<Any>{};
            }
        } else {
            return Array<Any>{};
        }
    } else {
        return Array<Any>{};
    }
}
template <typename C, typename F>
inline auto flat_map(const C& c, F&& f) {
    if constexpr (std::is_same_v<std::decay_t<C>, Any>) {
        if constexpr (std::is_invocable_v<F, const Any&>) {
            using ElemR = std::decay_t<decltype(f(c))>;
            if constexpr (is_optional_v<ElemR>) {
                return ElemR(std::nullopt);
            } else if constexpr (requires { typename ElemR::value_type; } && !std::is_same_v<ElemR, std::string>) {
                return _MapAnyResult<typename ElemR::value_type>{};
            } else if constexpr (!std::is_void_v<ElemR>) {
                return std::optional<ElemR>(std::nullopt);
            } else {
                return Any{};
            }
        } else {
            return Any{};
        }
    } else if constexpr (requires { c.flatMap(f); }) {
        return c.flatMap(std::forward<F>(f));
    } else if constexpr (std::is_same_v<std::decay_t<C>, std::string> && std::is_invocable_v<F, const std::string&>) {
        using R = std::decay_t<decltype(f(c))>;
        if (c.empty()) {
            if constexpr (is_optional_v<R>) return R{std::nullopt};
            else return R{};
        }
        return f(c);
    } else if constexpr (requires { c.items.begin(); c.items.end(); }) {
        using El = std::decay_t<decltype(*c.items.begin())>;
        if constexpr (std::is_invocable_v<F, const El&>) {
            using ElemR = std::decay_t<decltype(f(*c.items.begin()))>;
            if constexpr (requires { typename ElemR::value_type; } && !std::is_same_v<ElemR, std::string>) {
                Array<typename ElemR::value_type> out;
                for (const auto& x : c.items) {
                    auto r = f(x);
                    if constexpr (requires { r.items; }) {
                        for (auto& y : r.items) out.items.push_back(std::move(y));
                    } else if constexpr (requires { r.has_value(); }) {
                        if (r.has_value()) out.items.push_back(std::move(*r));
                    }
                }
                return out;
            } else {
                Array<ElemR> out;
                for (const auto& x : c.items) out.items.push_back(f(x));
                return out;
            }
        } else if constexpr (requires { (*c.begin()).first; (*c.begin()).second; }) {
            if constexpr (std::is_invocable_v<F, decltype((*c.begin()).first), decltype((*c.begin()).second)>) {
                using Opt = std::decay_t<decltype(f((*c.begin()).first, (*c.begin()).second))>;
                if constexpr (requires(Opt o) { o.has_value(); *o; }) {
                    using R = std::decay_t<decltype(*f((*c.begin()).first, (*c.begin()).second))>;
                    Array<R> out;
                    for (const auto& x : c) { auto o = f(x.first, x.second); if (o.has_value()) out.items.push_back(*o); }
                    return out;
                } else {
                    return Array<Any>{};
                }
            } else {
                return Array<Any>{};
            }
        } else if constexpr (requires { std::tuple_size<El>::value; }) {
            using ElemR = std::decay_t<decltype(std::apply(f, *c.items.begin()))>;
            if constexpr (requires { typename ElemR::value_type; } && !std::is_same_v<ElemR, std::string>) {
                Array<typename ElemR::value_type> out;
                for (const auto& x : c.items) {
                    auto r = std::apply(f, x);
                    if constexpr (requires { r.items; }) {
                        for (auto& y : r.items) out.items.push_back(std::move(y));
                    } else if constexpr (requires { r.has_value(); }) {
                        if (r.has_value()) out.items.push_back(std::move(*r));
                    }
                }
                return out;
            } else {
                Array<ElemR> out;
                for (const auto& x : c.items) out.items.push_back(std::apply(f, x));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    } else if constexpr (requires { c.begin(); c.end(); } && !requires { c.raw; } && !is_optional_v<std::decay_t<C>> && !requires { c.has_value(); } && !(std::is_same_v<std::decay_t<C>, Data> && std::is_invocable_v<F, const Data&>)) {
        using ElemR = std::decay_t<decltype(f(*c.begin()))>;
        if constexpr (requires { typename ElemR::value_type; } && !std::is_same_v<ElemR, std::string>) {
            Array<typename ElemR::value_type> out;
            for (const auto& x : c) {
                auto r = f(x);
                if constexpr (requires { r.items; }) {
                    for (auto& y : r.items) out.items.push_back(std::move(y));
                } else if constexpr (requires { r.has_value(); }) {
                    if (r.has_value()) out.items.push_back(std::move(*r));
                }
            }
            return out;
        } else {
            Array<ElemR> out;
            for (const auto& x : c) out.items.push_back(f(x));
            return out;
        }
    } else if constexpr (requires { c.has_value(); }) {
        if constexpr (requires { f(*c); }) {
            if (!c.has_value()) return decltype(f(*c))();
            return f(*c);
        } else if constexpr (requires { std::tuple_size<std::decay_t<decltype(*c)>>::value; }) {
            if (!c.has_value()) return decltype(std::apply(f, *c))();
            return std::apply(f, *c);
        } else {
            return Any{};
        }
    } else {
        return f(c);
    }
}
inline bool is_swift_keyword(const std::string& s) {
    static const std::unordered_set<std::string> kws = {
        "let","var","func","return","if","else","guard","switch","case","default",
        "for","while","repeat","break","continue","fallthrough","do","try","catch","throw",
        "throws","rethrows","async","await","struct","class","enum","protocol","extension",
        "import","typealias","associatedtype","init","deinit","subscript","operator",
        "public","private","fileprivate","internal","open","static","final","override",
        "mutating","nonmutating","lazy","weak","unowned","inout","some","any","where",
        "in","is","as","nil","true","false","self","Self","super","defer","actor","nonisolated",
    };
    return kws.contains(s);
}
inline bool starts_with(const std::string& s, const std::string& pfx) {
    return s.rfind(pfx, 0) == 0;
}
inline bool starts_with(const std::optional<std::string>& s, const std::string& pfx) {
    return s.has_value() && s->rfind(pfx, 0) == 0;
}
inline bool ends_with(const std::string& s, const std::string& sfx) {
    return s.size() >= sfx.size() && s.compare(s.size() - sfx.size(), sfx.size(), sfx) == 0;
}
inline bool starts_with(const void*, const std::string&) { return false; }
inline bool ends_with(const void*, const std::string&) { return false; }
template <typename _S> requires (!std::is_same_v<std::decay_t<_S>, std::string> && !std::is_same_v<std::decay_t<_S>, const void*> && !std::is_same_v<std::decay_t<_S>, void*>)
inline bool ends_with(const _S& s, const std::string& sfx) {
    if constexpr (requires { s.ends_with(sfx); }) return s.ends_with(sfx);
    else return false;
}
inline bool ends_with(const std::optional<std::string>& s, const std::string& sfx) {
    return s.has_value() && ends_with(*s, sfx);
}
template <typename T>
inline bool starts_with(const Array<T>& a, const Array<T>& pfx) {
    if (pfx.items.size() > a.items.size()) return false;
    for (std::size_t i = 0; i < pfx.items.size(); ++i) {
        if (!(a.items[i] == pfx.items[i])) return false;
    }
    return true;
}
template <typename C1, typename C2>
inline bool starts_with(const C1& a, const C2& pfx) {
    if constexpr (requires { a.begin(); a.end(); pfx.begin(); pfx.end(); }) {
        auto ia = a.begin();
        auto ip = pfx.begin();
        for (; ip != pfx.end(); ++ip, ++ia) {
            if (ia == a.end() || !(*ia == *ip)) return false;
        }
        return true;
    } else {
        return false;
    }
}
template <typename Pred>
inline bool str_contains_where(const std::string& s, Pred&& p) {
    for (char c : s) if (p(std::string(1, c))) return true;
    return false;
}
inline void append_elem(std::string& s, char c) { s.push_back(c); }
inline void append_elem(std::string& s, const std::string& o) { s.append(o); }
template <typename T, typename U>
inline void append_elem(Array<T>& a, U&& v) { if constexpr (requires { a.append(std::forward<U>(v)); }) a.append(std::forward<U>(v)); }
template <typename T, typename U>
inline void append_elem(const Array<T>& a, U&& v) { if constexpr (requires { const_cast<Array<T>&>(a).append(std::forward<U>(v)); }) const_cast<Array<T>&>(a).append(std::forward<U>(v)); }
template <typename C, typename U>
inline auto append_elem(C& c, U&& v) {
    auto& mc = const_cast<std::remove_const_t<C>&>(c);
    if constexpr (requires { mc.append(std::forward<U>(v)); }) return mc.append(std::forward<U>(v));
    else if constexpr (requires { mc->append(std::forward<U>(v)); }) return mc->append(std::forward<U>(v));
    else if constexpr (requires { mc.addObject(std::forward<U>(v)); }) return mc.addObject(std::forward<U>(v));
}
inline std::int32_t compare_str(const std::string& a, const std::string& b) {
    int r = a.compare(b);
    return r < 0 ? -1 : (r > 0 ? 1 : 0);
}
template <typename Pred>
inline std::optional<std::size_t> first_index(const std::string& s, Pred&& p) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        if constexpr (std::is_invocable_v<Pred, std::string>) {
            if (p(std::string(1, s[i]))) return i;
        } else if constexpr (std::is_same_v<std::decay_t<Pred>, std::string>) {
            if (!p.empty() && s[i] == p[0]) return i;
        } else {
            if (s[i] == p) return i;
        }
    }
    return std::nullopt;
}
template <typename C, typename Pred>
inline std::optional<std::size_t> last_index(const C& c, Pred&& p) {
    if constexpr (requires { c.size(); }) {
        for (std::size_t i = c.size(); i-- > 0;) {
            if constexpr (std::is_invocable_v<Pred, decltype(c[i])>) {
                if (p(c[i])) return i;
            } else if constexpr (requires { c[i] == p; }) {
                if (c[i] == p) return i;
            }
        }
    }
    return std::nullopt;
}
template <typename C, typename Pred>
inline std::optional<std::size_t> first_index(const C& c, Pred&& p) {
    if constexpr (requires { c.size(); }) {
        for (std::size_t i = 0; i < c.size(); ++i) {
            if constexpr (std::is_invocable_v<Pred, decltype(c[i])>) {
                if (p(c[i])) return i;
            } else {
                if (c[i] == p) return i;
            }
        }
    }
    return std::nullopt;
}
inline std::optional<std::string> readLine(bool strippingNewline = true) {
    char buf[4096];
    if (!std::fgets(buf, sizeof(buf), stdin)) return std::nullopt;
    std::string s(buf);
    if (strippingNewline && !s.empty() && s.back() == '\n') s.pop_back();
    return s;
}
[[noreturn]] inline void fatalError(const std::string& msg = "") {
    std::fprintf(stderr, "fatalError: %s\n", msg.c_str());
    std::abort();
}
[[noreturn]] inline void preconditionFailure(const std::string& msg = "") {
    std::fprintf(stderr, "preconditionFailure: %s\n", msg.c_str());
    std::abort();
}
template <typename... _PA>
[[noreturn]] inline void preconditionFailure(const std::string& msg, const _PA&...) {
    preconditionFailure(msg);
}
template <typename _L, typename _R>
inline bool pattern_match(const _L& l, const _R& r) {
    if constexpr (requires { l.lowerBound; l.upperBound; }) return r >= l.lowerBound && r < l.upperBound;
    else if constexpr (requires { l == r; }) return l == r;
    else return false;
}
inline bool _isDebugAssertConfiguration() { return false; }
inline bool _slowPath(bool x) { return x; }
inline bool _fastPath(bool x) { return x; }
template <std::size_t I, typename T>
inline decltype(auto) tuple_or_index(T&& v) {
    using D = __remove_cvref(T);
    if constexpr (__is_same(D, Any)) {
        return Any{};
    } else if constexpr (__is_base_of(_RefTag, D)) {
        return tuple_or_index<I>(*v);
    } else if constexpr (std::is_array_v<__remove_reference(T)>) {
        return v[I];
    } else if constexpr (requires { v.partialValue; v.overflow; }) {
        if constexpr (I == 0) return v.partialValue;
        else return v.overflow;
    } else if constexpr (requires { v.key; v.value; }) {
        if constexpr (I == 0) return v.key;
        else return v.value;
    } else if constexpr (requires { std::get<I>(std::forward<T>(v)); }) {
        return std::get<I>(std::forward<T>(v));
    } else if constexpr (requires { get<I>(std::forward<T>(v)); }) {
        return get<I>(std::forward<T>(v));
    } else if constexpr (I == 0) {
        return std::forward<T>(v);
    } else {
        return Any{};
    }
}
template <typename... Args>
inline void precondition(bool cond, Args&&...) {
    if (!cond) preconditionFailure("precondition failed");
}
template <typename T>
inline const T& force_unwrap(const std::optional<T>& o) { return *o; }
template <typename T>
inline T& force_unwrap(std::optional<T>& o) { return *o; }
template <typename T>
inline decltype(auto) force_unwrap(T&& v) {
    if constexpr (requires { v.arr; *v; }) return *v;
    else if constexpr (requires { *v; } && !std::is_pointer_v<std::decay_t<T>>) return *v;
    else return std::forward<T>(v);
}
template <typename... Args>
inline Any init(Args&&...) { return Any{}; }
template <typename... Args>
inline Any value(Args&&...) { return Any{}; }
struct OpRange {};
inline constexpr OpRange op_range{};
struct NSString {
    std::string s{};
    std::string expandingTildeInPath{};
    std::string deletingLastPathComponent{};
    bool isAbsolutePath = false;
    NSString() = default;
    NSString(std::string v) : s(std::move(v)), expandingTildeInPath(s), isAbsolutePath(!s.empty() && s[0] == '/') {
        const std::size_t slash = s.find_last_of('/');
        if (slash == std::string::npos) deletingLastPathComponent = "";
        else if (slash == 0) deletingLastPathComponent = "/";
        else deletingLastPathComponent = s.substr(0, slash);
    }
    operator std::string() const { return s; }
    std::string appendingPathComponent(const std::string& comp) const {
        if (s.empty()) return comp;
        if (s.back() == '/') return s + comp;
        return s + "/" + comp;
    }
};
struct NSRegularExpression : Regex {
    using Regex::Regex;
    template <typename T> explicit NSRegularExpression(const std::string& p, const T&) : Regex(p) {}
    explicit NSRegularExpression(const std::string& p, std::initializer_list<int>) : Regex(p) {}
    template <typename... Args> explicit NSRegularExpression(Args&&...) : Regex("") {}
};
template <typename T>
inline T numericCast(T v) { return v; }

}  // namespace swiftrt

inline bool operator==(char c, const std::string& s) { return s.size() == 1 && s[0] == c; }
inline bool operator!=(char c, const std::string& s) { return !(c == s); }
inline bool operator==(const std::string& s, char c) { return c == s; }
inline bool operator!=(const std::string& s, char c) { return !(c == s); }
template <typename T>
inline bool operator==(const std::shared_ptr<T>& p, std::nullopt_t) { return !p; }
template <typename T>
inline bool operator!=(const std::shared_ptr<T>& p, std::nullopt_t) { return static_cast<bool>(p); }
template <typename T>
inline bool operator==(std::nullopt_t, const std::shared_ptr<T>& p) { return !p; }
template <typename T>
inline bool operator!=(std::nullopt_t, const std::shared_ptr<T>& p) { return static_cast<bool>(p); }
struct _TimeVal { std::int32_t seconds = 0; std::int32_t microseconds = 0; };
struct thread_basic_info { _TimeVal user_time{}; _TimeVal system_time{}; };
using thread_act_t = unsigned int;
using mach_msg_type_number_t = unsigned int;
using thread_flavor_t = unsigned int;
inline constexpr int THREAD_BASIC_INFO = 3;
#ifndef KERN_SUCCESS
inline constexpr int KERN_SUCCESS = 0;
#endif
inline thread_act_t pthread_mach_thread_np(pthread_t) { return 0; }
template <typename P>
inline int thread_info(thread_act_t, thread_flavor_t, P, mach_msg_type_number_t&) { return -1; }
struct MemoryLayout {
    struct _SizeProp {
        constexpr operator std::int64_t() const { return 8; }
        constexpr std::int64_t operator()() const { return 8; }
        template <typename U> constexpr std::int64_t operator()(const U&) const { return static_cast<std::int64_t>(sizeof(U)); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator*(N a, _SizeProp) { return a * static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator*(_SizeProp, N a) { return static_cast<N>(8) * a; }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator+(N a, _SizeProp) { return a + static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator+(_SizeProp, N a) { return static_cast<N>(8) + a; }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator-(N a, _SizeProp) { return a - static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator/(_SizeProp, N a) { return static_cast<N>(8) / a; }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator/(N a, _SizeProp) { return a / static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator==(N a, _SizeProp) { return a == static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator==(_SizeProp, N a) { return static_cast<N>(8) == a; }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator!=(N a, _SizeProp) { return a != static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator!=(_SizeProp, N a) { return static_cast<N>(8) != a; }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator<(N a, _SizeProp) { return a < static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr bool operator<(_SizeProp, N a) { return static_cast<N>(8) < a; }
    };
    struct _AlignProp {
        constexpr operator std::int64_t() const { return 8; }
        template <typename U> constexpr std::int64_t operator()(const U&) const { return static_cast<std::int64_t>(alignof(U)); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator*(N a, _AlignProp) { return a * static_cast<N>(8); }
        template <typename N> requires std::is_arithmetic_v<N> friend constexpr auto operator*(_AlignProp, N a) { return static_cast<N>(8) * a; }
    };
    inline static constexpr _SizeProp size{};
    inline static constexpr _SizeProp stride{};
    inline static constexpr _AlignProp alignment{};
    template <typename K> static std::optional<std::int64_t> offset(const K&) { return 0; }
};
template <typename Out, typename In>
inline Out unsafeBitCast(const In& v) {
    Out out{};
    if constexpr (sizeof(Out) <= sizeof(In)) std::memcpy(&out, &v, sizeof(Out));
    else std::memcpy(&out, &v, sizeof(In));
    return out;
}
template <typename In, typename Dummy>
inline auto unsafeBitCast(const In& v, const Dummy&) {
    return v;
}
template <typename T, typename F>
inline auto withUnsafeMutableBytes(T&& v, F&& f) {
    using D = __remove_cvref(T);
    if constexpr (__is_pointer(D)) {
        UnsafeMutableRawBufferPointer buf{const_cast<void*>(static_cast<const void*>(v)), static_cast<std::int64_t>(sizeof(*v))};
        return f(buf);
    } else if constexpr (requires { v.p; }) {
        UnsafeMutableRawBufferPointer buf{const_cast<void*>(static_cast<const void*>(v.p)), 0};
        return f(buf);
    } else {
        UnsafeMutableRawBufferPointer buf{const_cast<void*>(static_cast<const void*>(&v)), static_cast<std::int64_t>(sizeof(D))};
        return f(buf);
    }
}
template <typename T, typename F>
inline auto withUnsafePointer(T* p, F&& f) {
    struct _CPtr {
        const T* p;
        operator const T*() const { return p; }
        const T& operator*() const { return *p; }
        template <typename U, typename Fn>
        auto withMemoryRebound(U, std::int64_t, Fn&& fn) const { return fn(p); }
    };
    return f(_CPtr{p});
}
template <typename T, typename F>
inline auto withUnsafePointer(const T& v, F&& f) {
    struct _CPtr {
        const T* p;
        operator const T*() const { return p; }
        const T& operator*() const { return *p; }
        template <typename U, typename Fn>
        auto withMemoryRebound(U, std::int64_t, Fn&& fn) const { return fn(p); }
    };
    return f(_CPtr{&v});
}
template <typename T>
inline const T& type(const T& x) { return x; }
template <typename A, typename B>
inline auto zip(const A& a, const B& b) {
    using TA = std::decay_t<decltype(*a.begin())>;
    using TB = std::decay_t<decltype(*b.begin())>;
    swiftrt::Array<std::pair<TA, TB>> out;
    auto ia = a.begin();
    auto ib = b.begin();
    while (ia != a.end() && ib != b.end()) {
        out.items.emplace_back(*ia, *ib);
        ++ia;
        ++ib;
    }
    return out;
}
template <typename T, typename F>
inline auto withUnsafeMutablePointer(T&& v, F&& f) {
    using D = __remove_cvref(T);
    if constexpr (__is_pointer(D)) {
        using E = __remove_pointer(D);
        struct _Ptr {
            E* p;
            operator E*() const { return p; }
            operator void*() const { return static_cast<void*>(p); }
            template <typename U, typename Fn>
            auto withMemoryRebound(U, std::int64_t, Fn&& fn) const { return fn(p); }
        };
        return f(_Ptr{v});
    } else {
        struct _Ptr {
            D* p;
            operator D*() const { return p; }
            operator void*() const { return static_cast<void*>(p); }
            template <typename U, typename Fn>
            auto withMemoryRebound(U, std::int64_t, Fn&& fn) const { return fn(p); }
        };
        return f(_Ptr{const_cast<D*>(&v)});
    }
}
using Character = char;
using String = std::string;
using StaticString = std::string;
using Double = double;
using Float = float;
using Int = std::int64_t;
using Int8 = std::int8_t;
using Int16 = std::int16_t;
using Int32 = std::int32_t;
using Int64 = std::int64_t;
using TimeInterval = double;
using UInt = std::size_t;
using UInt8 = std::uint8_t;
using UInt16 = std::uint16_t;
using UInt32 = std::uint32_t;
using UInt64 = std::uint64_t;

#ifdef SWIFTRT_PURE_STDLIB
namespace swiftrt {
template <typename T = void>
struct UnsafeMutablePointer {
    using _has_any_ctor = void;
    T* ptr = nullptr;
    UnsafeMutablePointer() = default;
    UnsafeMutablePointer(const Any&) : ptr(nullptr) {}
    UnsafeMutablePointer(T* p) : ptr(p) {}
    template <typename U = T> requires (!std::is_void_v<U> && !std::is_same_v<std::decay_t<U>, UnsafeMutablePointer> && !std::is_pointer_v<std::decay_t<U>> && !std::is_same_v<std::decay_t<U>, Any>) UnsafeMutablePointer(U& ref) : ptr(&ref) {}
    template <typename U> requires (!std::is_same_v<U, T>) UnsafeMutablePointer(U* p) : ptr(reinterpret_cast<T*>(p)) {}
    operator T*() const { return ptr; }
    template <typename _V = T> requires (std::is_same_v<_V, std::optional<::ftlc_bridge::ObjCObject>>) operator void**() const { return reinterpret_cast<void**>(ptr); }
    template <typename _V = T> requires (std::is_same_v<_V, std::optional<const void*>>) operator const void**() const { return reinterpret_cast<const void**>(ptr); }
    template <typename U> requires (std::is_void_v<T> && !std::is_void_v<U>) operator U*() const { return static_cast<U*>(ptr); }
    template <typename U> requires (std::is_void_v<T> && !std::is_void_v<U>) operator const U*() const { return static_cast<const U*>(ptr); }
    T* operator->() const { return ptr; }
    T& operator*() const { return *ptr; }
    static UnsafeMutablePointer allocate(std::size_t n) {
        if constexpr (std::is_void_v<T>) return {nullptr};
        else return {new T[n]()};
    }
    template <typename _P>
    void update(const _P& src, std::size_t n) const {
        if constexpr (!std::is_void_v<T>) {
            if (ptr && n > 0) {
                const void* sp = nullptr;
                if constexpr (std::is_pointer_v<std::decay_t<_P>>) sp = src;
                else if constexpr (requires { src.ptr; }) sp = src.ptr;
                if (sp) std::memcpy(ptr, sp, n * sizeof(T));
            }
        }
    }
    void initialize(const T& v) const {
        if constexpr (!std::is_void_v<T>) { if (ptr) *ptr = v; }
    }
    void initialize(const T& v, std::size_t n) const {
        if constexpr (!std::is_void_v<T>) { if (ptr) for (std::size_t i = 0; i < n; ++i) ptr[i] = v; }
    }
    UnsafeMutablePointer advanced(std::ptrdiff_t n) const {
        if constexpr (std::is_void_v<T>) return {ptr};
        else return {ptr ? ptr + n : nullptr};
    }
    void deinitialize(std::size_t = 1) const {}
    void deallocate() const {
        if constexpr (!std::is_void_v<T>) delete[] ptr;
    }
};
template <typename T = void>
using UnsafePointer = const T*;
template <typename P>
inline auto to_unsafe_ptr(P&& p) {
    if constexpr (std::is_pointer_v<std::decay_t<P>>) {
        using Base = std::remove_const_t<std::remove_pointer_t<std::decay_t<P>>>;
        return static_cast<const Base*>(p);
    } else if constexpr (requires { p.ptr; }) {
        using Base = std::remove_const_t<std::remove_pointer_t<decltype(p.ptr)>>;
        return static_cast<const Base*>(p.ptr);
    } else if constexpr (requires { p.items.data(); }) {
        return p.items.data();
    } else {
        return static_cast<const void*>(nullptr);
    }
}
template <typename Target, typename V>
inline Target cf_cast(V&& v) {
    using DV = std::decay_t<V>;
    if constexpr (std::is_same_v<Target, DV>) {
        return v;
    } else if constexpr (std::is_pointer_v<Target> && std::is_pointer_v<DV>) {
        return reinterpret_cast<Target>(const_cast<void*>(static_cast<const void*>(v)));
    } else if constexpr (std::is_pointer_v<Target> && (std::is_arithmetic_v<DV> || std::is_enum_v<DV>)) {
        return reinterpret_cast<Target>(static_cast<std::uintptr_t>(v));
    } else {
        if constexpr (std::is_constructible_v<Target, V>) return static_cast<Target>(std::forward<V>(v));
        else return Target{};
    }
}
inline std::string& operator+=(std::string& a, const std::optional<std::string>& b) {
    if (b.has_value()) a += *b;
    return a;
}
template <typename T = Any>
struct TaskLocal {
    T wrappedValue{};
    TaskLocal() = default;
    explicit TaskLocal(T v) : wrappedValue(std::move(v)) {}
    template <typename V, typename F> auto withValue(const V&, F&& f) const { return f(); }
};
struct Decoder {
    Decoder() = default;
    template <typename _T> requires (!__is_base_of(_DotTag, std::decay_t<_T>)) Decoder(const _T&) {}
    template <typename T = Any> T singleValueContainer() const { return T{}; }
    template <typename T = Any> T container(const Any&) const { return T{}; }
    Array<Any> codingPath{};
};
struct Encoder {
    Encoder() = default;
    template <typename _T> Encoder(const _T&) {}
    template <typename T = Any> T singleValueContainer() const { return T{}; }
    template <typename T = Any> T container(const Any&) const { return T{}; }
};
inline constexpr auto _op_3d_3d_3d = [](const auto& a, const auto& b) -> bool { if constexpr (requires { a == b; }) return a == b; else return false; };
struct Codable { Codable() = default; template <typename _T> Codable(const _T&) {} };
struct CodingKey { CodingKey() = default; template <typename _T> CodingKey(const _T&) {} };
struct UnkeyedDecodingContainer {
    UnkeyedDecodingContainer() = default;
    template <typename _T> UnkeyedDecodingContainer(const _T&) {}
    bool isAtEnd = true;
    std::optional<std::int64_t> count{};
    std::int64_t currentIndex = 0;
    template <typename... Args> Any decode(Args&&...) { return Any{}; }
    template <typename... Args> std::optional<Any> decodeIfPresent(Args&&...) { return std::nullopt; }
    bool decodeNil() { return true; }
    template <typename... Args> Any nestedContainer(Args&&...) { return Any{}; }
    template <typename... Args> UnkeyedDecodingContainer nestedUnkeyedContainer(Args&&...) { return {}; }
    Any superDecoder() { return Any{}; }
};
struct SingleValueDecodingContainer {
    SingleValueDecodingContainer() = default;
    template <typename _T> SingleValueDecodingContainer(const _T&) {}
    template <typename... Args> Any decode(Args&&...) const { return Any{}; }
    bool decodeNil() const { return true; }
};
template <typename... _A> inline std::string _typeName(_A&&...) { return {}; }
template <typename K = CodingKey>
struct KeyedDecodingContainer {
    Array<K> allKeys{};
    template <typename Key> bool contains(const Key&) const { return false; }
    template <typename T, typename Key>
    auto decode(T&&, Key&&) const {
        if constexpr (!std::is_same_v<std::decay_t<T>, Any> && std::is_default_constructible_v<std::decay_t<T>>) return std::decay_t<T>{};
        else return Any{};
    }
    template <typename... Args>
    requires (sizeof...(Args) != 2)
    Any decode(Args&&...) const { return Any{}; }
    template <typename T, typename Key>
    auto decodeIfPresent(T&&, Key&&) const {
        if constexpr (!std::is_same_v<std::decay_t<T>, Any>) return std::optional<std::decay_t<T>>{std::nullopt};
        else return std::optional<Any>{std::nullopt};
    }
    template <typename... Args>
    requires (sizeof...(Args) != 2)
    std::optional<Any> decodeIfPresent(Args&&...) const { return std::nullopt; }
    template <typename Key> bool decodeNil(const Key&) const { return true; }
    template <typename... Args> KeyedDecodingContainer<Any> nestedContainer(Args&&...) const { return {}; }
    template <typename... Args> UnkeyedDecodingContainer nestedUnkeyedContainer(Args&&...) const { return {}; }
    template <typename... Args> Any superDecoder(Args&&...) const { return Any{}; }
};
template <typename... Args>
inline void print(const Args&... args) {
    (std::printf("%s", to_string(args).c_str()), ...);
    std::printf("\n");
}
struct Decodable { Decodable() = default; template <typename _T> requires (!std::is_same_v<std::decay_t<_T>, swiftrt::Any>) Decodable(const _T&) {} friend bool operator==(const Decodable&, void*) { return false; } friend bool operator!=(const Decodable&, void*) { return true; } };
struct Encodable { Encodable() = default; template <typename _T> Encodable(const _T&) {} };
struct Equatable { Equatable() = default; template <typename _T> Equatable(const _T&) {} };
struct Hashable { Hashable() = default; template <typename _T> Hashable(const _T&) {} };
struct Hasher {
    std::int64_t h = 0;
    template <typename T> void combine(const T&) { h = (h * 31) ^ 0x9e3779b9; }
    std::int64_t finalize() const { return h; }
};
struct CustomStringConvertible { CustomStringConvertible() = default; template <typename _T> CustomStringConvertible(const _T&) {} };
struct Never {
    template <typename T> operator T() const { std::abort(); }
};
template <typename H = Any, typename E = Any>
struct ManagedBuffer {
    H header{};
    E elem{};
    ManagedBuffer() = default;
    template <typename H2, typename E2>
    ManagedBuffer& operator=(const ManagedBuffer<H2, E2>&) { return *this; }
    template <typename F> auto withUnsafeMutablePointers(F&& f) const {
        return f(const_cast<H*>(&header), const_cast<E*>(&elem));
    }
    template <typename F> auto withUnsafeMutablePointerToElements(F&& f) const {
        return f(const_cast<E*>(&elem));
    }
    template <typename F>
    static ManagedBuffer create(std::int64_t, F&& f) {
        ManagedBuffer b;
        b.header = f(b);
        return b;
    }
};
namespace Swift {
template <typename T = Any> using Set = ::swiftrt::Set<T>;
template <typename T = Any> using Array = ::swiftrt::Array<T>;
template <typename K = std::string, typename V = Any> using Dictionary = ::swiftrt::Dict<K, V>;
template <typename S = Any, typename F = AnyError> using Result = ::swiftrt::Result<S, F>;
using String = std::string;
template <typename A, typename B>
inline auto min(A a, B b) {
    if constexpr (std::is_same_v<A, Any> && !std::is_same_v<B, Any>) return b;
    else if constexpr (!std::is_same_v<A, Any> && std::is_same_v<B, Any>) return a;
    else if constexpr (std::is_same_v<A, Any> && std::is_same_v<B, Any>) return a;
    else if constexpr (requires { a < b; }) return a < b ? a : b;
    else return a;
}
template <typename A, typename B, typename C, typename... Rest>
inline auto min(A a, B b, C c, Rest... rest) {
    return min(min(a, b), c, rest...);
}
template <typename A, typename B>
inline auto max(A a, B b) {
    if constexpr (std::is_same_v<A, Any> && !std::is_same_v<B, Any>) return b;
    else if constexpr (!std::is_same_v<A, Any> && std::is_same_v<B, Any>) return a;
    else if constexpr (std::is_same_v<A, Any> && std::is_same_v<B, Any>) return a;
    else if constexpr (requires { a > b; }) return a > b ? a : b;
    else return a;
}
template <typename A, typename B, typename C, typename... Rest>
inline auto max(A a, B b, C c, Rest... rest) {
    return max(max(a, b), c, rest...);
}
inline std::optional<std::string> readLine(bool strippingNewline = true) {
    char buf[4096];
    if (!std::fgets(buf, sizeof(buf), stdin)) return std::nullopt;
    std::string s(buf);
    if (strippingNewline && !s.empty() && s.back() == '\n') s.pop_back();
    return s;
}
[[noreturn]] inline void fatalError(const std::string& msg = "") {
    std::fprintf(stderr, "fatalError: %s\n", msg.c_str());
    std::abort();
}
[[noreturn]] inline void preconditionFailure(const std::string& msg = "") {
    std::fprintf(stderr, "preconditionFailure: %s\n", msg.c_str());
    std::abort();
}
template <typename... _PA>
[[noreturn]] inline void preconditionFailure(const std::string& msg, const _PA&...) {
    preconditionFailure(msg);
}
template <typename _L, typename _R>
inline bool pattern_match(const _L& l, const _R& r) {
    if constexpr (requires { l.lowerBound; l.upperBound; }) return r >= l.lowerBound && r < l.upperBound;
    else if constexpr (requires { l == r; }) return l == r;
    else return false;
}
inline bool _isDebugAssertConfiguration() { return false; }
inline bool _slowPath(bool x) { return x; }
inline bool _fastPath(bool x) { return x; }
template <std::size_t I, typename T>
inline decltype(auto) tuple_or_index(T&& v) {
    using D = __remove_cvref(T);
    if constexpr (__is_same(D, Any)) {
        return Any{};
    } else if constexpr (__is_base_of(_RefTag, D)) {
        return tuple_or_index<I>(*v);
    } else if constexpr (std::is_array_v<__remove_reference(T)>) {
        return v[I];
    } else if constexpr (requires { v.partialValue; v.overflow; }) {
        if constexpr (I == 0) return v.partialValue;
        else return v.overflow;
    } else if constexpr (requires { v.key; v.value; }) {
        if constexpr (I == 0) return v.key;
        else return v.value;
    } else if constexpr (requires { std::get<I>(std::forward<T>(v)); }) {
        return std::get<I>(std::forward<T>(v));
    } else if constexpr (requires { get<I>(std::forward<T>(v)); }) {
        return get<I>(std::forward<T>(v));
    } else if constexpr (I == 0) {
        return std::forward<T>(v);
    } else {
        return Any{};
    }
}
template <typename... Args>
inline void precondition(bool cond, Args&&...) {
    if (!cond) preconditionFailure("precondition failed");
}
struct _AssertFn {
    template <typename... Args> void operator()(Args&&...) const {}
};
inline constexpr _AssertFn assert_{};
inline constexpr _AssertFn assertionFailure{};
template <typename T> inline std::string type(const T&) { return {}; }
}  // namespace Swift
namespace Darwin {
inline Never exit(std::int32_t code) { std::exit(code); }
using ::stderr;
using ::stdout;
}  // namespace Darwin
struct UTF8 {
    using CodeUnit = std::uint8_t;
};
namespace Unicode {
using Scalar = UnicodeScalar;
}  // namespace Unicode
template <typename T = Any>
using ArraySlice = Array<T>;
template <typename T = std::int64_t>
struct Range {
    using value_type = T;
    T lowerBound{};
    T upperBound{};
    std::size_t size() const { return upperBound > lowerBound ? static_cast<std::size_t>(upperBound - lowerBound) : 0; }
    T operator[](std::size_t i) const { return static_cast<T>(lowerBound + static_cast<T>(i)); }
    Range() = default;
    Range(const Any&) : lowerBound{}, upperBound{} {}
    Range(T l, T u) : lowerBound(l), upperBound(u) {}
    template <typename U>
    Range(const Range<U>& o) : lowerBound(static_cast<T>(o.lowerBound)), upperBound(static_cast<T>(o.upperBound)) {}
    template <typename _R> requires requires(_R r) { r.location; r.length; }
    Range(const _R& r, const std::string&)
        : lowerBound(static_cast<T>(r.location)), upperBound(static_cast<T>(r.location + r.length)) {}
    Range(const Any&, const std::string&) : lowerBound{}, upperBound{} {}
    Range(const IndicesProp& p) : lowerBound(0), upperBound(static_cast<T>(p.n)) {}
    struct Iter {
        T v;
        T operator*() const { return v; }
        Iter& operator++() { ++v; return *this; }
        bool operator!=(const Iter& o) const { return v != o.v; }
    };
    Iter begin() const { return Iter{lowerBound}; }
    Iter end() const { return Iter{upperBound}; }
    bool contains(const Range& o) const {
        return o.lowerBound >= lowerBound && o.upperBound <= upperBound;
    }
    template <typename U>
    bool contains(U v) const {
        if constexpr (std::is_convertible_v<U, T>) {
            auto tv = static_cast<T>(v);
            return tv >= lowerBound && tv < upperBound;
        } else {
            return false;
        }
    }
    template <typename U>
    T clamping(U v) const {
        T tv = static_cast<T>(v);
        if (tv < lowerBound) return lowerBound;
        if (tv > upperBound) return upperBound;
        return tv;
    }
    void formUnion(const Range& o) {
        if (o.lowerBound < lowerBound) lowerBound = o.lowerBound;
        if (o.upperBound > upperBound) upperBound = o.upperBound;
    }
    template <typename U>
    bool overlaps(const Range<U>& o) const {
        T lo = static_cast<T>(o.lowerBound);
        T hi = static_cast<T>(o.upperBound);
        return lowerBound < hi && lo < upperBound;
    }
    template <typename U>
    Range intersection(const Range<U>& o) const {
        T lo = std::max(lowerBound, static_cast<T>(o.lowerBound));
        T hi = std::min(upperBound, static_cast<T>(o.upperBound));
        return lo < hi ? Range{lo, hi} : Range{lo, lo};
    }
    std::optional<T> first() const { return lowerBound < upperBound ? std::optional<T>(lowerBound) : std::nullopt; }
    template <typename Pred>
    std::optional<T> first(Pred&& pred) const {
        for (T i = lowerBound; i < upperBound; ++i) if (pred(i)) return std::optional<T>(i);
        return std::nullopt;
    }
    template <typename V>
    requires (std::is_integral_v<V> || std::is_enum_v<V>)
    friend bool operator==(V v, const Range& r) { return r.contains(v); }
    template <typename V>
    requires (std::is_integral_v<V> || std::is_enum_v<V>)
    friend bool operator!=(V v, const Range& r) { return !r.contains(v); }
    std::optional<T> last() const { return lowerBound < upperBound ? std::optional<T>(upperBound - 1) : std::nullopt; }
    Array<T> sorted() const {
        Array<T> out;
        for (T i = lowerBound; i < upperBound; ++i) out.items.push_back(i);
        return out;
    }
    template <typename Pred>
    Array<T> sorted(Pred&& p) const {
        Array<T> out = sorted();
        std::sort(out.items.begin(), out.items.end(), std::forward<Pred>(p));
        return out;
    }
    template <typename U>
    Range clamping(const Range<U>& o) const { return clamped(o); }
    template <typename U>
    Range clamped(const Range<U>& o) const {
        T lo = static_cast<T>(o.lowerBound);
        T hi = static_cast<T>(o.upperBound);
        T nl = lowerBound < lo ? lo : (lowerBound > hi ? hi : lowerBound);
        T nu = upperBound < lo ? lo : (upperBound > hi ? hi : upperBound);
        return Range{nl, nu};
    }
    Array<T> reversed() const {
        Array<T> out;
        for (T i = upperBound; i > lowerBound; --i) out.items.push_back(i - 1);
        return out;
    }
    template <typename F>
    auto map(F&& f) const {
        using R = std::decay_t<decltype(f(lowerBound))>;
        Array<R> out;
        for (T i = lowerBound; i < upperBound; ++i) out.items.push_back(f(i));
        return out;
    }
    template <typename F>
    auto map(F&& f) const {
        if constexpr (std::is_invocable_v<F, const T&>) {
            using R = std::decay_t<decltype(f(std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { f(x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(f(x));
                return out;
            }
        } else if constexpr (requires { std::tuple_size<T>::value; }) {
            using R = std::decay_t<decltype(std::apply(f, std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { std::apply(f, x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(std::apply(f, x));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    }
    template <typename F>
    auto compactMap(F&& f) const {
        using RawR = std::decay_t<decltype(f(lowerBound))>;
        if constexpr (is_optional_v<RawR>) {
            Array<typename RawR::value_type> out;
            for (T i = lowerBound; i < upperBound; ++i) {
                auto r = f(i);
                if (r.has_value()) out.items.push_back(std::move(*r));
            }
            return out;
        } else {
            Array<RawR> out;
            for (T i = lowerBound; i < upperBound; ++i) out.items.push_back(f(i));
            return out;
        }
    }
    template <typename F>
    Array<T> filter(F&& f) const {
        Array<T> out;
        for (T i = lowerBound; i < upperBound; ++i) if (f(i)) out.items.push_back(i);
        return out;
    }
    template <typename F>
    void forEach(F&& f) const {
        for (T i = lowerBound; i < upperBound; ++i) f(i);
    }
    Array<std::pair<std::int64_t, T>> enumerated() const {
        Array<std::pair<std::int64_t, T>> out;
        std::int64_t idx = 0;
        for (T i = lowerBound; i < upperBound; ++i) out.items.emplace_back(idx++, i);
        return out;
    }
    bool operator==(const Range&) const = default;
    template <typename U>
    bool operator==(const Range<U>& o) const {
        return static_cast<std::int64_t>(lowerBound) == static_cast<std::int64_t>(o.lowerBound) &&
               static_cast<std::int64_t>(upperBound) == static_cast<std::int64_t>(o.upperBound);
    }
    template <typename U>
    bool operator!=(const Range<U>& o) const { return !(*this == o); }
};
template <typename T = std::int64_t>
using ClosedRange = Range<T>;
template <typename T = std::int64_t>
using CountableRange = Range<T>;
template <typename T = std::int64_t>
using CountableClosedRange = Range<T>;
template <typename T = Any>
struct Set {
    using __ftl_lazy_members = void;
    using _is_swiftrt_set = void;
    std::vector<T> items;
    Set() = default;
    template <typename U>
    Set(const Array<U>& a) {
        if constexpr (std::is_constructible_v<T, const U&>) {
            for (const auto& x : a.items) items.push_back(T(x));
        }
    }
    template <typename P>
    explicit Set(const P& p) requires requires { p.d->items; } {
        if (p.d) for (const auto& [k, v] : p.d->items) {
            if constexpr (std::is_constructible_v<T, decltype(v)>) items.push_back(T(v));
        }
    }
    Set(std::initializer_list<T> init) : items(init) {}
    explicit Set(const std::optional<T>& o) { if (o.has_value()) items.push_back(*o); }
    template <typename U>
    explicit Set(const std::optional<U>& o) {
        if constexpr (std::is_constructible_v<T, const U&>) {
            if (o.has_value()) items.push_back(static_cast<T>(*o));
        }
    }
    template <typename U>
    bool contains(U&& v) const {
        if constexpr (std::is_convertible_v<std::decay_t<U>, T> || requires(const T& x) { x == v; }) {
            for (const auto& x : items) if (x == v) return true;
            return false;
        } else if constexpr (requires(const T& x) { v(x); }) {
            for (const auto& x : items) if (v(x)) return true;
            return false;
        } else {
            return false;
        }
    }
    struct InsertResult { bool inserted; T memberAfterInsert; };
    InsertResult insert(const T& v) {
        if (!contains(v)) { items.push_back(v); return {true, v}; }
        return {false, v};
    }
    std::optional<T> remove(const T& v) {
        auto it = std::find(items.begin(), items.end(), v);
        if (it == items.end()) return std::nullopt;
        T removed = std::move(*it);
        items.erase(it);
        return std::optional<T>(std::move(removed));
    }
    void removeAll(bool = false) { items.clear(); }
    void subtract(const Set& o) {
        items.erase(std::remove_if(items.begin(), items.end(), [&](const T& x) { return o.contains(x); }), items.end());
    }
    void formUnion(const Set& o) {
        for (const auto& x : o.items) insert(x);
    }
    void formIntersection(const Set& o) {
        items.erase(std::remove_if(items.begin(), items.end(), [&](const T& x) { return !o.contains(x); }), items.end());
    }
    template <typename _C> requires (!std::is_same_v<std::decay_t<_C>, Set> && requires(const _C& c) { c.begin(); c.end(); })
    void formIntersection(const _C& o) {
        Set tmp;
        for (const auto& x : o) tmp.insert(static_cast<T>(x));
        formIntersection(tmp);
    }
    void formSymmetricDifference(const Set& o) {
        Set r = symmetricDifference(o);
        items = std::move(r.items);
    }
    bool isSubset(const Set& o) const {
        for (const auto& x : items) if (!o.contains(x)) return false;
        return true;
    }
    bool isSuperset(const Set& o) const { return o.isSubset(*this); }
    bool isStrictSubset(const Set& o) const { return items.size() < o.items.size() && isSubset(o); }
    bool isStrictSuperset(const Set& o) const { return o.isStrictSubset(*this); }
    template <typename U>
        requires (!std::is_same_v<U, T>)
    void formUnion(const Set<U>& o) {
        for (const auto& x : o.items) insert(static_cast<T>(x));
    }
    template <typename C>
        requires (requires(const C& c) { c.begin(); c.end(); } && !requires(const C& c) { c.items; })
    void formUnion(const C& c) {
        for (const auto& x : c) insert(static_cast<T>(x));
    }
    template <typename Pred>
    Set filter(Pred&& p) const {
        Set out;
        for (const auto& x : items) if (p(x)) out.items.push_back(x);
        return out;
    }
    template <typename U>
        requires (!std::is_same_v<U, T>)
    operator Set<U>() const {
        Set<U> out;
        if constexpr (std::is_constructible_v<U, const T&>) {
            for (const auto& x : items) out.items.push_back(static_cast<U>(x));
        }
        return out;
    }
    bool isEmpty() const { return items.empty(); }
    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
    Set union_(const Set& o) const {
        Set r = *this;
        for (const auto& x : o.items) r.insert(x);
        return r;
    }
    template <typename _Seq>
    requires (!std::is_same_v<std::decay_t<_Seq>, Set> && requires(const _Seq& s) { s.begin(); s.end(); })
    Set union_(const _Seq& o) const {
        Set r = *this;
        for (const auto& x : o) r.insert(static_cast<T>(x));
        return r;
    }
    Set subtracting(const Set& o) const {
        Set r;
        for (const auto& x : items) if (!o.contains(x)) r.items.push_back(x);
        return r;
    }
    template <typename C>
        requires (!std::is_same_v<std::decay_t<C>, Set> && requires(const C& c) { c.begin(); c.end(); })
    Set subtracting(const C& other) const {
        Set o;
        for (const auto& x : other) o.insert(static_cast<T>(x));
        return subtracting(o);
    }
    Set intersection(const Set& o) const {
        Set r;
        for (const auto& x : items) if (o.contains(x)) r.items.push_back(x);
        return r;
    }
    Set symmetricDifference(const Set& o) const {
        Set r;
        for (const auto& x : items) if (!o.contains(x)) r.items.push_back(x);
        for (const auto& x : o.items) if (!contains(x)) r.items.push_back(x);
        return r;
    }
    template <typename F>
    void forEach(F&& f) const { for (const auto& x : items) f(x); }
    Array<T> sorted() const {
        Array<T> out;
        out.items = items;
        if constexpr (requires(const T& a, const T& b) { a < b; }) std::sort(out.items.begin(), out.items.end());
        return out;
    }
    template <typename F>
    Array<T> sorted(F&& f) const {
        Array<T> out;
        out.items = items;
        std::sort(out.items.begin(), out.items.end(), std::forward<F>(f));
        return out;
    }
    template <typename F>
    auto map(F&& f) const {
        if constexpr (std::is_invocable_v<F, const T&>) {
            using R = std::decay_t<decltype(f(std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { f(x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(f(x));
                return out;
            }
        } else if constexpr (requires { std::tuple_size<T>::value; }) {
            using R = std::decay_t<decltype(std::apply(f, std::declval<const T&>()))>;
            if constexpr (std::is_void_v<R>) {
                Array<Any> out;
                for (const auto& x : items) { std::apply(f, x); out.items.emplace_back(); }
                return out;
            } else {
                Array<R> out;
                out.items.reserve(items.size());
                for (const auto& x : items) out.items.push_back(std::apply(f, x));
                return out;
            }
        } else {
            return Array<Any>{};
        }
    }
    template <typename F>
    auto compactMap(F&& f) const {
        using RawR = std::decay_t<decltype(f(std::declval<const T&>()))>;
        if constexpr (is_optional_v<RawR>) {
            Array<typename RawR::value_type> out;
            for (const auto& x : items) { auto r = f(x); if (r.has_value()) out.items.push_back(std::move(*r)); }
            return out;
        } else {
            Array<RawR> out;
            for (const auto& x : items) out.items.push_back(f(x));
            return out;
        }
    }
    bool operator==(const Set& o) const {
        if (items.size() != o.items.size()) return false;
        for (const auto& x : items) if (!o.contains(x)) return false;
        return true;
    }
    template <typename U> requires (!std::is_same_v<U, T>)
    bool operator==(const Set<U>& o) const {
        if (items.size() != o.items.size()) return false;
        return false;
    }
    bool operator!=(const Set& o) const { return !(*this == o); }
    template <typename U> requires (!std::is_same_v<U, T>)
    bool operator!=(const Set<U>& o) const { return !(*this == o); }
};
template <typename U>
Set(const Array<U>&) -> Set<U>;
template <typename U>
Array(const Set<U>&) -> Array<U>;
template <typename T, typename F>
auto map(const Set<T>& s, F&& f) {
    using R = std::decay_t<decltype(f(std::declval<const T&>()))>;
    Array<R> out;
    out.items.reserve(s.items.size());
    for (const auto& x : s.items) out.items.push_back(f(x));
    return out;
}
template <typename T, typename F>
auto map(const Range<T>& r, F&& f) {
    using R = std::decay_t<decltype(f(std::declval<T&>()))>;
    Array<R> out;
    for (T i = r.lowerBound; i < r.upperBound; ++i) out.items.push_back(f(i));
    return out;
}
template <typename C, typename F>
    requires (!std::is_same_v<std::decay_t<C>, std::string> &&
              !requires(const C& x) { x.items; } && !requires(const C& x) { x.lowerBound; x.upperBound; } &&
              !requires(const C& x) { x.has_value(); } && !requires(const C& x) { x.is_ok; } &&
              requires(const C& x) { x.begin(); x.end(); })
auto map(const C& c, F&& f) {
    using Elem = std::decay_t<decltype(*c.begin())>;
    using R = std::decay_t<decltype(f(std::declval<const Elem&>()))>;
    Array<R> out;
    for (const auto& x : c) out.items.push_back(f(x));
    return out;
}
template <typename T, typename F>
inline auto withUnsafeBytes(const T& x, F&& fn) {
    return fn(UnsafeRawBufferPointer{&x, sizeof(T)});
}
template <typename _T>
inline std::int64_t random_int(const Range<_T>& r) {
    if (r.upperBound <= r.lowerBound) return static_cast<std::int64_t>(r.lowerBound);
    return static_cast<std::int64_t>(r.lowerBound + (static_cast<std::size_t>(std::rand()) % static_cast<std::size_t>(r.upperBound - r.lowerBound)));
}
template <typename T, typename... Args>
inline T random_val(Args&&...) {
    if constexpr (std::is_same_v<T, bool>) return (std::rand() & 1) != 0;
    else if constexpr (std::is_floating_point_v<T>) return static_cast<T>(std::rand()) / static_cast<T>(RAND_MAX);
    else return static_cast<T>(std::rand());
}
template <typename T1, typename T2, typename S>
inline auto stride_to(T1 from, T2 to, S by) {
    using T = std::common_type_t<T1, T2>;
    Array<T> out;
    if (by == 0) return out;
    T f = static_cast<T>(from), t = static_cast<T>(to);
    if (by > 0) { for (T v = f; v < t; v = static_cast<T>(v + by)) out.items.push_back(v); }
    else { for (T v = f; v > t; v = static_cast<T>(v + by)) out.items.push_back(v); }
    return out;
}
template <typename T1, typename T2, typename S>
inline auto stride_through(T1 from, T2 through, S by) {
    using T = std::common_type_t<T1, T2>;
    Array<T> out;
    if (by == 0) return out;
    T f = static_cast<T>(from), t = static_cast<T>(through);
    if (by > 0) { for (T v = f; v <= t; v = static_cast<T>(v + by)) out.items.push_back(v); }
    else { for (T v = f; v >= t; v = static_cast<T>(v + by)) out.items.push_back(v); }
    return out;
}
template <typename C, typename F>
inline void for_each(const C& c, F&& f) {
    if constexpr (requires { c.forEach(std::forward<F>(f)); }) {
        c.forEach(std::forward<F>(f));
    } else if constexpr (requires { c.begin(); c.end(); }) {
        for (const auto& x : c) {
            if constexpr (requires { x.first; x.second; }) {
                if constexpr (std::is_invocable_v<F, decltype(x.first), decltype(x.second)>) f(x.first, x.second);
                else if constexpr (std::is_invocable_v<F, decltype(x)>) f(x);
            } else if constexpr (std::is_invocable_v<F, decltype(x)>) {
                f(x);
            }
        }
    }
}
template <typename C>
inline auto remove_first(C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        char ch = c.empty() ? '\0' : c.front();
        if (!c.empty()) c.erase(c.begin());
        return ch;
    } else if constexpr (requires { c.items; }) {
        using E = typename std::decay_t<C>::value_type;
        if (c.items.empty()) return E{};
        E v = std::move(c.items.front());
        c.items.erase(c.items.begin());
        return v;
    } else if constexpr (requires { c.removeFirst(); }) {
        return c.removeFirst();
    } else {
        return Any{};
    }
}
template <typename C>
inline auto remove_first(const C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        return c.empty() ? '\0' : c.front();
    } else if constexpr (requires { c.items; }) {
        using E = typename std::decay_t<C>::value_type;
        return c.items.empty() ? E{} : c.items.front();
    } else {
        return Any{};
    }
}
template <typename C, typename N>
inline void remove_first(C& c, N n) {
    if constexpr (std::is_const_v<C>) { (void)c; (void)n; return; }
    else if constexpr (std::is_integral_v<std::decay_t<N>>) {
        std::size_t k = n > 0 ? static_cast<std::size_t>(n) : 0;
        if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
            if (k >= c.size()) c.clear();
            else c.erase(0, k);
        } else if constexpr (requires { c.items; }) {
            if (k >= c.items.size()) c.items.clear();
            else c.items.erase(c.items.begin(), c.items.begin() + static_cast<std::ptrdiff_t>(k));
        } else if constexpr (requires { c.bytes; }) {
            if (k >= c.bytes.size()) c.bytes.clear();
            else c.bytes.erase(c.bytes.begin(), c.bytes.begin() + static_cast<std::ptrdiff_t>(k));
        }
    } else if constexpr (requires { c.removeFirst(n); }) {
        c.removeFirst(n);
    }
}
template <typename C, typename N>
inline void remove_last(C& c, N n) {
    std::size_t k = n > 0 ? static_cast<std::size_t>(n) : 0;
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        if (k >= c.size()) c.clear();
        else c.erase(c.size() - k);
    } else if constexpr (requires { c.items; }) {
        if (k >= c.items.size()) c.items.clear();
        else c.items.erase(c.items.end() - static_cast<std::ptrdiff_t>(k), c.items.end());
    } else if constexpr (requires { c.bytes; }) {
        if (k >= c.bytes.size()) c.bytes.clear();
        else c.bytes.erase(c.bytes.end() - static_cast<std::ptrdiff_t>(k), c.bytes.end());
    }
}
inline bool operator==(const std::string& s, const std::optional<char>& c) { return c.has_value() && s.size() == 1 && s[0] == *c; }
inline bool operator!=(const std::string& s, const std::optional<char>& c) { return !(s == c); }
inline bool operator==(const std::optional<char>& c, const std::string& s) { return s == c; }
inline bool operator!=(const std::optional<char>& c, const std::string& s) { return !(s == c); }
template <typename P, typename F>
requires std::is_same_v<std::decay_t<P>, void*>
inline auto map(P p, F&& f) {
    using R = std::decay_t<decltype(f(p))>;
    if constexpr (std::is_void_v<R>) { if (p) f(p); }
    else return p ? std::optional<R>(f(p)) : std::nullopt;
}
template <typename C, typename Pred>
inline auto prefix_while(const C& c, Pred&& p) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        std::size_t i = 0;
        while (i < c.size()) {
            if constexpr (std::is_void_v<decltype(p(c[i]))>) { p(c[i]); break; }
            else { if (!p(c[i])) break; }
            ++i;
        }
        return c.substr(0, i);
    } else if constexpr (requires { c.bytes; }) {
        Data out;
        for (std::uint8_t b : c.bytes) {
            if constexpr (std::is_void_v<decltype(p(b))>) { p(b); break; }
            else { if (!p(b)) break; }
            out.bytes.push_back(b);
        }
        return out;
    } else if constexpr (requires { c.items; }) {
        C out;
        for (const auto& x : c.items) {
            if constexpr (std::is_invocable_v<Pred, const decltype(x)&>) {
                if constexpr (std::is_void_v<decltype(p(x))>) { p(x); break; }
                else { if (!p(x)) break; }
            } else if constexpr (requires { std::tuple_size<std::decay_t<decltype(x)>>::value; }) {
                if (!std::apply(p, x)) break;
            }
            out.items.push_back(x);
        }
        return out;
    } else {
        return c;
    }
}
template <typename C, typename Pred>
requires (!std::is_arithmetic_v<std::decay_t<Pred>> && !std::is_convertible_v<Pred, std::size_t>)
inline auto prefix(const C& c, Pred&& p) {
    return prefix_while(c, std::forward<Pred>(p));
}
template <typename T, typename F>
requires (!requires(const T& x) { x.items; } && !requires(const T& x) { x.begin(); x.end(); } &&
          !is_optional_v<std::decay_t<T>>)
inline auto flat_map(const T& x, F&& f) {
    return f(x);
}
template <typename Idx>
inline auto str_subscript(const std::string& s, const Idx& idx) {
    if constexpr (requires { idx.lowerBound; idx.upperBound; }) {
        std::size_t lo = static_cast<std::size_t>(idx.lowerBound);
        std::size_t hi = static_cast<std::size_t>(idx.upperBound);
        if (lo > s.size()) return std::string{};
        if (hi == 0 || hi > s.size()) hi = s.size();
        if (hi < lo) return std::string{};
        return s.substr(lo, hi - lo);
    } else {
        std::size_t i = static_cast<std::size_t>(idx);
        return i < s.size() ? s[i] : '\0';
    }
}
inline std::size_t str_index(const std::string& s, std::size_t i, std::int64_t off) {
    std::int64_t r = static_cast<std::int64_t>(i) + off;
    if (r < 0) return 0;
    if (static_cast<std::size_t>(r) > s.size()) return s.size();
    return static_cast<std::size_t>(r);
}
inline std::optional<std::size_t> str_index(const std::string& s, std::size_t i, std::int64_t off, std::size_t lim) {
    std::int64_t r = static_cast<std::int64_t>(i) + off;
    if (r < 0 || static_cast<std::size_t>(r) > lim || static_cast<std::size_t>(r) > s.size()) return std::nullopt;
    return static_cast<std::size_t>(r);
}
template <typename T>
inline std::size_t str_index(const Array<T>& a, std::size_t i, std::int64_t off) {
    std::int64_t r = static_cast<std::int64_t>(i) + off;
    if (r < 0) return 0;
    if (static_cast<std::size_t>(r) > a.items.size()) return a.items.size();
    return static_cast<std::size_t>(r);
}
inline std::optional<std::size_t> str_index_limited(const std::string& s, std::size_t i, std::int64_t off, std::size_t lim) {
    std::int64_t r = static_cast<std::int64_t>(i) + off;
    if (off >= 0 && r > static_cast<std::int64_t>(lim)) return std::nullopt;
    if (off < 0 && r < static_cast<std::int64_t>(lim)) return std::nullopt;
    if (r < 0 || static_cast<std::size_t>(r) > s.size()) return std::nullopt;
    return static_cast<std::size_t>(r);
}
template <typename T>
inline std::optional<std::size_t> str_index_limited(const Array<T>& a, std::size_t i, std::int64_t off, std::size_t lim) {
    std::int64_t r = static_cast<std::int64_t>(i) + off;
    if (off >= 0 && r > static_cast<std::int64_t>(lim)) return std::nullopt;
    if (off < 0 && r < static_cast<std::int64_t>(lim)) return std::nullopt;
    if (r < 0 || static_cast<std::size_t>(r) > a.items.size()) return std::nullopt;
    return static_cast<std::size_t>(r);
}
inline Array<std::pair<std::int64_t, char>> str_enumerated(const std::string& s) {
    Array<std::pair<std::int64_t, char>> out;
    out.items.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) out.items.emplace_back(static_cast<std::int64_t>(i), s[i]);
    return out;
}
inline Array<Any> sorted(const Any&) { return {}; }
template <typename C, typename Pred>
inline auto split_where(const C& c, Pred&& p) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        Array<std::string> out;
        std::string cur;
        for (char ch : c) {
            bool sep = false;
            if constexpr (!std::is_void_v<decltype(p(ch))>) sep = static_cast<bool>(p(ch));
            else p(ch);
            if (sep) { if (!cur.empty()) { out.items.push_back(std::move(cur)); cur.clear(); } }
            else cur.push_back(ch);
        }
        if (!cur.empty()) out.items.push_back(std::move(cur));
        return out;
    } else if constexpr (requires { c.items; }) {
        Array<C> out;
        C cur;
        for (const auto& x : c.items) {
            bool sep = false;
            if constexpr (!std::is_void_v<decltype(p(x))>) sep = static_cast<bool>(p(x));
            else p(x);
            if (sep) { if (!cur.items.empty()) { out.items.push_back(std::move(cur)); cur.items.clear(); } }
            else cur.items.push_back(x);
        }
        if (!cur.items.empty()) out.items.push_back(std::move(cur));
        return out;
    } else {
        return Array<C>{};
    }
}
template <typename C, typename Pred>
inline bool contains_where(const C& c, Pred&& p) {
    if constexpr (requires { c.begin(); c.end(); }) {
        for (const auto& x : c) {
            if constexpr (std::is_void_v<decltype(p(x))>) { p(x); }
            else { if (p(x)) return true; }
        }
    }
    return false;
}
template <typename C, typename Pred>
inline auto first_where(const C& c, Pred&& p) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        for (char x : c) {
            if constexpr (std::is_void_v<decltype(p(x))>) { p(x); }
            else { if (p(x)) return std::optional<char>(x); }
        }
        return std::optional<char>{};
    } else if constexpr (requires { c.begin(); c.end(); }) {
        using E = std::decay_t<decltype(*c.begin())>;
        for (const auto& x : c) {
            if constexpr (std::is_invocable_v<Pred, const E&>) {
                if constexpr (std::is_void_v<decltype(p(x))>) { p(x); }
                else { if (p(x)) return std::optional<E>(x); }
            } else if constexpr (requires { std::apply(p, x); }) {
                if (std::apply(p, x)) return std::optional<E>(x);
            }
        }
        return std::optional<E>{};
    } else {
        return std::optional<Any>{};
    }
}
template <typename... Args>
inline std::string localized_string_with_format(const std::string& fmt, const Args&...) {
    return fmt;
}
template <typename R>
inline std::string replacing_characters(const std::string& s, const R& r, const std::string& rep) {
    std::size_t lo = 0, hi = 0;
    if constexpr (requires { r.lowerBound; r.upperBound; }) {
        lo = static_cast<std::size_t>(r.lowerBound);
        hi = static_cast<std::size_t>(r.upperBound);
    } else if constexpr (requires { r.location; r.length; }) {
        lo = static_cast<std::size_t>(r.location);
        hi = lo + static_cast<std::size_t>(r.length);
    }
    if (lo > s.size()) lo = s.size();
    if (hi > s.size()) hi = s.size();
    if (hi < lo) hi = lo;
    return s.substr(0, lo) + rep + s.substr(hi);
}
template <typename C>
inline auto pop_last(C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        if (c.empty()) return std::optional<char>{};
        char ch = c.back();
        c.pop_back();
        return std::optional<char>(ch);
    } else if constexpr (requires { c.popLast(); }) {
        return c.popLast();
    } else if constexpr (requires { c.items; }) {
        using E = typename std::decay_t<C>::value_type;
        if (c.items.empty()) return std::optional<E>{};
        E v = std::move(c.items.back());
        c.items.pop_back();
        return std::optional<E>(std::move(v));
    } else {
        return std::optional<Any>{};
    }
}
inline std::int32_t case_insensitive_compare(const std::string& a, const std::string& b) {
    const std::size_t n = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < n; ++i) {
        int ca = std::tolower(static_cast<unsigned char>(a[i]));
        int cb = std::tolower(static_cast<unsigned char>(b[i]));
        if (ca != cb) return ca < cb ? -1 : 1;
    }
    return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}
template <typename T, typename Dec, typename D>
inline auto decode_typed(const Dec& dec, const D& data) {
    if constexpr (std::is_base_of_v<JSONDecoder, std::decay_t<Dec>>) {
        return T{};
    } else if constexpr (requires { dec.decode(T{}, data); }) {
        return dec.decode(T{}, data);
    } else if constexpr (requires { dec.decode(Any{}, data); }) {
        return dec.decode(Any{}, data);
    } else {
        return T{};
    }
}
inline std::string suffix(const std::string& s, std::size_t k) {
    if (k >= s.size()) return s;
    return s.substr(s.size() - k);
}
inline Any suffix(const Any&, std::size_t) { return Any{}; }
template <typename T>
inline Array<T> suffix(const Array<T>& a, std::size_t k) {
    return a.suffix(k);
}
inline Data suffix(const Data& d, std::size_t k) {
    if (k >= d.bytes.size()) return d;
    return Data(std::vector<std::uint8_t>(d.bytes.end() - static_cast<std::ptrdiff_t>(k), d.bytes.end()));
}
inline Array<char> utf8_cstring(const std::string& s) {
    Array<char> out;
    out.items.assign(s.begin(), s.end());
    out.items.push_back('\0');
    return out;
}
inline std::uint64_t bit_pattern(double v) {
    std::uint64_t r = 0;
    std::memcpy(&r, &v, sizeof(r));
    return r;
}
inline std::uint32_t bit_pattern(float v) {
    std::uint32_t r = 0;
    std::memcpy(&r, &v, sizeof(r));
    return r;
}
template <typename _T>
inline bool is_low_surrogate(_T c) {
    auto v = static_cast<std::uint32_t>(c);
    return v >= 0xDC00u && v <= 0xDFFFu;
}
template <typename _T>
inline bool is_high_surrogate(_T c) {
    auto v = static_cast<std::uint32_t>(c);
    return v >= 0xD800u && v <= 0xDBFFu;
}
struct StrIterator {
    const std::string* s = nullptr;
    std::size_t idx = 0;
    std::optional<char> next() {
        if (!s || idx >= s->size()) return std::nullopt;
        return (*s)[idx++];
    }
};
inline StrIterator make_iterator(const std::string& s) { return StrIterator{&s, 0}; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator&(const Any&, _T b) { return b; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator&(_T a, const Any&) { return a; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator|(const Any&, _T b) { return b; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator|(_T a, const Any&) { return a; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator^(const Any&, _T b) { return b; }
template <typename _T> requires std::is_arithmetic_v<_T>
inline _T operator^(_T a, const Any&) { return a; }
template <typename _C>
inline auto make_iterator(const _C& c) requires requires { c.makeIterator(); } { return c.makeIterator(); }
template <typename _It>
inline _It make_iterator(const _It& it) requires (!requires { it.makeIterator(); } && requires(_It& x) { x.next(); }) { return it; }
template <typename _To, typename _From>
inline std::optional<_To> opt_cast(const std::optional<_From>& o) {
    if (!o.has_value()) return std::nullopt;
    return static_cast<_To>(*o);
}
template <typename _To, typename _U>
inline std::optional<_To> cast_opt(_U&& u) {
    using _D = std::decay_t<_U>;
    if constexpr (std::is_same_v<_D, std::nullopt_t>) return std::nullopt;
    else if constexpr (std::is_same_v<_D, std::optional<_To>>) return std::forward<_U>(u);
    else if constexpr (std::is_convertible_v<_U, std::optional<_To>>) return std::optional<_To>(std::forward<_U>(u));
    else if constexpr (is_optional_v<_D>) {
        if (!u.has_value()) return std::nullopt;
        if constexpr (std::is_convertible_v<decltype(*u), _To>) return std::optional<_To>(static_cast<_To>(*u));
        else if constexpr (std::is_constructible_v<_To, decltype(*u)>) return std::optional<_To>(_To(*u));
        else return std::nullopt;
    } else if constexpr (std::is_convertible_v<_U, _To>) {
        return std::optional<_To>(static_cast<_To>(std::forward<_U>(u)));
    } else if constexpr (std::is_constructible_v<_To, _U>) {
        return std::optional<_To>(_To(std::forward<_U>(u)));
    } else {
        return std::nullopt;
    }
}
template <typename _T>
inline bool isKnownUniquelyReferenced(_T&) { return true; }
template <typename _T>
inline std::ptrdiff_t ptr_distance(const _T* a, const _T* b) { return b - a; }
template <typename _A, typename _B>
inline std::int64_t ptr_distance(const _A& a, const _B& b) {
    if constexpr (requires { static_cast<std::int64_t>(b - a); }) return static_cast<std::int64_t>(b - a);
    else return 0;
}
template <typename _T>
inline auto abs_val(_T v) {
    if constexpr (std::is_floating_point_v<_T>) return std::fabs(v);
    else if constexpr (std::is_unsigned_v<_T>) return v;
    else if constexpr (std::is_signed_v<_T>) return v < 0 ? -v : v;
    else return v;
}
template <typename _R, typename... _Vs>
inline void tie_assign(_R&& rhs, _Vs&... vs) {
    if constexpr (!std::is_same_v<std::decay_t<_R>, Any>) {
        if constexpr (requires { std::tie(vs...) = std::forward<_R>(rhs); }) {
            std::tie(vs...) = std::forward<_R>(rhs);
        }
    }
}
template <typename A, typename B>
inline auto ternary(bool cond, A&& a, B&& b) {
    using DA = std::decay_t<A>;
    using DB = std::decay_t<B>;
    if constexpr (std::is_same_v<DA, DB>) return cond ? std::forward<A>(a) : std::forward<B>(b);
    else if constexpr (std::is_same_v<DA, Any> || std::is_same_v<DB, Any>) return cond ? Any(std::forward<A>(a)) : Any(std::forward<B>(b));
    else if constexpr (std::is_arithmetic_v<DA> && std::is_arithmetic_v<DB>) {
        using R = std::common_type_t<DA, DB>;
        return cond ? static_cast<R>(a) : static_cast<R>(b);
    } else if constexpr (std::is_convertible_v<DB, DA>) return cond ? std::forward<A>(a) : static_cast<DA>(std::forward<B>(b));
    else if constexpr (std::is_convertible_v<DA, DB>) return cond ? static_cast<DB>(std::forward<A>(a)) : std::forward<B>(b);
    else return cond ? Any(std::forward<A>(a)) : Any(std::forward<B>(b));
}
struct EmptyInit;
struct Any;
template <typename FA, typename FB>
inline auto ternary_lazy(bool cond, FA&& fa, FB&& fb) {
    using DA = std::decay_t<decltype(fa())>;
    using DB = std::decay_t<decltype(fb())>;
    if constexpr (std::is_void_v<DA> || std::is_void_v<DB>) {
        if (cond) { fa(); } else { fb(); }
        return;
    } else if constexpr (std::is_same_v<DA, DB>) return cond ? fa() : fb();
    else if constexpr (std::is_same_v<DA, EmptyInit>) return cond ? DB{} : fb();
    else if constexpr (std::is_same_v<DB, EmptyInit>) return cond ? fa() : DA{};
    else if constexpr (__is_base_of(_DotTag, DA) && std::is_same_v<DB, Any>) return cond ? Any{} : fb();
    else if constexpr (__is_base_of(_DotTag, DB) && std::is_same_v<DA, Any>) return cond ? fa() : Any{};
    else if constexpr (std::is_same_v<DA, Any> && (std::is_arithmetic_v<DB> || std::is_same_v<DB, std::string>)) return cond ? static_cast<DB>(fa()) : fb();
    else if constexpr (std::is_same_v<DB, Any> && (std::is_arithmetic_v<DA> || std::is_same_v<DA, std::string>)) return cond ? fa() : static_cast<DA>(fb());
    else if constexpr (std::is_same_v<DA, Any> || std::is_same_v<DB, Any>) return cond ? Any(fa()) : Any(fb());
    else if constexpr (std::is_base_of_v<DA, DB>) return cond ? fa() : static_cast<DA>(fb());
    else if constexpr (std::is_base_of_v<DB, DA>) return cond ? static_cast<DB>(fa()) : fb();
    else if constexpr (requires(const DA& a, const DB& b) { a.raw; b.raw; }) return cond ? Any(fa().raw) : Any(fb().raw);
    else if constexpr (std::is_arithmetic_v<DA> && std::is_arithmetic_v<DB>) {
        using R = std::common_type_t<DA, DB>;
        return cond ? static_cast<R>(fa()) : static_cast<R>(fb());
    } else if constexpr (std::is_convertible_v<DB, DA>) return cond ? fa() : static_cast<DA>(fb());
    else if constexpr (std::is_convertible_v<DA, DB>) return cond ? static_cast<DB>(fa()) : fb();
    else return cond ? Any(fa()) : Any(fb());
}
template <typename T, typename F>
inline auto withExtendedLifetime(const T& x, F&& f) {
    if constexpr (std::is_invocable_v<F, const T&>) return f(x);
    else return f();
}
template <typename Seq, typename Combine>
inline auto dict_from_pairs(const Seq& seq, Combine&& combine) {
    using El = std::decay_t<decltype(*seq.begin())>;
    if constexpr (requires { std::tuple_size<El>::value; }) {
        using K = std::decay_t<std::tuple_element_t<0, El>>;
        using V = std::decay_t<std::tuple_element_t<1, El>>;
        Dict<K, V> out;
        for (const auto& item : seq) {
            const auto& k = std::get<0>(item);
            const auto& v = std::get<1>(item);
            auto it = out.items.find(k);
            if (it == out.items.end()) out.items.emplace(k, v);
            else it->second = combine(it->second, v);
        }
        return out;
    } else {
        return Dict<Any, Any>{};
    }
}
template <typename Seq, typename KeyFn>
inline auto dict_grouping(const Seq& seq, KeyFn&& keyFn) {
    using El = std::decay_t<decltype(*seq.begin())>;
    using K = std::decay_t<decltype(keyFn(std::declval<const El&>()))>;
    Dict<K, Array<El>> out;
    for (const auto& item : seq) {
        out.items[keyFn(item)].append(item);
    }
    return out;
}
struct StringEncoding {
    std::uint64_t rawValue = 4;
    constexpr StringEncoding() = default;
    constexpr StringEncoding(std::uint64_t v) : rawValue(v) {}
    constexpr operator std::uint64_t() const { return rawValue; }
    inline static constexpr std::uint64_t ascii = 1;
    inline static constexpr std::uint64_t nextstep = 2;
    inline static constexpr std::uint64_t japaneseEUC = 3;
    inline static constexpr std::uint64_t utf8 = 4;
    inline static constexpr std::uint64_t isoLatin1 = 5;
    inline static constexpr std::uint64_t symbol = 6;
    inline static constexpr std::uint64_t nonLossyASCII = 7;
    inline static constexpr std::uint64_t shiftJIS = 8;
    inline static constexpr std::uint64_t isoLatin2 = 9;
    inline static constexpr std::uint64_t unicode = 10;
    inline static constexpr std::uint64_t utf16 = 10;
    inline static constexpr std::uint64_t windowsCP1251 = 11;
    inline static constexpr std::uint64_t windowsCP1252 = 12;
    inline static constexpr std::uint64_t windowsCP1253 = 13;
    inline static constexpr std::uint64_t windowsCP1254 = 14;
    inline static constexpr std::uint64_t windowsCP1250 = 15;
    inline static constexpr std::uint64_t iso2022JP = 21;
    inline static constexpr std::uint64_t macOSRoman = 30;
    inline static constexpr std::uint64_t utf16BigEndian = 0x90000100ULL;
    inline static constexpr std::uint64_t utf16LittleEndian = 0x94000100ULL;
    inline static constexpr std::uint64_t utf32 = 0x8c000100ULL;
    inline static constexpr std::uint64_t utf32BigEndian = 0x98000100ULL;
    inline static constexpr std::uint64_t utf32LittleEndian = 0x9c000100ULL;
};
inline Array<UnicodeScalar> unicode_scalars(const std::string& s) {
    Array<UnicodeScalar> out;
    out.items.reserve(s.size());
    for (unsigned char c : s) out.items.emplace_back(static_cast<std::uint32_t>(c));
    return out;
}
inline Array<UnicodeScalar> unicode_scalars(char c) {
    Array<UnicodeScalar> out;
    out.items.emplace_back(static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
    return out;
}
inline std::string string_from_bytes(const Data& d) {
    return std::string(d.bytes.begin(), d.bytes.end());
}
inline std::string string_from_bytes(const UnsafeRawBufferPointer& b) {
    if (!b.baseAddress || b.count <= 0) return {};
    return std::string(static_cast<const char*>(b.baseAddress), static_cast<std::size_t>(b.count));
}
template <typename T = Any>
struct UnsafeBufferPointer {
    const T* baseAddress = nullptr;
    std::int64_t count = 0;
    UnsafeBufferPointer() = default;
    UnsafeBufferPointer(const T* p) : baseAddress(p), count(0) {}
    template <typename _N> UnsafeBufferPointer(const T* p, _N n) : baseAddress(p), count(static_cast<std::int64_t>(n)) {}
    template <typename U> requires (!std::is_same_v<U, T>) UnsafeBufferPointer(const UnsafeBufferPointer<U>& o)
        : baseAddress(reinterpret_cast<const T*>(o.baseAddress)), count(o.count) {}
    template <typename _P, typename _N> requires (!__is_same(_P, T)) UnsafeBufferPointer(const _P* p, _N n) : baseAddress(static_cast<const T*>(static_cast<const void*>(p))), count(static_cast<std::int64_t>(n)) {}
    template <typename _P, typename _N> UnsafeBufferPointer(const std::optional<_P*>& p, _N n) : baseAddress(p ? reinterpret_cast<const T*>(*p) : nullptr), count(static_cast<std::int64_t>(n)) {}
    template <typename _P, typename _N> requires (!std::is_pointer_v<std::decay_t<_P>>)
    UnsafeBufferPointer(const _P& p, _N n) : count(static_cast<std::int64_t>(n)) {
        if constexpr (requires { p.ptr; }) baseAddress = reinterpret_cast<const T*>(p.ptr);
        else if constexpr (requires { p.baseAddress; }) baseAddress = reinterpret_cast<const T*>(p.baseAddress);
    }
    explicit UnsafeBufferPointer(const Array<T>& a) : baseAddress(a.items.data()), count(static_cast<std::int64_t>(a.items.size())) {}
    explicit UnsafeBufferPointer(const std::string& s) requires (std::is_same_v<T, std::uint8_t> || std::is_same_v<T, char>)
        : baseAddress(reinterpret_cast<const T*>(s.data())), count(static_cast<std::int64_t>(s.size())) {}
    template <typename _S> requires requires(const _S& s) { s.base; }
    explicit UnsafeBufferPointer(const _S&) {}
    const T* begin() const { return baseAddress; }
    const T* end() const { return baseAddress ? baseAddress + count : nullptr; }
    const T& operator[](std::size_t i) const { return baseAddress[i]; }
    template <typename _Seq>
    std::optional<Range<std::size_t>> firstRange(const _Seq& needle) const {
        if (!baseAddress || count <= 0) return std::nullopt;
        std::vector<T> pat;
        if constexpr (requires { needle.bytes; }) { for (auto b : needle.bytes) pat.push_back(static_cast<T>(b)); }
        else if constexpr (requires { needle.items; }) { for (auto b : needle.items) pat.push_back(static_cast<T>(b)); }
        else if constexpr (requires { needle.begin(); needle.end(); }) { for (auto b : needle) pat.push_back(static_cast<T>(b)); }
        if (pat.empty()) return Range<std::size_t>{0, 0};
        const std::size_t n = static_cast<std::size_t>(count);
        if (pat.size() > n) return std::nullopt;
        for (std::size_t i = 0; i + pat.size() <= n; ++i) {
            bool ok = true;
            for (std::size_t j = 0; j < pat.size(); ++j) {
                if (baseAddress[i + j] != pat[j]) { ok = false; break; }
            }
            if (ok) return Range<std::size_t>{i, i + pat.size()};
        }
        return std::nullopt;
    }
    template <typename _Seq, typename _A1, typename... _As>
    std::optional<Range<std::size_t>> firstRange(const _Seq& needle, const _A1&, const _As&...) const {
        return firstRange(needle);
    }
};
template <typename _T, typename _N> requires (!__is_same(std::remove_const_t<_T>, void)) UnsafeBufferPointer(const _T*, _N) -> UnsafeBufferPointer<_T>;
template <typename _T, typename _N> UnsafeBufferPointer(const std::optional<_T*>&, _N) -> UnsafeBufferPointer<std::remove_const_t<_T>>;
template <typename _N> UnsafeBufferPointer(const void*, _N) -> UnsafeBufferPointer<std::uint8_t>;
template <typename _P, typename _N> requires (!std::is_pointer_v<std::decay_t<_P>> && !is_optional_v<std::decay_t<_P>>) UnsafeBufferPointer(const _P&, _N) -> UnsafeBufferPointer<Any>;
template <typename _P, typename _N> UnsafeBufferPointer(const _P*, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename _P, typename _N> UnsafeBufferPointer(_P*, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename _P, typename _N> UnsafeBufferPointer(const std::optional<_P*>&, _N) -> UnsafeBufferPointer<std::conditional_t<std::is_void_v<std::remove_cv_t<_P>>, std::uint8_t, std::remove_cv_t<_P>>>;
template <typename T> UnsafeBufferPointer(const Array<T>&) -> UnsafeBufferPointer<T>;
template <typename C> UnsafeBufferPointer(const Slice<C>&) -> UnsafeBufferPointer<std::uint8_t>;
UnsafeBufferPointer(const std::string&) -> UnsafeBufferPointer<std::uint8_t>;
template <typename T>
inline std::string string_from_bytes(const UnsafeBufferPointer<T>& b) {
    if (!b.baseAddress || b.count <= 0) return {};
    return std::string(reinterpret_cast<const char*>(b.baseAddress), static_cast<std::size_t>(b.count));
}
template <typename... A>
inline std::string folding(const std::string& s, A&&...) {
    return lowercased(s);
}
template <typename T, typename U>
inline Array<Array<T>> split_seq(const Array<T>& a, const U& sep, bool omittingEmpty = true) {
    Array<Array<T>> out;
    Array<T> cur;
    for (const auto& x : a.items) {
        bool eq = false;
        if constexpr (requires { x == sep; }) eq = (x == sep);
        else if constexpr (requires { x.value == sep.value; }) eq = (x.value == sep.value);
        if (eq) {
            if (!omittingEmpty || !cur.items.empty()) out.items.push_back(std::move(cur));
            cur = Array<T>{};
        } else {
            cur.items.push_back(x);
        }
    }
    if (!omittingEmpty || !cur.items.empty()) out.items.push_back(std::move(cur));
    return out;
}
template <typename F>
inline Array<std::string> split_seq(const std::string& s, bool omittingEmpty, F&& pred) {
    Array<std::string> out;
    std::string cur;
    for (char c : s) {
        bool hit = false;
        if constexpr (!std::is_void_v<decltype(pred(c))>) hit = static_cast<bool>(pred(c));
        if (hit) {
            if (!omittingEmpty || !cur.empty()) out.items.push_back(std::move(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!omittingEmpty || !cur.empty()) out.items.push_back(std::move(cur));
    return out;
}
inline bool char_is_newline(char c) { return c == '\n' || c == '\r'; }
inline bool char_is_newline(const std::string& s) { return !s.empty() && (s[0] == '\n' || s[0] == '\r'); }
template <typename T> inline bool char_is_newline(const T&) { return false; }
inline bool char_is_number(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
inline bool char_is_number(const std::string& s) { return !s.empty() && std::isdigit(static_cast<unsigned char>(s[0])) != 0; }
template <typename T> inline bool char_is_number(const T&) { return false; }
template <typename T = std::int64_t>
using ClosedRange = Range<T>;
template <typename T>
inline std::string string_from_bytes(const Array<T>& a) {
    std::string s;
    s.reserve(a.items.size());
    for (const auto& c : a.items) {
        if constexpr (std::is_convertible_v<T, char>) s.push_back(static_cast<char>(c));
    }
    return s;
}
template <typename T>
inline T* opt_ptr(const std::optional<T*>& p) { return p.value_or(nullptr); }
template <typename T>
inline T* opt_ptr(T* p) { return p; }
inline void* opt_ptr(std::nullopt_t) { return nullptr; }
inline void* opt_ptr(std::nullptr_t) { return nullptr; }
template <typename T>
inline T* opt_ptr(Array<T>& a) { return a.items.data(); }
template <typename T>
inline const T* opt_ptr(const Array<T>& a) { return a.items.data(); }
inline const char* opt_ptr(const std::string& s) { return s.c_str(); }
template <typename T>
requires (!std::is_pointer_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, std::nullopt_t> && !std::is_same_v<std::decay_t<T>, std::nullptr_t> && !std::is_same_v<std::decay_t<T>, std::string>)
inline void* opt_ptr(const T& v) {
    if constexpr (requires { v.ptr; }) return const_cast<void*>(static_cast<const void*>(v.ptr));
    else return const_cast<void*>(static_cast<const void*>(&v));
}
template <typename T = Any>
struct Slice {
    using __ftl_lazy_members = void;
    T base{};
    std::vector<char> items{};
    std::optional<char> first{};
    template <typename... Args> std::optional<char> _eat(Args&&...) { return std::nullopt; }
    template <typename... Args> std::optional<char> _eatSequence(Args&&...) { return std::nullopt; }
    template <typename... Args> std::optional<Slice> _eatWhile(Args&&...) { return std::nullopt; }
    template <typename X> std::optional<std::size_t> lastIndex(const X&) const { return std::nullopt; }
    template <typename X> bool elementsEqual(const X&) const { return false; }
    template <typename R> Slice operator[](const R&) const { return *this; }
    Slice operator()() const { return *this; }
    template <typename U>
    Slice& operator=(const U&) { return *this; }
    template <typename U>
    Array<U> operator+(const Array<U>& o) const requires requires { base.items; } { return base + o; }
    template <typename O, typename F> Array<Any> difference(const O&, F&&) const { return {}; }
    Slice reversed() const { return *this; }
    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    auto begin() const { return items.begin(); }
    auto end() const { return items.end(); }
    std::string string() const { return ""; }
    IndicesProp indices() const { return IndicesProp{0}; }
};
template <typename T>
Array(const Slice<Array<T>>&) -> Array<T>;
inline std::optional<Range<std::size_t>> str_range(const std::string& s, const std::string& pat) {
    auto pos = s.find(pat);
    if (pos == std::string::npos) return std::nullopt;
    return Range<std::size_t>{pos, pos + pat.size()};
}
template <typename _A, typename _B>
    requires (std::is_same_v<std::decay_t<_A>, Any> && std::is_same_v<std::decay_t<_B>, Any>)
inline std::optional<Range<std::size_t>> str_range(const _A&, const _B&) { return std::nullopt; }
inline std::optional<Range<std::size_t>> str_range(const Data& d, const Data& pat) {
    if (pat.bytes.empty() || pat.bytes.size() > d.bytes.size()) return std::nullopt;
    auto it = std::search(d.bytes.begin(), d.bytes.end(), pat.bytes.begin(), pat.bytes.end());
    if (it == d.bytes.end()) return std::nullopt;
    std::size_t pos = static_cast<std::size_t>(it - d.bytes.begin());
    return Range<std::size_t>{pos, pos + pat.bytes.size()};
}
template <typename O, typename A, typename... Rest>
    requires (!std::is_same_v<std::decay_t<O>, std::string> && !std::is_same_v<std::decay_t<O>, Data> &&
              !std::is_convertible_v<A, std::string>)
inline std::optional<Range<std::int64_t>> str_range(const O&, const A&, const Rest&...) { return std::nullopt; }
template <typename O>
    requires (!std::is_same_v<std::decay_t<O>, std::string> && !std::is_same_v<std::decay_t<O>, Data> &&
              requires(const O& o) { o.raw; })
inline auto str_range(const O& o, const std::string& pat) {
    struct _NSR {
        std::size_t location;
        std::size_t length;
        std::size_t lowerBound() const { return location; }
        std::size_t upperBound() const { return location + length; }
        template <typename _R> requires (!std::is_same_v<std::decay_t<_R>, _NSR> && requires(_R r) { r.location; r.length; })
        operator _R() const { return _R{location, length}; }
    };
    std::string s = to_string(o);
    auto pos = s.find(pat);
    if (pos == std::string::npos) return _NSR{static_cast<std::size_t>(-1), 0};
    return _NSR{pos, pat.size()};
}
inline void replace_subrange(std::string& s, const Range<std::size_t>& r, const std::string& rep) {
    if (r.lowerBound <= s.size() && r.upperBound <= s.size() && r.lowerBound <= r.upperBound) {
        s.replace(r.lowerBound, r.upperBound - r.lowerBound, rep);
    }
}
template <typename R>
inline void replace_subrange(Data& d, const R& r, const Data& rep) {
    std::size_t lo = static_cast<std::size_t>(r.lowerBound);
    std::size_t hi = static_cast<std::size_t>(r.upperBound);
    if (lo > d.bytes.size()) lo = d.bytes.size();
    if (hi > d.bytes.size()) hi = d.bytes.size();
    if (hi < lo) hi = lo;
    d.bytes.erase(d.bytes.begin() + static_cast<std::ptrdiff_t>(lo), d.bytes.begin() + static_cast<std::ptrdiff_t>(hi));
    d.bytes.insert(d.bytes.begin() + static_cast<std::ptrdiff_t>(lo), rep.bytes.begin(), rep.bytes.end());
}
template <typename T, typename R, typename Seq>
inline void replace_subrange(Array<T>& a, const R& r, const Seq& rep) {
    std::size_t lo = static_cast<std::size_t>(r.lowerBound);
    std::size_t hi = static_cast<std::size_t>(r.upperBound);
    if (lo > a.items.size()) lo = a.items.size();
    if (hi > a.items.size()) hi = a.items.size();
    if (hi < lo) hi = lo;
    a.items.erase(a.items.begin() + static_cast<std::ptrdiff_t>(lo), a.items.begin() + static_cast<std::ptrdiff_t>(hi));
    std::vector<T> tmp;
    for (const auto& x : rep) tmp.push_back(static_cast<T>(x));
    a.items.insert(a.items.begin() + static_cast<std::ptrdiff_t>(lo), tmp.begin(), tmp.end());
}
template <typename D, typename R, typename Seq>
inline void replace_subrange(D&, const R&, const Seq&) {}
template <typename... _A>
inline void assert_(_A&&...) {}
inline std::uint8_t ascii_byte(const std::string& s) {
    return s.empty() ? 0 : static_cast<std::uint8_t>(s[0]);
}
inline std::uint8_t ascii_byte(char c) { return static_cast<std::uint8_t>(c); }
inline std::uint8_t ascii_byte(int c) { return static_cast<std::uint8_t>(c); }
inline std::uint8_t ascii_byte(const UnicodeScalar& u) { return static_cast<std::uint8_t>(u.value); }
template <typename _T> requires std::is_integral_v<std::decay_t<_T>>
inline char to_char(_T c) { return static_cast<char>(c); }
inline char to_char(const std::string& s) { return s.empty() ? '\0' : s[0]; }
inline char to_char(std::string_view s) { return s.empty() ? '\0' : s[0]; }
inline char to_char(const Any&) { return '\0'; }
template <typename _T>
inline bool is_nil(const _T& v) {
    using D = std::decay_t<_T>;
    if constexpr (is_optional_v<D>) return !v.has_value();
    else if constexpr (std::is_pointer_v<D>) return v == nullptr;
    else if constexpr (std::is_same_v<D, std::nullptr_t> || std::is_same_v<D, std::nullopt_t>) return true;
    else return false;
}
inline bool char_is_ascii_letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
inline bool char_is_ascii_letter(const std::string& s) { return !s.empty() && char_is_ascii_letter(s[0]); }
inline bool char_is_ascii_digit(char c) { return c >= '0' && c <= '9'; }
inline bool char_is_ascii_digit(const std::string& s) { return !s.empty() && char_is_ascii_digit(s[0]); }
template <typename P>
inline auto base_address(P&& p) {
    if constexpr (requires { p.baseAddress(); }) return p.baseAddress();
    else if constexpr (requires { p.baseAddress; }) return p.baseAddress;
    else if constexpr (std::is_pointer_v<std::decay_t<P>>) return p;
    else return static_cast<void*>(nullptr);
}
template <typename... _A>
inline void assertionFailure(_A&&...) {}
inline bool char_is_uppercase(char c) { return c >= 'A' && c <= 'Z'; }
inline bool char_is_uppercase(const std::string& s) { return !s.empty() && char_is_uppercase(s[0]); }
inline bool char_is_lowercase(char c) { return c >= 'a' && c <= 'z'; }
inline bool char_is_lowercase(const std::string& s) { return !s.empty() && char_is_lowercase(s[0]); }
template <typename T>
inline std::string formatted(const T& x) {
    if constexpr (requires { x.formatted(); }) return x.formatted();
    else return to_string(x);
}
template <typename T>
inline auto take_unmanaged(const T& v) {
    if constexpr (requires { v.takeRetainedValue(); }) return v.takeRetainedValue();
    else return v;
}
template <typename C>
inline auto full_slice(const C& c) {
    return c;
}
template <typename D>
inline std::size_t dirent_namlen(const D& d) {
    if constexpr (requires { d.d_namlen; }) return static_cast<std::size_t>(d.d_namlen);
    else return std::strlen(d.d_name);
}
template <typename T>
inline std::string base64_encoded(const T& x) {
    if constexpr (is_optional_v<std::decay_t<T>>) {
        return x.has_value() ? base64_encoded(*x) : std::string{};
    } else if constexpr (requires { x.base64EncodedString(); }) {
        return x.base64EncodedString();
    } else {
        return std::string{};
    }
}
template <typename T, typename F>
inline auto with_unsafe_bytes(const T& v, F&& f) {
    if constexpr (requires { v.withUnsafeBytes(f); }) {
        return v.withUnsafeBytes(std::forward<F>(f));
    } else if constexpr (requires { v.bytes(); v.length(); }) {
        UnsafeRawBufferPointer bp{v.bytes(), static_cast<std::size_t>(v.length())};
        return f(bp);
    } else if constexpr (requires { v.data(); v.size(); }) {
        UnsafeRawBufferPointer bp{v.data(), static_cast<std::size_t>(v.size()) * sizeof(*v.data())};
        return f(bp);
    } else if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        UnsafeRawBufferPointer bp{static_cast<const void*>(v), 0};
        return f(bp);
    } else {
        UnsafeRawBufferPointer bp{&v, sizeof(v)};
        return f(bp);
    }
}
template <typename C, typename V>
inline bool set_is_disjoint(const C& c, const V& v) {
    if constexpr (std::is_integral_v<std::decay_t<C>>) {
        if constexpr (requires { v.items; }) {
            C m = 0;
            for (const auto& x : v.items) m |= static_cast<C>(x);
            return (c & m) == 0;
        } else {
            return (c & static_cast<C>(v)) == 0;
        }
    } else if constexpr (requires { c.isDisjoint(v); }) {
        return c.isDisjoint(v);
    } else if constexpr (requires { c.begin(); c.end(); }) {
        for (const auto& x : c) if (set_contains(v, x)) return false;
        return true;
    } else {
        return true;
    }
}
template <typename T> inline T byte_swapped(T x) {
    if constexpr (sizeof(T) == 2) return static_cast<T>(__builtin_bswap16(static_cast<std::uint16_t>(x)));
    else if constexpr (sizeof(T) == 4) return static_cast<T>(__builtin_bswap32(static_cast<std::uint32_t>(x)));
    else if constexpr (sizeof(T) == 8) return static_cast<T>(__builtin_bswap64(static_cast<std::uint64_t>(x)));
    else return x;
}
template <typename T> inline T big_endian(T x) { return byte_swapped(x); }
template <typename T> inline T little_endian(T x) { return x; }
template <typename F>
inline auto with_utf8(const std::string& s, F&& f) {
    UnsafeBufferPointer<std::uint8_t> bp{reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
    return f(bp);
}
template <typename F>
inline auto with_utf8(std::string& s, F&& f) {
    UnsafeBufferPointer<std::uint8_t> bp{reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
    return f(bp);
}
template <typename F>
inline auto autoreleasepool(F&& f) {
    return f();
}
inline std::string removing_prefix(const std::string& s, const std::string& pfx) {
    return (!pfx.empty() && s.rfind(pfx, 0) == 0) ? s.substr(pfx.size()) : s;
}
template <typename C, typename R>
inline void remove_subrange(C&& c, const R& r) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        std::size_t lo = static_cast<std::size_t>(r.lowerBound);
        std::size_t hi = static_cast<std::size_t>(r.upperBound);
        if (lo > c.size()) lo = c.size();
        if (hi > c.size()) hi = c.size();
        if (hi > lo) c.erase(lo, hi - lo);
    } else if constexpr (requires { c.removeSubrange(r); }) {
        c.removeSubrange(r);
    }
}
#ifndef FTLC_SWIFT_OBJC_CLASSES
template <typename... A> inline void* make_cg_event(A&&...) { return nullptr; }
#endif
template <typename... A> inline void* make_cg_image(A&&...) { return nullptr; }
template <typename C>
inline auto enumerated(const C& c) {
    if constexpr (std::is_same_v<std::decay_t<C>, std::string>) {
        Array<std::pair<std::size_t, char>> out;
        out.items.reserve(c.size());
        for (std::size_t i = 0; i < c.size(); ++i) out.items.emplace_back(i, c[i]);
        return out;
    } else if constexpr (requires { c.enumerated(); }) {
        return c.enumerated();
    } else if constexpr (requires { c.begin(); c.end(); }) {
        using E = std::decay_t<decltype(*c.begin())>;
        Array<std::pair<std::size_t, E>> out;
        std::size_t idx = 0;
        for (const auto& el : c) out.items.emplace_back(idx++, el);
        return out;
    } else {
        return Array<std::pair<std::size_t, Any>>{};
    }
}
template <typename T>
inline decltype(auto) hash_value(const T& x) {
    if constexpr (std::is_same_v<std::decay_t<T>, std::string>) return static_cast<std::int64_t>(std::hash<std::string>{}(x));
    else if constexpr (std::is_arithmetic_v<std::decay_t<T>> || std::is_enum_v<std::decay_t<T>>) return static_cast<std::int64_t>(x);
    else if constexpr (requires { x.hash(); }) return x.hash();
    else if constexpr (requires { x.hash; }) return (x.hash);
    else if constexpr (requires { x.hashValue(); }) return static_cast<std::int64_t>(x.hashValue());
    else if constexpr (requires { x.hashValue; }) return static_cast<std::int64_t>(x.hashValue);
    else return static_cast<std::int64_t>(0);
}
template <typename C, typename V>
inline void set_remove(C&& c, const V& v) {
    if constexpr (std::is_integral_v<std::decay_t<C>>) {
        if constexpr (std::is_lvalue_reference_v<C> && !std::is_const_v<std::remove_reference_t<C>>) {
            c &= ~static_cast<std::decay_t<C>>(v);
        }
    } else if constexpr (requires { c.remove(v); }) {
        c.remove(v);
    }
}
inline std::optional<std::string> removing_percent_encoding(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    auto hex = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int hi = hex(s[i + 1]), lo = hex(s[i + 2]);
            if (hi >= 0 && lo >= 0) { out.push_back(static_cast<char>((hi << 4) | lo)); i += 2; continue; }
        }
        out.push_back(s[i]);
    }
    return out;
}
template <typename T>
inline std::optional<std::string> removing_percent_encoding(const std::optional<T>& s) {
    if (!s.has_value()) return std::nullopt;
    return removing_percent_encoding(*s);
}
template <typename P, typename F>
inline auto with_memory_rebound(P ptr, std::int64_t count, F&& fn) {
    if constexpr (std::is_pointer_v<std::decay_t<P>>) {
        using Elem = std::remove_cv_t<std::remove_pointer_t<std::decay_t<P>>>;
        return fn(UnsafeMutablePointer<Elem>{const_cast<Elem*>(ptr)});
    } else if constexpr (requires { ptr.withMemoryRebound(Any{}, count, fn); }) {
        return ptr.withMemoryRebound(Any{}, count, std::forward<F>(fn));
    } else {
        return fn(ptr);
    }
}
template <typename CS = Any>
inline std::optional<std::string> adding_percent_encoding(const std::string& s, const CS& = {}) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/' || c == ':') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 0xf]);
        }
    }
    return out;
}
template <typename Opt, typename CS = Any>
requires is_optional_v<std::decay_t<Opt>>
inline std::optional<std::string> adding_percent_encoding(const Opt& s, const CS& cs = {}) {
    if (!s.has_value()) return std::nullopt;
    return adding_percent_encoding(static_cast<std::string>(*s), cs);
}
struct EmptyInit {
    template <typename T> operator Array<T>() const { return Array<T>{}; }
    template <typename K, typename V> operator Dict<K, V>() const { return Dict<K, V>{}; }
    template <typename T> operator Set<T>() const { return Set<T>{}; }
    template <typename T> operator std::optional<T>() const { return std::nullopt; }
    operator unsigned long() const { return 0; }
    operator unsigned int() const { return 0; }
    operator std::int64_t() const { return 0; }
    operator Any() const { return Any{}; }
    const Any* begin() const { return nullptr; }
    const Any* end() const { return nullptr; }
    std::size_t size() const { return 0; }
    bool empty() const { return true; }
    template <typename F> EmptyInit filter(F&&) const { return {}; }
    template <typename F> EmptyInit map(F&&) const { return {}; }
    template <typename K> Any operator[](const K&) const { return Any{}; }
    template <typename T> friend bool operator==(const T& v, const EmptyInit&) {
        if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) return static_cast<std::int64_t>(v) == 0;
        else if constexpr (requires { v.empty(); }) return v.empty();
        else if constexpr (requires { v.isEmpty(); }) return v.isEmpty();
        else return false;
    }
    template <typename T> friend bool operator!=(const T& v, const EmptyInit& e) { return !(v == e); }
    template <typename T> friend bool operator==(const EmptyInit& e, const T& v) { return v == e; }
    template <typename T> friend bool operator!=(const EmptyInit& e, const T& v) { return !(v == e); }
};
template <typename T = Any>
struct Sequence {};
struct Mirror {
    enum class DisplayStyle { struct_, class_, enum_, tuple, optional, collection, dictionary, set };
    struct Child {
        std::optional<std::string> label{};
        Any value{};
    };
    Array<Child> children{};
    std::optional<DisplayStyle> displayStyle = std::nullopt;
    template <typename T>
    explicit Mirror(const T&) {}
};
using NSMutableArray = Array<Any>;
struct VoidVal {};
template <typename F>
inline auto void_safe_eval(F&& fn) {
    if constexpr (std::is_void_v<decltype(fn())>) {
        fn();
        return VoidVal{};
    } else {
        return fn();
    }
}
template <typename S = Any, typename F = Any>
struct Result {
    std::optional<S> _val{};
    std::optional<F> _err{};
    bool ok = false;
    bool isSuccess = false;
    Result() = default;
    template <typename _S = S> requires (std::is_same_v<std::decay_t<_S>, S> && std::is_copy_constructible_v<_S>)
    Result(const _S& v) : _val(std::in_place, v), ok(true), isSuccess(true) {}
    Result(S&& v) : _val(std::in_place, std::move(v)), ok(true), isSuccess(true) {}
    template <typename S2, typename F2>
    requires (!std::is_same_v<Result<S2, F2>, Result> &&
              (std::is_same_v<S2, Any> || std::is_convertible_v<S2, S>) &&
              (std::is_same_v<F2, Any> || std::is_convertible_v<F2, F>))
    Result(const Result<S2, F2>& r) : ok(r.ok), isSuccess(r.isSuccess) {
        if constexpr (std::is_same_v<S2, Any>) { if (r._val.has_value()) _val.emplace(); }
        else if (r._val.has_value()) _val.emplace(static_cast<S>(*r._val));
        if constexpr (std::is_same_v<F2, Any>) { if (r._err.has_value()) _err.emplace(); }
        else if (r._err.has_value()) _err.emplace(static_cast<F>(*r._err));
    }
    template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
    Result(const _D&) : ok(true), isSuccess(true) {}
    S get() const { return _val.has_value() ? *_val : S{}; }
    std::optional<S> successValue() const {
        if constexpr (std::is_copy_constructible_v<S>) return (ok && _val.has_value()) ? _val : std::nullopt;
        else return std::nullopt;
    }
    std::optional<F> failureValue() const {
        return ok ? std::nullopt : (_err.has_value() ? _err : std::optional<F>(std::in_place, F{}));
    }
    template <typename SFn, typename FFn>
    auto handle(SFn&& s_fn, FFn&& f_fn) const {
        using SR = std::decay_t<decltype(s_fn(*_val))>;
        using FR = std::decay_t<decltype(f_fn(*_err))>;
        if constexpr (std::is_void_v<SR> && std::is_void_v<FR>) {
            if (ok && _val.has_value()) s_fn(*_val);
            else if (_err.has_value()) f_fn(*_err);
            else f_fn(F{});
        } else if constexpr (std::is_same_v<SR, FR>) {
            return (ok && _val.has_value()) ? s_fn(*_val) : (_err.has_value() ? f_fn(*_err) : f_fn(F{}));
        } else if constexpr (std::is_convertible_v<FR, SR>) {
            return (ok && _val.has_value()) ? s_fn(*_val) : static_cast<SR>(_err.has_value() ? f_fn(*_err) : f_fn(F{}));
        } else if constexpr (std::is_convertible_v<SR, FR>) {
            return (ok && _val.has_value()) ? static_cast<FR>(s_fn(*_val)) : (_err.has_value() ? f_fn(*_err) : f_fn(F{}));
        } else {
            return (ok && _val.has_value()) ? Any(s_fn(*_val)) : Any(_err.has_value() ? f_fn(*_err) : f_fn(F{}));
        }
    }
    template <typename U = S>
    static Result success(U&& v) {
        Result r;
        if constexpr (std::is_constructible_v<S, U&&>) {
            r._val.emplace(std::forward<U>(v));
            r.ok = true;
            r.isSuccess = true;
        }
        return r;
    }
    template <typename U = F>
    static Result failure(U&& e) {
        Result r;
        if constexpr (std::is_constructible_v<F, U&&>) r._err.emplace(std::forward<U>(e));
        r.ok = false;
        r.isSuccess = false;
        return r;
    }
};
template <typename F>
struct Result<void, F> {
    F error{};
    bool ok = true;
    bool isSuccess = true;
    Result() = default;
    template <typename T>
    Result(const Result<T, F>&) {}
    template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
    Result(const _D&) {}
    void get() const {}
    operator Result<Any, F>() const { return ok ? Result<Any, F>::success(Any{}) : Result<Any, F>::failure(error); }
    static Result success(VoidVal) { return Result{}; }
    template <typename SFn, typename FFn>
    auto handle(SFn&& s_fn, FFn&& f_fn) const {
        using SR = std::decay_t<decltype(s_fn(std::tuple<>{}))>;
        using FR = std::decay_t<decltype(f_fn(error))>;
        if constexpr (std::is_void_v<SR> && std::is_void_v<FR>) {
            if (ok) s_fn(std::tuple<>{}); else f_fn(error);
        } else if constexpr (std::is_same_v<SR, FR>) {
            return ok ? s_fn(std::tuple<>{}) : f_fn(error);
        } else if constexpr (std::is_convertible_v<FR, SR>) {
            return ok ? s_fn(std::tuple<>{}) : static_cast<SR>(f_fn(error));
        } else if constexpr (std::is_convertible_v<SR, FR>) {
            return ok ? static_cast<FR>(s_fn(std::tuple<>{})) : f_fn(error);
        } else {
            return ok ? Any(s_fn(std::tuple<>{})) : Any(f_fn(error));
        }
    }
    static Result success() { return {}; }
    static Result failure(const F& e) { Result r; r.error = e; r.ok = false; r.isSuccess = false; return r; }
    template <typename U> static Result failure(const U&) { Result r; r.ok = false; r.isSuccess = false; return r; }
};
struct ResultFactory {
    template <typename S>
    struct SuccessBox {
        S val;
        template <typename T, typename E> operator Result<T, E>() const {
            if constexpr (__is_same(S, Result<T, E>)) return val;
            else if constexpr (requires { val._val; val.ok; }) return val.ok && val._val ? Result<T, E>::success(static_cast<T>(*val._val)) : Result<T, E>::failure(E{});
            else return Result<T, E>::success(static_cast<T>(val));
        }
        operator Any() const { return Any{}; }
    };
    template <typename E>
    struct FailureBox {
        E err;
        template <typename T, typename F> operator Result<T, F>() const { return Result<T, F>::failure(err); }
        operator Any() const { return Any{}; }
    };
    template <typename S> static SuccessBox<S> success(S v) { return SuccessBox<S>{std::move(v)}; }
    static Result<void, AnyError> success() { return Result<void, AnyError>::success(); }
    template <typename E> static FailureBox<E> failure(E e) { return FailureBox<E>{std::move(e)}; }
};
template <typename F>
inline auto result_success_eval(F&& fn) {
    if constexpr (std::is_void_v<decltype(fn())>) {
        fn();
        return ResultFactory::success();
    } else {
        return ResultFactory::success(fn());
    }
}
template <typename _R, typename F>
inline _R result_success_eval(F&& fn) {
    if constexpr (std::is_void_v<decltype(fn())>) {
        fn();
        return _R{};
    } else {
        return _R::success(fn());
    }
}
template <typename S, typename F>
inline bool result_is_success(const Result<S, F>& r) {
    if constexpr (std::is_void_v<S>) return r.ok;
    else return r.ok && r._val.has_value();
}
template <typename S, typename F>
inline bool result_is_success(const std::optional<Result<S, F>>& r) {
    return r.has_value() && result_is_success(*r);
}
template <typename T>
inline bool result_is_success(const T&) { return false; }
template <typename S, typename F>
inline auto result_value(const Result<S, F>& r) {
    if constexpr (std::is_void_v<S>) return Any{};
    else return r.get();
}
template <typename S, typename F>
inline auto result_value(const std::optional<Result<S, F>>& r) {
    if constexpr (std::is_void_v<S>) return Any{};
    else return r.has_value() ? r->get() : S{};
}
template <typename T>
inline Any result_value(const T&) { return Any{}; }
template <typename S, typename F>
inline F result_error(const Result<S, F>& r) {
    if constexpr (std::is_void_v<S>) return r.error;
    else return r._err.has_value() ? *r._err : F{};
}
template <typename S, typename F>
inline F result_error(const std::optional<Result<S, F>>& r) {
    return r.has_value() ? result_error(*r) : F{};
}
template <typename T>
inline AnyError result_error(const T&) { return AnyError{}; }
template <typename S, typename F, typename Fn>
inline auto map(const Result<S, F>& r, Fn&& fn) {
    if constexpr (std::is_void_v<S>) {
        using R = std::decay_t<decltype(fn())>;
        return r.ok ? Result<R, F>::success(fn()) : Result<R, F>::failure(result_error(r));
    } else {
        using R = std::decay_t<decltype(fn(*r._val))>;
        return (r.ok && r._val.has_value()) ? Result<R, F>::success(fn(*r._val)) : Result<R, F>::failure(result_error(r));
    }
}
namespace CInterop {
using PlatformChar = char;
using Mode = std::uint16_t;
}  // namespace CInterop

struct _FpSign {
    bool neg = false;
    template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
    bool operator==(_D) const { return neg; }
    template <typename _D> requires __is_base_of(_DotTag, std::decay_t<_D>)
    bool operator!=(_D) const { return !neg; }
};
template <typename _X>
inline auto fp_sign(const _X& x) {
    if constexpr (std::is_arithmetic_v<std::decay_t<_X>>) return _FpSign{x < 0};
    else if constexpr (requires { x.sign(); }) return x.sign();
    else if constexpr (requires { x.sign; }) return x.sign;
    else return _FpSign{false};
}
template <typename _X>
inline auto magnitude(const _X& x) {
    if constexpr (std::is_signed_v<std::decay_t<_X>>) return x < 0 ? -x : x;
    else if constexpr (std::is_arithmetic_v<std::decay_t<_X>>) return x;
    else if constexpr (requires { x.magnitude(); }) return x.magnitude();
    else if constexpr (requires { x.magnitude; }) return x.magnitude;
    else return 0.0;
}
template <typename _X>
inline double atan2(const _X&, const Any&) { return 0.0; }
inline double atan2(const Any&, const Any&) { return 0.0; }
template <typename _X>
inline bool is_null(const _X& x) {
    if constexpr (requires { x.isNull(); }) return x.isNull();
    else if constexpr (requires { x.isNull; }) return x.isNull;
    else return false;
}
template <typename _X>
inline bool is_infinite(const _X& x) {
    if constexpr (requires { x.isInfinite; }) return x.isInfinite;
    else if constexpr (requires { x.origin; x.size; }) return std::isinf(static_cast<double>(x.size.width)) || std::isinf(static_cast<double>(x.size.height));
    else return std::isinf(static_cast<double>(x));
}
template <typename _X>
inline auto swift_sqrt(const _X& x) {
    if constexpr (requires { x.x; x.y; x.z; x.w; }) return _X(std::sqrt(x.x), std::sqrt(x.y), std::sqrt(x.z), std::sqrt(x.w));
    else if constexpr (requires { x.x; x.y; x.z; }) return _X(std::sqrt(x.x), std::sqrt(x.y), std::sqrt(x.z));
    else if constexpr (requires { x.x; x.y; }) return _X(std::sqrt(x.x), std::sqrt(x.y));
    else return std::sqrt(static_cast<double>(x));
}
}  // namespace swiftrt
template <typename _L, typename _E>
requires (std::is_same_v<std::decay_t<_L>, std::exception> &&
          !std::is_same_v<std::decay_t<_E>, std::exception> &&
          !__is_base_of(_DotTag, std::decay_t<_E>))
inline bool operator==(const _L&, const _E&) { return false; }
template <typename _L, typename _E>
requires (std::is_same_v<std::decay_t<_L>, std::exception> &&
          !std::is_same_v<std::decay_t<_E>, std::exception> &&
          !__is_base_of(_DotTag, std::decay_t<_E>))
inline bool operator!=(const _L&, const _E&) { return true; }
inline bool operator>=(char c, const std::string& s) { return !s.empty() && c >= s[0]; }
inline bool operator<=(char c, const std::string& s) { return !s.empty() && c <= s[0]; }
inline bool operator>(char c, const std::string& s) { return !s.empty() && c > s[0]; }
inline bool operator<(char c, const std::string& s) { return !s.empty() && c < s[0]; }
using CChar = char;
using CInt = int;
using CUInt = unsigned int;
using CShort = short;
using CLong = long;
using CUnsignedLong = unsigned long;
using COffT = std::int64_t;
inline int& system_errno = errno;
namespace Unicode = swiftrt::Unicode;
using swiftrt::Any;
using swiftrt::AnyError;
using swiftrt::Array;
using swiftrt::ArraySlice;
using swiftrt::ClosedRange;
using swiftrt::CountableRange;
using swiftrt::CountableClosedRange;
using swiftrt::Codable;
using swiftrt::CodingKey;
using swiftrt::CodingUserInfoKey;
using swiftrt::CustomStringConvertible;
using swiftrt::Data;
using swiftrt::Date;
using swiftrt::DispatchQueue;
using swiftrt::DispatchGroup;
using swiftrt::OperationQueue;
using swiftrt::DispatchTime;
using swiftrt::timedOut;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::CFAbsoluteTimeGetCurrent;
#endif
using Error = swiftrt::AnyError;
using swiftrt::Decodable;
using swiftrt::Decoder;
using swiftrt::Encodable;
using swiftrt::Encoder;
using swiftrt::Equatable;
using swiftrt::FileHandle;
#ifndef FTLC_UT_fatalError
using swiftrt::fatalError;
#endif
using swiftrt::FileManager;
using swiftrt::Hashable;
using swiftrt::Hasher;
using swiftrt::init;
using swiftrt::value;
using swiftrt::KeyedDecodingContainer;
using swiftrt::ManagedBuffer;
using swiftrt::Never;
namespace Darwin = swiftrt::Darwin;
namespace Swift = swiftrt::Swift;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::NSRegularExpression;
using swiftrt::NSString;
#endif
using swiftrt::ObjCBool;
using swiftrt::numericCast;
using swiftrt::Swift::min;
using swiftrt::Swift::max;
using swiftrt::op_range;
using swiftrt::ObjectIdentifier;
using swiftrt::print;
using swiftrt::preconditionFailure;
using swiftrt::precondition;
using swiftrt::_isDebugAssertConfiguration;
using swiftrt::_slowPath;
using swiftrt::_fastPath;
using swiftrt::withUnsafeBytes;
using swiftrt::ProcessInfo;
using swiftrt::Range;
using swiftrt::ClosedRange;
using swiftrt::readLine;
using swiftrt::Sequence;
using swiftrt::Set;
using swiftrt::SingleValueDecodingContainer;
using swiftrt::Slice;
using swiftrt::TaskLocal;
using swiftrt::TimeZone;
using swiftrt::Locale;
using swiftrt::ComparisonResult;
using swiftrt::URLResourceValues;
using swiftrt::URLResourceKey;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::NSMutableArray;
#endif
using swiftrt::KeyPath;
using swiftrt::KeyValuePairs;
using swiftrt::Mirror;
using swiftrt::WritableKeyPath;
using swiftrt::ReferenceWritableKeyPath;
using swiftrt::UnsafeRawPointer;
using swiftrt::UnsafeMutableRawPointer;
using swiftrt::UnkeyedDecodingContainer;
using swiftrt::UnsafeMutablePointer;
using swiftrt::UnsafeMutableRawBufferPointer;
using swiftrt::UnsafePointer;
using swiftrt::UnsafeRawBufferPointer;
using swiftrt::URL;
using swiftrt::UTF8;
using swiftrt::UUID;
using swiftrt::UnicodeScalar;
using swiftrt::CharacterSet;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::NSLock;
#endif
using swiftrt::now;
#else
using swiftrt::AddressedEnvelope;
using swiftrt::AddressAllocator;
using swiftrt::Any;
using swiftrt::applicationSupportDirectory;
using swiftrt::ArchiveWriter;
using swiftrt::ArrayValue;
using swiftrt::AsyncLock;
using swiftrt::AsyncSignalHandler;
using swiftrt::Authentication;
using swiftrt::bidirectionalStreaming;
using swiftrt::ByteBuffer;
using swiftrt::bytes;
using swiftrt::CacheMode;
using swiftrt::CIDRv4;
using swiftrt::CIDRv6;
using swiftrt::clientStreaming;
using swiftrt::Codable;
using swiftrt::CodingKey;
using swiftrt::CodingKeys;
using swiftrt::ConfigKey;
using swiftrt::ConfigSnapshotReader;
namespace Containerization = swiftrt::Containerization;
using swiftrt::ContainerizationError;
using swiftrt::ContainerNetworkClient;
using swiftrt::containerBootstrap;
using swiftrt::containerCreateProcess;
using swiftrt::containerDelete;
using swiftrt::containerStop;
using swiftrt::forceDelete;
using swiftrt::processConfig;
using swiftrt::processIdentifier;
using swiftrt::stopOptions;
namespace ContainerizationOCI = swiftrt::ContainerizationOCI;
using swiftrt::Content;
using swiftrt::ContentStore;
using swiftrt::CustomStringConvertible;
using swiftrt::DaemonPluginType;
using swiftrt::Decodable;
using swiftrt::Decoder;
using swiftrt::DecodingError;
using swiftrt::Descriptor;
using swiftrt::DetailLevel;
using Dictionary = swiftrt::Dict<std::string, Any>;
using swiftrt::DispatchTime;
using swiftrt::Encodable;
using swiftrt::Encoder;
using swiftrt::Equatable;
using swiftrt::EventLoopFuture;
using swiftrt::EventLoopGroup;
using swiftrt::exabytes;
using swiftrt::exbibytes;
using swiftrt::exists;
using swiftrt::ExitStatus;
using swiftrt::EXT4;
using swiftrt::FilePath;
using swiftrt::forbidden;
namespace Foundation = swiftrt::Foundation;
using swiftrt::FSType;
using swiftrt::GRPCCore::GRPCClient;
using swiftrt::gibibytes;
using swiftrt::gigabytes;
using swiftrt::DateFormatter;
using swiftrt::Hashable;
using swiftrt::Hasher;
using swiftrt::HTTP2ClientTransport;
using swiftrt::HTTPClient;
using swiftrt::ImagesServiceXPCRoute;
using swiftrt::Containerization::ImageStore;
using swiftrt::Index;
using swiftrt::info;
using swiftrt::InputStream;
using swiftrt::Interface;
using swiftrt::internalError;
using swiftrt::invalidArgument;
using swiftrt::invalidState;
using swiftrt::notFound;
using swiftrt::CheckedContinuation;
using swiftrt::Kernel;
using swiftrt::KeyedDecodingContainer;
using swiftrt::KeyedEncodingContainer;
using swiftrt::kibibytes;
using swiftrt::kilobytes;
using swiftrt::Containerization::LinuxContainer;
using swiftrt::Containerization::LinuxProcess;
using swiftrt::Containerization::LinuxProcessConfiguration;
using swiftrt::LocalContentStore;
using swiftrt::Locale;
using swiftrt::LocalizedError;
namespace Logging = swiftrt::Logging;
using swiftrt::LoggingSystem;
using swiftrt::MACAddress;
using swiftrt::ContainerizationOCI::Manifest;
using swiftrt::max;
using swiftrt::mebibytes;
using swiftrt::Measurement;
using swiftrt::megabytes;
using swiftrt::Metadata;
using swiftrt::MethodDescriptor;
using swiftrt::min;
using swiftrt::Mount;
using swiftrt::Never;
using swiftrt::NIOAsyncChannelOutboundWriter;
using swiftrt::OutputMode;
using swiftrt::OutputStream;
using swiftrt::parse;
using swiftrt::pebibytes;
using swiftrt::petabytes;
using swiftrt::Pipe;
using swiftrt::Platform;
using swiftrt::POSIXError;
using swiftrt::prettyPrinted;
using swiftrt::ProcessInfo;
using swiftrt::ProgressHandler;
using swiftrt::RegistryInfo;
using swiftrt::RemoteContentStoreClient;
using swiftrt::Sendable;
using swiftrt::serverStreaming;
using swiftrt::Set;
using swiftrt::SHA256;
using swiftrt::Signal;
using swiftrt::SingleValueDecodingContainer;
using swiftrt::SingleValueEncodingContainer;
using swiftrt::sortedKeys;
namespace Swift = swiftrt::Swift;
namespace SwiftProtobuf = swiftrt::SwiftProtobuf;
using swiftrt::SwiftProtobuf::UnknownStorage;
using swiftrt::SyncMode;
using swiftrt::SystemPlatform;
using swiftrt::tebibytes;
using swiftrt::terabytes;
using swiftrt::Terminal;
using swiftrt::unary;
using swiftrt::unauthorized;
using swiftrt::UnitInformationStorage;
using swiftrt::UnkeyedDecodingContainer;
using swiftrt::UnkeyedEncodingContainer;
using swiftrt::UnsafeBufferPointer;
using swiftrt::UnsafeMutableBufferPointer;
using swiftrt::UnsafeMutablePointer;
using swiftrt::UnsafeMutableRawPointer;
using swiftrt::UnsafePointer;
using swiftrt::UnsafeRawPointer;
using swiftrt::User;
using swiftrt::userDomainMask;
using swiftrt::utf8;
using swiftrt::VersionInfo;
using swiftrt::whitespacesAndNewlines;
using swiftrt::VirtualMachineInstance;
using swiftrt::VirtualMachineManager;
using swiftrt::vmnet_network_ref;
using swiftrt::VZVirtualMachine;
using swiftrt::withExtendedLifetime;
using swiftrt::withThrowingTaskGroup;
using swiftrt::withoutEscapingSlashes;
using swiftrt::WriteEntry;
using swiftrt::xpc_connection_t;
using swiftrt::xpc_endpoint_t;
using swiftrt::xpc_object_t;
using swiftrt::XPCClient;
using swiftrt::XPCClientSession;
using swiftrt::XPCKeys;
using swiftrt::XPCMessage;
using swiftrt::XPCRoute;
using swiftrt::XPCServer;
using swiftrt::XPCServerSession;

using swiftrt::AsyncStream;
using swiftrt::Channel;
using swiftrt::ChannelHandlerContext;
using swiftrt::CodingUserInfoKey;
using swiftrt::CommandConfiguration;
using swiftrt::CommandGroup;
using swiftrt::Data;
using swiftrt::Date;
using swiftrt::Deque;
using swiftrt::DispatchQueue;
using swiftrt::DispatchGroup;
using swiftrt::OperationQueue;
using swiftrt::DispatchTime;
using swiftrt::timedOut;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::CFAbsoluteTimeGetCurrent;
#endif
using Error = swiftrt::AnyError;
using swiftrt::DispatchSourceFileSystemObject;
using swiftrt::DispatchTimeInterval;
using swiftrt::Duration;
using swiftrt::FileHandle;
#ifndef FTLC_UT_fatalError
using swiftrt::fatalError;
#endif
using swiftrt::FileManager;
using swiftrt::FilePermissions;
using swiftrt::IPAddress;
using swiftrt::IPv4Address;
using swiftrt::JSONDecoder;
using swiftrt::JSONEncoder;
using swiftrt::Logger;
using swiftrt::Mutex;
using swiftrt::NIOAny;
using swiftrt::ObjCBool;
namespace Darwin = swiftrt::Darwin;
namespace Swift = swiftrt::Swift;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using swiftrt::NSRegularExpression;
using swiftrt::NSString;
#endif
using swiftrt::ObjCBool;
using swiftrt::numericCast;
using swiftrt::Swift::min;
using swiftrt::Swift::max;
using swiftrt::op_range;
using swiftrt::ObjectIdentifier;
using swiftrt::SocketAddress;
using swiftrt::Task;
using swiftrt::URL;
using swiftrt::UUID;
namespace os = swiftrt::os;
namespace GRPCCore = swiftrt::GRPCCore;
using swiftrt::milliseconds;
using swiftrt::seconds;
using swiftrt::id;
#endif  // SWIFTRT_PURE_STDLIB
using swiftrt::prettyPrinted;
using swiftrt::sortedKeys;
using swiftrt::withoutEscapingSlashes;
inline constexpr auto _op_2b = [](const auto& a, const auto& b) { return a + b; };
inline constexpr auto _op_2d = [](const auto& a, const auto& b) { return a - b; };
inline constexpr auto _op_2a = [](const auto& a, const auto& b) { return a * b; };
inline constexpr auto _op_2f = [](const auto& a, const auto& b) { return a / b; };
inline constexpr auto _op_3c = [](const auto& a, const auto& b) { return a < b; };
inline constexpr auto _op_3e = [](const auto& a, const auto& b) { return a > b; };
inline constexpr auto _op_3d3d = [](const auto& a, const auto& b) { return a == b; };
inline constexpr auto _op_213d = [](const auto& a, const auto& b) { return a != b; };
inline constexpr auto _op_2626 = [](const auto& a, const auto& b) { return a && b; };
inline constexpr auto _op_7c7c = [](const auto& a, const auto& b) { return a || b; };
inline constexpr auto _op_3d_3d = _op_3d3d;
inline constexpr auto _op_21_3d = _op_213d;
inline constexpr auto _op_3c_3d = [](const auto& a, const auto& b) { return a <= b; };
inline constexpr auto _op_3e_3d = [](const auto& a, const auto& b) { return a >= b; };
inline constexpr auto _op_26_26 = _op_2626;
inline constexpr auto _op_7c_7c = _op_7c7c;
using Substring = std::string;
inline bool operator==(const std::string& s, const std::optional<char>& c) { return c.has_value() && s.size() == 1 && s[0] == *c; }
inline bool operator!=(const std::string& s, const std::optional<char>& c) { return !(s == c); }
inline bool operator==(const std::optional<char>& c, const std::string& s) { return s == c; }
inline bool operator!=(const std::optional<char>& c, const std::string& s) { return !(s == c); }
namespace swiftrt {
struct _NilRet {};
struct _EmptyRet {};
using ::unsafeBitCast;
template <typename _R> requires requires(_R r) { r.location; r.length; }
Range(const _R&, const std::string&) -> Range<std::size_t>;
Range(const Any&, const std::string&) -> Range<std::size_t>;
}  // namespace swiftrt
#ifdef SWIFTRT_PURE_STDLIB
using std::floor;
using std::ceil;
using std::round;
using std::trunc;
using std::abs;
using std::fabs;
using std::sqrt;
using std::pow;
using std::sin;
using std::cos;
using std::tan;
using std::asin;
using std::acos;
using std::atan;
using std::atan2;
using std::log;
using std::log2;
using std::log10;
using std::exp;
using std::fmod;
using std::hypot;
using _ftlc_stat_t = struct stat;
using _ftlc_statfs_t = struct statfs;
struct Pipe {
    swiftrt::FileHandle fileHandleForReading{};
    swiftrt::FileHandle fileHandleForWriting{};
};
struct Process {
    enum class TerminationReason : std::int64_t { exit = 1, uncaughtSignal = 2 };
    mutable swiftrt::URL executableURL{};
    mutable swiftrt::Array<std::string> arguments{};
    mutable swiftrt::Any standardOutput{};
    mutable swiftrt::Any standardError{};
    mutable swiftrt::Any standardInput{};
    mutable std::int32_t terminationStatus = 0;
    mutable TerminationReason terminationReason = TerminationReason::exit;
    void run() const {}
    void launch() const {}
    void waitUntilExit() const {}
    void terminate() const {}
    template <typename... A> static Process launchedProcess(A&&...) { return {}; }
};
struct DispatchSemaphore {
    explicit DispatchSemaphore(std::int64_t = 0) {}
    void signal() const {}
    int wait(swiftrt::Any = {}) const { return 0; }
};
inline bool operator==(char c, const std::optional<std::string>& s) {
    return s.has_value() && s->size() == 1 && (*s)[0] == c;
}
inline bool operator!=(char c, const std::optional<std::string>& s) { return !(c == s); }
inline bool operator==(const std::optional<std::string>& s, char c) { return c == s; }
inline bool operator!=(const std::optional<std::string>& s, char c) { return !(c == s); }
template <typename T>
requires (!requires(const T& a, const T& b) { a == b; })
inline bool operator==(const T& a, const std::optional<T>& b) { return b.has_value() && &a == &(*b); }
template <typename T>
requires (!requires(const T& a, const T& b) { a == b; })
inline bool operator!=(const T& a, const std::optional<T>& b) { return !(a == b); }
template <typename T>
requires (!requires(const T& a, const T& b) { a == b; })
inline bool operator==(const std::optional<T>& a, const T& b) { return b == a; }
template <typename T>
requires (!requires(const T& a, const T& b) { a == b; })
inline bool operator!=(const std::optional<T>& a, const T& b) { return !(b == a); }
inline double operator-(double a, std::nullopt_t) { return a; }
namespace swiftrt {
struct _IdFn {
    template <typename T> auto operator()(T&& x) const { return std::forward<T>(x); }
};
inline constexpr _IdFn _id_fn{};
struct _TrueFn {
    template <typename... Ts> bool operator()(const Ts&...) const noexcept { return true; }
};
inline constexpr _TrueFn _true_fn{};
template <typename C, typename K>
inline bool sub_has_value(C&& _c, K&& _k) {
    if constexpr (requires { _c.lookup(_k); }) return _c.lookup(_k).has_value();
    else if constexpr (requires { _c->lookup(_k); }) return _c.has_value() && _c->lookup(_k).has_value();
    else if constexpr (is_optional_v<__remove_cvref(C)>) return _c.has_value() && to_opt((*_c)[_k]).has_value();
    else return to_opt(_c[_k]).has_value();
}
}
using swiftrt::isKnownUniquelyReferenced;
#endif
