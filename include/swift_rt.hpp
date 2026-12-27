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

struct AnyError : std::runtime_error {
    AnyError() : std::runtime_error("Swift error") {}
    explicit AnyError(const std::string& msg) : std::runtime_error(msg) {}
    AnyError(const std::exception& e) : std::runtime_error(e.what()) {}
};

template <typename F>
struct Defer {
    F fn;
    explicit Defer(F f) : fn(std::move(f)) {}
    ~Defer() { fn(); }
    Defer(const Defer&) = delete;
    Defer& operator=(const Defer&) = delete;
};

struct IndicesProp {
    std::size_t n = 0;
    struct Iter {
        std::size_t i;
        std::size_t operator*() const { return i; }
        Iter& operator++() { ++i; return *this; }
        bool operator!=(const Iter& o) const { return i != o.i; }
    };
    Iter begin() const { return Iter{0}; }
    Iter end() const { return Iter{n}; }
    bool contains(std::int64_t i) const { return i >= 0 && static_cast<std::size_t>(i) < n; }
};

template <typename T>
struct Array {
    using value_type = T;
    using Index = std::size_t;
    std::vector<T> items;

    Array() = default;
    Array(std::initializer_list<T> init) : items(init) {}
    bool operator==(const Array& o) const { return items == o.items; }
    bool operator!=(const Array& o) const { return items != o.items; }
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
        const Array* arr;
        std::size_t idx = 0;
        std::optional<T> next() {
            if (!arr || idx >= arr->items.size()) return std::nullopt;
            return arr->items[idx++];
        }
    };
    Iterator makeIterator() const { return Iterator{this, 0}; }
    struct FirstProp {
        using first_prop_value_type = T;
        const Array* arr;
        operator std::optional<T>() const {
            if (!arr || arr->items.empty()) return std::nullopt;
            return arr->items.front();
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
        std::optional<T> operator()() const { return static_cast<std::optional<T>>(*this); }
        template <typename Pred>
        std::optional<T> operator()(Pred&& p) const {
            if (!arr) return std::nullopt;
            for (const auto& x : arr->items) if (p(x)) return std::optional<T>(x);
            return std::nullopt;
        }
    };
    FirstProp first{this};
    struct LastProp {
        using first_prop_value_type = T;
        const Array* arr;
        operator std::optional<T>() const {
            if (!arr || arr->items.empty()) return std::nullopt;
            return arr->items.back();
        }
        T operator*() const { return arr->items.back(); }
        operator T() const { return (arr && !arr->items.empty()) ? arr->items.back() : T{}; }
        std::optional<T> operator()() const { return static_cast<std::optional<T>>(*this); }
        template <typename Pred>
        std::optional<T> operator()(Pred&& p) const {
            if (!arr) return std::nullopt;
            for (std::size_t i = arr->items.size(); i > 0; --i) {
                if (p(arr->items[i - 1])) return arr->items[i - 1];
            }
            return std::nullopt;
        }
        bool operator==(const T& o) const { return arr && !arr->items.empty() && arr->items.back() == o; }
        friend bool operator==(const T& o, const LastProp& p) { return p == o; }
    };
    LastProp last{this};
    std::vector<std::pair<std::size_t, T>> enumerated() const {
        std::vector<std::pair<std::size_t, T>> out;
        out.reserve(items.size());
        for (std::size_t i = 0; i < items.size(); ++i) out.emplace_back(i, items[i]);
        return out;
    }
    explicit Array(std::vector<T> v) : items(std::move(v)) {}
    template <typename U>
    Array(const Array<U>& a) requires (!std::is_same_v<U, T>) {
        items.reserve(a.items.size());
        for (const auto& x : a.items) items.push_back(static_cast<T>(x));
    }
    template <typename U>
    explicit Array(const U* p) requires std::is_same_v<U, char> {
        if (p) for (const char* q = p; *q; ++q) items.push_back(T(*q));
    }
    template <typename P>
    explicit Array(const P& p) requires requires { p.ptr; } {}
    template <typename S>
    Array(const S& s) requires requires { s.base.items; } : items(s.base.items.begin(), s.base.items.end()) {}
    template <typename S>
    Array(const S& s) requires (requires { s.items; } && !requires { s.base.items; }) : items(s.items.begin(), s.items.end()) {}
    explicit Array(const std::string& s) requires std::is_same_v<T, char> : items(s.begin(), s.end()) {}
    operator std::string() const requires std::is_same_v<T, char> { return std::string(items.begin(), items.end()); }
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
    template <typename R>
        requires (!std::is_integral_v<R>)
    Array operator[](const R&) const { return *this; }
    void append(const T& v) { items.push_back(v); }
    Array dropFirst(std::size_t k = 1) const {
        if (k >= items.size()) return Array{};
        return Array(std::vector<T>(items.begin() + static_cast<std::ptrdiff_t>(k), items.end()));
    }
    std::optional<T> popFirst() {
        if (items.empty()) return std::nullopt;
        T v = std::move(items.front());
        items.erase(items.begin());
        return v;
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
    void remove(std::int64_t idx) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < items.size()) {
            items.erase(items.begin() + idx);
        }
    }
    void removeAll() { items.clear(); }
    void append(T&& v) { items.push_back(std::move(v)); }
    void insert(const T& v, std::size_t idx) {
        if (idx > items.size()) idx = items.size();
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(idx), v);
    }
    template <typename U>
    void removeObject(const U&) {}
    template <typename Pred>
    bool allSatisfy(Pred&& p) const {
        for (const auto& x : items) if (!p(x)) return false;
        return true;
    }
    template <typename Pred>
    Array sorted(Pred&& p) const {
        Array r = *this;
        std::sort(r.items.begin(), r.items.end(), std::forward<Pred>(p));
        return r;
    }
    template <typename Pred>
    void sort(Pred&& p) {
        std::sort(items.begin(), items.end(), std::forward<Pred>(p));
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
        for (const auto& x : items) if (p(x)) r.items.push_back(x);
        return r;
    }
    template <typename F>
    auto compactMap(F&& f) const {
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
    Array& operator+=(const Array& o) {
        items.insert(items.end(), o.items.begin(), o.items.end());
        return *this;
    }
    std::optional<T> lookup(std::size_t i) const {
        return i < items.size() ? std::optional<T>(items[i]) : std::nullopt;
    }
    template <typename S>
    Array split(const S&) const { return *this; }
};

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
    using Key = K;
    using Value = V;
    std::map<K, V, DictLess<K>> items;

    Dict() = default;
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
    std::optional<V> operator[](const K& key) const { return lookup(key); }
    template <typename Combine>
    void merge(const Dict& other, Combine&& combine) {
        for (const auto& [k, v] : other.items) {
            auto it = items.find(k);
            if (it == items.end()) items[k] = v;
            else it->second = combine(it->second, v);
        }
    }
    template <typename Combine>
    Dict merging(const Dict& other, Combine&& combine) const {
        Dict r = *this;
        for (const auto& [k, v] : other.items) {
            auto it = r.items.find(k);
            if (it == r.items.end()) r.items[k] = v;
            else it->second = combine(it->second, v);
        }
        return r;
    }

    std::optional<V> lookup(const K& key) const {
        auto it = items.find(key);
        if (it == items.end()) return std::nullopt;
        return std::optional<V>(it->second);
    }

    struct Entry {
        K key;
        V value;
    };
    template <typename Pred>
    Array<Entry> sorted(Pred&& p) const {
        Array<Entry> r;
        for (const auto& [k, v] : items) r.items.push_back(Entry{k, v});
        std::sort(r.items.begin(), r.items.end(), std::forward<Pred>(p));
        return r;
    }

    struct ValuesProp {
        const Dict* d;
        struct Iter {
            typename std::map<K, V, DictLess<K>>::const_iterator it;
            const V& operator*() const { return it->second; }
            Iter& operator++() { ++it; return *this; }
            bool operator!=(const Iter& o) const { return it != o.it; }
        };
        Iter begin() const { return Iter{d->items.begin()}; }
        Iter end() const { return Iter{d->items.end()}; }
        bool contains(const K& k) const { return d && d->items.find(k) != d->items.end(); }
        template <typename Pred>
        Array<K> sorted(Pred&& p) const {
            Array<K> out;
            if (d) {
                for (const auto& [k, _] : d->items) out.append(k);
                std::sort(out.items.begin(), out.items.end(), std::forward<Pred>(p));
            }
            return out;
        }
        operator Array<V>() const {
            Array<V> out;
            if (d) for (const auto& [k, v] : d->items) out.items.push_back(v);
            return out;
        }
        template <typename Pred>
        Array<V> sorted(Pred&& p) const {
            return static_cast<Array<V>>(*this).sorted(std::forward<Pred>(p));
        }
    };
    ValuesProp values{this};
    struct KeysProp {
        const Dict* d;
        struct Iter {
            typename std::map<K, V, DictLess<K>>::const_iterator it;
            const K& operator*() const { return it->first; }
            Iter& operator++() { ++it; return *this; }
            bool operator!=(const Iter& o) const { return it != o.it; }
        };
        Iter begin() const { return Iter{d->items.begin()}; }
        Iter end() const { return Iter{d->items.end()}; }
        bool contains(const K& k) const { return d && d->items.find(k) != d->items.end(); }
        template <typename Pred>
        Array<K> sorted(Pred&& p) const {
            Array<K> out;
            if (d) {
                for (const auto& [k, _] : d->items) out.append(k);
                std::sort(out.items.begin(), out.items.end(), std::forward<Pred>(p));
            }
            return out;
        }
        operator Array<K>() const {
            Array<K> out;
            if (d) for (const auto& [k, v] : d->items) out.items.push_back(k);
            return out;
        }
    };
    KeysProp keys{this};

    template <typename F>
    Dict compactMapValues(F&&) const { return *this; }

    bool operator==(const Dict& o) const { return items == o.items; }
};

template <typename K, typename V>
inline void dict_assign(Dict<K, V>& d, const K& k, const std::optional<V>& v) {
    if (v.has_value()) d.items[k] = *v;
    else d.items.erase(k);
}
template <typename K, typename V, typename U>
inline void dict_assign(Dict<K, V>& d, const K& k, const U& v) {
    d.items[k] = v;
}
template <typename C, typename K, typename U>
inline void dict_assign(C& c, const K& k, const U& v) {
    c[k] = v;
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

template <typename T>
Array<T> make_array(std::initializer_list<T> init) {
    return Array<T>(init);
}
Array(const std::string&) -> Array<char>;

template <typename Ret = void, typename F>
inline auto static_eval(F&& f) noexcept {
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
            return static_cast<Ret>(f());
        } catch (...) {
            return Ret{};
        }
    }
}

// String helpers
inline std::string to_string(const std::string& s) { return s; }
inline std::string to_string(const char* s) { return s ? std::string(s) : std::string(); }
inline std::string to_string(char c) { return std::string(1, c); }
inline std::string to_string(bool b) { return b ? "true" : "false"; }
template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline std::string to_string(T v) {
    return std::to_string(v);
}

inline std::string to_string(const std::exception& e) { return e.what(); }

template <typename T>
    requires (!std::is_arithmetic_v<T> && !std::is_convertible_v<T, std::string> &&
              !std::is_base_of_v<std::exception, T>)
inline std::string to_string(const T&) {
    return "";
}

inline std::string string_from_cstr(const char* p) {
    return p ? std::string(p) : std::string();
}

inline std::optional<std::string> opt_from_cstr(const char* p) {
    if (!p) return std::nullopt;
    return std::string(p);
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

inline std::string trim_ws(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r')) ++a;
    std::size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\n' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

inline std::string lowercased(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

inline std::int64_t count(const std::string& s) {
    return static_cast<std::int64_t>(s.size());
}
template <typename T>
inline std::int64_t count(const Array<T>& a) {
    return static_cast<std::int64_t>(a.size());
}
template <typename K, typename V>
inline std::int64_t count(const Dict<K, V>& d) {
    return static_cast<std::int64_t>(d.size());
}

inline bool is_empty(const std::string& s) { return s.empty(); }
template <typename T> requires requires(const T& x) { x.empty(); }
inline bool is_empty(const T& x) { return x.empty(); }
template <typename Acc, typename F>
inline Acc reduce(const std::string& s, Acc acc, F&& f) {
    for (unsigned char c : s) acc = f(acc, c);
    return acc;
}
template <typename T, typename Acc, typename F>
inline Acc reduce(const Array<T>& a, Acc acc, F&& f) {
    for (const auto& x : a.items) acc = f(acc, x);
    return acc;
}
template <typename T>
inline bool is_empty(const Array<T>& a) { return a.empty(); }
template <typename K, typename V>
inline bool is_empty(const Dict<K, V>& d) { return d.empty(); }

// Generic .map(...) over Optional, C-string (nullable pointer), Dict, and Array
template <typename F>
auto map(const std::string& s, F&& fn) {
    using R = std::decay_t<decltype(fn(s))>;
    if constexpr (std::is_void_v<R>) {
        if (!s.empty()) fn(s);
    } else {
        if (s.empty()) return std::optional<R>(std::nullopt);
        return std::optional<R>(fn(s));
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
    } else {
        using Pair = std::pair<const K, V>;
        using R = std::decay_t<decltype(fn(std::declval<const Pair&>()))>;
        Array<R> out;
        out.items.reserve(dict.size());
        for (const auto& kv : dict.items) {
            out.items.push_back(fn(kv));
        }
        return out;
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
template <typename C, typename F>
    requires requires(const C& c) { c.items; }
auto map(const C& arr, F&& fn) {
    using El = std::decay_t<decltype(arr.items[0])>;
    using R = std::decay_t<decltype(fn(std::declval<const El&>()))>;
    Array<R> out;
    out.items.reserve(arr.items.size());
    for (const auto& el : arr.items) {
        out.items.push_back(fn(el));
    }
    return out;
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

struct Any;

// Nil coalescing (??) with lazy RHS
template <typename T, typename F>
inline T nil_coalesce(const T& val, F&&) {
    return val;
}
template <typename T, typename F>
auto nil_coalesce(const std::optional<T>& opt, F&& rhs_fn) {
    using R = std::decay_t<decltype(rhs_fn())>;
    if constexpr (std::is_void_v<R>) {
        return opt.has_value() ? *opt : T{};
    } else if constexpr (std::is_same_v<T, Any> && !std::is_same_v<R, Any>) {
        if (opt.has_value()) return static_cast<R>(*opt);
        return rhs_fn();
    } else if constexpr (std::is_same_v<R, std::optional<T>>) {
        if (opt.has_value()) return opt;
        return rhs_fn();
    } else if constexpr (std::is_invocable_v<R>) {
        if (opt.has_value()) return *opt;
        return static_cast<T>(rhs_fn()());
    } else {
        if (opt.has_value()) return *opt;
        return static_cast<T>(rhs_fn());
    }
}

// Optional chaining (?.)
template <typename T, typename F>
auto opt_chain(const std::optional<T>& opt, F&& fn) {
    auto& ref = const_cast<T&>(*opt);
    using Raw = std::decay_t<decltype(fn(ref))>;
    if constexpr (std::is_void_v<Raw>) {
        if (opt.has_value()) fn(ref);
    } else if constexpr (requires(Raw r) { r.has_value(); *r; }) {
        if (!opt.has_value()) return Raw(std::nullopt);
        return fn(ref);
    } else {
        if (!opt.has_value()) return std::optional<Raw>(std::nullopt);
        return std::optional<Raw>(fn(ref));
    }
}

template <typename T, typename F>
auto opt_chain(const T& val, F&& fn) {
    if constexpr (requires { val.arr; }) {
        using E = typename std::remove_pointer_t<decltype(val.arr)>::value_type;
        return opt_chain(static_cast<std::optional<E>>(val), std::forward<F>(fn));
    } else {
        auto& ref = const_cast<T&>(val);
        using Raw = std::decay_t<decltype(fn(ref))>;
        if constexpr (std::is_void_v<Raw>) {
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
    return opt->lookup(K(key));
}

template <typename K, typename V, typename KeyArg>
std::optional<V> opt_subscript(const Dict<K, V>& dict, const KeyArg& key) {
    return dict.lookup(K(key));
}

// Type cast (as?)
template <typename Target, typename Src>
std::optional<Target> as_opt(const std::optional<Src>& v) {
    if (!v.has_value()) return std::nullopt;
    if constexpr (std::is_convertible_v<Src, Target>) {
        return static_cast<Target>(*v);
    } else {
        return std::nullopt;
    }
}

template <typename Target, typename Src>
std::optional<Target> as_opt(const Src& v) {
    if constexpr (std::is_convertible_v<Src, Target>) {
        return static_cast<Target>(v);
    } else {
        return std::nullopt;
    }
}

template <typename T>
inline std::optional<T> to_opt(std::optional<T> v) {
    return v;
}
template <typename T>
inline std::optional<T> to_opt(const std::shared_ptr<T>& p) {
    return p ? std::optional<T>(*p) : std::nullopt;
}
template <typename T>
requires requires { typename T::first_prop_value_type; }
inline std::optional<typename T::first_prop_value_type> to_opt(const T& v) {
    return static_cast<std::optional<typename T::first_prop_value_type>>(v);
}
template <typename T>
requires (!requires { typename T::first_prop_value_type; })
inline std::optional<T> to_opt(T v) {
    return std::optional<T>(std::move(v));
}

template <typename T> struct is_std_optional : std::false_type {};
template <typename T> struct is_std_optional<std::optional<T>> : std::true_type {};

template <typename F>
auto try_opt(F&& fn) {
    using R = std::decay_t<decltype(fn())>;
    if constexpr (std::is_void_v<R>) {
        try { fn(); } catch (...) {}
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
    std::optional<Dict<std::string, std::string>> infoDictionary;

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
    bool boolValue = false;
    ObjCBool() = default;
    ObjCBool(bool v) : boolValue(v) {}
};

struct Data {
    std::vector<std::uint8_t> bytes;
    Data() = default;
    explicit Data(std::vector<std::uint8_t> b) : bytes(std::move(b)) {}
    explicit Data(const std::string& s) : bytes(s.begin(), s.end()) {}
    explicit Data(std::size_t cap) { bytes.reserve(cap); }
    template <typename U>
    explicit Data(const U&) requires requires(U u) { u.path; } {}
    std::size_t count() const { return bytes.size(); }
    bool empty() const { return bytes.empty(); }
    void append(int b) { bytes.push_back(static_cast<std::uint8_t>(b)); }
    Data& operator=(const Data&) = default;
    const Data& operator=(const Data& o) const { const_cast<Data*>(this)->bytes = o.bytes; return *this; }
    bool isEmpty() const { return bytes.empty(); }
    bool operator==(const Data& o) const { return bytes == o.bytes; }
    bool operator!=(const Data& o) const { return bytes != o.bytes; }
};
inline std::optional<std::string> string_from_data(const Data& d) {
    return std::string(d.bytes.begin(), d.bytes.end());
}
inline std::optional<std::string> string_from_data(const std::string& s) { return s; }

struct Date {
    double timeIntervalSince1970 = 0.0;
    Date() = default;
    static Date now() { return Date{}; }
    inline static const std::string currentYear = "2026";
};

struct TimeZone {
    std::string identifier = "UTC";
    TimeZone() = default;
    explicit TimeZone(std::string id) : identifier(std::move(id)) {}
    static TimeZone current() { return TimeZone{"UTC"}; }
    bool operator==(const TimeZone&) const = default;
};

struct Locale {
    std::string identifier = "en_US";
    Locale() = default;
    explicit Locale(std::string id) : identifier(std::move(id)) {}
    bool operator==(const Locale&) const = default;
};
using ComparisonResult = std::int32_t;
struct URLResourceValues {
    std::optional<bool> isDirectory{};
    std::optional<bool> isSymbolicLink{};
    std::optional<bool> isAliasFile{};
    std::optional<bool> isRegularFile{};
    std::optional<Date> creationDate{};
    std::optional<std::string> path{};
};
struct URLResourceKey {
    std::string rawValue{};
    URLResourceKey() = default;
    URLResourceKey(std::string s) : rawValue(std::move(s)) {}
    inline static const URLResourceKey isDirectoryKey{"isDirectory"};
    inline static const URLResourceKey isSymbolicLinkKey{"isSymbolicLink"};
    inline static const URLResourceKey isRegularFileKey{"isRegularFile"};
    inline static const URLResourceKey isAliasFileKey{"isAliasFile"};
    inline static const URLResourceKey pathKey{"path"};
    inline static const URLResourceKey creationDateKey{"creationDate"};
    bool operator==(const URLResourceKey&) const = default;
};
using UnsafeRawPointer = const void*;
using UnsafeMutableRawPointer = void*;
template <typename K = Any, typename V = Any>
using KeyValuePairs = Dict<K, V>;
template <typename R = Any, typename V = Any>
struct KeyPath {};
template <typename R = Any, typename V = Any>
using WritableKeyPath = KeyPath<R, V>;
template <typename R = Any, typename V = Any>
using ReferenceWritableKeyPath = KeyPath<R, V>;

struct UUID {
    std::string uuidString = "00000000-0000-0000-0000-000000000000";
    UUID() = default;
    explicit UUID(std::string s) : uuidString(std::move(s)) {}
    bool operator==(const UUID& o) const { return uuidString == o.uuidString; }
    bool operator!=(const UUID& o) const { return uuidString != o.uuidString; }
};

struct URL {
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
    Array<std::string> pathComponents;
    URL() = default;
    explicit URL(std::string s) : path(s), absoluteString(std::move(s)) {}
    URL(std::string s, const URL&) : path(s), absoluteString(std::move(s)) {}
    URL(std::string s, bool) : path(s), absoluteString(std::move(s)) {}
    URL standardizedFileURL() const { return *this; }
    static URL fileURLWithPath(const std::string& p) { return URL(p); }
    URL resolvingSymlinksInPath() const { return *this; }
    template <typename K>
    URLResourceValues resourceValues(const K&) const { return URLResourceValues{}; }
    URL appendingPathComponent(const std::string& c) const {
        return URL(path.s.empty() ? c : (path.s + "/" + c));
    }
    void appendPathComponent(const std::string& c) { *this = appendingPathComponent(c); }
    URL deletingLastPathComponent() const {
        const auto pos = path.s.find_last_of('/');
        return URL(pos == std::string::npos ? "" : path.s.substr(0, pos));
    }
    std::string lastPathComponent() const {
        const auto pos = path.s.find_last_of('/');
        return pos == std::string::npos ? path.s : path.s.substr(pos + 1);
    }
    bool operator==(const URL& o) const { return path == o.path; }
    bool operator<(const URL& o) const { return path < o.path; }
    const URL& operator*() const { return *this; }
    URL& operator*() { return *this; }
};

struct SearchPathDirectory {};
struct SearchPathDomainMask {};
inline constexpr SearchPathDirectory applicationSupportDirectory{};
inline constexpr SearchPathDomainMask userDomainMask{};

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
    Array<URL> urls(SearchPathDirectory, SearchPathDomainMask) const {
        return Array<URL>{URL("/tmp")};
    }
    template <typename O = int>
    Array<URL> contentsOfDirectory(const URL&, const Array<URLResourceKey>& = {}, const O& = 0) const { return {}; }
    Array<std::string> contentsOfDirectory(const std::string&) const { return {}; }
    static FileManager default_;
};
inline FileManager FileManager::default_{};

struct ProcessInfo {
    Dict<std::string, std::string> environment{};
    std::string hostName = "localhost";
    std::int64_t processorCount = 8;
    std::uint64_t physicalMemory = 16ULL * 1024 * 1024 * 1024;
    static ProcessInfo processInfo;
};
inline ProcessInfo ProcessInfo::processInfo{};

struct Any {
    struct FirstHelper {
        using first_prop_value_type = Any;
        operator std::optional<Any>() const { return std::nullopt; }
        template <typename... Args> Any operator()(Args&&...) const { return Any{}; }
    template <typename... Args> bool contains(Args&&...) const { return false; }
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
    Any() = default;
    template <typename T> Any(const T&) {}
    template <typename R, typename... As> Any(R (*)(As...)) {}
    template <typename T> Any& operator=(const T&) { return *this; }
    template <typename T> requires (!std::is_pointer_v<T> && !std::is_same_v<T, char>) operator T() const { return T{}; }
    template <typename T> Any operator+(const T&) const { return Any{}; }
    friend std::string operator+(const std::string& s, const Any&) { return s; }
    template <typename... Args> Any operator()(Args&&...) const { return Any{}; }
    template <typename... Args> bool contains(Args&&...) const { return false; }
    template <typename U> void append(U&&) const {}
    const Any* begin() const { return nullptr; }
    const Any* end() const { return nullptr; }
    template <typename T> void add(const T&) const {}
    bool operator==(const Any&) const { return true; }
    bool operator!=(const Any&) const { return false; }
    bool operator==(bool) const { return false; }
    bool operator!=(bool) const { return true; }
    bool operator==(int) const { return false; }
    bool operator!=(int) const { return true; }
    bool operator==(long) const { return false; }
    bool operator!=(long) const { return true; }
    template <typename T> bool operator<(const T&) const { return false; }
    template <typename T> bool operator<=(const T&) const { return true; }
    template <typename T> bool operator>(const T&) const { return false; }
    template <typename T> bool operator>=(const T&) const { return true; }
};
template <typename T>
requires std::is_same_v<T, Any>
inline std::string to_string(const T&) { return ""; }
inline std::optional<std::string> first_elem(const std::string& s) {
    if (s.empty()) return std::nullopt;
    return std::string(1, s.front());
}

struct FileHandle {
    int fileDescriptor = -1;
    mutable Any readabilityHandler{};
    FileHandle() = default;
    explicit FileHandle(int fd) : fileDescriptor(fd) {}
    template <typename T> FileHandle(const T&) : fileDescriptor(-1) {}
    static const FileHandle standardOutput;
    static const FileHandle standardError;
    static const FileHandle standardInput;
    static const FileHandle nullDevice;
    void write(const Data&) const {}
    void closeFile() const {}
    void close() const {}
    Data readDataToEndOfFile() const { return Data{}; }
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
    bool contains(char c) const {
        if (kind == 1) return c >= '0' && c <= '9';
        if (kind == 2) return c == ' ' || c == '\t';
        if (kind == 3) return c == ' ' || c == '\t' || c == '\n' || c == '\r';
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
    DispatchQueue() = default;
    explicit DispatchQueue(std::string l) : label(std::move(l)) {}
    DispatchQueue(std::string l, DispatchQoS) : label(std::move(l)) {}
    static DispatchQueue global(DispatchQoS = DispatchQoS::default_) { return DispatchQueue{"global"}; }
    template <typename F> void async(F&& f) const { f(); }
    template <typename G, typename F> void async(const G&, F&& f) const { f(); }
    template <typename F> auto sync(F&& f) const -> decltype(f()) { return f(); }
};
struct OperationQueue {
    mutable std::string name;
    mutable int qualityOfService = 0;
    mutable std::int64_t maxConcurrentOperationCount = 1;
    void addOperation(const std::function<void()>& f) const { if (f) f(); }
    void waitUntilAllOperationsAreFinished() const {}
};
struct DispatchTime {
    std::uint64_t uptimeNanoseconds = 0;
    static DispatchTime now() {
        return DispatchTime{static_cast<std::uint64_t>(std::time(nullptr)) * 1000000000ULL};
    }
    DispatchTime operator+(double) const { return *this; }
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
};
inline constexpr int timedOut = 1;
struct UnicodeScalar {
    std::uint32_t value = 0;
    UnicodeScalar() = default;
    UnicodeScalar(char c) : value(static_cast<unsigned char>(c)) {}
    UnicodeScalar(char32_t c) : value(static_cast<std::uint32_t>(c)) {}
    UnicodeScalar(std::uint32_t v) : value(v) {}
    UnicodeScalar(int v) : value(static_cast<std::uint32_t>(v)) {}
    UnicodeScalar(const char* s) : value((s && s[0]) ? static_cast<unsigned char>(s[0]) : 0) {}
    UnicodeScalar(const std::string& s) : value(s.empty() ? 0 : static_cast<unsigned char>(s[0])) {}
    operator char() const { return static_cast<char>(value); }
    operator std::uint32_t() const { return value; }
    bool isDigit() const { return value >= '0' && value <= '9'; }
    bool isHexDigit() const { return isDigit() || (value >= 'a' && value <= 'f') || (value >= 'A' && value <= 'F'); }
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
    bool operator<(UnicodeScalar o) const { return value < o.value; }
};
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

template <typename T>
struct Mutex {
    T value{};
    Mutex() = default;
    explicit Mutex(T v) : value(std::move(v)) {}
    template <typename F>
    auto withLock(F&& f) const { return f(value); }
    template <typename F>
    auto withLock(F&& f) { return f(value); }
};

template <typename Success = void, typename Failure = AnyError>
struct Task {
    Task() = default;
    template <typename F> explicit Task(F&&) {}
    void cancel() const {}
    static void sleep(Duration) {}
};

template <typename T = void>
struct AsyncStream {
    struct Continuation {
        void yield() const {}
        template <typename U> void yield(const U&) const {}
        void finish() const {}
    };
    AsyncStream() = default;
    template <typename F> explicit AsyncStream(F&&) {}
    static std::pair<AsyncStream<T>, Continuation> makeStream() { return {}; }
};

struct ObjectIdentifier {
    std::uintptr_t value = 0;
    ObjectIdentifier() = default;
    explicit ObjectIdentifier(const void* p) : value(reinterpret_cast<std::uintptr_t>(p)) {}
    bool operator==(const ObjectIdentifier& o) const { return value == o.value; }
    bool operator<(const ObjectIdentifier& o) const { return value < o.value; }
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
        OutputFormatting(const Array<OutputFormatting>&) : rawValue(0) {}
        void insert(const OutputFormatting& o) { rawValue |= o.rawValue; }
        static const OutputFormatting prettyPrinted;
        static const OutputFormatting sortedKeys;
        static const OutputFormatting withoutEscapingSlashes;
    };
    mutable OutputFormatting outputFormatting{};
    enum class DateEncodingStrategy { deferredToDate, secondsSince1970, millisecondsSince1970, iso8601 };
    template <typename T> Data encode(const T&) const { return Data{}; }
};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::prettyPrinted{1};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::sortedKeys{2};
inline constexpr JSONEncoder::OutputFormatting JSONEncoder::OutputFormatting::withoutEscapingSlashes{4};
inline constexpr JSONEncoder::OutputFormatting prettyPrinted{1};
inline constexpr JSONEncoder::OutputFormatting sortedKeys{2};
inline constexpr JSONEncoder::OutputFormatting withoutEscapingSlashes{4};

struct JSONDecoder {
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
    Array dropFirst(std::size_t k = 1) const {
        if (k >= items.size()) return Array{};
        return Array(std::vector<T>(items.begin() + static_cast<std::ptrdiff_t>(k), items.end()));
    }
    std::optional<T> popFirst() {
        if (items.empty()) return std::nullopt;
        T v = std::move(items.front());
        items.erase(items.begin());
        return v;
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
    void remove(std::int64_t idx) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < items.size()) {
            items.erase(items.begin() + idx);
        }
    }
    void removeAll() { items.clear(); }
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
struct InputStream {};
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
};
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
    template <typename T> void combine(const T&) {}
};
struct ContainerizationError : AnyError {
    ContainerizationError() = default;
    template <typename... Args> explicit ContainerizationError(Args&&...) {}
};
template <typename T = void, typename E = AnyError>
struct CheckedContinuation {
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
struct Decodable {};
struct Codable {};
struct Equatable {};
struct Hashable {};
struct CustomStringConvertible {};
struct LocalizedError {};
struct Never {};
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

inline std::optional<std::int64_t> parse_int(const std::string& s) {
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return std::nullopt;
    return static_cast<std::int64_t>(v);
}
template <typename T>
    requires std::is_arithmetic_v<T>
inline std::int64_t parse_int(T v) {
    return static_cast<std::int64_t>(v);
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
template <typename C, typename T>
inline Slice<C> slice_str(const C& c, const Range<T>&) {
    return Slice<C>{c};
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
template <typename T>
inline bool is_empty(const Set<T>& s) { return s.items.empty(); }
template <typename T>
inline bool is_empty(const Slice<T>&) { return true; }
inline Array<std::size_t> drop_last(const IndicesProp& p, std::size_t k = 1) {
    Array<std::size_t> out;
    if (p.n > k) for (std::size_t i = 0; i < p.n - k; ++i) out.items.push_back(i);
    return out;
}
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
inline std::optional<std::string> last_elem(const std::string& s) {
    return s.empty() ? std::nullopt : std::optional<std::string>(std::string(1, s.back()));
}
template <typename C>
inline auto last_elem(const C& c) -> decltype(c.last) { return c.last; }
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
    return c.dropFirst(k);
}
template <typename C, typename F>
inline auto flat_map(const C& c, F&& f) {
    if constexpr (requires { c.flatMap(f); }) {
        return c.flatMap(std::forward<F>(f));
    } else if constexpr (requires { c.items; }) {
        using ElemR = std::decay_t<decltype(f(c.items[0]))>;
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
    } else if constexpr (requires { c.has_value(); }) {
        if (!c.has_value()) return decltype(f(*c)){};
        return f(*c);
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
template <typename Pred>
inline bool str_contains_where(const std::string& s, Pred&& p) {
    for (char c : s) if (p(std::string(1, c))) return true;
    return false;
}
inline void append_elem(std::string& s, char c) { s.push_back(c); }
inline void append_elem(std::string& s, const std::string& o) { s.append(o); }
template <typename T, typename U>
inline void append_elem(Array<T>& a, U&& v) { a.append(std::forward<U>(v)); }
template <typename C, typename U>
inline void append_elem(C& c, U&& v) { c.append(std::forward<U>(v)); }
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
inline std::optional<std::size_t> first_index(const C& c, Pred&& p) {
    for (std::size_t i = 0; i < c.size(); ++i) {
        if constexpr (std::is_invocable_v<Pred, decltype(c[i])>) {
            if (p(c[i])) return i;
        } else {
            if (c[i] == p) return i;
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
inline bool _isDebugAssertConfiguration() { return false; }
inline bool _slowPath(bool x) { return x; }
inline bool _fastPath(bool x) { return x; }
template <std::size_t I, typename T>
inline decltype(auto) tuple_or_index(T&& v) {
    if constexpr (std::is_array_v<std::remove_reference_t<T>>) {
        return v[I];
    } else {
        return std::get<I>(std::forward<T>(v));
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
    if constexpr (requires { *v; } && !std::is_pointer_v<std::decay_t<T>>) return *v;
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
struct MemoryLayout { inline static constexpr std::size_t size = 8; };
template <typename T, typename F>
inline auto withUnsafeMutablePointer(T& v, F&& f) {
    struct _Ptr {
        T* p;
        template <typename U, typename Fn>
        auto withMemoryRebound(U, std::int64_t, Fn&& fn) const { return fn(p); }
    };
    return f(_Ptr{&v});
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
    T* ptr = nullptr;
    UnsafeMutablePointer() = default;
    UnsafeMutablePointer(T* p) : ptr(p) {}
    template <typename U> UnsafeMutablePointer(U* p) : ptr(reinterpret_cast<T*>(p)) {}
    operator T*() const { return ptr; }
    T* operator->() const { return ptr; }
    T& operator*() const { return *ptr; }
    static UnsafeMutablePointer allocate(std::size_t n) {
        if constexpr (std::is_void_v<T>) return {nullptr};
        else return {new T[n]()};
    }
    void initialize(const T& v) const {
        if constexpr (!std::is_void_v<T>) { if (ptr) *ptr = v; }
    }
    void deinitialize(std::size_t = 1) const {}
    void deallocate() const {
        if constexpr (!std::is_void_v<T>) delete[] ptr;
    }
};
template <typename T = void>
using UnsafePointer = const T*;
template <typename T = Any>
struct TaskLocal {
    T wrappedValue{};
    TaskLocal() = default;
    explicit TaskLocal(T v) : wrappedValue(std::move(v)) {}
    template <typename F> auto withValue(T, F&& f) const { return f(); }
};
struct Decoder {
    template <typename T = Any> T singleValueContainer() const { return T{}; }
    template <typename T = Any> T container(const Any&) const { return T{}; }
};
struct Encoder {
    template <typename T = Any> T singleValueContainer() const { return T{}; }
    template <typename T = Any> T container(const Any&) const { return T{}; }
};
struct Codable {};
struct CodingKey {};
struct UnkeyedDecodingContainer {};
struct SingleValueDecodingContainer {};
template <typename K = CodingKey>
struct KeyedDecodingContainer {};
template <typename... Args>
inline void print(const Args&... args) {
    (std::printf("%s", to_string(args).c_str()), ...);
    std::printf("\n");
}
struct Decodable {};
struct Encodable {};
struct Equatable {};
struct Hashable {};
struct Hasher {
    template <typename T> void combine(const T&) {}
};
struct CustomStringConvertible {};
struct Never {};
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
template <typename A, typename B> inline auto min(A a, B b) { return a < b ? a : b; }
template <typename A, typename B> inline auto max(A a, B b) { return a > b ? a : b; }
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
inline bool _isDebugAssertConfiguration() { return false; }
inline bool _slowPath(bool x) { return x; }
inline bool _fastPath(bool x) { return x; }
template <std::size_t I, typename T>
inline decltype(auto) tuple_or_index(T&& v) {
    if constexpr (std::is_array_v<std::remove_reference_t<T>>) {
        return v[I];
    } else {
        return std::get<I>(std::forward<T>(v));
    }
}
template <typename... Args>
inline void precondition(bool cond, Args&&...) {
    if (!cond) preconditionFailure("precondition failed");
}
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
struct Scalar {
    std::uint32_t value = 0;
    Scalar() = default;
    Scalar(std::uint32_t v) : value(v) {}
    Scalar(const std::string& s) : value(s.empty() ? 0 : static_cast<std::uint32_t>(static_cast<unsigned char>(s[0]))) {}
    operator std::uint8_t() const { return static_cast<std::uint8_t>(value); }
    operator std::uint32_t() const { return value; }
};
}  // namespace Unicode
template <typename T = Any>
using ArraySlice = Array<T>;
template <typename T = std::int64_t>
struct Range {
    T lowerBound{};
    T upperBound{};
    Range() = default;
    Range(T l, T u) : lowerBound(l), upperBound(u) {}
    template <typename U>
    Range(const Range<U>& o) : lowerBound(static_cast<T>(o.lowerBound)), upperBound(static_cast<T>(o.upperBound)) {}
    Range(const IndicesProp& p) : lowerBound(0), upperBound(static_cast<T>(p.n)) {}
    struct Iter {
        T v;
        T operator*() const { return v; }
        Iter& operator++() { ++v; return *this; }
        bool operator!=(const Iter& o) const { return v != o.v; }
    };
    Iter begin() const { return Iter{lowerBound}; }
    Iter end() const { return Iter{upperBound}; }
    template <typename U>
    bool contains(U v) const {
        auto tv = static_cast<T>(v);
        return tv >= lowerBound && tv < upperBound;
    }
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
    bool operator==(const Range&) const = default;
};
template <typename T = std::int64_t>
using ClosedRange = Range<T>;
template <typename T = std::int64_t>
using CountableRange = Range<T>;
template <typename T = std::int64_t>
using CountableClosedRange = Range<T>;
template <typename T = Any>
struct Set {
    std::vector<T> items;
    Set() = default;
    template <typename U>
    Set(const Array<U>& a) {
        for (const auto& x : a.items) items.push_back(T(x));
    }
    template <typename P>
    explicit Set(const P& p) requires requires { p.d->items; } {
        if (p.d) for (const auto& [k, v] : p.d->items) items.push_back(T(v));
    }
    Set(std::initializer_list<T> init) : items(init) {}
    explicit Set(const std::optional<T>& o) { if (o.has_value()) items.push_back(*o); }
    template <typename U>
    explicit Set(const std::optional<U>& o) { if (o.has_value()) items.push_back(static_cast<T>(*o)); }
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
    void remove(const T& v) {
        items.erase(std::remove(items.begin(), items.end(), v), items.end());
    }
    void subtract(const Set& o) {
        items.erase(std::remove_if(items.begin(), items.end(), [&](const T& x) { return o.contains(x); }), items.end());
    }
    void formUnion(const Set& o) {
        for (const auto& x : o.items) insert(x);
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
    Set subtracting(const Set& o) const {
        Set r;
        for (const auto& x : items) if (!o.contains(x)) r.items.push_back(x);
        return r;
    }
    Set intersection(const Set& o) const {
        Set r;
        for (const auto& x : items) if (o.contains(x)) r.items.push_back(x);
        return r;
    }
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
    using R = std::decay_t<decltype(f(r.lowerBound))>;
    Array<R> out;
    for (T i = r.lowerBound; i < r.upperBound; ++i) out.items.push_back(f(i));
    return out;
}
struct UnsafeMutableRawBufferPointer {
    void* baseAddress = nullptr;
    std::size_t count = 0;
};
struct UnsafeRawBufferPointer {
    const void* baseAddress = nullptr;
    std::size_t count = 0;
    template <typename T = char>
    struct Bound { const T* baseAddress = nullptr; };
    template <typename T>
    Bound<char> assumingMemoryBound(const T&) const {
        return Bound<char>{static_cast<const char*>(baseAddress)};
    }
};
inline std::int64_t count(const UnsafeMutableRawBufferPointer& b) {
    return static_cast<std::int64_t>(b.count);
}
inline std::int64_t count(const UnsafeRawBufferPointer& b) {
    return static_cast<std::int64_t>(b.count);
}
template <typename T, typename F>
inline auto withUnsafeBytes(const T& x, F&& fn) {
    return fn(UnsafeRawBufferPointer{&x, sizeof(T)});
}
inline std::int64_t random_int(const Range<std::size_t>& r) {
    if (r.upperBound <= r.lowerBound) return static_cast<std::int64_t>(r.lowerBound);
    return static_cast<std::int64_t>(r.lowerBound + (static_cast<std::size_t>(std::rand()) % (r.upperBound - r.lowerBound)));
}
inline std::int64_t random_int(const Range<std::int64_t>& r) {
    if (r.upperBound <= r.lowerBound) return r.lowerBound;
    return r.lowerBound + (static_cast<std::int64_t>(std::rand()) % (r.upperBound - r.lowerBound));
}
inline Array<char> unicode_scalars(const std::string& s) {
    return Array<char>(s);
}
inline std::string string_from_bytes(const Data& d) {
    return std::string(d.bytes.begin(), d.bytes.end());
}
template <typename T>
inline std::string string_from_bytes(const Array<T>& a) {
    std::string s;
    s.reserve(a.items.size());
    for (const auto& c : a.items) s.push_back(static_cast<char>(c));
    return s;
}
template <typename T>
inline T* opt_ptr(const std::optional<T*>& p) { return p.value_or(nullptr); }
template <typename T>
inline T* opt_ptr(T* p) { return p; }
template <typename T = Any>
struct Slice {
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
template <typename T>
inline std::int64_t count(const Range<T>& r) {
    return r.upperBound > r.lowerBound ? static_cast<std::int64_t>(r.upperBound - r.lowerBound) : 0;
}
inline std::optional<Range<std::size_t>> str_range(const std::string& s, const std::string& pat) {
    auto pos = s.find(pat);
    if (pos == std::string::npos) return std::nullopt;
    return Range<std::size_t>{pos, pos + pat.size()};
}
inline void replace_subrange(std::string& s, const Range<std::size_t>& r, const std::string& rep) {
    if (r.lowerBound <= s.size() && r.upperBound <= s.size() && r.lowerBound <= r.upperBound) {
        s.replace(r.lowerBound, r.upperBound - r.lowerBound, rep);
    }
}
template <typename T>
inline std::int64_t count(const Slice<T>&) { return 0; }
template <typename C>
inline std::int64_t count(const C& c) requires requires { c.length(); } { return static_cast<std::int64_t>(c.length()); }
template <typename T = Any>
struct Sequence {};
struct Mirror {
    struct Child {
        std::optional<std::string> label{};
        Any value{};
    };
    Array<Child> children{};
    template <typename T>
    explicit Mirror(const T&) {}
};
using NSMutableArray = Array<Any>;
template <typename S = Any, typename F = Any>
struct Result {
    S value{};
    S get() const { return value; }
};
template <typename F>
struct Result<void, F> {
    Result() = default;
    template <typename T>
    Result(const Result<T, F>&) {}
    void get() const {}
};
template <typename S, typename F, typename Fn>
inline auto map(const Result<S, F>& r, Fn&& fn) {
    if constexpr (std::is_void_v<S>) {
        using R = std::decay_t<decltype(fn())>;
        return Result<R, F>{fn()};
    } else {
        using R = std::decay_t<decltype(fn(r.value))>;
        return Result<R, F>{fn(r.value)};
    }
}
namespace CInterop {
using PlatformChar = char;
using Mode = std::uint16_t;
}  // namespace CInterop

}  // namespace swiftrt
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
using swiftrt::CFAbsoluteTimeGetCurrent;
using Error = swiftrt::AnyError;
using swiftrt::Decodable;
using swiftrt::Decoder;
using swiftrt::Encodable;
using swiftrt::Encoder;
using swiftrt::Equatable;
using swiftrt::FileHandle;
using swiftrt::fatalError;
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
using swiftrt::NSRegularExpression;
using swiftrt::NSString;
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
using swiftrt::NSMutableArray;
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
using swiftrt::NSLock;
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
using swiftrt::CFAbsoluteTimeGetCurrent;
using Error = swiftrt::AnyError;
using swiftrt::DispatchSourceFileSystemObject;
using swiftrt::DispatchTimeInterval;
using swiftrt::Duration;
using swiftrt::FileHandle;
using swiftrt::fatalError;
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
using swiftrt::NSRegularExpression;
using swiftrt::NSString;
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
using Substring = std::string;
#ifdef SWIFTRT_PURE_STDLIB
struct Pipe {
    swiftrt::FileHandle fileHandleForReading{};
    swiftrt::FileHandle fileHandleForWriting{};
};
struct Process {
    mutable swiftrt::URL executableURL{};
    mutable swiftrt::Array<std::string> arguments{};
    mutable swiftrt::Any standardOutput{};
    mutable swiftrt::Any standardError{};
    mutable swiftrt::Any standardInput{};
    mutable std::int32_t terminationStatus = 0;
    void run() const {}
    void waitUntilExit() const {}
    void terminate() const {}
};
struct DispatchSemaphore {
    explicit DispatchSemaphore(std::int64_t = 0) {}
    void signal() const {}
    int wait(swiftrt::Any = {}) const { return 0; }
};
#endif
