#pragma once

#include "ftlc_objc.hpp"
#include "CoreFoundation.hpp"

#include <cstddef>
#include <cstdint>

#ifndef NS_ASSUME_NONNULL_BEGIN
#define NS_ASSUME_NONNULL_BEGIN
#define NS_ASSUME_NONNULL_END
#endif
#ifndef NS_ENUM
#define NS_ENUM(_type, _name) enum _name : _type _name; enum _name : _type
#endif
#ifndef NS_OPTIONS
#define NS_OPTIONS(_type, _name) _type _name; enum : _type
#endif
using dispatch_once_t = long;
template <typename F>
inline void dispatch_once(dispatch_once_t* pred, F&& block) {
    if (pred && *pred == 0) {
        *pred = 1;
        block();
    }
}

using BOOL = char;
using NSInteger = long;
using NSUInteger = unsigned long;
using CGFloat = double;
using id = ::ftlc_objc::id;
using Class = ::ftlc_objc::Class;
using SEL = ::ftlc_objc::SEL;

// Foundation ObjC class pointers map cleanly to void* (matching ::ftlc_objc::id).
#ifndef FTLC_SWIFT_OBJC_CLASSES
using NSObject = void;
using NSString = void;
using NSMutableString = void;
using NSURL = void;
using NSDictionary = void;
using NSMutableDictionary = void;
using NSArray = void;
using NSMutableArray = void;
using NSNumber = void;
using NSEnumerator = void;
using NSData = void;
using NSMutableData = void;
using NSDate = void;
using NSError = void;
using NSBundle = void;
using NSFileManager = void;
using NSProcessInfo = void;
using NSRunLoop = void;
using NSTimer = void;
using NSNotification = void;
using NSNotificationCenter = void;
using NSThread = void;
using NSValue = void;
using NSNull = void;
using NSSet = void;
using NSMutableSet = void;
using NSIndexSet = void;
using NSCharacterSet = void;
using NSLocale = void;
using NSCalendar = void;
using NSDateFormatter = void;
using NSJSONSerialization = void;
using NSURLSession = void;
using NSURLRequest = void;
using NSMutableURLRequest = void;
using NSURLResponse = void;
using NSHTTPURLResponse = void;
using NSUserDefaults = void;
using NSAutoreleasePool = void;
using NSException = void;
using NSLock = void;
using NSRecursiveLock = void;
using NSCondition = void;
using NSOperation = void;
using NSOperationQueue = void;
using NSAttributedString = void;
using NSMutableAttributedString = void;
using NSRegularExpression = void;
using NSUUID = void;
#endif

struct NSRange {
    NSUInteger location;
    NSUInteger length;
#ifdef __cplusplus
    static constexpr NSRange make() { return NSRange{0, 0}; }
    static constexpr NSRange make(NSUInteger loc, NSUInteger len) { return NSRange{loc, len}; }
    template <typename _R> requires (!std::is_same_v<std::decay_t<_R>, NSRange> && requires(_R r) { r.location; r.length; })
    static constexpr NSRange make(const _R& r) {
        return NSRange{static_cast<NSUInteger>(r.location), static_cast<NSUInteger>(r.length)};
    }
    template <typename _R> requires requires(_R r) { r.lowerBound; r.upperBound; }
    static constexpr NSRange make(const _R& r) {
        return NSRange{static_cast<NSUInteger>(r.lowerBound),
                       r.upperBound > r.lowerBound ? static_cast<NSUInteger>(r.upperBound - r.lowerBound) : 0};
    }
    template <typename _R, typename _S> requires requires(_R r) { r.lowerBound; r.upperBound; }
    static constexpr NSRange make(const _R& r, const _S&) {
        return NSRange{static_cast<NSUInteger>(r.lowerBound),
                       r.upperBound > r.lowerBound ? static_cast<NSUInteger>(r.upperBound - r.lowerBound) : 0};
    }
    template <typename _R, typename _S> requires (!std::is_arithmetic_v<std::decay_t<_R>> && !requires(_R r) { r.lowerBound; r.upperBound; })
    static constexpr NSRange make(const _R&, const _S&) {
        return NSRange{0, 0};
    }
    static constexpr NSRange make(const NSRange& r) { return r; }
    constexpr NSUInteger lowerBound() const { return location; }
    constexpr NSUInteger upperBound() const { return location + length; }
    constexpr bool contains(NSUInteger x) const { return x >= location && x < location + length; }
    constexpr std::optional<NSRange> intersection(const NSRange& o) const {
        NSUInteger lo = location > o.location ? location : o.location;
        NSUInteger hi1 = location + length;
        NSUInteger hi2 = o.location + o.length;
        NSUInteger hi = hi1 < hi2 ? hi1 : hi2;
        if (hi < lo) return std::nullopt;
        return NSRange{lo, hi - lo};
    }
    constexpr NSRange union_(const NSRange& o) const {
        NSUInteger lo = location < o.location ? location : o.location;
        NSUInteger hi1 = location + length;
        NSUInteger hi2 = o.location + o.length;
        NSUInteger hi = hi1 > hi2 ? hi1 : hi2;
        return NSRange{lo, hi - lo};
    }
    constexpr bool operator==(const NSRange& o) const { return location == o.location && length == o.length; }
    constexpr bool operator!=(const NSRange& o) const { return !(*this == o); }
#endif
};

inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) {
    return NSRange{loc, len};
}
