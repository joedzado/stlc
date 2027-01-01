#pragma once
// General-purpose Apple Swift SDK overlay & standard library type aliases for stlc.
// Included when compiling Swift translation units against macOS Cocoa/Foundation SDKs.

#include "swift_rt.hpp"
#include "fw/Cocoa.hpp"
#include "ftlc_bridge.hpp"

#include <arpa/inet.h>
#include <cstdint>
#include <functional>
#include <libproc.h>
#include <netinet/in.h>
#include <optional>
#include <string>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/un.h>
#include <tuple>
#include <vector>

// Swift stdlib assertion helper (avoids colliding with C <assert.h> macro)
template <typename... A> inline void assert_(A&&...) {}

// Swift FloatingPointRoundingRule cases
enum class FloatingPointRoundingRule : int { toNearestOrAwayFromZero = 0, toNearestOrEven = 1, up = 2, down = 3, towardZero = 4, awayFromZero = 5 };
inline constexpr FloatingPointRoundingRule towardZero = FloatingPointRoundingRule::towardZero;
inline constexpr FloatingPointRoundingRule awayFromZero = FloatingPointRoundingRule::awayFromZero;
inline constexpr FloatingPointRoundingRule toNearestOrAwayFromZero = FloatingPointRoundingRule::toNearestOrAwayFromZero;
inline constexpr FloatingPointRoundingRule toNearestOrEven = FloatingPointRoundingRule::toNearestOrEven;

// Swift fixed-width primitive aliases
using Int = std::int64_t;
using UInt = std::uint64_t;
using Int8 = std::int8_t;
using Int16 = std::int16_t;
using Int32 = std::int32_t;
using Int64 = std::int64_t;
using UInt8 = std::uint8_t;
using UInt16 = std::uint16_t;
using UInt32 = std::uint32_t;
using UInt64 = std::uint64_t;
using Float16 = float;
using Float32 = float;
using Float64 = double;
using Double = double;
using Float = float;
using Bool = bool;
using String = std::string;
using TimeInterval = double;
using AnyObject = ::ftlc_bridge::ObjCObject;
struct AnyClass {
    ::ftlc_objc::Class raw = nullptr;
    AnyClass() = default;
    AnyClass(::ftlc_objc::Class c) : raw(c) {}
    AnyClass(std::nullptr_t) : raw(nullptr) {}
    AnyClass(const ::swiftrt::Any&) : raw(nullptr) {}
    template <typename T> requires (!std::is_same_v<std::decay_t<T>, AnyClass>) AnyClass(const T&) : raw(nullptr) {}
    operator ::ftlc_objc::Class() const { return raw; }
    explicit operator ::ftlc_objc::id() const { return reinterpret_cast<::ftlc_objc::id>(raw); }
    template <typename T> bool isSubclass(const T&) const { return false; }
};
using AXValue = const void*;
struct UTF16 {
    static bool isLeadSurrogate(std::uint16_t c) { return c >= 0xD800 && c <= 0xDBFF; }
    static bool isTrailSurrogate(std::uint16_t c) { return c >= 0xDC00 && c <= 0xDFFF; }
};
struct UTF32 {};
using AnyHashable = ::swiftrt::Any;
using CVarArg = ::swiftrt::Any;
using Selector = ::ftlc_objc::SEL;
using NSErrorPointer = ::ftlc_objc::id*;
struct StringTransform {
    ::ftlc_objc::id raw = nullptr;
    StringTransform() = default;
    StringTransform(::ftlc_objc::id p) : raw(p) {}
    StringTransform(const std::string& s) : raw(::ftlc_bridge::to_objc(s)) {}
    StringTransform(const char* s) : raw(::ftlc_bridge::to_objc(std::string(s ? s : ""))) {}
    operator ::ftlc_objc::id() const { return raw; }
    inline static const ::ftlc_bridge::NSStringName latinToKatakana{"NSStringTransformLatinToKatakana"};
    inline static const ::ftlc_bridge::NSStringName stripDiacritics{"NSStringTransformStripDiacritics"};
    inline static const ::ftlc_bridge::NSStringName stripCombiningMarks{"NSStringTransformStripCombiningMarks"};
    inline static const ::ftlc_bridge::NSStringName toLatin{"NSStringTransformToLatin"};
};
#if !TARGET_OS_IPHONE
using ModifierFlags = NSEventModifierFlags;
#else
using ModifierFlags = std::uint64_t;
#endif
struct NWProtocolTCP {
    struct Options {
        bool noDelay = false;
        bool enableKeepalive = false;
        std::int32_t keepaliveIdle = 0;
        std::int32_t keepaliveInterval = 0;
        std::int32_t keepaliveCount = 0;
        std::int32_t connectionTimeout = 0;
        bool enableFastOpen = false;
        Options() = default;
    };
};
struct NWProtocolTLS {
    struct Options { Options() = default; };
};
struct FileAttributeKey : ::ftlc_bridge::NSStringName {
    using NSStringName::NSStringName;
    FileAttributeKey(const ::ftlc_bridge::NSStringName& s) : NSStringName(s) {}
    inline static const FileAttributeKey type{"NSFileType"}, size{"NSFileSize"}, modificationDate{"NSFileModificationDate"},
        referenceCount{"NSFileReferenceCount"}, deviceIdentifier{"NSFileDeviceIdentifier"}, ownerAccountName{"NSFileOwnerAccountName"},
        groupOwnerAccountName{"NSFileGroupOwnerAccountName"}, posixPermissions{"NSFilePosixPermissions"},
        systemNumber{"NSFileSystemNumber"}, systemFileNumber{"NSFileSystemFileNumber"}, extensionHidden{"NSFileExtensionHidden"},
        hfsCreatorCode{"NSFileHFSCreatorCode"}, hfsTypeCode{"NSFileHFSTypeCode"}, immutable{"NSFileImmutable"},
        appendOnly{"NSFileAppendOnly"}, creationDate{"NSFileCreationDate"}, ownerAccountID{"NSFileOwnerAccountID"},
        groupOwnerAccountID{"NSFileGroupOwnerAccountID"}, busy{"NSFileBusy"}, protectionKey{"NSFileProtectionKey"},
        systemSize{"NSFileSystemSize"}, systemFreeSize{"NSFileSystemFreeSize"}, systemNodes{"NSFileSystemNodes"},
        systemFreeNodes{"NSFileSystemFreeNodes"};
};
using FileAttributeType = ::ftlc_objc::id;
struct OpaquePointer {
    void* raw = nullptr;
    OpaquePointer() = default;
    OpaquePointer(std::nullptr_t) : raw(nullptr) {}
    OpaquePointer(std::nullopt_t) : raw(nullptr) {}
    OpaquePointer(void* p) : raw(p) {}
    OpaquePointer(const void* p) : raw(const_cast<void*>(p)) {}
    template <typename _T> OpaquePointer(_T* p) : raw(static_cast<void*>(p)) {}
    template <typename _T> OpaquePointer(const _T* p) : raw(const_cast<void*>(static_cast<const void*>(p))) {}
    template <typename _T> OpaquePointer(const std::optional<_T*>& p) : raw(p ? const_cast<void*>(static_cast<const void*>(*p)) : nullptr) {}
    OpaquePointer(const ::swiftrt::Any&) : raw(nullptr) {}
    operator void*() const { return raw; }
    template <typename _T> requires (!std::is_void_v<std::remove_cv_t<_T>>) operator _T*() const { return static_cast<_T*>(raw); }
    template <typename _T> requires (!std::is_void_v<_T>) explicit operator _T**() { return reinterpret_cast<_T**>(&raw); }
    explicit operator bool() const { return raw != nullptr; }
    bool has_value() const { return raw != nullptr; }
    OpaquePointer operator*() const { return *this; }
    bool operator==(std::nullptr_t) const { return raw == nullptr; }
    bool operator!=(std::nullptr_t) const { return raw != nullptr; }
    bool operator==(std::nullopt_t) const { return raw == nullptr; }
    bool operator!=(std::nullopt_t) const { return raw != nullptr; }
    bool operator==(const OpaquePointer& o) const { return raw == o.raw; }
    bool operator!=(const OpaquePointer& o) const { return raw != o.raw; }
};
using CVaListPointer = void*;
struct AnyKeyPath {
    AnyKeyPath() = default;
    template <typename _F> AnyKeyPath(_F&&) {}
};
template <typename Root = ::swiftrt::Any> struct PartialKeyPath : AnyKeyPath {
    PartialKeyPath() = default;
    template <typename _F> PartialKeyPath(_F&&) {}
};
using OperatingSystemVersion = NSOperatingSystemVersion;
template <typename C = ::swiftrt::Any>
struct IndexingIterator {
    IndexingIterator() = default;
    template <typename T> IndexingIterator(const T&) {}
    std::optional<::swiftrt::Any> next() { return std::nullopt; }
};
using ::swiftrt::UnsafeBufferPointer;
template <typename T = ::swiftrt::Any>
struct UnsafeMutableBufferPointer {
    T* baseAddress = nullptr;
    std::int64_t count = 0;
    UnsafeMutableBufferPointer() = default;
    UnsafeMutableBufferPointer(T* p, std::int64_t n = 0) : baseAddress(p), count(n) {}
    T* begin() const { return baseAddress; }
    T* end() const { return baseAddress ? baseAddress + count : nullptr; }
    T& operator[](std::size_t i) const { return baseAddress[i]; }
    static UnsafeMutableBufferPointer allocate(std::int64_t cap) { return UnsafeMutableBufferPointer{new T[static_cast<std::size_t>(cap)]{}, cap}; }
    void deallocate() const { delete[] baseAddress; }
};
template <typename T = std::uint8_t, typename F>
inline auto withUnsafeTemporaryAllocation(std::size_t count, F&& body) {
    std::vector<T> buf(count ? count : 1);
    return body(UnsafeMutableBufferPointer<T>{buf.data(), static_cast<std::int64_t>(count)});
}
template <typename _TyTag, typename F>
inline auto withUnsafeTemporaryAllocation(const _TyTag&, std::size_t count, F&& body) {
    return withUnsafeTemporaryAllocation<std::uint8_t>(count, std::forward<F>(body));
}
template <typename T = ::swiftrt::Any> using AutoreleasingUnsafeMutablePointer = T*;
template <typename T = ::swiftrt::Any>
struct Unmanaged {
    void* ptr = nullptr;
    Unmanaged() = default;
    explicit Unmanaged(void* p) : ptr(p) {}
    static Unmanaged fromOpaque(const void* p) { return Unmanaged(const_cast<void*>(p)); }
    template <typename U> static Unmanaged passRetained(const U& v) {
        if constexpr (std::is_pointer_v<std::decay_t<U>>) return Unmanaged(const_cast<void*>(static_cast<const void*>(v)));
        else if constexpr (requires { v.raw; }) return Unmanaged(v.raw);
        else return Unmanaged(nullptr);
    }
    template <typename U> static Unmanaged passUnretained(const U& v) { return passRetained(v); }
    ::ftlc_objc::id takeUnretainedValue() const { return ptr; }
    ::ftlc_objc::id takeRetainedValue() const { return ptr; }
    void* toOpaque() const { return ptr; }
    void release() const {}
    Unmanaged retain() const { return *this; }
    operator void*() const { return ptr; }
    template <typename U> operator Unmanaged<U>() const { return Unmanaged<U>(ptr); }
};
template <typename T = ::swiftrt::Any> using ContiguousArray = ::swiftrt::Array<T>;
template <typename K = std::string, typename V = ::swiftrt::Any> using Dictionary = ::swiftrt::Dict<K, V>;
template <typename T = ::swiftrt::Any> using Optional = std::optional<T>;
template <typename T = ::swiftrt::Any> using PartialRangeFrom = ::swiftrt::Range<T>;
template <typename T = ::swiftrt::Any> using PartialRangeThrough = ::swiftrt::Range<T>;
template <typename T = ::swiftrt::Any> using PartialRangeUpTo = ::swiftrt::Range<T>;
template <typename T = ::swiftrt::Any>
struct AnyIterator {
    using value_type = T;
    std::function<std::optional<T>()> _next{};
    AnyIterator() = default;
    template <typename F> requires (!std::is_same_v<std::decay_t<F>, AnyIterator>)
    AnyIterator(F&& f) {
        if constexpr (std::is_invocable_v<F>) {
            using R = std::decay_t<std::invoke_result_t<F>>;
            if constexpr (std::is_same_v<R, std::nullopt_t>) {
                _next = []() -> std::optional<T> { return std::nullopt; };
            } else if constexpr (std::is_convertible_v<R, std::optional<T>>) {
                _next = [ff = std::forward<F>(f)]() mutable -> std::optional<T> { return ff(); };
            }
        }
    }
    template <typename U>
    operator AnyIterator<U>() const { return AnyIterator<U>{}; }
    std::optional<T> next() const { return _next ? _next() : std::nullopt; }
    struct _It {
        const AnyIterator* p = nullptr;
        std::optional<T> cur{};
        T operator*() const { return *cur; }
        _It& operator++() { cur = p ? p->next() : std::nullopt; return *this; }
        bool operator!=(const _It& o) const { return cur.has_value() != o.cur.has_value(); }
    };
    _It begin() const { return _It{this, next()}; }
    _It end() const { return _It{nullptr, std::nullopt}; }
};
template <typename F> AnyIterator(F&&) -> AnyIterator<::swiftrt::Any>;
template <typename T = ::swiftrt::Any>
struct AnySequence : ::swiftrt::Array<T> {
    using ::swiftrt::Array<T>::Array;
    AnySequence() = default;
    AnySequence(const ::swiftrt::Array<T>& a) : ::swiftrt::Array<T>(a) {}
    template <typename Fn> requires (!std::is_same_v<std::decay_t<Fn>, AnySequence>)
    AnySequence(Fn&&) {}
    template <typename U>
    operator AnySequence<U>() const { return AnySequence<U>{}; }
};
template <typename Fn> AnySequence(Fn&&) -> AnySequence<::swiftrt::Any>;
template <typename T = ::swiftrt::Any> using AnyCollection = ::swiftrt::Array<T>;
template <typename T = ::swiftrt::Any> using ReversedCollection = ::swiftrt::Array<T>;
template <typename T = ::swiftrt::Any> using EnumeratedSequence = ::swiftrt::Array<T>;
template <typename A = ::swiftrt::Any, typename B = ::swiftrt::Any> using Zip2Sequence = ::swiftrt::Array<std::pair<A, B>>;
template <typename K = ::swiftrt::Any> struct KeyedEncodingContainer {
    template <typename T> void encode(const T&, const K&) const {}
    template <typename T> void encodeIfPresent(const T&, const K&) const {}
    void encodeNil(const K&) const {}
};
struct UnkeyedEncodingContainer {
    UnkeyedEncodingContainer() = default;
    template <typename _T> UnkeyedEncodingContainer(const _T&) {}
    template <typename T> void encode(const T&) const {}
    void encodeNil() const {}
};
struct SingleValueEncodingContainer {
    SingleValueEncodingContainer() = default;
    template <typename _T> SingleValueEncodingContainer(const _T&) {}
    template <typename T> void encode(const T&) const {}
    void encodeNil() const {}
};
using ::swiftrt::_typeName;
using ::swiftrt::_op_3d_3d_3d;
using ::swiftrt::assert_;
template <typename _T> inline ::swiftrt::Array<_T> repeatElement(const _T& v, std::int64_t n) {
    ::swiftrt::Array<_T> a;
    if (n > 0) a.items.assign(static_cast<std::size_t>(n), v);
    return a;
}

// Swift stdlib marker & standard protocols
struct Sendable { Sendable() = default; template <typename T> Sendable(const T&) {} };
struct Comparable { Comparable() = default; template <typename T> Comparable(const T&) {} };
#ifndef FTLC_UT_Identifiable
struct Identifiable { Identifiable() = default; template <typename T> Identifiable(const T&) {} };
#endif
struct CaseIterable { CaseIterable() = default; template <typename T> CaseIterable(const T&) {} };
struct RawRepresentable { RawRepresentable() = default; template <typename T> RawRepresentable(const T&) {} };
struct OptionSet { OptionSet() = default; template <typename T> OptionSet(const T&) {} };
struct Collection { Collection() = default; template <typename T> Collection(const T&) {} };
struct BidirectionalCollection { BidirectionalCollection() = default; template <typename T> BidirectionalCollection(const T&) {} };
struct RandomAccessCollection { RandomAccessCollection() = default; template <typename T> RandomAccessCollection(const T&) {} };
struct RangeReplaceableCollection { RangeReplaceableCollection() = default; template <typename T> RangeReplaceableCollection(const T&) {} };
struct MutableCollection { MutableCollection() = default; template <typename T> MutableCollection(const T&) {} };
struct IteratorProtocol { IteratorProtocol() = default; template <typename T> IteratorProtocol(const T&) {} };
struct AsyncSequence { AsyncSequence() = default; template <typename T> AsyncSequence(const T&) {} };
struct AsyncIteratorProtocol { AsyncIteratorProtocol() = default; template <typename T> AsyncIteratorProtocol(const T&) {} };
struct LocalizedError : ::swiftrt::AnyError { using ::swiftrt::AnyError::AnyError; };
struct URLError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    template <typename _C, typename _D> URLError(const _C&, const _D&) {}
    enum class Code : std::int64_t { unknown = -1, cancelled = -999, badURL = -1000, timedOut = -1001, unsupportedURL = -1002, cannotFindHost = -1003, cannotConnectToHost = -1004, networkConnectionLost = -1005, notConnectedToInternet = -1009, badServerResponse = -1011, secureConnectionFailed = -1200, serverCertificateHasBadDate = -1201, serverCertificateUntrusted = -1202, serverCertificateHasUnknownRoot = -1203, serverCertificateNotYetValid = -1204, clientCertificateRejected = -1205, clientCertificateRequired = -1206 };
    inline static constexpr Code serverCertificateHasBadDate = Code::serverCertificateHasBadDate;
    inline static constexpr Code serverCertificateUntrusted = Code::serverCertificateUntrusted;
    inline static constexpr Code serverCertificateHasUnknownRoot = Code::serverCertificateHasUnknownRoot;
    inline static constexpr Code serverCertificateNotYetValid = Code::serverCertificateNotYetValid;
    inline static constexpr Code clientCertificateRejected = Code::clientCertificateRejected;
    inline static constexpr Code clientCertificateRequired = Code::clientCertificateRequired;
    inline static constexpr Code secureConnectionFailed = Code::secureConnectionFailed;
    inline static constexpr Code networkConnectionLost = Code::networkConnectionLost;
    inline static constexpr Code cancelled = Code::cancelled;
    inline static constexpr Code timedOut = Code::timedOut;
    inline static constexpr Code cannotFindHost = Code::cannotFindHost;
    inline static constexpr Code cannotConnectToHost = Code::cannotConnectToHost;
    inline static constexpr Code notConnectedToInternet = Code::notConnectedToInternet;
    Code code = Code::unknown;
    std::int64_t errorCode = 0;
    ::swiftrt::Dict<std::string, ::swiftrt::Any> userInfo{};
};
struct CocoaError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    struct Code {
        std::int64_t rawValue = 0;
        constexpr Code() = default;
        constexpr Code(std::int64_t v) : rawValue(v) {}
        constexpr operator std::int64_t() const { return rawValue; }
        bool operator==(const Code& o) const { return rawValue == o.rawValue; }
        bool operator!=(const Code& o) const { return rawValue != o.rawValue; }
    };
    Code code{};
    CocoaError() = default;
    CocoaError(Code c) : code(c) {}
    template <typename _D> requires (requires { typename std::decay_t<_D>::_is_ftlc_dot; }) CocoaError(const _D&) {}
    template <typename _C, typename _U> CocoaError(const _C&, const _U&) {}
    inline static const Code fileNoSuchFile{4};
    inline static const Code fileReadNoPermission{257};
    inline static const Code fileReadNoSuchFile{260};
    inline static const Code fileWriteUnknown{512};
    inline static const Code fileWriteNoPermission{513};
    inline static const Code fileWriteFileExists{516};
    inline static const Code fileWriteOutOfSpace{640};
    inline static const Code userCancelled{3072};
    inline static const Code coderValueNotFound{4865};
    inline static const Code coderReadCorrupt{4864};
};
struct POSIXErrorCode {
    std::int32_t rawValue = 0;
    constexpr POSIXErrorCode() = default;
    constexpr POSIXErrorCode(std::int32_t v) : rawValue(v) {}
    constexpr operator std::int32_t() const { return rawValue; }
    bool operator==(const POSIXErrorCode& o) const { return rawValue == o.rawValue; }
    bool operator!=(const POSIXErrorCode& o) const { return rawValue != o.rawValue; }
    inline static const POSIXErrorCode EPERM{1}, ENOENT{2}, ESRCH{3}, EINTR{4}, EIO{5}, ENXIO{6}, E2BIG{7}, ENOEXEC{8}, EBADF{9}, ECHILD{10}, EDEADLK{11}, ENOMEM{12}, EACCES{13}, EFAULT{14}, EBUSY{16}, EEXIST{17}, EXDEV{18}, ENODEV{19}, ENOTDIR{20}, EISDIR{21}, EINVAL{22}, ENFILE{23}, EMFILE{24}, ENOTTY{25}, EFBIG{27}, ENOSPC{28}, ESPIPE{29}, EROFS{30}, EMLINK{31}, EPIPE{32}, EDOM{33}, ERANGE{34}, EAGAIN{35}, EWOULDBLOCK{35}, EINPROGRESS{36}, EALREADY{37}, ENOTSOCK{38}, EDESTADDRREQ{39}, EMSGSIZE{40}, EPROTOTYPE{41}, ENOPROTOOPT{42}, EPROTONOSUPPORT{43}, ENOTSUP{45}, EOPNOTSUPP{102}, EAFNOSUPPORT{47}, EADDRINUSE{48}, EADDRNOTAVAIL{49}, ENETDOWN{50}, ENETUNREACH{51}, ENETRESET{52}, ECONNABORTED{53}, ECONNRESET{54}, ENOBUFS{55}, EISCONN{56}, ENOTCONN{57}, ETIMEDOUT{60}, ECONNREFUSED{61}, ELOOP{62}, ENAMETOOLONG{63}, EHOSTDOWN{64}, EHOSTUNREACH{65}, ENOTEMPTY{66}, ECANCELED{89};
};
struct POSIXError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    using Code = POSIXErrorCode;
    Code code{};
    POSIXError(Code c) : code(c) {}
    POSIXError(Code c, const ::swiftrt::Dict<std::string, ::swiftrt::Any>&) : code(c) {}
};
struct MachError : ::swiftrt::AnyError { using ::swiftrt::AnyError::AnyError; };
struct DecodingError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    struct Context {
        std::string debugDescription{};
        Context() = default;
        template <typename... _A> Context(_A&&...) {}
    };
    template <typename... _A> static DecodingError dataCorrupted(_A&&...) { return DecodingError{}; }
    template <typename... _A> static DecodingError typeMismatch(_A&&...) { return DecodingError{}; }
    template <typename... _A> static DecodingError keyNotFound(_A&&...) { return DecodingError{}; }
    template <typename... _A> static DecodingError valueNotFound(_A&&...) { return DecodingError{}; }
};
struct EncodingError : ::swiftrt::AnyError { using ::swiftrt::AnyError::AnyError; struct Context { std::string debugDescription{}; }; };
struct CancellationError : ::swiftrt::AnyError { using ::swiftrt::AnyError::AnyError; };
struct CustomDebugStringConvertible { CustomDebugStringConvertible() = default; template <typename T> CustomDebugStringConvertible(const T&) {} };
struct CustomReflectable { CustomReflectable() = default; template <typename T> CustomReflectable(const T&) {} };
struct LosslessStringConvertible { LosslessStringConvertible() = default; template <typename T> LosslessStringConvertible(const T&) {} };
struct StringProtocol { StringProtocol() = default; template <typename T> StringProtocol(const T&) {} };
struct TextOutputStream { TextOutputStream() = default; template <typename T> TextOutputStream(const T&) {} };
struct RangeExpression { RangeExpression() = default; template <typename T> RangeExpression(const T&) {} };
struct ExpressibleByStringLiteral { ExpressibleByStringLiteral() = default; template <typename T> ExpressibleByStringLiteral(const T&) {} };
struct ExpressibleByArrayLiteral { ExpressibleByArrayLiteral() = default; template <typename T> ExpressibleByArrayLiteral(const T&) {} };
struct ExpressibleByDictionaryLiteral { ExpressibleByDictionaryLiteral() = default; template <typename T> ExpressibleByDictionaryLiteral(const T&) {} };
struct ExpressibleByIntegerLiteral { ExpressibleByIntegerLiteral() = default; template <typename T> ExpressibleByIntegerLiteral(const T&) {} };
struct ExpressibleByFloatLiteral { ExpressibleByFloatLiteral() = default; template <typename T> ExpressibleByFloatLiteral(const T&) {} };
struct ExpressibleByBooleanLiteral { ExpressibleByBooleanLiteral() = default; template <typename T> ExpressibleByBooleanLiteral(const T&) {} };
struct ExpressibleByNilLiteral { ExpressibleByNilLiteral() = default; template <typename T> ExpressibleByNilLiteral(const T&) {} };
struct ExpressibleByExtendedGraphemeClusterLiteral { ExpressibleByExtendedGraphemeClusterLiteral() = default; template <typename T> ExpressibleByExtendedGraphemeClusterLiteral(const T&) {} };
struct ExpressibleByUnicodeScalarLiteral { ExpressibleByUnicodeScalarLiteral() = default; template <typename T> ExpressibleByUnicodeScalarLiteral(const T&) {} };

// Swift Concurrency & Clocks
struct MainActor {
    template <typename F> static auto assumeIsolated(F&& f) -> decltype(f()) { return f(); }
    template <typename F> static auto run(F&& f) -> decltype(f()) { return f(); }
};
struct TaskPriority {
    std::int64_t rawValue = 0;
    inline static const TaskPriority high{25};
    inline static const TaskPriority medium{21};
    inline static const TaskPriority low{17};
    inline static const TaskPriority userInitiated{25};
    inline static const TaskPriority utility{17};
    inline static const TaskPriority background{9};
};
template <typename S = void, typename F = ::swiftrt::AnyError>
struct Task {
    Task() = default;
    template <typename... A> Task(A&&...) {}
    S value() const {
        if constexpr (!std::is_void_v<S>) return S{};
    }
    void cancel() const {}
    static constexpr bool isCancelled = false;
    static void sleep(std::uint64_t) {}
    template <typename D> static void sleep(const D&) {}
    static void yield() {}
    static void checkCancellation() {}
    template <typename Fn> requires std::is_invocable_v<Fn>
    static auto detached(Fn&& fn) { return Task<std::invoke_result_t<Fn>>(std::forward<Fn>(fn)); }
    template <typename P, typename Fn> requires std::is_invocable_v<Fn>
    static auto detached(P&&, Fn&& fn) { return Task<std::invoke_result_t<Fn>>(std::forward<Fn>(fn)); }
    template <typename... A> requires (sizeof...(A) == 0 || sizeof...(A) > 2)
    static Task detached(A&&...) { return {}; }
};
template <typename Fn> requires std::is_invocable_v<Fn>
Task(Fn&&) -> Task<std::invoke_result_t<Fn>>;
template <typename T = ::swiftrt::Any> struct AsyncStream {
    struct Continuation {
        Continuation() = default;
        template <typename U> requires (!std::is_same_v<U, T>)
        Continuation(const typename AsyncStream<U>::Continuation&) {}
        void yield(const T&) const {}
        template <typename U> void yield(const U&) const {}
        void yield() const {}
        void finish() const {}
    };
    AsyncStream() = default;
    template <typename U> requires (!std::is_same_v<U, T>)
    AsyncStream(const AsyncStream<U>&) {}
    template <typename Fn> requires (!requires(const Fn& f) { typename std::decay_t<Fn>::Continuation; })
    AsyncStream(Fn&&) {}
    template <typename _A0, typename _A1, typename... _As>
    AsyncStream(_A0&&, _A1&&, _As&&...) {}
    static std::pair<AsyncStream<T>, Continuation> makeStream() { return {}; }
    const T* begin() const { return nullptr; }
    const T* end() const { return nullptr; }
};
template <typename Fn> AsyncStream(Fn&&) -> AsyncStream<::swiftrt::Any>;
template <typename... _As> AsyncStream(_As&&...) -> AsyncStream<::swiftrt::Any>;
template <typename T = ::swiftrt::Any, typename E = ::swiftrt::AnyError> struct AsyncThrowingStream {
    struct Continuation {
        void yield(const T&) const {}
        void yield() const {}
        void finish() const {}
        template <typename Err> void finish(const Err&) const {}
    };
    AsyncThrowingStream() = default;
    template <typename Fn> AsyncThrowingStream(Fn&&) {}
    const T* begin() const { return nullptr; }
    const T* end() const { return nullptr; }
    static std::pair<AsyncThrowingStream<T, E>, Continuation> makeStream() { return {}; }
};
template <typename T = ::swiftrt::Any, typename E = ::swiftrt::AnyError> struct CheckedContinuation {
    CheckedContinuation() = default;
    template <typename T2, typename E2> CheckedContinuation(const CheckedContinuation<T2, E2>&) {}
    void resume() const {}
    template <typename U> void resume(const U&) const {}
};
template <typename T = ::swiftrt::Any, typename E = ::swiftrt::AnyError> struct UnsafeContinuation {
    void resume() const {}
    template <typename U> void resume(const U&) const {}
};
template <typename T = ::swiftrt::Any> struct TaskGroup {
    template <typename... A> void addTask(A&&...) const {}
    template <typename... A> bool addTaskUnlessCancelled(A&&...) const { return true; }
    void cancelAll() const {}
    void waitForAll() const {}
    std::optional<T> next() const { return std::nullopt; }
};
template <typename T = ::swiftrt::Any, typename E = ::swiftrt::AnyError> struct ThrowingTaskGroup {
    template <typename... A> void addTask(A&&...) const {}
    template <typename... A> bool addTaskUnlessCancelled(A&&...) const { return true; }
    void cancelAll() const {}
    void waitForAll() const {}
    std::optional<T> next() const { return std::nullopt; }
};
struct Duration {
    std::int64_t seconds = 0;
    std::int64_t attoseconds = 0;
    static Duration seconds_(double s) { return Duration{static_cast<std::int64_t>(s), 0}; }
    static Duration milliseconds(std::int64_t ms) { return Duration{ms / 1000, (ms % 1000) * 1000000000000000LL}; }
};
struct ContinuousClock {
    struct Instant {
        std::int64_t ticks = 0;
        Duration operator-(const Instant& o) const { return Duration{ticks - o.ticks, 0}; }
        Duration duration(const Instant& o) const { return Duration{o.ticks - ticks, 0}; }
    };
    static Instant now() { return {}; }
};
struct SuspendingClock { struct Instant { std::int64_t ticks = 0; }; static Instant now() { return {}; } };
struct Clock {};

// CoreFoundation / CoreGraphics / CoreText / Security / CoreVideo / CoreMedia Swift overlay aliases (strip `Ref`)
using CFType = CFTypeRef;
using CFString = CFStringRef;
using CFMutableString = CFMutableStringRef;
using CFData = CFDataRef;
#ifndef kCFTypeArrayCallBacks
inline const CFArrayCallBacks kCFTypeArrayCallBacks{};
#endif
inline std::uint64_t CFBooleanGetTypeID() { return 1; }
inline std::uint64_t CFNumberGetTypeID() { return 2; }
inline std::uint64_t CFStringGetTypeID() { return 3; }
inline std::uint64_t CFArrayGetTypeID() { return 4; }
inline std::uint64_t CFDataGetTypeID() { return 6; }
inline std::uint64_t CFNullGetTypeID() { return 7; }
inline bool CFBooleanGetValue(const void*) { return false; }
inline bool CFNumberIsFloatType(const void*) { return false; }
#ifndef kCVPixelBufferBytesPerRowAlignmentKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferBytesPerRowAlignmentKey{"BytesPerRowAlignment"};
#endif
#ifndef kCIInputRadiusKey
inline const ::ftlc_bridge::NSStringName kCIInputRadiusKey{"inputRadius"};
#endif
#ifndef kCIInputImageKey
inline const ::ftlc_bridge::NSStringName kCIInputImageKey{"inputImage"};
#endif
#ifndef kCIInputScaleKey
inline const ::ftlc_bridge::NSStringName kCIInputScaleKey{"inputScale"};
#endif
#ifndef kCIInputIntensityKey
inline const ::ftlc_bridge::NSStringName kCIInputIntensityKey{"inputIntensity"};
#endif
inline const ::ftlc_bridge::NSStringName AVFormatIDKey{"AVFormatIDKey"};
inline const ::ftlc_bridge::NSStringName AVSampleRateKey{"AVSampleRateKey"};
inline const ::ftlc_bridge::NSStringName AVNumberOfChannelsKey{"AVNumberOfChannelsKey"};
inline const ::ftlc_bridge::NSStringName AVEncoderAudioQualityKey{"AVEncoderAudioQualityKey"};
inline const ::ftlc_bridge::NSStringName AVEncoderBitRateKey{"AVEncoderBitRateKey"};
inline const ::ftlc_bridge::NSStringName AVLinearPCMBitDepthKey{"AVLinearPCMBitDepthKey"};
inline const ::ftlc_bridge::NSStringName AVLinearPCMIsBigEndianKey{"AVLinearPCMIsBigEndianKey"};
inline const ::ftlc_bridge::NSStringName AVLinearPCMIsFloatKey{"AVLinearPCMIsFloatKey"};
inline const ::ftlc_bridge::NSStringName AVLinearPCMIsNonInterleaved{"AVLinearPCMIsNonInterleaved"};
#define FTLC_ZLIB_PROBE 1
#if defined(FTLC_ZLIB_PROBE) && __has_include(<zlib.h>)
#include <zlib.h>
#endif
using CFMutableData = void*;
using CFArray = CFArrayRef;
using CFMutableArray = CFMutableArrayRef;
using CFDictionary = CFDictionaryRef;
using CFMutableDictionary = CFMutableDictionaryRef;
using CFURL = CFURLRef;
using CFNumber = CFNumberRef;
using CFBoolean = CFBooleanRef;
using CFError = CFErrorRef;
using CFRunLoop = CFRunLoopRef;
using CFRunLoopSource = CFRunLoopSourceRef;
using CFRunLoopTimer = CFRunLoopTimerRef;
using CFBundle = CFBundleRef;
using CFUUID = CFUUIDRef;
using CFNotificationCenter = CFNotificationCenterRef;
using CFAttributedString = CFAttributedStringRef;
using CFMutableAttributedString = void*;
struct CGColor {
    void* raw = nullptr;
    CGColor() = default;
    CGColor(void* p) : raw(p) {}
    CGColor(std::nullptr_t) : raw(nullptr) {}
    template <typename _A0, typename _A1, typename... _As> CGColor(const _A0&, const _A1&, const _As&...) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    static CGColor black() { return CGColor(nullptr); }
    static CGColor white() { return CGColor(nullptr); }
    static CGColor clear() { return CGColor(nullptr); }
    template <typename... A> static CGColor rgb(A&&...) { return CGColor(nullptr); }
    static inline constexpr std::uint64_t typeID = 0;
    double alpha() const { return 1.0; }
    std::optional<CGColor> copy(double = 1.0) const { return *this; }
    bool operator==(const CGColor& o) const { return raw == o.raw; }
    bool operator!=(const CGColor& o) const { return raw != o.raw; }
};
struct CGColorSpace {
    using _has_any_ctor = void;
    void* raw = nullptr;
    CGColorSpace() = default;
    CGColorSpace(void* p) : raw(p) {}
    CGColorSpace(const void* p) : raw(const_cast<void*>(p)) {}
    CGColorSpace(std::nullptr_t) : raw(nullptr) {}
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>
    CGColorSpace(const _A&) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    std::int32_t model() const { return 1; }
    std::optional<std::string> name() const { return std::nullopt; }
    std::optional<::swiftrt::Data> copyICCData() const { return std::nullopt; }
    static inline constexpr std::uint64_t typeID = 0;
    static inline const ::ftlc_bridge::NSStringName extendedLinearSRGB{"kCGColorSpaceExtendedLinearSRGB"};
    bool operator==(const CGColorSpace& o) const { return raw == o.raw; }
    bool operator!=(const CGColorSpace& o) const { return raw != o.raw; }
};
struct CGImage {
    using _has_any_ctor = void;
    void* raw = nullptr;
    CGImage() = default;
    CGImage(void* p) : raw(p) {}
    CGImage(std::nullptr_t) : raw(nullptr) {}
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>
    CGImage(const _A&) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    std::int64_t width() const { return 0; }
    std::int64_t height() const { return 0; }
    static inline constexpr std::uint64_t typeID = 0;
    std::int64_t bitsPerComponent() const { return 8; }
    std::int64_t bitsPerPixel() const { return 32; }
    std::int64_t bytesPerRow() const { return 0; }
    std::optional<CGColorSpace> colorSpace() const { return std::nullopt; }
    std::optional<void*> dataProvider() const { return std::nullopt; }
    std::uint32_t byteOrderInfo() const { return 0; }
    std::uint32_t alphaInfo() const { return 0; }
    std::uint32_t bitmapInfo() const { return 0; }
    std::optional<CGImage> cropping(CGRect) const { return std::nullopt; }
    bool operator==(const CGImage& o) const { return raw == o.raw; }
    bool operator!=(const CGImage& o) const { return raw != o.raw; }
};
struct CGContext {
    void* raw = nullptr;
    void fillEllipse(CGRect) const {}
    void strokeEllipse(CGRect) const {}
    void addEllipse(CGRect) const {}
    void setAlpha(double) const {}
    void setMiterLimit(double) const {}
    void setShouldAntialias(bool) const {}
    void setAllowsAntialiasing(bool) const {}
    void setShouldSmoothFonts(bool) const {}
    void setAllowsFontSmoothing(bool) const {}
    void replacePathWithStrokedPath() const {}
    void setAllowsFontSubpixelPositioning(bool) const {}
    void setAllowsFontSubpixelQuantization(bool) const {}
    void setShouldSubpixelPositionFonts(bool) const {}
    void setShouldSubpixelQuantizeFonts(bool) const {}
    template <typename... _A> void setTextDrawingMode(const _A&...) const {}
    void move(CGPoint) const {}
    void addLine(CGPoint) const {}
    template <typename... A> void addArc(A&&...) const {}
    template <typename... A> void drawLinearGradient(A&&...) const {}
    template <typename... A> void drawRadialGradient(A&&...) const {}
    mutable CGPoint textPosition{};
    CGAffineTransform ctm{};
    CGRect boundingBoxOfClipPath{};
    CGContext() = default;
    CGContext(void* p) : raw(p) {}
    CGContext(std::nullptr_t) : raw(nullptr) {}
    template <typename _A0, typename _A1, typename... _As> CGContext(const _A0&, const _A1&, const _As&...) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    std::optional<void*> data() const { return std::nullopt; }
    std::int64_t width() const { return 0; }
    std::int64_t height() const { return 0; }
    static inline constexpr std::uint64_t typeID = 0;
    std::int64_t bytesPerRow() const { return 0; }
    void saveGState() const {}
    void restoreGState() const {}
    template <typename... _A> void draw(const _A&...) const {}
    template <typename... _A> void clip(const _A&...) const {}
    template <typename... _A> void fill(const _A&...) const {}
    template <typename... _A> void stroke(const _A&...) const {}
    template <typename... _A> void setFillColor(const _A&...) const {}
    template <typename... _A> void setStrokeColor(const _A&...) const {}
    template <typename... _A> void setBlendMode(const _A&...) const {}
    template <typename... _A> void setLineWidth(const _A&...) const {}
    template <typename... _A> void addPath(const _A&...) const {}
    template <typename... _A> void scaleBy(const _A&...) const {}
    template <typename... _A> void translateBy(const _A&...) const {}
    void beginPath() const {}
    void strokePath() const {}
    void fillPath() const {}
    void closePath() const {}
    template <typename... _A> void move(const _A&...) const {}
    template <typename... _A> void addLine(const _A&...) const {}
    template <typename... _A> void addCurve(const _A&...) const {}
    template <typename... _A> void addQuadCurve(const _A&...) const {}
    template <typename... _A> void addArc(const _A&...) const {}
    template <typename... _A> void addRect(const _A&...) const {}
    template <typename... _A> void addEllipse(const _A&...) const {}
    template <typename... _A> void rotate(const _A&...) const {}
    template <typename... _A> void concatenate(const _A&...) const {}
    template <typename... _A> void setAlpha(const _A&...) const {}
    template <typename... _A> void clear(const _A&...) const {}
    template <typename... _A> void setLineDash(const _A&...) const {}
    template <typename... _A> void setLineJoin(const _A&...) const {}
    template <typename... _A> void setLineCap(const _A&...) const {}
    template <typename... _A> void setShadow(const _A&...) const {}
    CGPoint convertToDeviceSpace(CGPoint p) const { return p; }
    CGSize convertToDeviceSpace(CGSize s) const { return s; }
    CGRect convertToDeviceSpace(CGRect r) const { return r; }
    CGPoint convertToUserSpace(CGPoint p) const { return p; }
    CGSize convertToUserSpace(CGSize s) const { return s; }
    CGRect convertToUserSpace(CGRect r) const { return r; }
    void flush() const {}
    void synchronize() const {}
    std::optional<CGImage> makeImage() const { return std::nullopt; }
};
struct CGPath {
    CGPathRef raw = nullptr;
    CGPath() = default;
    CGPath(CGPathRef p) : raw(p) {}
    CGPath(std::nullptr_t) : raw(nullptr) {}
    template <typename... A> requires (!swiftrt::is_optional_v<std::decay_t<A>> && ...) explicit CGPath(A&&...) : raw(::CGPathCreateMutable()) {}
    operator CGPathRef() const { return raw; }
    bool isEmpty() const { return raw == nullptr; }
    CGRect boundingBox() const { return CGRect{0, 0, 0, 0}; }
    CGPath copy() const { return CGPath(raw ? ::CGPathCreateCopy(raw) : nullptr); }
    template <typename... _T> CGPath copy(const _T&...) const { return CGPath(raw ? ::CGPathCreateCopy(raw) : nullptr); }
    template <typename... _A> static CGPath curve(const _A&...) { return CGPath(); }
    static constexpr unsigned long typeID = 0;
};
struct CGMutablePath : CGPath {
    CGMutablePath() : CGPath(::CGPathCreateMutable()) {}
    CGMutablePath(CGMutablePathRef p) : CGPath(p) {}
    CGMutablePath(std::nullptr_t) : CGPath(nullptr) {}
    template <typename _T = std::nullopt_t> CGMutablePath(CGRect r, const _T& = {}) : CGPath(::CGPathCreateMutable()) { if (raw) ::CGPathAddRect(raw, nullptr, r); }
    void move(CGPoint p, const CGAffineTransform* m = nullptr) const { if (raw) ::CGPathMoveToPoint(raw, m, p.x, p.y); }
    void addLine(CGPoint p, const CGAffineTransform* m = nullptr) const { if (raw) ::CGPathAddLineToPoint(raw, m, p.x, p.y); }
    template <typename... A> void addLines(A&&...) const {}
    void addRect(CGRect r, const CGAffineTransform* m = nullptr) const { if (raw) ::CGPathAddRect(raw, m, r); }
    void addRoundedRect(CGRect r, CGFloat cw, CGFloat ch, const CGAffineTransform* m = nullptr) const { if (raw) ::CGPathAddRoundedRect(raw, m, r, cw, ch); }
    template <typename... A> void addArc(A&&...) const {}
    template <typename... A> void addEllipse(A&&...) const {}
    template <typename... A> void addCurve(A&&...) const {}
    template <typename... A> void addQuadCurve(A&&...) const {}
    template <typename... A> void addPath(A&&...) const {}
    void closeSubpath() const { if (raw) ::CGPathCloseSubpath(raw); }
};
using CGFont = CGFontRef;
struct CGDataProvider {
    void* raw = nullptr;
    CGDataProvider() = default;
    CGDataProvider(void* p) : raw(p) {}
    CGDataProvider(std::nullptr_t) : raw(nullptr) {}
    template <typename... A> CGDataProvider(A&&...) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
};
struct CGGradient {
    void* raw = nullptr;
    CGGradient() = default;
    CGGradient(void* p) : raw(p) {}
    CGGradient(std::nullptr_t) : raw(nullptr) {}
    template <typename... A> CGGradient(A&&...) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
};
struct CGEvent {
    CGEventRef raw = nullptr;
    CGEvent() = default;
    CGEvent(CGEventRef p) : raw(p) {}
    CGEvent(std::nullptr_t) : raw(nullptr) {}
    CGEvent(const ::swiftrt::Any&) : raw(nullptr) {}
    operator CGEventRef() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
    std::uint64_t timestamp() const { return 0; }
    std::uint32_t type() const { return 0; }
    std::uint64_t flags() const { return 0; }
    CGPoint location() const { return raw ? CGEventGetLocation(raw) : CGPoint{0, 0}; }
    template <typename... A> std::int64_t getIntegerValueField(A&&...) const { return 0; }
    template <typename... A> void setIntegerValueField(A&&...) const {}
    template <typename... A> void keyboardSetUnicodeString(A&&...) const {}
};
template <typename... A> inline std::optional<CGEvent> make_cg_event(A&&...) { return std::nullopt; }
struct CGEventSource {
    CGEventSourceRef raw = nullptr;
    CGEventSource() = default;
    CGEventSource(CGEventSourceRef r) : raw(r) {}
    CGEventSource(std::int32_t s) : raw(CGEventSourceCreate(s)) {}
    template <typename _T> requires requires { typename std::decay_t<_T>::_is_ftlc_dot; }
    CGEventSource(_T) : raw(CGEventSourceCreate(0)) {}
    operator CGEventSourceRef() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
};
using CGPattern = void*;
using CGShading = void*;
using CGLayer = void*;
using CGPDFDocument = void*;
using CGPDFPage = void*;
using CTFont = CTFontRef;
using CTLine = CTLineRef;
using CTRun = CTRunRef;
using CTFramesetter = CTFramesetterRef;
using CTFrame = CTFrameRef;
using CTFontDescriptor = CTFontDescriptorRef;
using CTTypesetter = void*;
using CTParagraphStyle = void*;
using SecCertificate = SecCertificateRef;
using SecIdentity = SecIdentityRef;
using SecKey = SecKeyRef;
using SecTrust = SecTrustRef;
using SecAccess = SecAccessRef;
using SecKeychain = SecKeychainRef;
using SecKeychainItem = SecKeychainItemRef;
using SecCode = SecCodeRef;
using SecStaticCode = SecStaticCodeRef;
using CVPixelBuffer = void*;
using CVPixelBufferRef = void*;
using CVPixelBufferPool = void*;
using CVPixelBufferPoolRef = void*;
using CVImageBuffer = void*;
using CVMetalTexture = void*;
using CVMetalTextureCache = void*;
using CVMetalTextureCacheRef = void*;
using CFSet = void*;
using CFMutableSet = void*;
using CFBag = void*;
using CFCharacterSet = void*;
using CFLocale = void*;
using CFTimeZone = void*;
using CFCalendar = void*;
using CFDate = void*;
using CFDateFormatter = void*;
using CFNumberFormatter = void*;
using CFReadStream = void*;
using CFWriteStream = void*;
using CFSocket = void*;
using CFHost = void*;
using CFHTTPMessage = void*;
using CFMachPort = void*;
using CFMessagePort = void*;
using CFPropertyList = void*;
using CFUserNotification = void*;
using CGDisplayStream = void*;
using CGEventTimestamp = std::uint64_t;
using CGCharCode = std::uint16_t;
using io_object_t = std::uint32_t;
using io_service_t = std::uint32_t;
using io_iterator_t = std::uint32_t;
using io_registry_entry_t = std::uint32_t;
using io_connect_t = std::uint32_t;
using AudioDeviceID = std::uint32_t;
using AudioObjectID = std::uint32_t;
using SystemSoundID = std::uint32_t;
using SecPolicy = void*;
struct audit_token_t { std::uint32_t val[8]{}; };
using SecTransform = void*;
using SecRandomRef = void*;
using AudioQueueRef = void*;
using AudioFileID = void*;
using ExtAudioFileRef = void*;
using AUGraph = void*;
using AudioComponent = void*;
using AudioComponentInstance = void*;
using AudioUnit = void*;
struct AEDesc { std::uint32_t descriptorType = 0; void* dataHandle = nullptr; };
using AEAddressDesc = AEDesc;
using AppleEvent = AEDesc;
using AEDescList = AEDesc;
using AERecord = AEDesc;
using DescType = std::uint32_t;
using AEEventClass = std::uint32_t;
using AEEventID = std::uint32_t;
using AEKeyword = std::uint32_t;
using AEReturnID = std::int16_t;
using AETransactionID = std::int32_t;
using AESendMode = std::int32_t;
using AESendPriority = std::int16_t;
using CVDisplayLink = void*;
using CVDisplayLinkRef = void*;
using VTCompressionSession = void*;
using VTDecompressionSession = void*;
using VTPixelTransferSession = void*;
struct VTCompressionOutputCallback {
    void* fn = nullptr;
    VTCompressionOutputCallback() = default;
    VTCompressionOutputCallback(void* p) : fn(p) {}
    VTCompressionOutputCallback(std::nullptr_t) : fn(nullptr) {}
    template <typename F> VTCompressionOutputCallback(F&&) : fn(nullptr) {}
    operator void*() const { return fn; }
};
inline const ::ftlc_bridge::NSStringName kVTProfileLevel_H264_Baseline_AutoLevel{"H264_Baseline_AutoLevel"};
inline const ::ftlc_bridge::NSStringName kVTProfileLevel_H264_Main_AutoLevel{"H264_Main_AutoLevel"};
inline const ::ftlc_bridge::NSStringName kVTProfileLevel_H264_High_AutoLevel{"H264_High_AutoLevel"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_RealTime{"RealTime"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_AllowFrameReordering{"AllowFrameReordering"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_MaxKeyFrameInterval{"MaxKeyFrameInterval"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_AverageBitRate{"AverageBitRate"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_ExpectedFrameRate{"ExpectedFrameRate"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_DataRateLimits{"DataRateLimits"};
inline const ::ftlc_bridge::NSStringName kVTCompressionPropertyKey_ProfileLevel{"ProfileLevel"};
inline constexpr std::uint32_t kCMVideoCodecType_H264 = 0x61766331U;
inline constexpr std::uint32_t kCMVideoCodecType_HEVC = 0x68766331U;
struct VTDecompressionOutputCallback {
    void* fn = nullptr;
    VTDecompressionOutputCallback() = default;
    VTDecompressionOutputCallback(void* p) : fn(p) {}
    VTDecompressionOutputCallback(std::nullptr_t) : fn(nullptr) {}
    template <typename F> VTDecompressionOutputCallback(F&&) : fn(nullptr) {}
    operator void*() const { return fn; }
};
struct VTDecompressionOutputCallbackRecord {
    VTDecompressionOutputCallback decompressionOutputCallback{};
    void* decompressionOutputRefCon = nullptr;
};
template <typename... A> inline std::int32_t VTDecompressionSessionCreate(A&&...) { return 0; }
template <typename... A> inline void VTDecompressionSessionInvalidate(A&&...) {}
template <typename... A> inline std::int32_t VTDecompressionSessionDecodeFrame(A&&...) { return 0; }
template <typename... A> inline std::int32_t VTDecompressionSessionWaitForAsynchronousFrames(A&&...) { return 0; }
template <typename... A> inline std::int32_t VTCompressionSessionCreate(A&&...) { return 0; }
template <typename... A> inline void VTCompressionSessionInvalidate(A&&...) {}
template <typename... A> inline std::int32_t VTCompressionSessionEncodeFrame(A&&...) { return 0; }
template <typename... A> inline std::int32_t VTCompressionSessionCompleteFrames(A&&...) { return 0; }
template <typename... A> inline std::int32_t VTCompressionSessionPrepareToEncodeFrames(A&&...) { return 0; }
template <typename... A> inline std::int32_t VTSessionSetProperty(A&&...) { return 0; }
template <typename... A> inline void* CMSampleBufferGetFormatDescription(A&&...) { return nullptr; }
template <typename... A> inline void* CMSampleBufferGetDataBuffer(A&&...) { return nullptr; }
template <typename... A> inline std::int32_t CMVideoFormatDescriptionCreateFromH264ParameterSets(A&&...) { return 0; }
template <typename... A> inline std::int32_t CMVideoFormatDescriptionGetH264ParameterSetAtIndex(A&&...) { return 0; }
template <typename... A> inline std::int32_t CMBlockBufferCreateWithMemoryBlock(A&&...) { return 0; }
template <typename... A> inline std::int32_t CMSampleBufferCreateReady(A&&...) { return 0; }
using CGImageSource = void*;
using CGImageDestination = void*;
using CGImageMetadata = void*;
using CMVideoFormatDescription = void*;
using CMBlockBuffer = void*;
using CMMemoryPool = void*;
using IOHIDManager = void*;
using IOHIDDevice = void*;
using SecRequirement = void*;
using SecACL = void*;
using SecTrustedApplication = void*;
#ifndef errSecUnimplemented
inline constexpr std::int32_t errSecUnimplemented = -4;
#endif
#ifndef errSecParam
inline constexpr std::int32_t errSecParam = -50;
#endif
#ifndef errSecUserCanceled
inline constexpr std::int32_t errSecUserCanceled = -128;
#endif
#ifndef errSecNotAvailable
inline constexpr std::int32_t errSecNotAvailable = -25291;
#endif
#ifndef errSecDuplicateItem
inline constexpr std::int32_t errSecDuplicateItem = -25299;
#endif
#ifndef errSecItemNotFound
inline constexpr std::int32_t errSecItemNotFound = -25300;
#endif
#ifndef errSecInteractionNotAllowed
inline constexpr std::int32_t errSecInteractionNotAllowed = -25308;
#endif
#ifndef errSecDecode
inline constexpr std::int32_t errSecDecode = -26275;
#endif
#ifndef errSecAuthFailed
inline constexpr std::int32_t errSecAuthFailed = -25293;
#endif
#ifndef errSecMissingEntitlement
inline constexpr std::int32_t errSecMissingEntitlement = -34018;
#endif
enum CGRectEdge : std::uint32_t { CGRectMinXEdge = 0, CGRectMinYEdge = 1, CGRectMaxXEdge = 2, CGRectMaxYEdge = 3 };
struct CMSampleBuffer;
using CMSampleBufferRef = void*;
using CMFormatDescription = void*;
using CMTimeValue = std::int64_t;
using CMTimeScale = std::int32_t;
template <typename... A> inline std::int32_t CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(A&&...) { return 0; }
template <typename... A> inline void* CMSampleBufferGetSampleAttachmentsArray(A&&...) { return nullptr; }
inline bool CMSampleBufferDataIsReady(CMSampleBufferRef) { return true; }
inline const ::ftlc_bridge::NSStringName kCMSampleAttachmentKey_NotSync{"NotSync"};
inline const ::ftlc_bridge::NSStringName kCFPreferencesAnyApplication{"kCFPreferencesAnyApplication"};
inline const ::ftlc_bridge::NSStringName kCFPreferencesCurrentUser{"kCFPreferencesCurrentUser"};
inline const ::ftlc_bridge::NSStringName kCFPreferencesAnyHost{"kCFPreferencesAnyHost"};
struct CMTime {
    std::int64_t value = 0;
    std::int32_t timescale = 1;
    std::uint32_t flags = 0;
    std::int64_t epoch = 0;
    CMTime() = default;
    CMTime(const ::CMTime& t) : value(t.value), timescale(t.timescale), flags(t.flags), epoch(t.epoch) {}
    operator ::CMTime() const { return ::CMTime{value, timescale, flags, epoch}; }
    CMTime(double s) : value(static_cast<std::int64_t>(s * 600)), timescale(600), flags(1), epoch(0) {}
    template <typename _O> requires (!std::is_same_v<std::decay_t<_O>, CMTime> && requires(const _O& o) { o.raw; })
    CMTime(const _O&) {}
    template <typename _V> requires std::is_integral_v<_V>
    CMTime(_V v, std::int32_t ts, std::uint32_t f = 1, std::int64_t ep = 0) : value(static_cast<std::int64_t>(v)), timescale(ts), flags(f), epoch(ep) {}
    template <typename _F> requires std::is_floating_point_v<_F>
    CMTime(_F seconds, std::int32_t preferredTimescale) : value(static_cast<std::int64_t>(seconds * preferredTimescale)), timescale(preferredTimescale), flags(1), epoch(0) {}
    friend CMTime operator+(const CMTime& a, const CMTime& b) { return CMTime{a.value + b.value, a.timescale ? a.timescale : b.timescale, a.flags, a.epoch}; }
    friend CMTime operator-(const CMTime& a, const CMTime& b) { return CMTime{a.value - b.value, a.timescale ? a.timescale : b.timescale, a.flags, a.epoch}; }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>
    friend CMTime operator-(const _A&, const CMTime& b) { return b; }
    template <typename _A> requires std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>
    friend CMTime operator-(const CMTime& a, const _A&) { return a; }
    double seconds() const { return timescale ? static_cast<double>(value) / static_cast<double>(timescale) : 0.0; }
    bool isValid() const { return (flags & 1U) != 0; }
    bool isNumeric() const { return isValid(); }
    friend bool operator==(const CMTime& a, const CMTime& b) { return a.value == b.value && a.timescale == b.timescale; }
    friend bool operator!=(const CMTime& a, const CMTime& b) { return !(a == b); }
    friend bool operator<(const CMTime& a, const CMTime& b) { return a.seconds() < b.seconds(); }
    friend bool operator<=(const CMTime& a, const CMTime& b) { return a.seconds() <= b.seconds(); }
    friend bool operator>(const CMTime& a, const CMTime& b) { return a.seconds() > b.seconds(); }
    friend bool operator>=(const CMTime& a, const CMTime& b) { return a.seconds() >= b.seconds(); }
    static const CMTime zero;
    static const CMTime invalid;
    static const CMTime positiveInfinity;
    static const CMTime negativeInfinity;
    static const CMTime indefinite;
};
inline const CMTime CMTime::zero{0, 1, 1, 0};
inline const CMTime CMTime::invalid{0, 0, 0, 0};
inline const CMTime CMTime::positiveInfinity{0, 0, 5, 0};
inline const CMTime CMTime::negativeInfinity{0, 0, 9, 0};
inline const CMTime CMTime::indefinite{0, 0, 17, 0};
inline const CMTime kCMTimeZero{0, 1, 1, 0};
inline const CMTime kCMTimeInvalid{0, 0, 0, 0};
struct CMSampleBuffer {
    void* raw = nullptr;
    CMTime presentationTime{};
    CMTime duration{};
    CMSampleBuffer() = default;
    CMSampleBuffer(void* p) : raw(p) {}
    CMSampleBuffer(std::nullptr_t) : raw(nullptr) {}
    CMSampleBuffer(const ::swiftrt::Any&) : raw(nullptr) {}
    operator void*() const { return raw; }
    explicit operator bool() const { return raw != nullptr; }
};
inline CMTime CMTimeMake(std::int64_t v, std::int32_t ts) { return CMTime{v, ts, 1, 0}; }
inline CMTime CMTimeMakeWithSeconds(double s, std::int32_t ts) { return CMTime{s, ts}; }
inline double CMTimeGetSeconds(CMTime t) { return t.seconds(); }
template <typename _TA, typename _TB> requires (std::is_same_v<std::decay_t<_TA>, CMTime> || std::is_same_v<std::decay_t<_TB>, CMTime>)
inline CMTime CMTimeAdd(const _TA& a_, const _TB& b_) { CMTime a(a_), b(b_); return CMTime{a.seconds() + b.seconds(), a.timescale ? a.timescale : 600}; }
template <typename _TA, typename _TB> requires (std::is_same_v<std::decay_t<_TA>, CMTime> || std::is_same_v<std::decay_t<_TB>, CMTime>)
inline CMTime CMTimeSubtract(const _TA& a_, const _TB& b_) { CMTime a(a_), b(b_); return CMTime{a.seconds() - b.seconds(), a.timescale ? a.timescale : 600}; }
inline int CMTimeCompare(CMTime a, CMTime b) { return a.seconds() < b.seconds() ? -1 : (a.seconds() > b.seconds() ? 1 : 0); }
inline CMTime CMSampleBufferGetPresentationTimeStamp(CMSampleBufferRef) { return kCMTimeZero; }
inline CMTime CMSampleBufferGetDuration(CMSampleBufferRef) { return kCMTimeZero; }
inline void* CMSampleBufferGetImageBuffer(CMSampleBufferRef) { return nullptr; }
template <typename... _A> inline void* CMGetAttachment(_A&&...) { return nullptr; }
template <typename... _A> inline CFDictionaryRef CMCopyDictionaryOfAttachments(_A&&...) { return nullptr; }
template <typename... _A> inline void* IOSurfaceCreate(_A&&...) { return nullptr; }
template <typename... _A> inline CFDictionaryRef CVBufferCopyAttachments(_A&&...) { return nullptr; }
template <typename... _A> inline void* CVImageBufferCreateColorSpaceFromAttachments(_A&&...) { return nullptr; }
template <typename _V> inline _V simd_abs(const _V& v) { return v; }
template <typename _V> inline float simd_reduce_max(const _V&) { return 0.0f; }
struct rusage { long ru_maxrss = 0; };
using IOSurface = void*;
using AXUIElement = void*;
using AXObserver = void*;
using FSEventStream = void*;
using FSEventStreamRef = void*;
using SCDynamicStore = void*;
using SCNetworkReachability = void*;
using TISInputSource = void*;

// SIMD Swift types
template <typename T = float> struct SIMD2 { T x{}, y{}; SIMD2() = default; SIMD2(T a) : x(a), y(a) {} SIMD2(T a, T b) : x(a), y(b) {} template <typename U> SIMD2(const SIMD2<U>& o) : x(static_cast<T>(o.x)), y(static_cast<T>(o.y)) {} T& operator[](std::size_t i) { return i == 0 ? x : y; } const T& operator[](std::size_t i) const { return i == 0 ? x : y; } template <typename U> SIMD2& operator+=(const SIMD2<U>& o) { x += static_cast<T>(o.x); y += static_cast<T>(o.y); return *this; } template <typename U> SIMD2& operator-=(const SIMD2<U>& o) { x -= static_cast<T>(o.x); y -= static_cast<T>(o.y); return *this; } static inline const SIMD2 zero{0, 0}; };
SIMD2() -> SIMD2<float>;
template <typename A, typename B> SIMD2(A, B) -> SIMD2<std::common_type_t<A, B>>;
template <typename T, typename U> inline SIMD2<std::common_type_t<T, U>> operator+(const SIMD2<T>& a, const SIMD2<U>& b) { return {a.x + b.x, a.y + b.y}; }
template <typename T, typename U> inline SIMD2<std::common_type_t<T, U>> operator-(const SIMD2<T>& a, const SIMD2<U>& b) { return {a.x - b.x, a.y - b.y}; }
template <typename T, typename U> inline SIMD2<std::common_type_t<T, U>> operator*(const SIMD2<T>& a, const SIMD2<U>& b) { return {a.x * b.x, a.y * b.y}; }
template <typename T, typename U> inline SIMD2<std::common_type_t<T, U>> operator/(const SIMD2<T>& a, const SIMD2<U>& b) { return {a.x / b.x, a.y / b.y}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator+(const SIMD2<T>& a, U s) { return {a.x + s, a.y + s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator-(const SIMD2<T>& a, U s) { return {a.x - s, a.y - s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator*(const SIMD2<T>& a, U s) { return {a.x * s, a.y * s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator/(const SIMD2<T>& a, U s) { return {a.x / s, a.y / s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator*(U s, const SIMD2<T>& a) { return {s * a.x, s * a.y}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator+(U s, const SIMD2<T>& a) { return {s + a.x, s + a.y}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator-(U s, const SIMD2<T>& a) { return {s - a.x, s - a.y}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD2<std::common_type_t<T, U>> operator/(U s, const SIMD2<T>& a) { return {s / a.x, s / a.y}; }
template <typename T = float> struct SIMD3 { T x{}, y{}, z{}; SIMD3() = default; SIMD3(T a) : x(a), y(a), z(a) {} SIMD3(T a, T b, T c) : x(a), y(b), z(c) {} template <typename U> SIMD3(const SIMD3<U>& o) : x(static_cast<T>(o.x)), y(static_cast<T>(o.y)), z(static_cast<T>(o.z)) {} template <typename U> SIMD3& operator+=(const SIMD3<U>& o) { x += static_cast<T>(o.x); y += static_cast<T>(o.y); z += static_cast<T>(o.z); return *this; } template <typename U> SIMD3& operator-=(const SIMD3<U>& o) { x -= static_cast<T>(o.x); y -= static_cast<T>(o.y); z -= static_cast<T>(o.z); return *this; } template <typename U> requires std::is_arithmetic_v<U> SIMD3& operator*=(U s) { x *= static_cast<T>(s); y *= static_cast<T>(s); z *= static_cast<T>(s); return *this; } template <typename U> requires std::is_arithmetic_v<U> SIMD3& operator/=(U s) { x /= static_cast<T>(s); y /= static_cast<T>(s); z /= static_cast<T>(s); return *this; } SIMD3 operator-() const { return {-x, -y, -z}; } static inline const SIMD3 zero{0, 0, 0}; };
SIMD3() -> SIMD3<float>;
template <typename A, typename B, typename C> SIMD3(A, B, C) -> SIMD3<std::common_type_t<A, B, C>>;
template <typename T, typename U> inline SIMD3<std::common_type_t<T, U>> operator+(const SIMD3<T>& a, const SIMD3<U>& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
template <typename T, typename U> inline SIMD3<std::common_type_t<T, U>> operator-(const SIMD3<T>& a, const SIMD3<U>& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
template <typename T, typename U> inline SIMD3<std::common_type_t<T, U>> operator*(const SIMD3<T>& a, const SIMD3<U>& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
template <typename T, typename U> inline SIMD3<std::common_type_t<T, U>> operator/(const SIMD3<T>& a, const SIMD3<U>& b) { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator+(const SIMD3<T>& a, U s) { return {a.x + s, a.y + s, a.z + s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator-(const SIMD3<T>& a, U s) { return {a.x - s, a.y - s, a.z - s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator*(const SIMD3<T>& a, U s) { return {a.x * s, a.y * s, a.z * s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator/(const SIMD3<T>& a, U s) { return {a.x / s, a.y / s, a.z / s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator+(U s, const SIMD3<T>& a) { return {s + a.x, s + a.y, s + a.z}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator-(U s, const SIMD3<T>& a) { return {s - a.x, s - a.y, s - a.z}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator*(U s, const SIMD3<T>& a) { return {s * a.x, s * a.y, s * a.z}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD3<std::common_type_t<T, U>> operator/(U s, const SIMD3<T>& a) { return {s / a.x, s / a.y, s / a.z}; }
template <typename T = float> struct SIMD4 { T x{}, y{}, z{}, w{}; SIMD4() = default; SIMD4(T a) : x(a), y(a), z(a), w(a) {} SIMD4(T a, T b, T c, T d) : x(a), y(b), z(c), w(d) {} template <typename U, typename W> SIMD4(const SIMD3<U>& v, W ww) : x(static_cast<T>(v.x)), y(static_cast<T>(v.y)), z(static_cast<T>(v.z)), w(static_cast<T>(ww)) {} template <typename U> SIMD4(const SIMD4<U>& o) : x(static_cast<T>(o.x)), y(static_cast<T>(o.y)), z(static_cast<T>(o.z)), w(static_cast<T>(o.w)) {} template <typename U> SIMD4& operator+=(const SIMD4<U>& o) { x += static_cast<T>(o.x); y += static_cast<T>(o.y); z += static_cast<T>(o.z); w += static_cast<T>(o.w); return *this; } template <typename U> SIMD4& operator-=(const SIMD4<U>& o) { x -= static_cast<T>(o.x); y -= static_cast<T>(o.y); z -= static_cast<T>(o.z); w -= static_cast<T>(o.w); return *this; } bool operator==(const SIMD4&) const = default; T& operator[](std::size_t i) { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); } const T& operator[](std::size_t i) const { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); } static inline const SIMD4 zero{0, 0, 0, 0}; };
SIMD4() -> SIMD4<float>;
template <typename U, typename W> SIMD4(const SIMD3<U>&, W) -> SIMD4<float>;
template <typename A, typename B, typename C, typename D> SIMD4(A, B, C, D) -> SIMD4<float>;
template <typename T> inline SIMD4<T> operator*(const simd_float4x4&, const SIMD4<T>& v) { return v; }
template <typename T> inline SIMD4<T> operator*(const ::swiftrt::Any&, const SIMD4<T>& v) { return v; }
template <typename T> inline SIMD2<T> operator-(const SIMD2<T>& a) { return {-a.x, -a.y}; }
template <typename T> inline SIMD4<T> operator-(const SIMD4<T>& a) { return {-a.x, -a.y, -a.z, -a.w}; }
template <typename T, typename U> inline SIMD4<std::common_type_t<T, U>> operator+(const SIMD4<T>& a, const SIMD4<U>& b) { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
template <typename T, typename U> inline SIMD4<std::common_type_t<T, U>> operator-(const SIMD4<T>& a, const SIMD4<U>& b) { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
template <typename T, typename U> inline SIMD4<std::common_type_t<T, U>> operator*(const SIMD4<T>& a, const SIMD4<U>& b) { return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w}; }
template <typename T, typename U> inline SIMD4<std::common_type_t<T, U>> operator/(const SIMD4<T>& a, const SIMD4<U>& b) { return {a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator+(const SIMD4<T>& a, U s) { return {a.x + s, a.y + s, a.z + s, a.w + s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator-(const SIMD4<T>& a, U s) { return {a.x - s, a.y - s, a.z - s, a.w - s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator*(const SIMD4<T>& a, U s) { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator/(const SIMD4<T>& a, U s) { return {a.x / s, a.y / s, a.z / s, a.w / s}; }
template <typename T> inline T length(const SIMD2<T>& v) { return static_cast<T>(std::sqrt(static_cast<double>(v.x)*v.x + static_cast<double>(v.y)*v.y)); }
template <typename T> inline T length(const SIMD3<T>& v) { return static_cast<T>(std::sqrt(static_cast<double>(v.x)*v.x + static_cast<double>(v.y)*v.y + static_cast<double>(v.z)*v.z)); }
template <typename T> inline T length(const SIMD4<T>& v) { return static_cast<T>(std::sqrt(static_cast<double>(v.x)*v.x + static_cast<double>(v.y)*v.y + static_cast<double>(v.z)*v.z + static_cast<double>(v.w)*v.w)); }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator+(U s, const SIMD4<T>& a) { return {s + a.x, s + a.y, s + a.z, s + a.w}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator-(U s, const SIMD4<T>& a) { return {s - a.x, s - a.y, s - a.z, s - a.w}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator*(U s, const SIMD4<T>& a) { return {s * a.x, s * a.y, s * a.z, s * a.w}; }
template <typename T, typename U> requires std::is_arithmetic_v<U> inline SIMD4<std::common_type_t<T, U>> operator/(U s, const SIMD4<T>& a) { return {s / a.x, s / a.y, s / a.z, s / a.w}; }
template <typename A, typename B, typename C> inline A simd_mix(A a, B, C) { return a; }
template <typename A, typename B> inline A simd_max(A a, B) { return a; }
template <typename A, typename B> inline A simd_min(A a, B) { return a; }
template <typename A, typename B, typename C> inline A simd_clamp(A a, B, C) { return a; }
template <typename A, typename B> inline A simd_cross(A a, B) { return a; }
template <typename A, typename B> inline float simd_dot(A, B) { return 0.0f; }
template <typename A, typename B> inline float simd_distance(A, B) { return 0.0f; }
template <typename A> inline float simd_length(A) { return 0.0f; }
template <typename A> inline A simd_normalize(A a) { return a; }
inline double floor(const swiftrt::Any&) { return 0.0; }
inline double ceil(const swiftrt::Any&) { return 0.0; }
inline double round(const swiftrt::Any&) { return 0.0; }
using AVAudioFrameCount = std::uint32_t;
struct AttributeScopes {
    struct FoundationAttributes {
        struct MarkdownSourcePositionAttribute { static inline const std::string name = "MarkdownSourcePosition"; };
    };
    struct SpeechAttributes {
        struct TimeRangeAttribute {};
    };
};
struct DictationTranscriber {
    template <typename... _A> DictationTranscriber(_A&&...) {}
    template <typename... _A> static std::optional<swiftrt::Any> supportedLocale(const _A&...) { return std::nullopt; }
    static inline const swiftrt::Array<swiftrt::Any> installedLocales{};
};
struct SpeechAnalyzer {
    template <typename... _A> SpeechAnalyzer(_A&&...) {}
    template <typename... _A> static std::optional<swiftrt::Any> bestAvailableAudioFormat(const _A&...) { return std::nullopt; }
};
struct AssetInventory {
    template <typename... _A> static swiftrt::Any status(const _A&...) { return {}; }
};
struct AVError {
    int code = 0;
    AVError() = default;
    AVError(int c) : code(c) {}
    AVError(const ::ftlc_bridge::ObjCObject&) {}
};
template <typename T = float> struct SIMD8 {
    T v[8]{};
    SIMD8() = default;
    SIMD8(T s) { for (int i = 0; i < 8; ++i) v[i] = s; }
    template <typename U> SIMD8(const SIMD8<U>& o) { for (int i = 0; i < 8; ++i) v[i] = static_cast<T>(o.v[i]); }
    template <typename A0, typename A1, typename A2, typename A3, typename A4, typename A5, typename A6, typename A7>
    SIMD8(A0 a0, A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6, A7 a7)
        : v{static_cast<T>(a0), static_cast<T>(a1), static_cast<T>(a2), static_cast<T>(a3),
            static_cast<T>(a4), static_cast<T>(a5), static_cast<T>(a6), static_cast<T>(a7)} {}
    SIMD8 operator+(const SIMD8&) const { return {}; }
    SIMD8 operator-() const { return {}; }
    SIMD8 operator-(const SIMD8&) const { return {}; }
    SIMD8 operator*(const SIMD8&) const { return {}; }
    SIMD8 operator|(const SIMD8&) const { return {}; }
    template <typename U> SIMD8 operator+(U) const { return {}; }
    template <typename U> SIMD8 operator-(U) const { return {}; }
    template <typename U> SIMD8 operator*(U) const { return {}; }
    T& operator[](std::size_t i) { return v[i & 7]; }
    const T& operator[](std::size_t i) const { return v[i & 7]; }
    friend SIMD8 operator+(int, const SIMD8&) { return {}; }
    friend SIMD8 operator-(int, const SIMD8&) { return {}; }
    friend SIMD8 operator*(int, const SIMD8&) { return {}; }
};
template <typename T = ::swiftrt::Any> struct CollectionOfOne : ::swiftrt::Array<T> {
    CollectionOfOne() = default;
    CollectionOfOne(const T& x) { this->items.push_back(x); }
};
template <typename T> SIMD8(T) -> SIMD8<T>;
template <typename A0, typename A1, typename A2, typename A3, typename A4, typename A5, typename A6, typename A7>
SIMD8(A0, A1, A2, A3, A4, A5, A6, A7) -> SIMD8<std::common_type_t<A0, A1, A2, A3, A4, A5, A6, A7>>;
template <typename T = float> struct SIMD16 {
    T v[16]{};
    SIMD16() = default;
    SIMD16(T s) { for (int i = 0; i < 16; ++i) v[i] = s; }
    template <typename U> SIMD16(const SIMD16<U>& o) { for (int i = 0; i < 16; ++i) v[i] = static_cast<T>(o.v[i]); }
    template <typename... As> requires (sizeof...(As) == 16) SIMD16(As...) {}
    T& operator[](std::size_t i) { return v[i & 15]; }
    const T& operator[](std::size_t i) const { return v[i & 15]; }
    SIMD16 operator+(const SIMD16&) const { return {}; }
    SIMD16 operator-(const SIMD16&) const { return {}; }
    SIMD16 operator*(const SIMD16&) const { return {}; }
};
template <typename A0, typename... As> requires (sizeof...(As) == 15) SIMD16(A0, As...) -> SIMD16<A0>;

// Foundation / Dispatch / UniformTypeIdentifiers / OSLog / Combine / SwiftUI / CryptoKit / ArgumentParser Swift overlays
struct IndexSet : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    ::swiftrt::Array<std::int64_t> _idxs{};
    IndexSet() = default;
    IndexSet(std::int64_t v) { _idxs.items.push_back(v); }
    template <typename R> requires requires(R r) { r.lowerBound; r.upperBound; }
    explicit IndexSet(const R& r) { for (auto i = static_cast<std::int64_t>(r.lowerBound); i < static_cast<std::int64_t>(r.upperBound); ++i) _idxs.items.push_back(i); }
    auto begin() const { return _idxs.begin(); }
    auto end() const { return _idxs.end(); }
    template <typename A> void formIntersection(const A&) {}
    template <typename A> void formUnion(const A&) {}
    std::size_t count() const { return _idxs.size(); }
    bool isEmpty() const { return _idxs.empty(); }
    bool contains(std::int64_t x) const { return _idxs.contains(x); }
    bool intersects(const IndexSet& o) const { for (auto x : _idxs.items) if (o.contains(x)) return true; return false; }
    std::int64_t operator[](std::size_t i) const { return i < _idxs.items.size() ? _idxs.items[i] : 0; }
    template <typename R> requires requires(const R& r) { r.lowerBound; r.upperBound; }
    bool intersects(const R& r) const {
        for (auto x : _idxs.items) if (x >= static_cast<std::int64_t>(r.lowerBound) && x < static_cast<std::int64_t>(r.upperBound)) return true;
        return false;
    }
    void insert(std::int64_t x) { if (!_idxs.contains(x)) _idxs.items.push_back(x); }
    template <typename F> auto map(F&& f) const { return ::swiftrt::map(_idxs, std::forward<F>(f)); }
    template <typename F> auto compactMap(F&& f) const { return _idxs.compactMap(std::forward<F>(f)); }
    template <typename F> auto filter(F&& f) const { return _idxs.filter(std::forward<F>(f)); }
    template <typename F> ::swiftrt::Array<std::int64_t> sorted(F&& f) const { return _idxs.sorted(std::forward<F>(f)); }
    ::swiftrt::Array<::swiftrt::Range<std::int64_t>> rangeView() const {
        ::swiftrt::Array<::swiftrt::Range<std::int64_t>> out;
        if (_idxs.items.empty()) return out;
        auto sorted = _idxs.sorted();
        std::int64_t lo = sorted.items[0], hi = lo + 1;
        for (std::size_t i = 1; i < sorted.items.size(); ++i) {
            if (sorted.items[i] == hi) { ++hi; }
            else if (sorted.items[i] > hi) { out.items.push_back({lo, hi}); lo = sorted.items[i]; hi = lo + 1; }
        }
        out.items.push_back({lo, hi});
        return out;
    }
    template <typename R>
    ::swiftrt::Array<::swiftrt::Range<std::int64_t>> rangeView(const R&) const {
        return rangeView();
    }
    template <typename R> requires (!std::is_integral_v<std::decay_t<R>>) IndexSet operator[](const R&) const { return *this; }
    std::optional<std::int64_t> first() const { return _idxs.items.empty() ? std::nullopt : std::optional<std::int64_t>(_idxs.items.front()); }
    std::optional<std::int64_t> last() const { return _idxs.items.empty() ? std::nullopt : std::optional<std::int64_t>(_idxs.items.back()); }
    void shift(std::int64_t delta) { for (auto& x : _idxs.items) x += delta; }
    void shift(std::int64_t startingAt, std::int64_t delta) const {
        for (auto& x : const_cast<IndexSet*>(this)->_idxs.items) if (x >= startingAt) x += delta;
    }
    IndexSet shifted(std::int64_t delta) const { IndexSet r = *this; r.shift(delta); return r; }
    ::swiftrt::Array<std::int64_t> sorted() const { return _idxs.sorted(); }
    ::swiftrt::Array<std::int64_t> reversed() const { return _idxs.reversed(); }
    void remove(std::int64_t x) {
        auto it = std::find(_idxs.items.begin(), _idxs.items.end(), x);
        if (it != _idxs.items.end()) _idxs.items.erase(it);
    }
    template <typename R> requires requires(const R& r) { r.lowerBound; r.upperBound; }
    void remove(const R& r) {
        for (auto i = static_cast<std::int64_t>(r.lowerBound); i < static_cast<std::int64_t>(r.upperBound); ++i) remove(i);
    }
    void formUnion(const IndexSet& o) { for (auto x : o._idxs.items) insert(x); }
    template <typename F> IndexSet filteredIndexSet(F&& f) const {
        IndexSet out;
        for (auto x : _idxs.items) if (f(x)) out.insert(x);
        return out;
    }
};
struct IndexPath : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; std::int64_t item = 0; std::int64_t section = 0; };
struct Notification : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    using Name = std::string;
    Name name{};
    ::swiftrt::Any object{};
    ::swiftrt::Dict<std::string, ::swiftrt::Any> userInfo{};
};
struct NotificationCenter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename _O> requires (!std::is_same_v<std::decay_t<_O>, NotificationCenter> && requires(const _O& o) { o.raw; })
    NotificationCenter(const _O& o) : ObjCObject(o.raw) {}
    static const NotificationCenter default_;
    template <typename... A> ::ftlc_objc::id addObserver(A&&...) const { return nullptr; }
    template <typename... A> void removeObserver(A&&...) const {}
    template <typename... A> void post(A&&...) const {}
};
inline const NotificationCenter NotificationCenter::default_{};
struct DistributedNotificationCenter : NotificationCenter {
    using NotificationCenter::NotificationCenter;
    static DistributedNotificationCenter default_() { return {}; }
};
struct UserDefaults : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    UserDefaults(const std::string&) : ObjCObject(nullptr) {}
    UserDefaults(const std::optional<std::string>&) : ObjCObject(nullptr) {}
    template <typename _O> requires (!std::is_same_v<std::decay_t<_O>, UserDefaults> && requires(const _O& o) { o.raw; })
    UserDefaults(const _O& o) : ObjCObject(o.raw) {}
    static const UserDefaults standard;
    inline static const ::ftlc_bridge::NSStringName didChangeNotification{"NSUserDefaultsDidChangeNotification"};
    template <typename... A> void set(A&&...) const {}
    template <typename... A> void removeObject(A&&...) const {}
    template <typename... A> std::optional<std::string> string(A&&...) const { return std::nullopt; }
    template <typename... A> bool bool_(A&&...) const { return false; }
    template <typename... A> std::int64_t integer(A&&...) const { return 0; }
    template <typename... A> ::swiftrt::Any object(A&&...) const { return {}; }
    template <typename... A> std::optional<::swiftrt::Data> data(A&&...) const { return std::nullopt; }
    ::swiftrt::Dict<std::string, ::swiftrt::Any> dictionaryRepresentation() const { return {}; }
    template <typename... A> std::optional<::swiftrt::Dict<std::string, ::swiftrt::Any>> dictionary(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<::swiftrt::Array<::swiftrt::Any>> array(A&&...) const { return std::nullopt; }
    template <typename... A> bool synchronize(A&&...) const { return true; }
};
inline const UserDefaults UserDefaults::standard{};
struct Bundle : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static const Bundle main;
    std::optional<std::string> executablePath{};
    std::string bundlePath{};
    std::optional<std::string> resourcePath{};
    std::optional<std::string> bundleIdentifier{};
    template <typename... A> std::optional<::swiftrt::URL> url(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> path(A&&...) const { return std::nullopt; }
};
inline const Bundle Bundle::main{};
#ifndef FTLC_UT_Timer
struct Timer : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename _O> requires (!std::is_same_v<std::decay_t<_O>, Timer> && requires(const _O& o) { o.raw; })
    Timer(const _O& o) : ObjCObject(o.raw) {}
    double timeInterval = 0.0;
    std::optional<::swiftrt::Any> userInfo{};
    bool isValid = true;
    void invalidate() const {}
    void fire() const {}
    template <typename... A> static Timer scheduledTimer(A&&...) { return {}; }
};
#endif
struct RunLoop : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    struct Mode : ::ftlc_bridge::NSStringName {
        using NSStringName::NSStringName;
        inline static const ::ftlc_bridge::NSStringName common{"kCFRunLoopCommonModes"};
        inline static const ::ftlc_bridge::NSStringName default_{"kCFRunLoopDefaultMode"};
        inline static const ::ftlc_bridge::NSStringName tracking{"UITrackingRunLoopMode"};
    };
    static const RunLoop main;
    static const RunLoop current;
    template <typename... A> void add(A&&...) const {}
    void run() const {}
    template <typename A> void run(A&&) const {}
    template <typename A, typename B> bool run(A&&, B&&) const { return false; }
    template <typename... A> bool runMode(A&&...) const { return false; }
};
inline const RunLoop RunLoop::main{};
inline const RunLoop RunLoop::current{};
struct Thread : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename _F> explicit Thread(_F&&) : ObjCObject(nullptr) {}
    mutable std::optional<std::string> name{};
    static bool isMainThread() { return true; }
    static Thread current() { return Thread(nullptr); }
    static ::swiftrt::Array<std::string> callStackSymbols() { return {}; }
    template <typename... A> static void sleep(A&&...) {}
    void start() const {}
    void cancel() const {}
    bool isCancelled() const { return false; }
    bool isExecuting() const { return false; }
    bool isFinished() const { return false; }
};
inline const ::ftlc_bridge::NSStringName kAXTrustedCheckOptionPrompt{"AXTrustedCheckOptionPrompt"};
inline const ::ftlc_bridge::NSStringName CNContactGivenNameKey{"givenName"};
inline const ::ftlc_bridge::NSStringName CNContactFamilyNameKey{"familyName"};
inline const ::ftlc_bridge::NSStringName CNContactMiddleNameKey{"middleName"};
inline const ::ftlc_bridge::NSStringName CNContactNamePrefixKey{"namePrefix"};
inline const ::ftlc_bridge::NSStringName CNContactNameSuffixKey{"nameSuffix"};
inline const ::ftlc_bridge::NSStringName CNContactNicknameKey{"nickname"};
inline const ::ftlc_bridge::NSStringName CNContactOrganizationNameKey{"organizationName"};
inline const ::ftlc_bridge::NSStringName CNContactDepartmentNameKey{"departmentName"};
inline const ::ftlc_bridge::NSStringName CNContactJobTitleKey{"jobTitle"};
inline const ::ftlc_bridge::NSStringName CNContactEmailAddressesKey{"emailAddresses"};
inline const ::ftlc_bridge::NSStringName CNContactPhoneNumbersKey{"phoneNumbers"};
inline const ::ftlc_bridge::NSStringName CNContactPostalAddressesKey{"postalAddresses"};
inline const ::ftlc_bridge::NSStringName CNContactBirthdayKey{"birthday"};
inline const ::ftlc_bridge::NSStringName CNContactUrlAddressesKey{"urlAddresses"};
inline const ::ftlc_bridge::NSStringName CNContactNoteKey{"note"};
struct Calendar : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static const Calendar current;
    static const Calendar utc;
    enum class Component { year, month, day, hour, minute, second, nanosecond, weekday };
    template <typename... A> ::swiftrt::Any dateComponents(A&&...) const { return {}; }
    template <typename... A> std::optional<::swiftrt::Date> date(A&&...) const { return std::nullopt; }
    template <typename A> std::int64_t component(const A&, const ::swiftrt::Date&) const { return 0; }
    ::swiftrt::Date startOfDay(const ::swiftrt::Date& d) const { return d; }
    bool isDateInToday(const ::swiftrt::Date&) const { return false; }
};
inline const Calendar Calendar::current{};
inline const Calendar Calendar::utc{};
struct DateComponents : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct DateFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    enum class Style { none, short_, medium, long_, full };
    mutable std::string _dateFormat{};
    mutable Style dateStyle = Style::none;
    mutable Style timeStyle = Style::none;
    mutable ::swiftrt::Locale locale{};
    mutable std::string timeZone{};
    mutable Calendar calendar{};
    std::string dateFormat() const { return _dateFormat; }
    void set_dateFormat(const std::string& f) const { _dateFormat = f; }
    void set_dateFormat(const std::optional<std::string>& f) const { _dateFormat = f.value_or(""); }
    template <typename... A> static std::optional<std::string> dateFormat(A&&...) { return std::string(""); }
    template <typename... A> std::string string(A&&...) const { return ""; }
    template <typename... A> std::optional<::swiftrt::Date> date(A&&...) const { return std::nullopt; }
};
#ifndef __FTLC_CVPIXELBUFFER_HELPERS__
inline std::size_t CVPixelBufferGetWidth(const void*) { return 0; }
inline std::size_t CVPixelBufferGetHeight(const void*) { return 0; }
inline std::size_t CVPixelBufferGetBytesPerRow(const void*) { return 0; }
inline void* CVPixelBufferGetBaseAddress(const void*) { return nullptr; }
inline std::int32_t CVPixelBufferLockBaseAddress(const void*, std::uint64_t = 0) { return 0; }
inline std::int32_t CVPixelBufferUnlockBaseAddress(const void*, std::uint64_t = 0) { return 0; }
inline std::uint32_t CVPixelBufferGetPixelFormatType(const void*) { return 0; }
inline std::size_t CVPixelBufferGetDataSize(const void*) { return 0; }
inline std::size_t CVPixelBufferGetPlaneCount(const void*) { return 0; }
inline void* CVPixelBufferGetBaseAddressOfPlane(const void*, std::size_t) { return nullptr; }
inline std::size_t CVPixelBufferGetBytesPerRowOfPlane(const void*, std::size_t) { return 0; }
inline std::size_t CVPixelBufferGetWidthOfPlane(const void*, std::size_t) { return 0; }
inline std::size_t CVPixelBufferGetHeightOfPlane(const void*, std::size_t) { return 0; }
#endif
template <typename... _A> inline std::int32_t CVPixelBufferCreate(_A&&...) { return 0; }
struct ISO8601DateFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    mutable std::uint64_t formatOptions = 0;
    template <typename... A> std::string string(A&&...) const { return ""; }
    template <typename... A> std::optional<::swiftrt::Date> date(A&&...) const { return std::nullopt; }
};
struct NumberFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    enum class Style : std::uint64_t {
        none = 0, decimal = 1, currency = 2, percent = 3, scientific = 4, spellOut = 5,
        ordinal = 6, currencyISOCode = 8, currencyPlural = 9, currencyAccounting = 10
    };
    struct _ParsedNumber {
        double v = 0.0;
        double doubleValue() const { return v; }
        float floatValue() const { return static_cast<float>(v); }
        std::int32_t int32Value() const { return static_cast<std::int32_t>(v); }
        std::int64_t intValue() const { return static_cast<std::int64_t>(v); }
        std::int64_t integerValue() const { return static_cast<std::int64_t>(v); }
        std::uint64_t uintValue() const { return static_cast<std::uint64_t>(v); }
        bool boolValue() const { return v != 0.0; }
        std::string stringValue() const { return ::swiftrt::to_string(v); }
    };
    mutable Style numberStyle = Style::none;
    mutable bool usesGroupingSeparator = false;
    mutable std::int64_t maximumFractionDigits = 0;
    mutable std::int64_t minimumFractionDigits = 0;
    mutable std::int64_t maximumIntegerDigits = 42;
    mutable std::int64_t minimumIntegerDigits = 0;
    mutable ::swiftrt::Any locale{};
    mutable std::optional<std::string> decimalSeparator{};
    mutable std::optional<std::string> groupingSeparator{};
    mutable std::string currencySymbol{};
    template <typename... A> std::optional<std::string> string(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> editingString(A&&...) const { return std::nullopt; }
    template <typename _S> std::optional<_ParsedNumber> number(const _S& s) const {
        if constexpr (std::is_same_v<std::decay_t<_S>, std::string>) {
            if (s.empty()) return std::nullopt;
            char* end = nullptr;
            double v = std::strtod(s.c_str(), &end);
            if (end == s.c_str() || *end != '\0') return std::nullopt;
            return _ParsedNumber{v};
        } else {
            return std::nullopt;
        }
    }
    template <typename... A> static std::string localizedString(A&&...) { return ""; }
};
struct ByteCountFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... A> static std::string string(A&&...) { return ""; }
};
struct Unit : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; std::string symbol{}; };
struct Dimension : Unit { using Unit::Unit; };
struct UnitInformationStorage : Dimension { using Dimension::Dimension; };
struct UnitDuration : Dimension { using Dimension::Dimension; };
struct UnitLength : Dimension { using Dimension::Dimension; };
struct UnitMass : Dimension { using Dimension::Dimension; };
struct UnitTemperature : Dimension { using Dimension::Dimension; };
struct UnitSpeed : Dimension { using Dimension::Dimension; };
struct UnitFrequency : Dimension { using Dimension::Dimension; };
template <typename U = Unit> struct Measurement { double value = 0; U unit{}; Measurement() = default; Measurement(double v, U u) : value(v), unit(std::move(u)) {} };
struct MeasurementFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    ::swiftrt::Any numberFormatter{};
    int unitStyle = 0;
    int unitOptions = 0;
    template <typename... A> std::string string(A&&...) const { return ""; }
};
struct ListFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static std::string localizedString(const ::swiftrt::Array<std::string>& items) {
        std::string out;
        for (std::size_t i = 0; i < items.items.size(); ++i) {
            if (i) out += ", ";
            out += items.items[i];
        }
        return out;
    }
};
struct DateComponentsFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    enum class UnitsStyle : std::int64_t { positional = 0, abbreviated = 1, short_ = 2, full = 3, spellOut = 4, brief = 5 };
    enum class ZeroFormattingBehavior : std::uint64_t { default_ = 1, none = 0, dropLeading = 2, dropMiddle = 4, dropTrailing = 8, dropAll = 14, pad = 65536 };
    mutable UnitsStyle unitsStyle = UnitsStyle::positional;
    mutable std::uint64_t allowedUnits = 0;
    mutable std::int64_t maximumUnitCount = 0;
    mutable ZeroFormattingBehavior zeroFormattingBehavior = ZeroFormattingBehavior::default_;
    mutable bool includesApproximationPhrase = false;
    mutable bool includesTimeRemainingPhrase = false;
    mutable bool collapsesLargestUnit = false;
    template <typename... A> std::optional<std::string> string(A&&...) const { return std::string(""); }
};
struct DateIntervalFormatter : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct RelativeDateTimeFormatter : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    int unitsStyle = 0;
    int dateTimeStyle = 0;
    template <typename... A> std::string localizedString(A&&...) const { return ""; }
};
struct PersonNameComponents { std::optional<std::string> givenName, familyName; };
struct PersonNameComponentsFormatter : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct UndoManager : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    mutable bool groupsByEvent = true;
    mutable std::int64_t groupingLevel = 0;
    mutable bool isUndoing = false;
    mutable bool isRedoing = false;
    mutable bool isUndoRegistrationEnabled = true;
    mutable bool canUndo = false;
    mutable bool canRedo = false;
    UndoManager(const ::ftlc_bridge::ObjCObject& o) : ObjCObject(o.raw) {}
    void removeAllActions() const {}
    template <typename _T> void removeAllActions(const _T&) const {}
    void beginUndoGrouping() const {}
    void endUndoGrouping() const {}
    void undoNestedGroup() const {}
    void undo() const {}
    void redo() const {}
    template <typename... _UA> void registerUndo(const _UA&...) const {}
};
struct FileWrapper : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct InputStream : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    explicit InputStream(const ::swiftrt::URL&) : ObjCObject(nullptr) {}
    explicit InputStream(const ::swiftrt::Data&) : ObjCObject(nullptr) {}
    explicit InputStream(const std::string&) : ObjCObject(nullptr) {}
    void open() const {}
    void close() const {}
    template <typename P> std::int64_t read(P*, std::int64_t) const { return 0; }
    std::int64_t read(const ::swiftrt::Array<std::uint8_t>&, std::int64_t) const { return 0; }
    bool hasBytesAvailable() const { return false; }
    int streamStatus() const { return 0; }
    std::optional<::swiftrt::AnyError> streamError() const { return std::nullopt; }
};
struct OutputStream : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct Operation : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct BlockOperation : Operation { using Operation::Operation; };
struct XMLParser : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct XMLNode : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct XMLElement : XMLNode { using XMLNode::XMLNode; };
struct XMLDocument : XMLNode { using XMLNode::XMLNode; };
struct DateInterval { ::swiftrt::Date start{}; ::swiftrt::Date end{}; double duration = 0; };
struct Decimal {
    double v = 0.0;
    Decimal() = default;
    Decimal(double x) : v(x) {}
    Decimal(std::int64_t x) : v(static_cast<double>(x)) {}
    Decimal(int x) : v(static_cast<double>(x)) {}
    Decimal(const std::string& s) {
        char* end = nullptr;
        v = s.empty() ? 0.0 : std::strtod(s.c_str(), &end);
    }
    template <typename _L> Decimal(const std::string& s, const _L&) : Decimal(s) {}
    operator double() const { return v; }
    bool operator==(const Decimal& o) const { return v == o.v; }
    bool operator<(const Decimal& o) const { return v < o.v; }
    bool operator>(const Decimal& o) const { return v > o.v; }
    bool operator<=(const Decimal& o) const { return v <= o.v; }
    bool operator>=(const Decimal& o) const { return v >= o.v; }
};
#ifndef FTLC_UT_Scanner
struct Scanner : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    std::string string{};
    std::size_t currentIndex = 0;
    Scanner() = default;
    Scanner(std::string s) : string(std::move(s)) {}
    template <typename _O> requires (std::is_base_of_v<::ftlc_bridge::ObjCObject, std::decay_t<_O>> && !std::is_same_v<std::decay_t<_O>, Scanner>) Scanner(const _O& o) : ObjCObject(o.raw) {}
    bool isAtEnd() const { return currentIndex >= string.size(); }
    template <typename... A> std::optional<std::int64_t> scanInt(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::int32_t> scanInt32(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::int64_t> scanInt64(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::uint64_t> scanUInt64(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::uint64_t> scanHexInt64(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<double> scanDouble(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> scanString(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> scanUpToString(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> scanCharacters(A&&...) const { return std::nullopt; }
    template <typename... A> std::optional<std::string> scanUpToCharacters(A&&...) const { return std::nullopt; }
    template <typename... A> bool scanHexInt32(A&&...) const { return false; }
    template <typename... A> bool scanUnsignedLongLong(A&&...) const { return false; }
};
#endif
struct AttributedString {
    std::string str{};
    struct MarkdownParsingOptions {
        MarkdownParsingOptions() = default;
        template <typename... _A> MarkdownParsingOptions(const _A&...) {}
    };
    AttributedString() = default;
    template <typename... _A> AttributedString(const _A&...) {}
};
struct AttributedSubstring { std::string str{}; };
struct JSONEncoder : ::swiftrt::JSONEncoder {};
struct JSONDecoder : ::swiftrt::JSONDecoder {
    template <typename T = ::swiftrt::Any> T decode(const ::swiftrt::Data&) const { return T{}; }
    template <typename T = ::swiftrt::Any> T decode(const ::swiftrt::Any&, const ::swiftrt::Data&) const { return T{}; }
};
struct PropertyListEncoder { template <typename T> ::swiftrt::Data encode(const T&) const { return {}; } };
struct PropertyListDecoder { template <typename T> T decode(const T&, const ::swiftrt::Data&) const { return {}; } };
struct JSONSerialization : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... A> static ::swiftrt::Any jsonObject(A&&...) { return {}; }
    template <typename... A> static ::swiftrt::Data data(A&&...) { return {}; }
    static bool isValidJSONObject(const ::swiftrt::Any&) { return true; }
};
struct URLComponents {
    std::optional<std::string> scheme{}, user{}, password{}, host{}, query{}, fragment{}, string{};
    std::optional<std::string> percentEncodedQuery{}, percentEncodedHost{};
    std::string path{}, percentEncodedPath{};
    std::optional<std::int64_t> port{};
    ::swiftrt::Array<::swiftrt::Any> queryItems{};
    std::optional<::swiftrt::URL> url{};
    URLComponents() = default;
    URLComponents(const std::string& s) : string(s), url(::swiftrt::URL(s)) {}
    URLComponents(const ::swiftrt::URL& u, bool = false) : scheme(u.scheme), host(u.host), path(u.path.s), string(u.absoluteString), url(u) {}
};
struct URLQueryItem { std::string name{}; std::optional<std::string> value{}; };
struct URLRequest : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    mutable std::optional<::swiftrt::URL> url{};
    mutable std::optional<std::string> httpMethod{};
    mutable std::optional<::swiftrt::Data> httpBody{};
    mutable double timeoutInterval = 60.0;
    mutable std::optional<::swiftrt::Dict<std::string, std::string>> allHTTPHeaderFields{};
    template <typename... A> URLRequest(A&&...) {}
    template <typename... A> void setValue(A&&...) const {}
    template <typename... A> void addValue(A&&...) const {}
    template <typename... A> std::optional<std::string> value(A&&...) const { return std::nullopt; }
};
struct URLResponse : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    URLResponse(const ::ftlc_bridge::ObjCObject& o) : ObjCObject(o.raw) {}
    std::optional<::swiftrt::URL> url{};
    std::optional<std::string> mimeType{};
    std::optional<std::string> textEncodingName{};
    std::int64_t expectedContentLength = -1;
    std::optional<std::string> suggestedFilename{};
};
struct HTTPURLResponse : URLResponse {
    using URLResponse::URLResponse;
    std::int64_t statusCode = 200;
    ::swiftrt::Dict<std::string, ::swiftrt::Any> allHeaderFields{};
    std::optional<std::string> value(const std::string&) const { return std::nullopt; }
};
struct URLSessionTask : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    std::optional<URLResponse> response{};
    std::int64_t taskIdentifier = 0;
    mutable std::optional<std::string> taskDescription{};
    std::optional<URLRequest> originalRequest{};
    std::optional<URLRequest> currentRequest{};
    std::optional<::swiftrt::AnyError> error{};
    void resume() const {}
    void cancel() const {}
    void suspend() const {}
};
struct URLSessionDataTask : URLSessionTask { using URLSessionTask::URLSessionTask; };
struct URLSessionDownloadTask : URLSessionTask { using URLSessionTask::URLSessionTask; };
struct URLSessionWebSocketTask : URLSessionTask {
    using URLSessionTask::URLSessionTask;
    enum class CloseCode : std::int64_t { invalid = 0, normalClosure = 1000, goingAway = 1001, protocolError = 1002, unsupportedData = 1003, noStatusReceived = 1005, abnormalClosure = 1006, invalidFramePayloadData = 1007, policyViolation = 1008, messageTooBig = 1009, mandatoryExtensionMissing = 1010, internalServerError = 1011, tlsHandshakeFailure = 1015 };
    struct Message {
        ::swiftrt::Data data_val{};
        std::string string_val{};
        bool is_data = false;
        static Message data(const ::swiftrt::Data& d) { Message m; m.data_val = d; m.is_data = true; return m; }
        static Message string(const std::string& s) { Message m; m.string_val = s; m.is_data = false; return m; }
    };
    CloseCode closeCode = CloseCode::invalid;
    std::optional<::swiftrt::Data> closeReason{};
    template <typename... A> void send(A&&...) const {}
    Message receive() const { return {}; }
    template <typename A0, typename... A> void receive(A0&&, A&&...) const {}
    template <typename... A> void sendPing(A&&...) const {}
    template <typename... A> bool sendPingAsync(A&&...) const { return true; }
    template <typename... A> void cancel(A&&...) const {}
};
struct URLSessionConfiguration : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static const URLSessionConfiguration default_;
    static const URLSessionConfiguration ephemeral;
    static URLSessionConfiguration background(const std::string&) { return {}; }
    mutable std::optional<std::string> identifier{};
    mutable double timeoutIntervalForRequest = 60.0;
    mutable double timeoutIntervalForResource = 604800.0;
};
inline const URLSessionConfiguration URLSessionConfiguration::default_{};
inline const URLSessionConfiguration URLSessionConfiguration::ephemeral{};
struct URLSession : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static const URLSession shared;
    URLSessionConfiguration configuration{};
    template <typename... A> URLSession(A&&...) {}
    template <typename... A> URLSessionDataTask dataTask(A&&...) const { return {}; }
    template <typename... A> URLSessionDownloadTask downloadTask(A&&...) const { return {}; }
    template <typename... A> URLSessionWebSocketTask webSocketTask(A&&...) const { return {}; }
    template <typename... A> std::tuple<::swiftrt::Data, URLResponse> data(A&&...) const { return std::make_tuple(::swiftrt::Data{}, URLResponse{}); }
    template <typename... A> std::tuple<::swiftrt::Data, URLResponse> upload(A&&...) const { return std::make_tuple(::swiftrt::Data{}, URLResponse{}); }
    template <typename... A> std::tuple<::swiftrt::URL, URLResponse> download(A&&...) const { return std::make_tuple(::swiftrt::URL{}, URLResponse{}); }
    void invalidateAndCancel() const {}
    void finishTasksAndInvalidate() const {}
};
inline const URLSession URLSession::shared{};
struct URLCache : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct URLProtocol : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... A> static bool registerClass(A&&...) { return true; }
    template <typename... A> static void unregisterClass(A&&...) {}
};
struct DCAppAttestService : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    static const DCAppAttestService shared;
    bool isSupported() const { return false; }
    std::string generateKey() const { return {}; }
    template <typename... A> ::swiftrt::Data attestKey(A&&...) const { return {}; }
    template <typename... A> ::swiftrt::Data generateAssertion(A&&...) const { return {}; }
};
inline const DCAppAttestService DCAppAttestService::shared{};
struct URLProtectionSpace : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    std::string host{};
    std::int64_t port = 0;
    std::string authenticationMethod{};
    std::optional<std::string> protocol{};
    std::optional<std::string> realm{};
    void* serverTrust = nullptr;
};
struct URLCredential : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... A> URLCredential(A&&...) {}
};
struct URLAuthenticationChallenge : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    URLProtectionSpace protectionSpace{};
    std::optional<URLCredential> proposedCredential{};
    std::int64_t previousFailureCount = 0;
    ::swiftrt::Any sender{};
};
using CLLocationCoordinate2D = ::CLLocationCoordinate2D;
#ifndef FTLC_UT_CLLocation
struct CLLocation : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    CLLocationCoordinate2D coordinate{};
    double horizontalAccuracy = 0.0;
    double verticalAccuracy = 0.0;
    double altitude = 0.0;
    double speed = 0.0;
    double course = 0.0;
    ::swiftrt::Date timestamp{};
};
#endif
namespace Darwin {
using ::sockaddr;
using ::sockaddr_un;
using ::sockaddr_in;
using ::sockaddr_in6;
using ::sockaddr_storage;
using ::in_addr;
using ::in6_addr;
}  // namespace Darwin
struct DispatchQoS {
    enum class QoSClass { background, utility, default_, userInitiated, userInteractive, unspecified };
    QoSClass qosClass = QoSClass::default_;
    int relativePriority = 0;
    constexpr DispatchQoS() = default;
    constexpr DispatchQoS(QoSClass c, int p = 0) : qosClass(c), relativePriority(p) {}
    static const DispatchQoS background, utility, default_, userInitiated, userInteractive, unspecified;
};
inline const DispatchQoS DispatchQoS::background{DispatchQoS::QoSClass::background};
inline const DispatchQoS DispatchQoS::utility{DispatchQoS::QoSClass::utility};
inline const DispatchQoS DispatchQoS::default_{DispatchQoS::QoSClass::default_};
inline const DispatchQoS DispatchQoS::userInitiated{DispatchQoS::QoSClass::userInitiated};
inline const DispatchQoS DispatchQoS::userInteractive{DispatchQoS::QoSClass::userInteractive};
inline const DispatchQoS DispatchQoS::unspecified{DispatchQoS::QoSClass::unspecified};
template <typename T, typename F> inline decltype(auto) withExtendedLifetime(const T&, F&& f) { return f(); }
template <typename T, typename F> inline decltype(auto) withExtendedLifetime(const T& x, F&& f) requires requires { f(x); } { return f(x); }
struct DispatchWorkItem { DispatchWorkItem() = default; template <typename Fn> DispatchWorkItem(Fn&&) {} void cancel() const {} void perform() const {} void operator()() const { perform(); } };
struct DispatchSourceRead;
struct DispatchSourceWrite;
struct DispatchSourceTimer;
struct DispatchSourceSignal;
struct DispatchSourceProcess;
struct DispatchSourceFileSystemObject;
struct DispatchSourceUserDataAdd;
struct DispatchSourceUserDataOr;
struct DispatchSourceMemoryPressure;
struct DispatchSource : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    mutable std::uint64_t data = 0;
    mutable bool isCancelled = false;
    void resume() const {}
    void activate() const {}
    void suspend() const {}
    void cancel() const {}
    template <typename... A> void setEventHandler(A&&...) const {}
    template <typename... A> void setCancelHandler(A&&...) const {}
    template <typename... A> void setRegistrationHandler(A&&...) const {}
    template <typename... A> void schedule(A&&...) const {}
    template <typename... A> void add(A&&...) const {}
    template <typename... A> void or_data(A&&...) const {}
    template <typename... A> void or_(A&&...) const {}
    template <typename... A> static DispatchSourceRead makeReadSource(A&&...);
    template <typename... A> static DispatchSourceWrite makeWriteSource(A&&...);
    template <typename... A> static DispatchSourceTimer makeTimerSource(A&&...);
    template <typename... A> static DispatchSourceSignal makeSignalSource(A&&...);
    template <typename... A> static DispatchSourceProcess makeProcessSource(A&&...);
    template <typename... A> static DispatchSourceFileSystemObject makeFileSystemObjectSource(A&&...);
    template <typename... A> static DispatchSourceUserDataAdd makeUserDataAddSource(A&&...);
    template <typename... A> static DispatchSourceUserDataOr makeUserDataOrSource(A&&...);
    template <typename... A> static DispatchSourceMemoryPressure makeMemoryPressureSource(A&&...);
};
using DispatchSourceProtocol = DispatchSource;
struct DispatchSourceRead : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceWrite : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceTimer : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceSignal : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceProcess : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceFileSystemObject : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceUserDataAdd : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceUserDataOr : DispatchSource { using DispatchSource::DispatchSource; };
struct DispatchSourceMemoryPressure : DispatchSource { using DispatchSource::DispatchSource; };
template <typename... A> inline DispatchSourceRead DispatchSource::makeReadSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceWrite DispatchSource::makeWriteSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceTimer DispatchSource::makeTimerSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceSignal DispatchSource::makeSignalSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceProcess DispatchSource::makeProcessSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceFileSystemObject DispatchSource::makeFileSystemObjectSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceUserDataAdd DispatchSource::makeUserDataAddSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceUserDataOr DispatchSource::makeUserDataOrSource(A&&...) { return {}; }
template <typename... A> inline DispatchSourceMemoryPressure DispatchSource::makeMemoryPressureSource(A&&...) { return {}; }
struct PropertyListSerialization {
    enum class PropertyListFormat : std::uint64_t { openStep = 1, xml = 100, binary = 200 };
    template <typename... A> static ::swiftrt::Data data(A&&...) { return {}; }
    template <typename... A> static ::swiftrt::Any propertyList(A&&...) { return {}; }
};
template <typename... A> inline std::int32_t SecItemDelete(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecItemAdd(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecItemCopyMatching(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecItemUpdate(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecStaticCodeCreateWithPath(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecRequirementCreateWithString(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecStaticCodeCheckValidity(A&&...) { return 0; }
template <typename... A> inline std::int32_t SecCodeCopySigningInformation(A&&...) { return 0; }
struct DispatchIO : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... A> void setLimit(A&&...) const {}
    template <typename... A> void setInterval(A&&...) const {}
    template <typename... A> void read(A&&...) const {}
    template <typename... A> void write(A&&...) const {}
    template <typename... A> void close(A&&...) const {}
};
// POSIX spawn C++ overloads for Swift String & Optional bridging
using ::free;
inline void free(const void* p) { if (p) ::free(const_cast<void*>(p)); }
inline void free(const std::optional<char*>& p) { if (p.has_value() && *p) ::free(*p); }
inline void free(const ::swiftrt::UnsafeMutableRawPointer& p) { if (p.ptr) ::free(p.ptr); }
template <typename _T> inline int posix_spawnattr_init(_T&&) { return 0; }
template <typename _T> inline int posix_spawnattr_destroy(_T&&) { return 0; }
template <typename _T, typename _F> inline int posix_spawnattr_setflags(_T&&, _F) { return 0; }
template <typename _T> inline int posix_spawn_file_actions_init(_T&&) { return 0; }
template <typename _T> inline int posix_spawn_file_actions_destroy(_T&&) { return 0; }
template <typename _T> inline int posix_spawn_file_actions_addopen(_T&&, int, const std::string&, int, int) { return 0; }
template <typename _T> inline int posix_spawn_file_actions_adddup2(_T&&, int, int) { return 0; }
template <typename _T> inline int posix_spawn_file_actions_addclose(_T&&, int) { return 0; }
template <typename _P, typename _FA, typename _AT, typename _AV, typename _EV>
inline int posix_spawn(_P&&, const std::string&, const _FA&, const _AT&, const _AV&, const _EV&) { return -1; }
using ::waitpid;
inline pid_t waitpid(pid_t pid, std::int32_t& status, int opts) { int st = 0; pid_t r = ::waitpid(pid, &st, opts); status = st; return r; }
template <typename T = ::swiftrt::Any> struct DispatchSpecificKey {};
struct DispatchPredicate {
    static DispatchPredicate onQueue(const ::swiftrt::DispatchQueue&) { return {}; }
    static DispatchPredicate notOnQueue(const ::swiftrt::DispatchQueue&) { return {}; }
};
inline void dispatchPrecondition(const DispatchPredicate&) {}
inline DispatchPredicate onQueue(const ::swiftrt::DispatchQueue& q) { return DispatchPredicate::onQueue(q); }
inline DispatchPredicate notOnQueue(const ::swiftrt::DispatchQueue& q) { return DispatchPredicate::notOnQueue(q); }
struct DispatchData : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    ::swiftrt::Array<::swiftrt::Data> regions{};
};
struct DispatchTimeInterval {
    std::int64_t ns = 0;
    static DispatchTimeInterval seconds(std::int64_t n) { return {n * 1000000000LL}; }
    static DispatchTimeInterval milliseconds(std::int64_t n) { return {n * 1000000LL}; }
    static DispatchTimeInterval microseconds(std::int64_t n) { return {n * 1000LL}; }
    static DispatchTimeInterval nanoseconds(std::int64_t n) { return {n}; }
    static constexpr std::int64_t never = -1;
    friend ::swiftrt::DispatchTime operator+(const ::swiftrt::DispatchTime& t, DispatchTimeInterval d) {
        return ::swiftrt::DispatchTime{t.uptimeNanoseconds + static_cast<std::uint64_t>(d.ns > 0 ? d.ns : 0)};
    }
};
struct DispatchWallTime { std::uint64_t rawValue = 0; };
struct NSKeyValueObservation : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; void invalidate() const {} };
struct OSLog : ::ftlc_bridge::ObjCObject { using ObjCObject::ObjCObject; };
struct OSLogType { std::uint8_t rawValue = 0; };
struct OSSignpostID { std::uint64_t rawValue = 0; };
struct OSSignpostIntervalState { std::uint64_t rawValue = 0; };
struct OSSignposter {
    OSSignposter() = default;
    template <typename... A> OSSignposter(A&&...) {}
    OSSignpostID makeSignpostID() const { return {}; }
    template <typename... A> OSSignpostIntervalState beginInterval(A&&...) const { return {}; }
    template <typename... A> void endInterval(A&&...) const {}
    template <typename... A> void emitEvent(A&&...) const {}
};
#ifndef FTLC_UT_Logger
struct Logger {
    Logger() = default;
    Logger(const std::string&, const std::string&) {}
    template <typename... A> void info(A&&...) const {}
    template <typename... A> void debug(A&&...) const {}
    template <typename... A> void error(A&&...) const {}
    template <typename... A> void warning(A&&...) const {}
    template <typename... A> void notice(A&&...) const {}
    template <typename... A> void fault(A&&...) const {}
    template <typename... A> void critical(A&&...) const {}
    template <typename... A> void trace(A&&...) const {}
    template <typename... A> void log(A&&...) const {}
};
#endif
struct TranslationSession {
    struct Configuration : ::swiftrt::Any { using ::swiftrt::Any::Any; template <typename... _A> Configuration(_A&&...) {} };
    struct Response : ::swiftrt::Any { using ::swiftrt::Any::Any; };
    TranslationSession() = default;
    template <typename... _A> TranslationSession(_A&&...) {}
};
template <typename State = ::swiftrt::Any>
struct OSAllocatedUnfairLock {
    mutable State state{};
    OSAllocatedUnfairLock() = default;
    explicit OSAllocatedUnfairLock(State s) : state(std::move(s)) {}
    template <typename F> auto withLock(F&& f) const -> decltype(f(state)) { return f(state); }
    template <typename F> auto withLockUnchecked(F&& f) const -> decltype(f(state)) { return f(state); }
    void lock() const {}
    void unlock() const {}
};
template <typename T = ::swiftrt::Any, typename F>
inline T withCheckedContinuation(F&& fn) {
    CheckedContinuation<T> c{};
    fn(c);
    if constexpr (!std::is_void_v<T>) return T{};
}
template <typename T = ::swiftrt::Any, typename F>
inline T withCheckedThrowingContinuation(F&& fn) {
    CheckedContinuation<T> c{};
    fn(c);
    if constexpr (!std::is_void_v<T>) return T{};
}
template <typename T = ::swiftrt::Any, typename F>
inline T withUnsafeContinuation(F&& fn) {
    UnsafeContinuation<T> c{};
    fn(c);
    if constexpr (!std::is_void_v<T>) return T{};
}
template <typename T = ::swiftrt::Any, typename F>
inline T withUnsafeThrowingContinuation(F&& fn) {
    UnsafeContinuation<T> c{};
    fn(c);
    if constexpr (!std::is_void_v<T>) return T{};
}
template <typename T = void, typename F>
inline auto withTaskGroup(const ::swiftrt::Any&, F&& fn) {
    TaskGroup<::swiftrt::Any> g{};
    return fn(g);
}
template <typename T = void, typename F>
inline auto withThrowingTaskGroup(const ::swiftrt::Any&, F&& fn) {
    ThrowingTaskGroup<::swiftrt::Any> g{};
    return fn(g);
}
template <typename F1, typename F2>
inline auto withTaskCancellationHandler(F1&& op, F2&&) -> decltype(op()) {
    return op();
}

// Combine
struct AnyCancellable { AnyCancellable() = default; template <typename Fn> AnyCancellable(Fn&&) {} void cancel() const {} };
template <typename Output = ::swiftrt::Any, typename Failure = ::swiftrt::AnyError> struct PassthroughSubject {};
template <typename Output = ::swiftrt::Any, typename Failure = ::swiftrt::AnyError> struct CurrentValueSubject { Output value{}; CurrentValueSubject() = default; explicit CurrentValueSubject(Output v) : value(std::move(v)) {} };
template <typename Output = ::swiftrt::Any, typename Failure = ::swiftrt::AnyError> struct AnyPublisher {};
struct Publisher {};
struct ObservableObject { ObservableObject() = default; template <typename T> ObservableObject(const T&) {} };
template <typename T = ::swiftrt::Any> struct Published { T wrappedValue{}; Published() = default; Published(T v) : wrappedValue(std::move(v)) {} operator T() const { return wrappedValue; } };

// SwiftUI (guarded so module-local Swift types shadow framework names cleanly)
#ifndef FTLC_UT_View
struct View {
    View() = default;
    template <typename T> View(const T&) {}
    template <typename... A> View padding(A&&...) const { return *this; }
    template <typename... A> View frame(A&&...) const { return *this; }
    template <typename... A> View background(A&&...) const { return *this; }
    template <typename... A> View foregroundStyle(A&&...) const { return *this; }
    template <typename... A> View foregroundColor(A&&...) const { return *this; }
    template <typename... A> View font(A&&...) const { return *this; }
    template <typename... A> View opacity(A&&...) const { return *this; }
    template <typename... A> View clipShape(A&&...) const { return *this; }
    template <typename... A> View overlay(A&&...) const { return *this; }
    template <typename... A> View cornerRadius(A&&...) const { return *this; }
    template <typename... A> View help(A&&...) const { return *this; }
    template <typename... A> View accessibilityLabel(A&&...) const { return *this; }
    template <typename... A> View chartXAxis(A&&...) const { return *this; }
    template <typename... A> View chartYAxis(A&&...) const { return *this; }
    template <typename... A> View chartOverlay(A&&...) const { return *this; }
};
struct StrokeStyle {
    StrokeStyle() = default;
    template <typename... A> StrokeStyle(A&&...) {}
};
struct AxisMarks {
    AxisMarks() = default;
    template <typename... A> AxisMarks(A&&...) {}
};
namespace _ftlc_ext {
inline NSRange intersection(NSRange a, NSRange b) {
    std::size_t lo = a.location > b.location ? a.location : b.location;
    std::size_t a_end = a.location + a.length;
    std::size_t b_end = b.location + b.length;
    std::size_t hi = a_end < b_end ? a_end : b_end;
    return lo < hi ? NSRange{lo, hi - lo} : NSRange{lo, 0};
}
}  // namespace _ftlc_ext
#endif
#ifndef FTLC_UT_AnyView
struct AnyView { AnyView() = default; template <typename T> AnyView(const T&) {} };
#endif
#ifndef FTLC_UT_State
template <typename T = ::swiftrt::Any> struct State { T wrappedValue{}; State() = default; State(T v) : wrappedValue(std::move(v)) {} operator T() const { return wrappedValue; } };
#endif
#ifndef FTLC_UT_Binding
template <typename T = ::swiftrt::Any> struct Binding { T wrappedValue{}; Binding() = default; Binding(T v) : wrappedValue(std::move(v)) {} template <typename G, typename S> Binding(G&&, S&&) {} operator T() const { return wrappedValue; } };
template <typename G, typename S> Binding(G&&, S&&) -> Binding<::swiftrt::Any>;
#endif
#ifndef FTLC_UT_ObservedObject
template <typename T = ::swiftrt::Any> struct ObservedObject { T wrappedValue{}; ObservedObject() = default; ObservedObject(T v) : wrappedValue(std::move(v)) {} };
#endif
#ifndef FTLC_UT_StateObject
template <typename T = ::swiftrt::Any> struct StateObject { T wrappedValue{}; StateObject() = default; StateObject(T v) : wrappedValue(std::move(v)) {} };
#endif
#ifndef FTLC_UT_EnvironmentObject
template <typename T = ::swiftrt::Any> struct EnvironmentObject { T wrappedValue{}; EnvironmentObject() = default; };
#endif
#ifndef FTLC_UT_Environment
template <typename T = ::swiftrt::Any> struct Environment { T wrappedValue{}; Environment() = default; };
#endif
#ifndef FTLC_UT_Color
struct Color {
    Color() = default;
    template <typename T> Color(const T&) {}
    Color opacity(double) const { return *this; }
    static Color red() { return {}; }
    static Color blue() { return {}; }
    static Color green() { return {}; }
    static Color yellow() { return {}; }
    static Color orange() { return {}; }
    static Color purple() { return {}; }
    static Color pink() { return {}; }
    static Color primary() { return {}; }
    static Color secondary() { return {}; }
    static Color clear() { return {}; }
    static Color white() { return {}; }
    static Color black() { return {}; }
    static Color gray() { return {}; }
};
#endif
#ifndef FTLC_UT_Font
struct Font { Font() = default; template <typename T> Font(const T&) {} };
#endif
#ifndef FTLC_UT_Text
struct Text { Text() = default; template <typename T> Text(const T&) {} };
#endif
#ifndef FTLC_UT_Image
struct Image { Image() = default; template <typename T> Image(const T&) {} };
#endif
#ifndef FTLC_UT_VStack
struct VStack { VStack() = default; template <typename T> VStack(const T&) {} };
#endif
#ifndef FTLC_UT_HStack
struct HStack { HStack() = default; template <typename T> HStack(const T&) {} };
#endif
#ifndef FTLC_UT_ZStack
struct ZStack { ZStack() = default; template <typename T> ZStack(const T&) {} };
#endif
#ifndef FTLC_UT_Button
struct Button { Button() = default; template <typename T> Button(const T&) {} };
#endif
#ifndef FTLC_UT_Toggle
struct Toggle { Toggle() = default; template <typename T> Toggle(const T&) {} };
#endif
#ifndef FTLC_UT_TextField
struct TextField { TextField() = default; template <typename T> TextField(const T&) {} };
#endif
#ifndef FTLC_UT_TextEditor
struct TextEditor { TextEditor() = default; template <typename T> TextEditor(const T&) {} };
#endif
#ifndef FTLC_UT_Picker
struct Picker { Picker() = default; template <typename T> Picker(const T&) {} };
#endif
#ifndef FTLC_UT_Slider
struct Slider { Slider() = default; template <typename T> Slider(const T&) {} };
#endif
#ifndef FTLC_UT_Spacer
struct Spacer { Spacer() = default; template <typename T> Spacer(const T&) {} };
#endif
#ifndef FTLC_UT_Divider
struct Divider { Divider() = default; template <typename T> Divider(const T&) {} };
#endif
#ifndef FTLC_UT_ScrollView
struct ScrollView { ScrollView() = default; template <typename T> ScrollView(const T&) {} };
#endif
#ifndef FTLC_UT_List
struct List { List() = default; template <typename T> List(const T&) {} };
#endif
#ifndef FTLC_UT_ForEach
struct ForEach { ForEach() = default; template <typename... A> ForEach(A&&...) {} };
#endif
#ifndef FTLC_UT_Group
struct Group : View { Group() = default; template <typename T> Group(const T&) {} };
#endif
#ifndef FTLC_UT_EmptyView
struct EmptyView { EmptyView() = default; };
#endif
struct GeometryProxy { CGSize size{}; };
struct GeometryReader { GeometryReader() = default; template <typename T> GeometryReader(const T&) {} };
template <typename RootView = ::swiftrt::Any>
struct UIHostingController : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    UIHostingController() = default;
    template <typename... A> UIHostingController(A&&...) {}
    template <typename _VC> requires (std::is_base_of_v<::ftlc_bridge::ObjCObject, _VC> && !std::is_same_v<_VC, UIHostingController>)
    operator _VC() const { return _VC(this->raw); }
};
template <typename RootView = ::swiftrt::Any>
struct NSHostingController : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    NSHostingController() = default;
    template <typename... A> NSHostingController(A&&...) {}
};
template <typename Scalar = float>
struct MLShapedArray : ::swiftrt::Any {
    using ::swiftrt::Any::Any;
    MLShapedArray() = default;
    template <typename... A> MLShapedArray(A&&...) {}
};
template <typename K = ::swiftrt::Any, typename V = ::swiftrt::Any>
struct DictionaryIndex : ::swiftrt::Any {
    using ::swiftrt::Any::Any;
    DictionaryIndex() = default;
    template <typename... A> DictionaryIndex(A&&...) {}
};
struct PresentationIntent : ::swiftrt::Any {
    using ::swiftrt::Any::Any;
    struct TableColumn : ::swiftrt::Any { using ::swiftrt::Any::Any; };
    struct IntentType : ::swiftrt::Any { using ::swiftrt::Any::Any; };
    PresentationIntent() = default;
    template <typename... A> PresentationIntent(A&&...) {}
};
struct SKError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    struct Code {
        std::int64_t rawValue = 0;
        static constexpr std::int64_t unknown = 0, clientInvalid = 1, paymentCancelled = 2,
            paymentInvalid = 3, paymentNotAllowed = 4, storeProductNotAvailable = 5,
            cloudServicePermissionDenied = 6, cloudServiceNetworkConnectionFailed = 7,
            cloudServiceRevoked = 8, privacyAcknowledgementRequired = 9, unauthorizedRequestData = 10,
            invalidOfferIdentifier = 11, invalidSignature = 12, missingOfferParams = 13, invalidOfferPrice = 14;
        constexpr bool operator==(const Code& o) const { return rawValue == o.rawValue; }
        constexpr bool operator==(std::int64_t v) const { return rawValue == v; }
    };
    Code code{};
    SKError() = default;
    template <typename... A> SKError(A&&...) {}
};
struct AppStore {
    static void sync() {}
    template <typename... A> static void showManageSubscriptions(A&&...) {}
    template <typename... A> static void presentOfferCodeRedeemSheet(A&&...) {}
};
struct EdgeInsets { CGFloat top = 0, leading = 0, bottom = 0, trailing = 0; };
#ifndef FTLC_UT_Alignment
struct Alignment {};
#endif
#ifndef FTLC_UT_HorizontalAlignment
struct HorizontalAlignment {};
#endif
#ifndef FTLC_UT_VerticalAlignment
struct VerticalAlignment {};
#endif
#ifndef FTLC_UT_Axis
struct Axis { struct Set {}; };
#endif
#ifndef FTLC_UT_Angle
struct Angle { double degrees = 0; double radians = 0; };
#endif
struct UnitPoint { CGFloat x = 0, y = 0; };
#ifndef FTLC_UT_Animation
struct Animation {};
#endif
#ifndef FTLC_UT_Transaction
struct Transaction {};
#endif
struct ViewModifier {};
struct PreferenceKey {};
struct PreviewProvider {};
struct LocalizedStringKey { std::string key{}; };
struct LocalizedStringResource {
    std::string key{};
    LocalizedStringResource() = default;
    LocalizedStringResource(const std::string& k) : key(k) {}
    LocalizedStringResource(const ::swiftrt::Any&) {}
    template <typename... A> requires (sizeof...(A) > 0) explicit LocalizedStringResource(A&&...) {}
    std::string string() const { return key; }
};
struct ChartContent { ChartContent() = default; template <typename T> ChartContent(const T&) {} };
struct Chart : View {
    Chart() = default;
    template <typename... A> Chart(A&&...) {}
    template <typename... A> Chart chartOverlay(A&&...) const { return *this; }
    template <typename... A> Chart chartXSelection(A&&...) const { return *this; }
    template <typename... A> Chart chartYSelection(A&&...) const { return *this; }
    template <typename... A> Chart chartXAxis(A&&...) const { return *this; }
    template <typename... A> Chart chartYAxis(A&&...) const { return *this; }
    template <typename... A> Chart chartXScale(A&&...) const { return *this; }
    template <typename... A> Chart chartYScale(A&&...) const { return *this; }
    template <typename... A> Chart chartLegend(A&&...) const { return *this; }
};
struct BarMark : ChartContent { BarMark() = default; template <typename... A> BarMark(A&&...) {} template <typename... A> BarMark foregroundStyle(A&&...) const { return *this; } };
struct LineMark : ChartContent { LineMark() = default; template <typename... A> LineMark(A&&...) {} template <typename... A> LineMark foregroundStyle(A&&...) const { return *this; } template <typename... A> LineMark lineStyle(A&&...) const { return *this; } };
struct AreaMark : ChartContent { AreaMark() = default; template <typename... A> AreaMark(A&&...) {} template <typename... A> AreaMark foregroundStyle(A&&...) const { return *this; } };
struct PointMark : ChartContent { PointMark() = default; template <typename... A> PointMark(A&&...) {} template <typename... A> PointMark foregroundStyle(A&&...) const { return *this; } };
struct RuleMark : ChartContent { RuleMark() = default; template <typename... A> RuleMark(A&&...) {} template <typename... A> RuleMark foregroundStyle(A&&...) const { return *this; } template <typename... A> RuleMark lineStyle(A&&...) const { return *this; } };
struct RectangleMark : ChartContent { RectangleMark() = default; template <typename... A> RectangleMark(A&&...) {} template <typename... A> RectangleMark foregroundStyle(A&&...) const { return *this; } };
struct SectorMark : ChartContent { SectorMark() = default; template <typename... A> SectorMark(A&&...) {} template <typename... A> SectorMark foregroundStyle(A&&...) const { return *this; } };

// CryptoKit
struct SHA256 {
    struct Digest : ::swiftrt::Array<std::uint8_t> { using ::swiftrt::Array<std::uint8_t>::Array; };
    static Digest hash(const ::swiftrt::Data&) { return {}; }
    void update(const ::swiftrt::Data&) {}
    template <typename _B> void update(const _B&) {}
    Digest finalize() const { return {}; }
};
struct SHA384 { struct Digest : ::swiftrt::Array<std::uint8_t> { using ::swiftrt::Array<std::uint8_t>::Array; }; static Digest hash(const ::swiftrt::Data&) { return {}; } };
struct SHA512 { struct Digest : ::swiftrt::Array<std::uint8_t> { using ::swiftrt::Array<std::uint8_t>::Array; }; static Digest hash(const ::swiftrt::Data&) { return {}; } };
struct SymmetricKey {
    SymmetricKey() = default;
    template <typename T> explicit SymmetricKey(const T&) {}
    template <typename F>
    auto withUnsafeBytes(F&& fn) const {
        std::uint8_t buf[32]{};
        return fn(::swiftrt::UnsafeRawBufferPointer{buf, 32});
    }
};
struct AES {
#undef GCM
    struct GCM {
        struct Nonce {
            Nonce() = default;
            template <typename... A> Nonce(A&&...) {}
        };
        struct SealedBox {
            std::optional<::swiftrt::Data> combined{};
            ::swiftrt::Data ciphertext{};
            ::swiftrt::Data tag{};
            Nonce nonce{};
            SealedBox() = default;
            template <typename... A> SealedBox(A&&...) {}
        };
        template <typename... A> static SealedBox seal(A&&...) { return {}; }
        template <typename... A> static ::swiftrt::Data open(A&&...) { return {}; }
    };
};
struct ChaChaPoly {
    struct Nonce { Nonce() = default; template <typename... A> Nonce(A&&...) {} };
    struct SealedBox {
        std::optional<::swiftrt::Data> combined{};
        ::swiftrt::Data ciphertext{};
        ::swiftrt::Data tag{};
        SealedBox() = default;
        template <typename... A> SealedBox(A&&...) {}
    };
    template <typename... A> static SealedBox seal(A&&...) { return {}; }
    template <typename... A> static ::swiftrt::Data open(A&&...) { return {}; }
};
template <typename H = SHA256> struct HMAC {
    template <typename... A> static ::swiftrt::Data authenticationCode(A&&...) { return {}; }
    template <typename... A> static bool isValidAuthenticationCode(A&&...) { return true; }
};
struct Curve25519 {
    struct KeyAgreement {
        struct PublicKey { PublicKey() = default; template <typename... A> PublicKey(A&&...) {} ::swiftrt::Data rawRepresentation() const { return {}; } };
        struct PrivateKey { PrivateKey() = default; template <typename... A> PrivateKey(A&&...) {} PublicKey publicKey() const { return {}; } ::swiftrt::Data rawRepresentation() const { return {}; } };
    };
    struct Signing {
        struct PublicKey { PublicKey() = default; template <typename... A> PublicKey(A&&...) {} ::swiftrt::Data rawRepresentation() const { return {}; } template <typename... A> bool isValidSignature(A&&...) const { return false; } };
        struct PrivateKey { PrivateKey() = default; template <typename... A> PrivateKey(A&&...) {} PublicKey publicKey() const { return {}; } ::swiftrt::Data rawRepresentation() const { return {}; } template <typename... A> ::swiftrt::Data signature(A&&...) const { return {}; } };
    };
};

// ArgumentParser
struct CommandConfiguration {
    std::string commandName{};
    std::string abstract{};
    std::string discussion{};
    std::string version{};
    bool shouldDisplay = true;
    CommandConfiguration() = default;
    template <typename... A> CommandConfiguration(A&&...) {}
    ::swiftrt::Array<::swiftrt::Any> subcommands() const { return {}; }
};
struct ParsableCommand {
    CommandConfiguration configuration{};
    ParsableCommand() = default;
    template <typename T> requires (!std::is_same_v<std::decay_t<T>, ::swiftrt::Any> && !std::is_same_v<std::decay_t<T>, ParsableCommand>)
    ParsableCommand(const T&) {}
    void run() const {}
};
struct AsyncParsableCommand : ParsableCommand { using ParsableCommand::ParsableCommand; };
struct CommandGroup {
    CommandGroup() = default;
    template <typename... A> CommandGroup(A&&...) {}
};
struct ValidationError : ::swiftrt::AnyError {
    using ::swiftrt::AnyError::AnyError;
    ValidationError() = default;
    ValidationError(const std::string& m) : ::swiftrt::AnyError(m) {}
};
struct CleanExit : ::swiftrt::AnyError { using ::swiftrt::AnyError::AnyError; };
struct ExitCode : ::swiftrt::AnyError { std::int32_t rawValue = 0; ExitCode(std::int32_t c = 0) : ::swiftrt::AnyError("exit"), rawValue(c) {} };
struct ExpressibleByArgument { ExpressibleByArgument() = default; template <typename T> ExpressibleByArgument(const T&) {} };
struct EnumerableFlag { EnumerableFlag() = default; template <typename T> EnumerableFlag(const T&) {} };
struct NameSpecification {
    int rawValue = 0;
    constexpr NameSpecification() = default;
    constexpr NameSpecification(int v) : rawValue(v) {}
    inline static constexpr int short_ = 1, long_ = 2, shortAndLong = 3;
};
struct CompletionKind {};
struct ArgumentHelp {
    std::string abstract{};
    std::string discussion{};
    ArgumentHelp() = default;
    ArgumentHelp(const std::string& s) : abstract(s) {}
    template <typename... A> ArgumentHelp(A&&...) {}
};
struct ArgumentVisibility {};
struct ArrayParsingStrategy {};
struct SingleValueParsingStrategy {};
struct FlagInversion {};
struct FlagExclusivity {};
#ifndef FTLC_UT_Argument
template <typename T = ::swiftrt::Any> struct Argument { T wrappedValue{}; Argument() = default; Argument(T v) : wrappedValue(std::move(v)) {} };
#endif
#ifndef FTLC_UT_Option
template <typename T = ::swiftrt::Any> struct Option { T wrappedValue{}; Option() = default; Option(T v) : wrappedValue(std::move(v)) {} };
#endif
#ifndef FTLC_UT_Flag
template <typename T = bool> struct Flag { T wrappedValue{}; Flag() = default; Flag(T v) : wrappedValue(std::move(v)) {} };
#endif

// Network framework Swift types
struct IPv4Address {
    std::string rawValue{};
    IPv4Address() = default;
    explicit IPv4Address(const std::string& s) : rawValue(s) {}
    bool operator==(const IPv4Address&) const = default;
    inline static const IPv4Address loopback{"127.0.0.1"};
};
struct IPv6Address {
    std::string rawValue{};
    IPv6Address() = default;
    explicit IPv6Address(const std::string& s) : rawValue(s) {}
    bool operator==(const IPv6Address&) const = default;
    inline static const IPv6Address loopback{"::1"};
};
struct NWEndpoint {
    struct Host { std::string rawValue{}; Host() = default; Host(std::string s) : rawValue(std::move(s)) {} };
    struct Port { std::uint16_t rawValue = 0; Port() = default; Port(std::uint16_t p) : rawValue(p) {} };
    template <typename A, typename B> static NWEndpoint hostPort(const A&, const B&) { return {}; }
};
struct ProxyConfiguration {
    ProxyConfiguration() = default;
    template <typename... A> ProxyConfiguration(A&&...) {}
};
inline std::int32_t TISSelectInputSource(const void*) { return 0; }
struct NWConnection {
    NWConnection() = default;
    template <typename... A> NWConnection(A&&...) {}
    mutable ::swiftrt::Any stateUpdateHandler{};
    template <typename... A> void start(A&&...) const {}
    template <typename... A> void cancel(A&&...) const {}
    template <typename... A> void send(A&&...) const {}
    template <typename... A> void receive(A&&...) const {}
};
struct NWListener { NWListener() = default; template <typename... A> NWListener(A&&...) {} };
struct NWParameters { NWParameters() = default; template <typename... A> NWParameters(A&&...) {} };
struct NWProtocolFramer { struct Definition { Definition() = default; template <typename... A> Definition(A&&...) {} }; };
struct NWPath {};
struct NWPathMonitor {};
struct NWInterface {};
struct NWBrowser {
    struct Descriptor {
        template <typename... A> static Descriptor bonjour(A&&...) { return {}; }
        template <typename... A> static Descriptor bonjourWithTXTRecord(A&&...) { return {}; }
    };
    struct State {};
    mutable ::swiftrt::Any stateUpdateHandler{};
    mutable ::swiftrt::Any browseResultsChangedHandler{};
    NWBrowser() = default;
    template <typename... A> NWBrowser(A&&...) {}
    template <typename... A> void start(A&&...) const {}
    void cancel() const {}
};
struct NWError : ::swiftrt::AnyError {};
struct SwiftCLError : ::swiftrt::AnyError {
    enum class Code : std::int64_t {
        locationUnknown = 0, denied = 1, network = 2, headingFailure = 3,
        regionMonitoringDenied = 4, regionMonitoringFailure = 5,
        regionMonitoringSetupDelayed = 6, regionMonitoringResponseDelayed = 7,
        geocodeFoundNoResult = 8, geocodeFoundPartialResult = 9, geocodeCanceled = 10,
        deferredFailed = 11, deferredNotUpdatingLocation = 12, deferredAccuracyTooLow = 13,
        deferredDistanceFiltered = 14, deferredCanceled = 15, rangingUnavailable = 16,
        rangingFailure = 17, promptDeclined = 18, historicalLocationError = 19
    };
    Code code = Code::locationUnknown;
};

// FoundationModels (macOS 26+ on-device LLM framework)
struct Instructions {
    Instructions() = default;
    template <typename... A> Instructions(A&&...) {}
};
struct SystemLanguageModel {
    static const SystemLanguageModel default_;
    struct Availability {};
    Availability availability{};
    template <typename... A> std::int64_t tokenCount(A&&...) const { return 0; }
};
inline const SystemLanguageModel SystemLanguageModel::default_{};
struct LanguageModelSession {
    struct Response { swiftrt::Any content{}; };
    LanguageModelSession() = default;
    template <typename... A> LanguageModelSession(A&&...) {}
    template <typename... A> Response respond(A&&...) const { return {}; }
};
struct GenerationOptions { GenerationOptions() = default; template <typename... A> GenerationOptions(A&&...) {} };
struct Transcript { Transcript() = default; };

// Swift -> POSIX C-string implicit bridges
template <typename _OldP, typename _LenP>
inline int sysctl(int* mib, unsigned int namelen, _OldP oldp, _LenP oldlenp, void* newp, std::size_t newlen) {
    std::size_t len = oldlenp ? static_cast<std::size_t>(*oldlenp) : 0;
    int r = ::sysctl(mib, namelen, oldp, oldlenp ? &len : nullptr, newp, newlen);
    if (oldlenp) {
        if constexpr (requires { *oldlenp = len; }) *oldlenp = len;
        else if constexpr (requires { *oldlenp = static_cast<std::decay_t<decltype(*oldlenp)>>(len); }) *oldlenp = static_cast<std::decay_t<decltype(*oldlenp)>>(len);
    }
    return r;
}
template <typename _OldP, typename _LenP>
inline int sysctlbyname(const char* name, _OldP oldp, _LenP oldlenp, void* newp, std::size_t newlen) {
    std::size_t len = oldlenp ? static_cast<std::size_t>(*oldlenp) : 0;
    int r = ::sysctlbyname(name, oldp, oldlenp ? &len : nullptr, newp, newlen);
    if (oldlenp) {
        if constexpr (requires { *oldlenp = len; }) *oldlenp = len;
        else if constexpr (requires { *oldlenp = static_cast<std::decay_t<decltype(*oldlenp)>>(len); }) *oldlenp = static_cast<std::decay_t<decltype(*oldlenp)>>(len);
    }
    return r;
}
inline int open(const std::string& p, int flags) { return ::open(p.c_str(), flags); }
inline int open(const char* p, int flags) { return ::open(p, flags); }
inline std::string NSHomeDirectory() {
    ::ftlc_objc::id s = ::NSHomeDirectory();
    if (!s) return "";
    const char* p = ::ftlc_objc::msg_send<const char*>(s, ::ftlc_objc::sel("UTF8String"));
    return p ? std::string(p) : std::string();
}
inline std::string NSTemporaryDirectory() {
    ::ftlc_objc::id s = ::NSTemporaryDirectory();
    if (!s) return "/tmp/";
    const char* p = ::ftlc_objc::msg_send<const char*>(s, ::ftlc_objc::sel("UTF8String"));
    return p ? std::string(p) : std::string("/tmp/");
}
inline std::string NSUserName() {
    ::ftlc_objc::id s = ::NSUserName();
    if (!s) return "";
    const char* p = ::ftlc_objc::msg_send<const char*>(s, ::ftlc_objc::sel("UTF8String"));
    return p ? std::string(p) : std::string();
}
inline int open(const std::string& p, int flags, mode_t mode) { return ::open(p.c_str(), flags, mode); }
inline int open(const char* p, int flags, mode_t mode) { return ::open(p, flags, mode); }
inline int openat(int fd, const std::string& p, int flags) { return ::openat(fd, p.c_str(), flags); }
inline int openat(int fd, const std::string& p, int flags, mode_t mode) { return ::openat(fd, p.c_str(), flags, mode); }
inline int faccessat(int fd, const std::string& p, int m, int fl) { return ::faccessat(fd, p.c_str(), m, fl); }
inline int unlinkat(int fd, const std::string& p, int fl) { return ::unlinkat(fd, p.c_str(), fl); }
inline int mkdirat(int fd, const std::string& p, mode_t m) { (void)fd; (void)p; (void)m; return -1; }
inline int fstatat(int fd, const std::string& p, struct stat* st, int fl) { return ::fstatat(fd, p.c_str(), st, fl); }
inline FILE* fopen(const std::string& p, const std::string& m) { return ::fopen(p.c_str(), m.c_str()); }
inline int unlink(const std::string& p) { return ::unlink(p.c_str()); }
inline int access(const std::string& p, int m) { return ::access(p.c_str(), m); }
inline int chmod(const std::string& p, mode_t m) { return ::chmod(p.c_str(), m); }
inline int mkdir(const std::string& p, mode_t m) { return ::mkdir(p.c_str(), m); }
inline int rmdir(const std::string& p) { return ::rmdir(p.c_str()); }
inline int stat(const std::string& p, struct stat* st) { return ::stat(p.c_str(), st); }
inline int lstat(const std::string& p, struct stat* st) { return ::lstat(p.c_str(), st); }
inline int rename(const std::string& a, const std::string& b) { return ::rename(a.c_str(), b.c_str()); }
inline int symlink(const std::string& a, const std::string& b) { return ::symlink(a.c_str(), b.c_str()); }
inline const char* getenv(const std::string& k) { return ::getenv(k.c_str()); }
inline char* strdup(const std::string& s) { return ::strdup(s.c_str()); }
inline FILE*& stderr_ = stderr;
inline FILE*& stdout_ = stdout;
inline FILE*& stdin_ = stdin;
template <typename... A>
inline void NSLog(const std::string& fmt, const A&...) {
    std::fprintf(stderr, "%s\n", fmt.c_str());
}
inline int& errno_ = errno;
inline ::swiftrt::Array<std::string> swift_search_path_dirs(NSUInteger dir, NSUInteger mask, bool expand) {
    ::ftlc_objc::id arr = ::NSSearchPathForDirectoriesInDomains(dir, mask, expand);
    return ::ftlc_bridge::from_objc<::swiftrt::Array<std::string>>(arr);
}

// Security Keychain attribute/class string constants (guarded against AppleSDK_gen.hpp macros)
#define FTLC_SEC_STR(NAME, VAL) \
    /* only define if not already macro-defined */
#ifndef kSecClass
inline const ::ftlc_bridge::NSStringName kSecClass{"class"};
#endif
#ifndef kSecClassGenericPassword
inline const ::ftlc_bridge::NSStringName kSecClassGenericPassword{"genp"};
#endif
#ifndef kSecClassInternetPassword
inline const ::ftlc_bridge::NSStringName kSecClassInternetPassword{"inet"};
#endif
#ifndef kSecClassKey
inline const ::ftlc_bridge::NSStringName kSecClassKey{"keys"};
#endif
#ifndef kSecClassCertificate
inline const ::ftlc_bridge::NSStringName kSecClassCertificate{"cert"};
#endif
#ifndef kSecClassIdentity
inline const ::ftlc_bridge::NSStringName kSecClassIdentity{"idnt"};
#endif
#ifndef kSecAttrService
inline const ::ftlc_bridge::NSStringName kSecAttrService{"svce"};
#endif
#ifndef kSecAttrAccount
inline const ::ftlc_bridge::NSStringName kSecAttrAccount{"acct"};
#endif
#ifndef kSecAttrLabel
inline const ::ftlc_bridge::NSStringName kSecAttrLabel{"labl"};
#endif
#ifndef kSecAttrApplicationTag
inline const ::ftlc_bridge::NSStringName kSecAttrApplicationTag{"atag"};
#endif
#ifndef kSecAttrKeyType
inline const ::ftlc_bridge::NSStringName kSecAttrKeyType{"type"};
#endif
#ifndef kSecAttrKeyTypeRSA
inline const ::ftlc_bridge::NSStringName kSecAttrKeyTypeRSA{"42"};
#endif
#ifndef kSecAttrKeyTypeEC
inline const ::ftlc_bridge::NSStringName kSecAttrKeyTypeEC{"73"};
#endif
#ifndef kSecAttrKeyTypeECSECPrimeRandom
inline const ::ftlc_bridge::NSStringName kSecAttrKeyTypeECSECPrimeRandom{"73"};
#endif
#ifndef kSecAttrKeyClass
inline const ::ftlc_bridge::NSStringName kSecAttrKeyClass{"kcls"};
#endif
#ifndef kSecAttrKeyClassPublic
inline const ::ftlc_bridge::NSStringName kSecAttrKeyClassPublic{"0"};
#endif
#ifndef kSecAttrKeyClassPrivate
inline const ::ftlc_bridge::NSStringName kSecAttrKeyClassPrivate{"1"};
#endif
#ifndef kSecAttrKeyClassSymmetric
inline const ::ftlc_bridge::NSStringName kSecAttrKeyClassSymmetric{"2"};
#endif
#ifndef kSecAttrIsPermanent
inline const ::ftlc_bridge::NSStringName kSecAttrIsPermanent{"perm"};
#endif
#ifndef kSecAttrKeySizeInBits
inline const ::ftlc_bridge::NSStringName kSecAttrKeySizeInBits{"bsiz"};
#endif
#ifndef kSecAttrAccessible
inline const ::ftlc_bridge::NSStringName kSecAttrAccessible{"pdmn"};
#endif
#ifndef kSecAttrAccessibleAfterFirstUnlock
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleAfterFirstUnlock{"ck"};
#endif
#ifndef kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly{"cku"};
#endif
#ifndef kSecAttrAccessibleWhenUnlocked
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleWhenUnlocked{"ak"};
#endif
#ifndef kSecAttrAccessibleWhenUnlockedThisDeviceOnly
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleWhenUnlockedThisDeviceOnly{"aku"};
#endif
#ifndef kSecAttrAccessibleAlways
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleAlways{"dk"};
#endif
#ifndef kSecAttrAccessibleAlwaysThisDeviceOnly
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleAlwaysThisDeviceOnly{"dku"};
#endif
#ifndef kSecAttrSynchronizable
inline const ::ftlc_bridge::NSStringName kSecAttrSynchronizable{"sync"};
#endif
#ifndef kSecAttrSynchronizableAny
inline const ::ftlc_bridge::NSStringName kSecAttrSynchronizableAny{"syna"};
#endif
#ifndef kSecValueData
inline const ::ftlc_bridge::NSStringName kSecValueData{"v_Data"};
#endif
#ifndef kSecValueRef
inline const ::ftlc_bridge::NSStringName kSecValueRef{"v_Ref"};
#endif
#ifndef kSecReturnData
inline const ::ftlc_bridge::NSStringName kSecReturnData{"r_Data"};
#endif
#ifndef kSecReturnAttributes
inline const ::ftlc_bridge::NSStringName kSecReturnAttributes{"r_Attributes"};
#endif
#ifndef kSecReturnRef
inline const ::ftlc_bridge::NSStringName kSecReturnRef{"r_Ref"};
#endif
#ifndef kSecMatchLimit
inline const ::ftlc_bridge::NSStringName kSecMatchLimit{"m_Limit"};
#endif
#ifndef kSecMatchLimitOne
inline const ::ftlc_bridge::NSStringName kSecMatchLimitOne{"m_LimitOne"};
#endif
#ifndef kSecMatchLimitAll
inline const ::ftlc_bridge::NSStringName kSecMatchLimitAll{"m_LimitAll"};
#endif
#ifndef kSecUseDataProtectionKeychain
inline const ::ftlc_bridge::NSStringName kSecUseDataProtectionKeychain{"nleg"};
#endif
#ifndef kSecAttrAccessGroup
inline const ::ftlc_bridge::NSStringName kSecAttrAccessGroup{"agrp"};
#endif
#undef FTLC_SEC_STR
inline int posix_spawnattr_init(std::optional<posix_spawnattr_t>& a) { a.emplace(); return ::posix_spawnattr_init(&(*a)); }
inline int posix_spawnattr_destroy(std::optional<posix_spawnattr_t>& a) { return a.has_value() ? ::posix_spawnattr_destroy(&(*a)) : 0; }
inline int posix_spawnattr_setflags(std::optional<posix_spawnattr_t>& a, short f) { return a.has_value() ? ::posix_spawnattr_setflags(&(*a), f) : -1; }
inline int posix_spawn_file_actions_init(std::optional<posix_spawn_file_actions_t>& a) { a.emplace(); return ::posix_spawn_file_actions_init(&(*a)); }
inline int posix_spawn_file_actions_destroy(std::optional<posix_spawn_file_actions_t>& a) { return a.has_value() ? ::posix_spawn_file_actions_destroy(&(*a)) : 0; }
inline int posix_spawn_file_actions_addopen(std::optional<posix_spawn_file_actions_t>& a, int fd, const std::string& p, int oflag, mode_t mode) {
    return a.has_value() ? ::posix_spawn_file_actions_addopen(&(*a), fd, p.c_str(), oflag, mode) : -1;
}
inline int posix_spawn_file_actions_adddup2(std::optional<posix_spawn_file_actions_t>& a, int f1, int f2) {
    return a.has_value() ? ::posix_spawn_file_actions_adddup2(&(*a), f1, f2) : -1;
}
inline int posix_spawn_file_actions_addclose(std::optional<posix_spawn_file_actions_t>& a, int fd) {
    return a.has_value() ? ::posix_spawn_file_actions_addclose(&(*a), fd) : -1;
}

// CoreVideo pixel buffer constants
#ifndef kCVPixelBufferPixelFormatTypeKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferPixelFormatTypeKey{"PixelFormatType"};
#endif
#ifndef kCVPixelBufferWidthKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferWidthKey{"Width"};
#endif
#ifndef kCVPixelBufferHeightKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferHeightKey{"Height"};
#endif
#ifndef kCVPixelBufferMetalCompatibilityKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferMetalCompatibilityKey{"MetalCompatibility"};
#endif
#ifndef kCVPixelBufferIOSurfacePropertiesKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferIOSurfacePropertiesKey{"IOSurfaceProperties"};
#endif
#ifndef kCVPixelBufferCGImageCompatibilityKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferCGImageCompatibilityKey{"CGImageCompatibility"};
#endif
#ifndef kCVPixelBufferCGBitmapContextCompatibilityKey
inline const ::ftlc_bridge::NSStringName kCVPixelBufferCGBitmapContextCompatibilityKey{"CGBitmapContextCompatibility"};
#endif
#ifndef kCVPixelFormatType_32BGRA
inline constexpr std::uint32_t kCVPixelFormatType_32BGRA = 0x42475241U;
#endif
#ifndef kCVPixelFormatType_32ARGB
inline constexpr std::uint32_t kCVPixelFormatType_32ARGB = 0x00000020U;
#endif

// Security Code Signing API (macOS Security.framework)
using SecCodeRef = void*;
using SecStaticCodeRef = void*;
#ifndef kSecCSSigningInformation
inline constexpr std::uint32_t kSecCSSigningInformation = 2;
#endif
#ifndef kSecCodeInfoTeamIdentifier
inline const ::ftlc_bridge::NSStringName kSecCodeInfoTeamIdentifier{"teamid"};
#endif
#ifndef kSecCodeInfoIdentifier
inline const ::ftlc_bridge::NSStringName kSecCodeInfoIdentifier{"identifier"};
#endif
#ifndef kSecCodeInfoFlags
inline const ::ftlc_bridge::NSStringName kSecCodeInfoFlags{"flags"};
#endif
template <typename _F, typename _O> inline std::int32_t SecCodeCopySelf(_F, _O&&) { return -1; }
template <typename _C, typename _F, typename _O> inline std::int32_t SecCodeCopyStaticCode(const _C&, _F, _O&&) { return -1; }
template <typename _C, typename _F, typename _O> inline std::int32_t SecCodeCopySigningInformation(const _C&, _F, _O&&) { return -1; }
template <typename _C, typename _F, typename _R> inline std::int32_t SecCodeCheckValidity(const _C&, _F, const _R&) { return -1; }
template <typename _C, typename _F, typename _R> inline std::int32_t SecStaticCodeCheckValidity(const _C&, _F, const _R&) { return -1; }
#ifndef kSecGuestAttributeAudit
inline const ::ftlc_bridge::NSStringName kSecGuestAttributeAudit{"audit"};
#endif
#ifndef kCTFontMatrixAttribute
inline const ::ftlc_bridge::NSStringName kCTFontMatrixAttribute{"NSCTFontMatrixAttribute"};
#endif
using CMTimeScale = std::int32_t;
namespace Foundation {
using ::exit;
using std::floor;
using std::ceil;
using std::round;
using std::trunc;
using std::pow;
using std::sqrt;
using std::log;
using std::log10;
using std::log2;
using std::fabs;
using std::sin;
using std::cos;
using std::tan;
using std::atan2;
using std::fmod;
}

// CoreLocation accuracy constants
#ifndef kCLLocationAccuracyBest
inline constexpr double kCLLocationAccuracyBest = -1.0;
#endif
#ifndef kCLLocationAccuracyBestForNavigation
inline constexpr double kCLLocationAccuracyBestForNavigation = -2.0;
#endif
#ifndef kCLLocationAccuracyNearestTenMeters
inline constexpr double kCLLocationAccuracyNearestTenMeters = 10.0;
#endif
#ifndef kCLLocationAccuracyHundredMeters
inline constexpr double kCLLocationAccuracyHundredMeters = 100.0;
#endif
#ifndef kCLLocationAccuracyKilometer
inline constexpr double kCLLocationAccuracyKilometer = 1000.0;
#endif
#ifndef kCLLocationAccuracyThreeKilometers
inline constexpr double kCLLocationAccuracyThreeKilometers = 3000.0;
#endif
#ifndef kCLLocationAccuracyReduced
inline constexpr double kCLLocationAccuracyReduced = 5000.0;
#endif

// POSIX / libproc nil-pointer overload
inline int proc_listallpids(std::nullopt_t, int buffersize) { (void)buffersize; return 0; }
inline bool operator==(const void* p, std::nullopt_t) { return p == nullptr; }
inline bool operator!=(const void* p, std::nullopt_t) { return p != nullptr; }
inline bool operator==(std::nullopt_t, const void* p) { return p == nullptr; }
inline bool operator!=(std::nullopt_t, const void* p) { return p != nullptr; }
inline ::ftlc_objc::SEL NSSelectorFromString(const ::swiftrt::Any&) { return nullptr; }
using ::operator==;
using ::operator!=;
using ::operator<;
using ::operator<=;
using ::operator>;
using ::operator>=;

// macOS AppleEvents C API (ApplicationServices / Carbon)
#ifndef FTLC_APPLE_EVENTS_DECLS
#define FTLC_APPLE_EVENTS_DECLS
using DescType = std::uint32_t;
using AEKeyword = std::uint32_t;
using AEEventClass = std::uint32_t;
using AEEventID = std::uint32_t;
using AEReturnID = std::int16_t;
using AETransactionID = std::int32_t;
using AESendMode = std::int32_t;
using AESendPriority = std::int16_t;
inline constexpr std::int16_t kAutoGenerateReturnID = -1;
inline constexpr std::int32_t kAnyTransactionID = 0;
inline constexpr std::uint32_t typeUTF8Text = 0x75746638U;
inline constexpr std::uint32_t typeSInt32 = 0x6c6f6e67U;
inline constexpr std::uint32_t typeWildCard = 0x2a2a2a2aU;
inline constexpr std::uint32_t typeApplicationBundleID = 0x62756e64U;
inline constexpr std::uint32_t keyErrorNumber = 0x6572726eU;
inline constexpr std::int32_t kAEWaitReply = 3;
inline constexpr std::int32_t kAENeverInteract = 0x00000010;
inline constexpr std::int16_t kAENormalPriority = 0;
inline constexpr std::int32_t kAEDefaultTimeout = -1;
template <typename... A> inline std::int32_t AEDisposeDesc(A&&...) { return 0; }
template <typename... A> inline std::int32_t AECreateDesc(A&&...) { return 0; }
template <typename... A> inline std::int32_t AECreateAppleEvent(A&&...) { return 0; }
template <typename... A> inline std::int32_t AEBuildAppleEvent(A&&...) { return 0; }
template <typename... A> inline std::int32_t AESendMessage(A&&...) { return -1; }
template <typename... A> inline std::int32_t AEGetParamDesc(A&&...) { return -1; }
template <typename... A> inline std::int32_t AEPutParamDesc(A&&...) { return 0; }
template <typename... A> inline std::int32_t AEPutParamPtr(A&&...) { return 0; }
template <typename... A> inline std::int64_t AEGetDescDataSize(A&&...) { return 0; }
template <typename... A> inline std::int32_t AEGetDescData(A&&...) { return 0; }
template <typename... A> inline std::int32_t AEDeterminePermissionToAutomateTarget(A&&...) { return -1; }
#endif

// Cocoa / Foundation error codes & CoreFoundation byte-swap / Carbon / Accessibility helpers
#ifndef NSFileNoSuchFileError
inline constexpr std::int64_t NSFileNoSuchFileError = 4;
#endif
#ifndef NSFileReadNoSuchFileError
inline constexpr std::int64_t NSFileReadNoSuchFileError = 260;
#endif
#ifndef NSFileReadNoPermissionError
inline constexpr std::int64_t NSFileReadNoPermissionError = 257;
#endif
#ifndef NSFileWriteNoPermissionError
inline constexpr std::int64_t NSFileWriteNoPermissionError = 513;
#endif
#ifndef NSFileWriteFileExistsError
inline constexpr std::int64_t NSFileWriteFileExistsError = 516;
#endif
#ifndef NSUserCancelledError
inline constexpr std::int64_t NSUserCancelledError = 3072;
#endif
#ifndef NSURLErrorCancelled
inline constexpr std::int64_t NSURLErrorCancelled = -999;
#endif
using ::swiftrt::autoreleasepool;
using ::swiftrt::assertionFailure;
inline std::uint16_t CFSwapInt16HostToBig(std::uint16_t x) { return __builtin_bswap16(x); }
inline std::uint32_t CFSwapInt32HostToBig(std::uint32_t x) { return __builtin_bswap32(x); }
inline std::uint64_t CFSwapInt64HostToBig(std::uint64_t x) { return __builtin_bswap64(x); }
inline std::uint16_t CFSwapInt16BigToHost(std::uint16_t x) { return __builtin_bswap16(x); }
inline std::uint32_t CFSwapInt32BigToHost(std::uint32_t x) { return __builtin_bswap32(x); }
inline std::uint64_t CFSwapInt64BigToHost(std::uint64_t x) { return __builtin_bswap64(x); }
inline const ::ftlc_bridge::NSStringName kTISNotifyEnabledKeyboardInputSourcesChanged{"com.apple.Carbon.TISNotifyEnabledKeyboardInputSourcesChanged"};
inline const ::ftlc_bridge::NSStringName kPasteboardTypeFileURLPromise{"com.apple.pasteboard.promised-file-url"};
template <typename... A> inline bool AXIsProcessTrustedWithOptions(A&&...) { return true; }
template <typename... A> inline std::int32_t LSRegisterURL(A&&...) { return 0; }
inline constexpr unsigned int kIOMainPortDefault = 0;
inline const ::ftlc_bridge::NSStringName kVTEncodeFrameOptionKey_ForceKeyFrame{"ForceKeyFrame"};
template <typename... A> inline std::int64_t CMSampleBufferGetNumSamples(A&&...) { return 0; }
template <typename... A> inline std::size_t CMBlockBufferGetDataLength(A&&...) { return 0; }
template <typename... A> inline std::int32_t AudioServicesCreateSystemSoundID(A&&...) { return 0; }
template <typename... A> inline void AudioServicesPlayAlertSound(A&&...) {}
template <typename... A> inline std::int32_t AudioServicesDisposeSystemSoundID(A&&...) { return 0; }
template <typename T> inline void free(const std::optional<::swiftrt::UnsafeMutablePointer<T>>& p) {
    if (p.has_value() && p->ptr) ::free(p->ptr);
}
namespace Yams {
inline ::swiftrt::Any load(const std::string&) { return {}; }
inline std::string dump(const ::swiftrt::Any&) { return ""; }
}  // namespace Yams
inline constexpr std::int32_t kCMBlockBufferNoErr = 0;
inline constexpr std::int32_t kCVReturnError = -6660;
inline constexpr std::uint32_t kSecCSCheckAllArchitectures = 1U;
inline constexpr std::uint32_t kSecCSRequirementInformation = 1U << 2;
template <typename... A> inline ::ftlc_objc::id SecCopyErrorMessageString(std::int32_t, A&&...) { return nullptr; }
template <typename... A> inline void* CGImageSourceCreateWithData(A&&...) { return nullptr; }
template <typename... A> inline ::ftlc_objc::id CGImageSourceCopyPropertiesAtIndex(A&&...) { return nullptr; }
template <typename... A> inline CGImage CGImageSourceCreateImageAtIndex(A&&...) { return CGImage(nullptr); }
template <typename... A> inline std::size_t CGImageSourceGetCount(A&&...) { return 0; }
inline const ::ftlc_bridge::NSStringName kCGImagePropertyPixelWidth{"PixelWidth"};
inline const ::ftlc_bridge::NSStringName kCGImagePropertyPixelHeight{"PixelHeight"};
inline const ::ftlc_bridge::NSStringName kCGImagePropertyOrientation{"Orientation"};
template <typename H = SHA256>
struct HKDF {
    template <typename... A> static SymmetricKey deriveKey(A&&...) { return SymmetricKey{}; }
};
struct CFRunLoopMode : ::ftlc_bridge::NSStringName {
    using NSStringName::NSStringName;
    inline static const ::ftlc_bridge::NSStringName defaultMode{"kCFRunLoopDefaultMode"};
    inline static const ::ftlc_bridge::NSStringName commonModes{"kCFRunLoopCommonModes"};
};
template <typename... A> inline void CFRunLoopPerformBlock(A&&...) {}
template <typename... A> inline void CFRunLoopWakeUp(A&&...) {}
extern "C" {
int backtrace(void**, int);
template <typename _T> requires (!__is_same(_T, void*)) inline int backtrace(_T* p, int n) { return ::backtrace(reinterpret_cast<void**>(p), n); }
char** backtrace_symbols(void* const*, int);
template <typename _T> requires (!__is_same(_T, void*) && !__is_same(_T, void* const)) inline char** backtrace_symbols(_T* p, int n) { return ::backtrace_symbols(reinterpret_cast<void* const*>(p), n); }
}
inline int timingsafe_bcmp(const void* a, const void* b, std::size_t n) {
    if (!a || !b) return (a == b) ? 0 : 1;
    const auto* pa = static_cast<const unsigned char*>(a);
    const auto* pb = static_cast<const unsigned char*>(b);
    unsigned char diff = 0;
    for (std::size_t i = 0; i < n; ++i) diff |= static_cast<unsigned char>(pa[i] ^ pb[i]);
    return diff != 0;
}
inline int fputs(const std::string& s, FILE* f) { return ::fputs(s.c_str(), f); }
struct SystemRandomNumberGenerator {
    std::uint64_t next() {
        static std::uint64_t s = 0x9e3779b97f4a7c15ULL;
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return s * 0x2545F4914F6CDD1DULL;
    }
};
template <typename... A> inline void* SecTaskCreateFromSelf(A&&...) { return nullptr; }
inline constexpr std::uint32_t kSecCSCheckNestedCode = 1U << 3;
inline constexpr std::uint32_t kSecCSDynamicInformation = 1U << 4;
template <typename... A> inline std::int32_t AEGetParamPtr(A&&...) { return -1; }
template <typename... A> inline void* IOServiceMatching(A&&...) { return nullptr; }
template <typename... A> inline std::int32_t CVPixelBufferPoolCreatePixelBuffer(A&&...) { return 0; }
template <typename... A> inline std::int32_t CVPixelBufferPoolCreate(A&&...) { return 0; }
struct CMSampleTimingInfo {
    CMTime duration{};
    CMTime presentationTimeStamp{};
    CMTime decodeTimeStamp{};
    CMSampleTimingInfo() = default;
    CMSampleTimingInfo(CMTime d, CMTime p, CMTime dt) : duration(d), presentationTimeStamp(p), decodeTimeStamp(dt) {}
    static const CMSampleTimingInfo invalid;
};
inline const CMSampleTimingInfo CMSampleTimingInfo::invalid{};
struct ASCredentialUpdater : ::ftlc_bridge::ObjCObject {
    using ObjCObject::ObjCObject;
    template <typename... _A> ASCredentialUpdater(const _A&...) : ObjCObject(nullptr) {}
    template <typename... _A> void reportUnknownPublicKeyCredential(const _A&...) const {}
    template <typename... _A> void reportAllAcceptedPublicKeyCredentials(const _A&...) const {}
    template <typename... _A> void reportUpdatedUserDetails(const _A&...) const {}
};
struct WKError : ::swiftrt::AnyError {
    enum Code : std::int64_t { unknown = 1, webContentProcessTerminated = 2, webViewInvalidated = 3, javaScriptExceptionOccurred = 4, javaScriptResultTypeIsUnsupported = 5, contentRuleListStoreCompileFailed = 6, contentRuleListStoreLookUpFailed = 7, contentRuleListStoreRemoveFailed = 8, contentRuleListStoreVersionMismatch = 9, attributedStringContentFailedToLoad = 10, attributedStringContentLoadTimedOut = 11 };
    Code code = unknown;
    WKError() = default;
    WKError(const ::swiftrt::Any&) {}
};
inline const ::ftlc_bridge::NSStringName kCMSampleAttachmentKey_DisplayImmediately{"DisplayImmediately"};
#ifndef kSecUseAuthenticationContext
inline const ::ftlc_bridge::NSStringName kSecUseAuthenticationContext{"u_AuthCtx"};
#endif
#ifndef kSecAttrAccessibleWhenPasscodeSetThisDeviceOnly
inline const ::ftlc_bridge::NSStringName kSecAttrAccessibleWhenPasscodeSetThisDeviceOnly{"akpu"};
#endif
#ifndef kSecAttrAccessControl
inline const ::ftlc_bridge::NSStringName kSecAttrAccessControl{"accc"};
#endif
template <typename _T, typename _F> inline decltype(auto) withTransaction(const _T&, _F&& f) { return f(); }
template <typename... A> inline std::int32_t CMBlockBufferCopyDataBytes(A&&...) { return 0; }
template <typename... A> inline std::int32_t CMBlockBufferReplaceDataBytes(A&&...) { return 0; }
template <typename... A> inline std::int32_t CMVideoFormatDescriptionCreateFromHEVCParameterSets(A&&...) { return 0; }
template <typename... A> inline void* SecTaskCopyValueForEntitlement(A&&...) { return nullptr; }
template <typename... A> inline std::int32_t SecCodeCopyGuestWithAttributes(A&&...) { return -1; }
inline std::uint64_t SecTrustGetTypeID() { return 100; }
template <typename... A> inline void* SecTrustCopyCertificateChain(A&&...) { return nullptr; }
inline constexpr std::int32_t errSSLXCertChainInvalid = -9807;
template <typename... A> inline void* CTFontCreateWithName(A&&...) { return nullptr; }
template <typename... A> inline void* CTFontManagerCopyAvailableFontFamilyNames(A&&...) { return nullptr; }
template <typename... A> inline std::uint32_t IOServiceGetMatchingService(A&&...) { return 0; }
template <typename... A> inline bool class_conformsToProtocol(A&&...) { return false; }
inline const ::ftlc_bridge::NSStringName kCFNetworkProxiesHTTPSEnable{"HTTPSEnable"};
inline const ::ftlc_bridge::NSStringName kCMMetadataBaseDataType_RawData{"com.apple.metadata.datatype.raw-data"};
#ifndef NSURLErrorResourceUnavailable
inline constexpr std::int64_t NSURLErrorResourceUnavailable = -1008;
#endif
#ifndef NSURLErrorNotConnectedToInternet
inline constexpr std::int64_t NSURLErrorNotConnectedToInternet = -1009;
#endif
#ifndef NSURLErrorCannotFindHost
inline constexpr std::int64_t NSURLErrorCannotFindHost = -1003;
#endif
inline constexpr std::int32_t errSSLUnknownRootCert = -9812;
inline constexpr std::uint32_t kAEOpenApplication = 0x6f617070U;
inline const ::ftlc_bridge::NSStringName kCFNetworkProxiesHTTPSProxy{"HTTPSProxy"};
inline const ::ftlc_bridge::NSStringName kCFNetworkProxiesHTTPSPort{"HTTPSPort"};
#ifndef NSURLErrorCannotConnectToHost
inline constexpr std::int64_t NSURLErrorCannotConnectToHost = -1004;
#endif
#ifndef NSURLErrorNetworkConnectionLost
inline constexpr std::int64_t NSURLErrorNetworkConnectionLost = -1005;
#endif
#ifndef NSURLErrorDNSLookupFailed
inline constexpr std::int64_t NSURLErrorDNSLookupFailed = -1006;
#endif
#ifndef NSURLErrorHTTPTooManyRedirects
inline constexpr std::int64_t NSURLErrorHTTPTooManyRedirects = -1007;
#endif
#ifndef NSURLErrorFileDoesNotExist
inline constexpr std::int64_t NSURLErrorFileDoesNotExist = -1100;
#endif
#ifndef NSURLErrorSecureConnectionFailed
inline constexpr std::int64_t NSURLErrorSecureConnectionFailed = -1200;
#endif
#ifndef NSURLErrorServerCertificateUntrusted
inline constexpr std::int64_t NSURLErrorServerCertificateUntrusted = -1202;
#endif
#ifndef NSURLErrorFailingURLPeerTrustErrorKey
inline const ::ftlc_bridge::NSStringName NSURLErrorFailingURLPeerTrustErrorKey{"NSURLErrorFailingURLPeerTrustErrorKey"};
#endif
inline constexpr std::int32_t errSSLNoRootCert = -9813;
inline constexpr std::int32_t errSSLBadCert = -9808;
inline constexpr std::int32_t errSSLCertExpired = -9814;
inline constexpr std::int32_t errSSLCertNotYetValid = -9815;
inline constexpr std::int32_t errSSLHostNameMismatch = -9843;
template <typename... A> inline void* CFAttributedStringCreate(A&&...) { return nullptr; }
template <typename... A> inline std::int32_t IOObjectRelease(A&&...) { return 0; }
template <typename... A> inline void* IORegistryEntryCreateCFProperty(A&&...) { return nullptr; }
template <typename... A> inline void CTFontManagerRegisterFontDescriptors(A&&...) {}
#ifndef UNNotificationDefaultActionIdentifier
inline const std::string UNNotificationDefaultActionIdentifier{"com.apple.UNNotificationDefaultActionIdentifier"};
#endif
#ifndef UNNotificationDismissActionIdentifier
inline const std::string UNNotificationDismissActionIdentifier{"com.apple.UNNotificationDismissActionIdentifier"};
#endif
#ifndef CSSearchableItemActionType
inline const std::string CSSearchableItemActionType{"com.apple.corespotlightitem"};
#endif
#ifndef CSSearchableItemActivityIdentifier
inline const std::string CSSearchableItemActivityIdentifier{"kCSSearchableItemActivityIdentifier"};
#endif
#ifndef CNContactSocialProfilesKey
inline const ::ftlc_bridge::NSStringName CNContactSocialProfilesKey{"socialProfiles"};
inline const ::ftlc_bridge::NSStringName CNContactInstantMessageAddressesKey{"instantMessageAddresses"};
inline const ::ftlc_bridge::NSStringName CNContactRelationsKey{"contactRelations"};
inline const ::ftlc_bridge::NSStringName CNContactImageDataKey{"imageData"};
inline const ::ftlc_bridge::NSStringName CNContactThumbnailImageDataKey{"thumbnailImageData"};
inline const ::ftlc_bridge::NSStringName CNContactImageDataAvailableKey{"imageDataAvailable"};
#endif
#ifndef FTLC_UT_UIAccessibility
struct WidgetCenter {
    static WidgetCenter shared() { return {}; }
    template <typename... _A> void reloadAllTimelines(const _A&...) const {}
    template <typename... _A> void reloadTimelines(const _A&...) const {}
    template <typename... _A> void getCurrentConfigurations(const _A&...) const {}
};
struct UIAccessibility {
    struct Notification {
        std::uint32_t rawValue = 0;
        constexpr Notification(std::uint32_t v = 0) : rawValue(v) {}
        inline static constexpr std::uint32_t screenChanged = 1000, layoutChanged = 1001, announcement = 1008, pageScrolled = 1009, pauseAssistiveTechnology = 1010, resumeAssistiveTechnology = 1011;
    };
    inline static bool isVoiceOverRunning = false;
    inline static bool isReduceMotionEnabled = false;
    inline static bool isReduceTransparencyEnabled = false;
    inline static bool isBoldTextEnabled = false;
    inline static bool isAssistiveTouchRunning = false;
    inline static const std::string reduceTransparencyStatusDidChangeNotification = "UIAccessibilityReduceTransparencyStatusDidChange";
    inline static const ::ftlc_bridge::NSStringName reduceMotionStatusDidChangeNotification{"UIAccessibilityReduceMotionStatusDidChangeNotification"};
    inline static const ::ftlc_bridge::NSStringName voiceOverStatusDidChangeNotification{"UIAccessibilityVoiceOverStatusDidChangeNotification"};
    inline static const ::ftlc_bridge::NSStringName darkerSystemColorsStatusDidChangeNotification{"UIAccessibilityDarkerSystemColorsStatusDidChangeNotification"};
    inline static const ::ftlc_bridge::NSStringName elementFocusedNotification{"UIAccessibilityElementFocusedNotification"};
    inline static const ::ftlc_bridge::NSStringName focusedElementUserInfoKey{"UIAccessibilityFocusedElementKey"};
    inline static bool isSwitchControlRunning = false;
    inline static bool isDarkerSystemColorsEnabled = false;
    inline static bool isSpeakSelectionEnabled = false;
    inline static bool isSpeakScreenEnabled = false;
    inline static bool isInvertColorsEnabled = false;
    inline static bool isClosedCaptioningEnabled = false;
    inline static bool isGuidedAccessEnabled = false;
    template <typename... A> static CGRect convertToScreenCoordinates(CGRect r, A&&...) { return r; }
    template <typename... A> static void post(A&&...) {}
    inline static bool prefersCrossFadeTransitions = false;
    template <typename... _A> static void post(const _A&...) {}
};
#endif
