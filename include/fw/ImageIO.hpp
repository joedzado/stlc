#pragma once

#include "../ftlc_bind.hpp"
#include "CoreFoundation.hpp"
#include "CoreGraphics.hpp"

#include <cstddef>
#include <cstdint>

using CGImageSourceRef = void*;
using CGImageDestinationRef = void*;

FTLC_FW_FN(CGImageSourceCreateWithURL,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageSourceCreateWithURL",
           CGImageSourceRef, CFURLRef, CFDictionaryRef)
FTLC_FW_FN(CGImageSourceCreateWithData,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageSourceCreateWithData",
           CGImageSourceRef, CFDataRef, CFDictionaryRef)
FTLC_FW_FN(CGImageSourceCreateImageAtIndex,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageSourceCreateImageAtIndex",
           CGImageRef, CGImageSourceRef, std::size_t, CFDictionaryRef)
FTLC_FW_FN(CGImageSourceGetCount,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageSourceGetCount",
           std::size_t, CGImageSourceRef)

FTLC_FW_FN(CGImageDestinationCreateWithURL,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageDestinationCreateWithURL",
           CGImageDestinationRef, CFURLRef, CFStringRef, std::size_t, CFDictionaryRef)
FTLC_FW_FN(CGImageDestinationAddImage,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageDestinationAddImage",
           void, CGImageDestinationRef, CGImageRef, CFDictionaryRef)
FTLC_FW_FN(CGImageDestinationFinalize,
           "/System/Library/Frameworks/ImageIO.framework/ImageIO",
           "_CGImageDestinationFinalize",
           bool, CGImageDestinationRef)

namespace ftlc_fw_imageio {
FTLC_FW_DATA(kCGImageSourceShouldCacheImmediately_ref,
             "/System/Library/Frameworks/ImageIO.framework/ImageIO",
             "_kCGImageSourceShouldCacheImmediately",
             CFStringRef)
FTLC_FW_DATA(kCGImageSourceShouldCache_ref,
             "/System/Library/Frameworks/ImageIO.framework/ImageIO",
             "_kCGImageSourceShouldCache",
             CFStringRef)
FTLC_FW_DATA(kCGImageDestinationLossyCompressionQuality_ref,
             "/System/Library/Frameworks/ImageIO.framework/ImageIO",
             "_kCGImageDestinationLossyCompressionQuality",
             CFStringRef)
}  // namespace ftlc_fw_imageio

#define kCGImageSourceShouldCacheImmediately (::ftlc_fw_imageio::kCGImageSourceShouldCacheImmediately_ref())
#define kCGImageSourceShouldCache (::ftlc_fw_imageio::kCGImageSourceShouldCache_ref())
#define kCGImageDestinationLossyCompressionQuality (::ftlc_fw_imageio::kCGImageDestinationLossyCompressionQuality_ref())
