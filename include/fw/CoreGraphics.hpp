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

#ifndef FTLC_FW_COCOA_HPP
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
#ifdef __cplusplus
    using _is_cg_rect = void;
    CGRect integral() const {
        CGFloat x0 = std::floor(origin.x), y0 = std::floor(origin.y);
        CGFloat x1 = std::ceil(origin.x + size.width), y1 = std::ceil(origin.y + size.height);
        return CGRect{CGPoint{x0, y0}, CGSize{x1 - x0, y1 - y0}};
    }
#endif
};
#endif

struct CGAffineTransform {
    CGFloat a, b, c, d, tx, ty;
#ifdef __cplusplus
    static const CGAffineTransform identity;
    bool isIdentity() const { return a == 1 && b == 0 && c == 0 && d == 1 && tx == 0 && ty == 0; }
    CGAffineTransform translatedBy(CGFloat x, CGFloat y) const {
        return CGAffineTransform{a, b, c, d, a * x + c * y + tx, b * x + d * y + ty};
    }
    CGAffineTransform scaledBy(CGFloat sx, CGFloat sy) const {
        return CGAffineTransform{a * sx, b * sx, c * sy, d * sy, tx, ty};
    }
    CGAffineTransform rotated(CGFloat angle) const {
        CGFloat cs = std::cos(angle), sn = std::sin(angle);
        return CGAffineTransform{a * cs + c * sn, b * cs + d * sn, c * cs - a * sn, d * cs - b * sn, tx, ty};
    }
    CGAffineTransform concatenating(const CGAffineTransform& t2) const {
        return CGAffineTransform{
            a * t2.a + b * t2.c, a * t2.b + b * t2.d,
            c * t2.a + d * t2.c, c * t2.b + d * t2.d,
            tx * t2.a + ty * t2.c + t2.tx, tx * t2.b + ty * t2.d + t2.ty
        };
    }
    CGAffineTransform inverted() const {
        CGFloat det = a * d - b * c;
        if (det == 0) return *this;
        CGFloat inv = 1.0 / det;
        return CGAffineTransform{d * inv, -b * inv, -c * inv, a * inv, (c * ty - d * tx) * inv, (b * tx - a * ty) * inv};
    }
    CGFloat horizontalScale() const { return std::sqrt(a * a + c * c); }
    bool operator==(const CGAffineTransform& o) const {
        return a == o.a && b == o.b && c == o.c && d == o.d && tx == o.tx && ty == o.ty;
    }
    bool operator!=(const CGAffineTransform& o) const { return !(*this == o); }
#endif
};
#ifdef __cplusplus
inline const CGAffineTransform CGAffineTransform::identity{1, 0, 0, 1, 0, 0};
#endif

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
