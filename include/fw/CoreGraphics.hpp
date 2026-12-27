#pragma once

#include "../ftlc_bind.hpp"
#include "CoreFoundation.hpp"

#include <cstddef>
#include <cstdint>

using CGFloat = double;
using CGGlyph = std::uint16_t;
using CGColorSpaceRef = void*;
using CGContextRef = void*;
using CGImageRef = void*;
using CGDataProviderRef = void*;
using CGColorRef = void*;
using CGPathRef = const void*;
using CGMutablePathRef = void*;
using CGFontRef = void*;
using CGBitmapInfo = std::uint32_t;
using CGImageAlphaInfo = std::uint32_t;
using CGInterpolationQuality = int;

struct CGPoint {
    CGFloat x;
    CGFloat y;
};

struct CGSize {
    CGFloat width;
    CGFloat height;
};

struct CGRect {
    CGPoint origin;
    CGSize size;
};

struct CGAffineTransform {
    CGFloat a, b, c, d, tx, ty;
};

inline CGPoint CGPointMake(CGFloat x, CGFloat y) {
    return CGPoint{x, y};
}

inline CGSize CGSizeMake(CGFloat w, CGFloat h) {
    return CGSize{w, h};
}

inline CGRect CGRectMake(CGFloat x, CGFloat y, CGFloat w, CGFloat h) {
    return CGRect{CGPoint{x, y}, CGSize{w, h}};
}

inline constexpr std::uint32_t kCGImageAlphaNone = 0U;
inline constexpr std::uint32_t kCGImageAlphaPremultipliedLast = 1U;
inline constexpr std::uint32_t kCGImageAlphaPremultipliedFirst = 2U;
inline constexpr std::uint32_t kCGImageAlphaLast = 3U;
inline constexpr std::uint32_t kCGImageAlphaFirst = 4U;
inline constexpr std::uint32_t kCGImageAlphaNoneSkipLast = 5U;
inline constexpr std::uint32_t kCGImageAlphaNoneSkipFirst = 6U;
inline constexpr std::uint32_t kCGImageAlphaOnly = 7U;

inline constexpr std::uint32_t kCGBitmapAlphaInfoMask = 0x1FU;
inline constexpr std::uint32_t kCGBitmapFloatComponents = (1U << 8);
inline constexpr std::uint32_t kCGBitmapByteOrderMask = 0x7000U;
inline constexpr std::uint32_t kCGBitmapByteOrderDefault = (0U << 12);
inline constexpr std::uint32_t kCGBitmapByteOrder16Little = (1U << 12);
inline constexpr std::uint32_t kCGBitmapByteOrder32Little = (2U << 12);
inline constexpr std::uint32_t kCGBitmapByteOrder16Big = (3U << 12);
inline constexpr std::uint32_t kCGBitmapByteOrder32Big = (4U << 12);

inline constexpr CGInterpolationQuality kCGInterpolationDefault = 0;
inline constexpr CGInterpolationQuality kCGInterpolationNone = 1;
inline constexpr CGInterpolationQuality kCGInterpolationLow = 2;
inline constexpr CGInterpolationQuality kCGInterpolationMedium = 4;
inline constexpr CGInterpolationQuality kCGInterpolationHigh = 3;

FTLC_FW_FN(CGColorSpaceCreateDeviceGray,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGColorSpaceCreateDeviceGray",
           CGColorSpaceRef)
FTLC_FW_FN(CGColorSpaceCreateDeviceRGB,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGColorSpaceCreateDeviceRGB",
           CGColorSpaceRef)
FTLC_FW_FN(CGColorSpaceRelease,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGColorSpaceRelease",
           void, CGColorSpaceRef)
FTLC_FW_STUB(CGBitmapContextCreate,
             "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
             "_CGBitmapContextCreate",
             CGContextRef, void*, std::size_t, std::size_t, std::size_t, std::size_t, CGColorSpaceRef, std::uint32_t)
FTLC_FW_FN(CGBitmapContextCreateImage,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGBitmapContextCreateImage",
           CGImageRef, CGContextRef)
FTLC_FW_FN(CGContextSetGrayFillColor,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextSetGrayFillColor",
           void, CGContextRef, CGFloat, CGFloat)
FTLC_FW_FN(CGContextSetRGBFillColor,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextSetRGBFillColor",
           void, CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat)
FTLC_FW_FN(CGContextSetInterpolationQuality,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextSetInterpolationQuality",
           void, CGContextRef, CGInterpolationQuality)
FTLC_FW_STUB(CGContextDrawImage,
             "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
             "_CGContextDrawImage",
             void, CGContextRef, CGRect, CGImageRef)
FTLC_FW_FN(CGContextRelease,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextRelease",
           void, CGContextRef)
FTLC_FW_FN(CGContextRetain,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextRetain",
           CGContextRef, CGContextRef)
FTLC_FW_FN(CGContextSaveGState,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextSaveGState",
           void, CGContextRef)
FTLC_FW_FN(CGContextRestoreGState,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextRestoreGState",
           void, CGContextRef)
FTLC_FW_FN(CGImageRelease,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGImageRelease",
           void, CGImageRef)
FTLC_FW_FN(CGImageRetain,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGImageRetain",
           CGImageRef, CGImageRef)
FTLC_FW_FN(CGImageGetWidth,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGImageGetWidth",
           std::size_t, CGImageRef)
FTLC_FW_FN(CGImageGetHeight,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGImageGetHeight",
           std::size_t, CGImageRef)
FTLC_FW_STUB(CGImageCreateWithImageInRect,
             "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
             "_CGImageCreateWithImageInRect",
             CGImageRef, CGImageRef, CGRect)
