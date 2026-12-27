#pragma once

#include "../ftlc_bind.hpp"
#include "CoreFoundation.hpp"
#include "CoreGraphics.hpp"

#include <cstddef>
#include <cstdint>

using CTFontRef = const void*;
using CTFontOrientation = std::uint32_t;

inline constexpr CTFontOrientation kCTFontOrientationDefault = 0U;
inline constexpr CTFontOrientation kCTFontOrientationHorizontal = 1U;
inline constexpr CTFontOrientation kCTFontOrientationVertical = 2U;

FTLC_FW_FN(CTFontCreateWithName,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontCreateWithName",
           CTFontRef, CFStringRef, CGFloat, const void*)
FTLC_FW_FN(CTFontGetGlyphWithName,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetGlyphWithName",
           CGGlyph, CTFontRef, CFStringRef)
FTLC_FW_FN(CTFontGetAdvancesForGlyphs,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetAdvancesForGlyphs",
           double, CTFontRef, CTFontOrientation, const CGGlyph*, void*, CFIndex)
FTLC_FW_FN(CTFontGetAscent,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetAscent",
           CGFloat, CTFontRef)
FTLC_FW_FN(CTFontGetDescent,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetDescent",
           CGFloat, CTFontRef)
FTLC_FW_FN(CTFontGetLeading,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetLeading",
           CGFloat, CTFontRef)
FTLC_FW_FN(CTFontGetGlyphsForCharacters,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetGlyphsForCharacters",
           bool, CTFontRef, const UniChar*, CGGlyph*, CFIndex)
FTLC_FW_FN(CTFontDrawGlyphs,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontDrawGlyphs",
           void, CTFontRef, const CGGlyph*, const CGPoint*, std::size_t, CGContextRef)
