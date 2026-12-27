#pragma once

#include "../ftlc_bind.hpp"

#include <cstddef>
#include <cstdint>

using CFTypeRef = const void*;
using CFStringRef = const void*;
using CFAllocatorRef = const void*;
using CFURLRef = const void*;
using CFDictionaryRef = const void*;
using CFArrayRef = const void*;
using CFDataRef = const void*;
using CFNumberRef = const void*;
using CFErrorRef = void*;
using CFIndex = std::ptrdiff_t;
using CFOptionFlags = unsigned long;
using CFStringEncoding = std::uint32_t;
using Boolean = unsigned char;
using UniChar = std::uint16_t;

inline constexpr CFStringEncoding kCFStringEncodingUTF8 = 0x08000100U;
inline constexpr CFAllocatorRef kCFAllocatorDefault = nullptr;

FTLC_FW_FN(CFStringCreateWithCString,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFStringCreateWithCString",
           CFStringRef, CFAllocatorRef, const char*, CFStringEncoding)
FTLC_FW_FN(CFRelease,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFRelease",
           void, CFTypeRef)
FTLC_FW_FN(CFRetain,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFRetain",
           CFTypeRef, CFTypeRef)
FTLC_FW_FN(CFGetRetainCount,
           "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
           "_CFGetRetainCount",
           CFIndex, CFTypeRef)
