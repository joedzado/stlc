// Generates font_data.cpp: two monospaced bitmap faces (4-bit coverage, ASCII 32..126) rendered once with CoreText.
// Pure FTLC C++ port of mkfont.mm via ftlc-bind.
#include "ftlc_bind.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using CFTypeRef = const void*;
using CFStringRef = const void*;
using CFAllocatorRef = const void*;
using CTFontRef = const void*;
using CGColorSpaceRef = void*;
using CGContextRef = void*;
using CGGlyph = std::uint16_t;
using UniChar = std::uint16_t;
using CGFloat = double;

struct CGPoint {
    CGFloat x;
    CGFloat y;
};

constexpr std::uint32_t kCFStringEncodingUTF8 = 0x08000100U;
constexpr std::uint32_t kCTFontOrientationDefault = 0U;
constexpr std::uint32_t kCGImageAlphaNone = 0U;

// CoreFoundation
FTLC_FW_FN(CFStringCreateWithCString,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFStringCreateWithCString",
           CFStringRef, CFAllocatorRef, const char*, std::uint32_t)
FTLC_FW_FN(CFRelease,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFRelease",
           void, CFTypeRef)

// CoreText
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
           double, CTFontRef, std::uint32_t, const CGGlyph*, void*, std::ptrdiff_t)
FTLC_FW_FN(CTFontGetAscent,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetAscent",
           CGFloat, CTFontRef)
FTLC_FW_FN(CTFontGetDescent,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetDescent",
           CGFloat, CTFontRef)
FTLC_FW_FN(CTFontGetGlyphsForCharacters,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontGetGlyphsForCharacters",
           bool, CTFontRef, const UniChar*, CGGlyph*, std::ptrdiff_t)
FTLC_FW_FN(CTFontDrawGlyphs,
           "/System/Library/Frameworks/CoreText.framework/CoreText",
           "_CTFontDrawGlyphs",
           void, CTFontRef, const CGGlyph*, const CGPoint*, std::size_t, CGContextRef)

// CoreGraphics
FTLC_FW_FN(CGColorSpaceCreateDeviceGray,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGColorSpaceCreateDeviceGray",
           CGColorSpaceRef)
FTLC_FW_FN(CGColorSpaceRelease,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGColorSpaceRelease",
           void, CGColorSpaceRef)
FTLC_FW_STUB(CGBitmapContextCreate,
             "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
             "_CGBitmapContextCreate",
             CGContextRef, void*, std::size_t, std::size_t, std::size_t, std::size_t, CGColorSpaceRef, std::uint32_t)
FTLC_FW_FN(CGContextSetGrayFillColor,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextSetGrayFillColor",
           void, CGContextRef, CGFloat, CGFloat)
FTLC_FW_FN(CGContextRelease,
           "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
           "_CGContextRelease",
           void, CGContextRef)

inline CFStringRef cfstr(const char* s) {
    return CFStringCreateWithCString(nullptr, s, kCFStringEncodingUTF8);
}

void emit(const char* name, double size) {
    CFStringRef font_name = cfstr("Menlo-Bold");
    CFStringRef m_name = cfstr("M");
    CTFontRef font = CTFontCreateWithName(font_name, size, nullptr);
    CGGlyph m_glyph = CTFontGetGlyphWithName(font, m_name);
    CFRelease(m_name);
    CFRelease(font_name);
    const int cell_w = static_cast<int>(std::ceil(CTFontGetAdvancesForGlyphs(font, kCTFontOrientationDefault, &m_glyph, nullptr, 1))) + 1;
    const int ascent = static_cast<int>(std::ceil(CTFontGetAscent(font)));
    const int cell_h = ascent + static_cast<int>(std::ceil(CTFontGetDescent(font))) + 1;
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    std::vector<unsigned char> bytes;
    for (int c = 32; c < 127; ++c) {
        std::vector<unsigned char> px(static_cast<std::size_t>(cell_w) * cell_h, 0);
        CGContextRef ctx = CGBitmapContextCreate(px.data(), cell_w, cell_h, 8, cell_w, gray, kCGImageAlphaNone);
        CGContextSetGrayFillColor(ctx, 1, 1);
        UniChar ch = static_cast<UniChar>(c);
        CGGlyph glyph = 0;
        CTFontGetGlyphsForCharacters(font, &ch, &glyph, 1);
        CGPoint pos{0.5, static_cast<double>(cell_h - ascent) - 0.5};  // CoreGraphics origin is bottom left
        CTFontDrawGlyphs(font, &glyph, &pos, 1, ctx);
        CGContextRelease(ctx);
        // Rows top to bottom (the bitmap context is stored top row first), two 4-bit pixels per byte.
        for (std::size_t i = 0; i < px.size(); i += 2) {
            const unsigned a = px[i] >> 4, b = i + 1 < px.size() ? px[i + 1] >> 4 : 0;
            bytes.push_back(static_cast<unsigned char>(a << 4 | b));
        }
    }
    std::printf("static const unsigned char %s_data[] = {", name);
    for (std::size_t i = 0; i < bytes.size(); ++i) std::printf("%s%u,", i % 24 == 0 ? "\n" : "", bytes[i]);
    std::printf("\n};\nconst Face %s{%d, %d, %d, %s_data};\n\n", name, cell_w, cell_h, ascent, name);
    CGColorSpaceRelease(gray);
    CFRelease(font);
}

}  // namespace

int main() {
    std::printf("// Generated by tools/mkfont.mm (Menlo Bold, rendered with CoreText). Do not edit.\n#include \"font.hpp\"\n\nnamespace font {\n\n");
    emit("small", 15);
    emit("large", 26);
    std::printf("}  // namespace font\n");
}
