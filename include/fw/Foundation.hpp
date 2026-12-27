#pragma once

#include "../ftlc_objc.hpp"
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
#define NS_OPTIONS(_type, _name) enum _name : _type _name; enum _name : _type
#endif
using dispatch_once_t = long;
template <typename F>
inline void dispatch_once(dispatch_once_t* pred, F&& block) {
    if (pred && *pred == 0) {
        *pred = 1;
        block();
    }
}

using BOOL = bool;
using NSInteger = long;
using NSUInteger = unsigned long;
using CGFloat = double;
using id = ::ftlc_objc::id;
using Class = ::ftlc_objc::Class;
using SEL = ::ftlc_objc::SEL;

// Foundation ObjC class pointers map cleanly to void* (matching ::ftlc_objc::id).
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

struct NSRange {
    NSUInteger location;
    NSUInteger length;
};

inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) {
    return NSRange{loc, len};
}
