#pragma once
#ifndef FTLC_FW_COCOA_HPP
#define FTLC_FW_COCOA_HPP

#include "Foundation.hpp"

#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <cstdio>
#include <cstring>
#include <functional>
#include <sys/mount.h>
#include <Availability.h>
#include <os/lock.h>
#include <libkern/OSAtomic.h>
#ifndef FOUNDATION_EXPORT
#define FOUNDATION_EXPORT extern
#endif
#ifndef FOUNDATION_EXTERN
#define FOUNDATION_EXTERN extern
#endif
#ifndef UIKIT_EXTERN
#define UIKIT_EXTERN extern
#endif
#ifndef NS_ROOT_CLASS
#define NS_ROOT_CLASS
#endif
#ifndef __unused
#define __unused __attribute__((unused))
#endif

// Core macOS Cocoa / AppKit / QuartzCore / Metal / Carbon C types & inline geometry helpers.
// Framework symbols resolve lazily via RTLD_DEFAULT (zero dead binary slots, zero header-padding cap).

using unichar = std::uint16_t;
using UniChar = std::uint16_t;
using UTF8Char = std::uint8_t;
using UTF16Char = std::uint16_t;
using UTF32Char = std::uint32_t;
using Boolean = unsigned char;
using Byte = unsigned char;
using SignedByte = signed char;
using SInt8 = std::int8_t;
using SInt16 = std::int16_t;
using SInt32 = std::int32_t;
using SInt64 = std::int64_t;
using UInt8 = std::uint8_t;
using UInt16 = std::uint16_t;
using UInt32 = std::uint32_t;
using UInt64 = std::uint64_t;
using Float32 = float;
using Float64 = double;
using CGImagePropertyOrientation = std::uint32_t;
using CGPathFillRule = std::int64_t;
using PHImageRequestID = std::int32_t;
using UIAccessibilityTraits = std::uint64_t;
using UIRectEdge = NSUInteger;
using UIRectCorner = NSUInteger;
using UITextDirection = NSInteger;
using UITextLayoutDirection = NSInteger;
using UITextStorageDirection = NSInteger;
using UITextGranularity = NSInteger;
using UIBackgroundTaskIdentifier = NSUInteger;
using compression_algorithm = int;
using compression_status = int;
using compression_stream_operation = int;
using compression_stream_flags = int;
struct vImage_ARGBToYpCbCr { std::uint8_t opaque[128]{}; };
struct vImage_YpCbCrToARGB { std::uint8_t opaque[128]{}; };
struct compression_stream {
    std::uint8_t* dst_ptr = nullptr;
    std::size_t dst_size = 0;
    const std::uint8_t* src_ptr = nullptr;
    std::size_t src_size = 0;
    void* state = nullptr;
};
struct task_vm_info_data_t {
    std::uint64_t virtual_size = 0;
    std::int32_t region_count = 0;
    std::int32_t page_size = 0;
    std::uint64_t resident_size = 0;
    std::uint64_t resident_size_peak = 0;
    std::uint64_t phys_footprint = 0;
    std::uint64_t internal = 0;
    std::uint64_t compressed = 0;
};
inline constexpr std::uint32_t TASK_VM_INFO = 22;
inline constexpr std::uint32_t TASK_VM_INFO_COUNT = sizeof(task_vm_info_data_t) / sizeof(std::uint32_t);
using CFRunLoopObserverRef = void*;
using CFRunLoopObserver = CFRunLoopObserverRef;
using __darwin_ino64_t = std::uint64_t;
using vImagePixelCount = unsigned long;
using vImage_Error = long;
using vImage_Flags = std::uint32_t;
using Pixel_8 = std::uint8_t;
using Pixel_8888 = std::uint8_t[4];
struct vImage_Buffer {
    void* data = nullptr;
    vImagePixelCount height = 0;
    vImagePixelCount width = 0;
    std::size_t rowBytes = 0;
};
using CLLocationDegrees = double;
using CLLocationAccuracy = double;
using CLLocationSpeed = double;
using CLLocationSpeedAccuracy = double;
using CLLocationDirection = double;
using CLLocationDirectionAccuracy = double;
using CLLocationDistance = double;
struct CLLocationCoordinate2D {
    CLLocationDegrees latitude = 0;
    CLLocationDegrees longitude = 0;
    constexpr bool operator==(const CLLocationCoordinate2D& o) const { return latitude == o.latitude && longitude == o.longitude; }
    constexpr bool operator!=(const CLLocationCoordinate2D& o) const { return !(*this == o); }
};
inline CLLocationCoordinate2D CLLocationCoordinate2DMake(CLLocationDegrees lat, CLLocationDegrees lon) { return CLLocationCoordinate2D{lat, lon}; }
inline bool CLLocationCoordinate2DIsValid(CLLocationCoordinate2D c) { return c.latitude >= -90.0 && c.latitude <= 90.0 && c.longitude >= -180.0 && c.longitude <= 180.0; }
using OSStatus = std::int32_t;
using OSErr = std::int16_t;
using OSType = std::uint32_t;
using FourCharCode = std::uint32_t;
using NSTimeInterval = double;
using CFTimeInterval = double;
using CFAbsoluteTime = double;
constexpr double kCFAbsoluteTimeIntervalSince1970 = 978307200.0;
constexpr double kCFAbsoluteTimeIntervalSince1904 = 3061152000.0;
#ifdef __cplusplus
#ifndef YES
inline constexpr signed char YES = 1;
#endif
#ifndef NO
inline constexpr signed char NO = 0;
#endif
inline unsigned short NSSwapShort(unsigned short inv) { return __builtin_bswap16(inv); }
inline unsigned int NSSwapInt(unsigned int inv) { return __builtin_bswap32(inv); }
inline unsigned long NSSwapLong(unsigned long inv) { return sizeof(unsigned long) == 8 ? static_cast<unsigned long>(__builtin_bswap64(inv)) : static_cast<unsigned long>(__builtin_bswap32(static_cast<unsigned int>(inv))); }
inline unsigned long long NSSwapLongLong(unsigned long long inv) { return __builtin_bswap64(inv); }
inline unsigned short NSSwapBigShortToHost(unsigned short x) { return NSSwapShort(x); }
inline unsigned int NSSwapBigIntToHost(unsigned int x) { return NSSwapInt(x); }
inline unsigned long NSSwapBigLongToHost(unsigned long x) { return NSSwapLong(x); }
inline unsigned long long NSSwapBigLongLongToHost(unsigned long long x) { return NSSwapLongLong(x); }
inline unsigned short NSSwapHostShortToBig(unsigned short x) { return NSSwapShort(x); }
inline unsigned int NSSwapHostIntToBig(unsigned int x) { return NSSwapInt(x); }
inline unsigned long NSSwapHostLongToBig(unsigned long x) { return NSSwapLong(x); }
inline unsigned long long NSSwapHostLongLongToBig(unsigned long long x) { return NSSwapLongLong(x); }
inline unsigned short NSSwapLittleShortToHost(unsigned short x) { return x; }
inline unsigned int NSSwapLittleIntToHost(unsigned int x) { return x; }
inline unsigned long NSSwapLittleLongToHost(unsigned long x) { return x; }
inline unsigned long long NSSwapLittleLongLongToHost(unsigned long long x) { return x; }
inline unsigned short NSSwapHostShortToLittle(unsigned short x) { return x; }
inline unsigned int NSSwapHostIntToLittle(unsigned int x) { return x; }
inline unsigned long NSSwapHostLongToLittle(unsigned long x) { return x; }
inline unsigned long long NSSwapHostLongLongToLittle(unsigned long long x) { return x; }
using GLenum = unsigned int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLbyte = signed char;
using GLshort = short;
using GLint = int;
using GLsizei = int;
using GLubyte = unsigned char;
using GLushort = unsigned short;
using GLuint = unsigned int;
using GLfloat = float;
using GLclampf = float;
using GLfixed = int;
using GLchar = char;
using GLintptr = long;
using GLsizeiptr = long;
using CVBufferRef = void*;
using CVImageBufferRef = void*;
using CVPixelBufferRef = void*;
using CVPixelBufferPoolRef = void*;
using CVMetalTextureRef = void*;
using CVMetalTextureCacheRef = void*;
using CMSampleBufferRef = void*;
inline constexpr std::uint32_t kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment = 1u << 0;
inline std::size_t CMSampleBufferGetTotalSampleSize(CMSampleBufferRef) { return 0; }
template <typename... _CMArgs>
inline std::int32_t CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(_CMArgs&&...) { return 0; }
using CMFormatDescriptionRef = void*;
using CMFormatDescription = CMFormatDescriptionRef;
using CMVideoFormatDescriptionRef = void*;
using CMVideoFormatDescription = CMVideoFormatDescriptionRef;
using CMAudioFormatDescriptionRef = void*;
using CMAudioFormatDescription = CMAudioFormatDescriptionRef;
using CMBlockBufferRef = void*;
using CMClockRef = void*;
using CMClock = CMClockRef;
using CMTimebaseRef = void*;
using CMTimebase = CMTimebaseRef;
using CMVideoCodecType = std::uint32_t;
struct CMVideoDimensions {
    std::int32_t width = 0;
    std::int32_t height = 0;
};
using CMTimeValue = std::int64_t;
using CMTimeScale = std::int32_t;
using CMTimeEpoch = std::int64_t;
struct CMTime {
    CMTimeValue value = 0;
    CMTimeScale timescale = 0;
    std::uint32_t flags = 0;
    CMTimeEpoch epoch = 0;
    constexpr CMTime() = default;
    constexpr CMTime(CMTimeValue v, CMTimeScale ts, std::uint32_t fl = 1, CMTimeEpoch ep = 0) : value(v), timescale(ts), flags(fl), epoch(ep) {}
    template <typename _SwA> requires requires { typename std::decay_t<_SwA>::_is_swiftrt_any; } CMTime(const _SwA&) {}
    static const CMTime zero;
    static const CMTime invalid;
    static const CMTime indefinite;
    static const CMTime positiveInfinity;
    static const CMTime negativeInfinity;
    constexpr bool operator==(const CMTime& o) const { return value == o.value && timescale == o.timescale && flags == o.flags && epoch == o.epoch; }
    constexpr bool operator!=(const CMTime& o) const { return !(*this == o); }
};
inline const CMTime CMTime::zero{0, 1, 1, 0};
inline const CMTime CMTime::invalid{0, 0, 0, 0};
inline const CMTime CMTime::indefinite{0, 0, 17, 0};
inline const CMTime CMTime::positiveInfinity{0, 0, 5, 0};
inline const CMTime CMTime::negativeInfinity{0, 0, 9, 0};
struct CMTimeRange {
    CMTime start{};
    CMTime duration{};
    constexpr CMTimeRange() = default;
    constexpr CMTimeRange(CMTime s, CMTime d) : start(s), duration(d) {}
    template <typename _A, typename _B> CMTimeRange(const _A&, const _B&) {}
};
inline constexpr CMTime kCMTimeZero{0, 1, 1, 0};
inline constexpr CMTime kCMTimeInvalid{0, 0, 0, 0};
inline constexpr CMTime kCMTimeIndefinite{0, 0, 17, 0};
inline constexpr CMTime kCMTimePositiveInfinity{0, 0, 5, 0};
inline constexpr CMTime kCMTimeNegativeInfinity{0, 0, 9, 0};
inline CMTime CMTimeMake(CMTimeValue value, CMTimeScale timescale) { return CMTime{value, timescale, 1, 0}; }
inline CMTime CMTimeMakeWithSeconds(double seconds, CMTimeScale preferredTimescale) { return CMTime{static_cast<CMTimeValue>(seconds * preferredTimescale), preferredTimescale, 1, 0}; }
inline double CMTimeGetSeconds(CMTime t) { return t.timescale ? static_cast<double>(t.value) / static_cast<double>(t.timescale) : 0.0; }
using AudioFormatID = std::uint32_t;
using AudioFormatFlags = std::uint32_t;
inline constexpr AudioFormatID kAudioFormatLinearPCM = 0x6c70636d;
inline constexpr AudioFormatID kAudioFormatMPEG4AAC = 0x61616320;
inline constexpr AudioFormatID kAudioFormatOpus = 0x6f707573;
extern "C" unsigned int mach_task_self_;
using AudioComponent = void*;
using AudioComponentInstance = void*;
using AudioUnit = AudioComponentInstance;
using AudioQueueRef = void*;
using AudioQueueBufferRef = void*;
using AudioConverterRef = void*;
using AudioFileID = void*;
using ExtAudioFileRef = void*;
using nw_error_t = void*;
using nw_connection_t = void*;
using nw_listener_t = void*;
using nw_parameters_t = void*;
using nw_endpoint_t = void*;
using nw_path_t = void*;
using nw_path_monitor_t = void*;
using nw_protocol_options_t = void*;
using nw_protocol_stack_t = void*;
using nw_interface_t = void*;
using nw_connection_state_t = int;
using nw_listener_state_t = int;
using nw_path_status_t = int;
using nw_endpoint_type_t = int;
using nw_interface_type_t = int;
using nw_error_domain_t = int;
using nw_content_context_t = void*;
using nw_protocol_metadata_t = void*;
using nw_protocol_definition_t = void*;
using nw_framer_t = void*;
using nw_framer_message_t = void*;
#if __has_include(<simd/vector_types.h>)
#include <simd/vector_types.h>
#endif
#ifndef __FTLC_SIMD_TYPES_DEFINED__
#define __FTLC_SIMD_TYPES_DEFINED__ 1
using simd_float1 = float;
using simd_double1 = double;
using simd_int1 = std::int32_t;
using simd_uint1 = std::uint32_t;
struct simd_float2 {
    float x = 0, y = 0;
    float& operator[](std::size_t i) { return (&x)[i]; }
    float operator[](std::size_t i) const { return (&x)[i]; }
    simd_float2 operator+(const simd_float2& o) const { return {x + o.x, y + o.y}; }
    simd_float2 operator-(const simd_float2& o) const { return {x - o.x, y - o.y}; }
    simd_float2 operator*(const simd_float2& o) const { return {x * o.x, y * o.y}; }
    simd_float2 operator/(const simd_float2& o) const { return {x / o.x, y / o.y}; }
    simd_float2 operator-() const { return {-x, -y}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float2 operator*(S s) const { return {x * static_cast<float>(s), y * static_cast<float>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float2 operator/(S s) const { return {x / static_cast<float>(s), y / static_cast<float>(s)}; }
    simd_float2& operator+=(const simd_float2& o) { x += o.x; y += o.y; return *this; }
    simd_float2& operator-=(const simd_float2& o) { x -= o.x; y -= o.y; return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float2& operator*=(S s) { x *= static_cast<float>(s); y *= static_cast<float>(s); return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float2& operator/=(S s) { x /= static_cast<float>(s); y /= static_cast<float>(s); return *this; }
    template <typename S> requires std::is_arithmetic_v<S> friend simd_float2 operator*(S s, const simd_float2& a) { return {static_cast<float>(s) * a.x, static_cast<float>(s) * a.y}; }
};
struct simd_float3 {
    float x = 0, y = 0, z = 0;
    float& operator[](std::size_t i) { return (&x)[i]; }
    float operator[](std::size_t i) const { return (&x)[i]; }
    simd_float3 operator+(const simd_float3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    simd_float3 operator-(const simd_float3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    simd_float3 operator*(const simd_float3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    simd_float3 operator/(const simd_float3& o) const { return {x / o.x, y / o.y, z / o.z}; }
    simd_float3 operator-() const { return {-x, -y, -z}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float3 operator*(S s) const { return {x * static_cast<float>(s), y * static_cast<float>(s), z * static_cast<float>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float3 operator/(S s) const { return {x / static_cast<float>(s), y / static_cast<float>(s), z / static_cast<float>(s)}; }
    simd_float3& operator+=(const simd_float3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    simd_float3& operator-=(const simd_float3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float3& operator*=(S s) { x *= static_cast<float>(s); y *= static_cast<float>(s); z *= static_cast<float>(s); return *this; }
    template <typename S> requires std::is_arithmetic_v<S> friend simd_float3 operator*(S s, const simd_float3& a) { return {static_cast<float>(s) * a.x, static_cast<float>(s) * a.y, static_cast<float>(s) * a.z}; }
};
struct simd_float4 {
    float x = 0, y = 0, z = 0, w = 0;
    float& operator[](std::size_t i) { return (&x)[i]; }
    float operator[](std::size_t i) const { return (&x)[i]; }
    simd_float4 operator+(const simd_float4& o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    simd_float4 operator-(const simd_float4& o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    simd_float4 operator*(const simd_float4& o) const { return {x * o.x, y * o.y, z * o.z, w * o.w}; }
    simd_float4 operator/(const simd_float4& o) const { return {x / o.x, y / o.y, z / o.z, w / o.w}; }
    simd_float4 operator-() const { return {-x, -y, -z, -w}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float4 operator*(S s) const { return {x * static_cast<float>(s), y * static_cast<float>(s), z * static_cast<float>(s), w * static_cast<float>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float4 operator/(S s) const { return {x / static_cast<float>(s), y / static_cast<float>(s), z / static_cast<float>(s), w / static_cast<float>(s)}; }
    simd_float4& operator+=(const simd_float4& o) { x += o.x; y += o.y; z += o.z; w += o.w; return *this; }
    simd_float4& operator-=(const simd_float4& o) { x -= o.x; y -= o.y; z -= o.z; w -= o.w; return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_float4& operator*=(S s) { x *= static_cast<float>(s); y *= static_cast<float>(s); z *= static_cast<float>(s); w *= static_cast<float>(s); return *this; }
    template <typename S> requires std::is_arithmetic_v<S> friend simd_float4 operator*(S s, const simd_float4& a) { return {static_cast<float>(s) * a.x, static_cast<float>(s) * a.y, static_cast<float>(s) * a.z, static_cast<float>(s) * a.w}; }
};
struct simd_double2 {
    double x = 0, y = 0;
    double& operator[](std::size_t i) { return (&x)[i]; }
    double operator[](std::size_t i) const { return (&x)[i]; }
    simd_double2 operator+(const simd_double2& o) const { return {x + o.x, y + o.y}; }
    simd_double2 operator-(const simd_double2& o) const { return {x - o.x, y - o.y}; }
    simd_double2 operator*(const simd_double2& o) const { return {x * o.x, y * o.y}; }
    simd_double2 operator/(const simd_double2& o) const { return {x / o.x, y / o.y}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double2 operator*(S s) const { return {x * static_cast<double>(s), y * static_cast<double>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double2 operator/(S s) const { return {x / static_cast<double>(s), y / static_cast<double>(s)}; }
    simd_double2& operator+=(const simd_double2& o) { x += o.x; y += o.y; return *this; }
    simd_double2& operator-=(const simd_double2& o) { x -= o.x; y -= o.y; return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double2& operator*=(S s) { x *= static_cast<double>(s); y *= static_cast<double>(s); return *this; }
};
struct simd_double3 {
    double x = 0, y = 0, z = 0;
    double& operator[](std::size_t i) { return (&x)[i]; }
    double operator[](std::size_t i) const { return (&x)[i]; }
    simd_double3 operator+(const simd_double3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    simd_double3 operator-(const simd_double3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    simd_double3 operator*(const simd_double3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    simd_double3 operator/(const simd_double3& o) const { return {x / o.x, y / o.y, z / o.z}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double3 operator*(S s) const { return {x * static_cast<double>(s), y * static_cast<double>(s), z * static_cast<double>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double3 operator/(S s) const { return {x / static_cast<double>(s), y / static_cast<double>(s), z / static_cast<double>(s)}; }
    simd_double3& operator+=(const simd_double3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    simd_double3& operator-=(const simd_double3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double3& operator*=(S s) { x *= static_cast<double>(s); y *= static_cast<double>(s); z *= static_cast<double>(s); return *this; }
};
struct simd_double4 {
    double x = 0, y = 0, z = 0, w = 0;
    double& operator[](std::size_t i) { return (&x)[i]; }
    double operator[](std::size_t i) const { return (&x)[i]; }
    simd_double4 operator+(const simd_double4& o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    simd_double4 operator-(const simd_double4& o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    simd_double4 operator*(const simd_double4& o) const { return {x * o.x, y * o.y, z * o.z, w * o.w}; }
    simd_double4 operator/(const simd_double4& o) const { return {x / o.x, y / o.y, z / o.z, w / o.w}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double4 operator*(S s) const { return {x * static_cast<double>(s), y * static_cast<double>(s), z * static_cast<double>(s), w * static_cast<double>(s)}; }
    template <typename S> requires std::is_arithmetic_v<S> simd_double4 operator/(S s) const { return {x / static_cast<double>(s), y / static_cast<double>(s), z / static_cast<double>(s), w / static_cast<double>(s)}; }
};
struct simd_uint2 { std::uint32_t x = 0, y = 0; std::uint32_t& operator[](std::size_t i) { return (&x)[i]; } std::uint32_t operator[](std::size_t i) const { return (&x)[i]; } };
struct simd_uint3 { std::uint32_t x = 0, y = 0, z = 0; };
struct simd_uint4 { std::uint32_t x = 0, y = 0, z = 0, w = 0; };
using vector_uint2 = simd_uint2;
using vector_uint3 = simd_uint3;
using vector_uint4 = simd_uint4;
inline simd_float2 simd_make_float2(float x, float y) { return {x, y}; }
inline simd_float3 simd_make_float3(float x, float y, float z) { return {x, y, z}; }
inline simd_float4 simd_make_float4(float x, float y, float z, float w) { return {x, y, z, w}; }
inline simd_float4 simd_mix(simd_float4 a, simd_float4 b, simd_float4 t) { return {a.x + (b.x - a.x) * t.x, a.y + (b.y - a.y) * t.y, a.z + (b.z - a.z) * t.z, a.w + (b.w - a.w) * t.w}; }
template <typename _S> inline bool simd_equal(const _S& a, const _S& b) { return std::memcmp(&a, &b, sizeof(_S)) == 0; }
struct simd_float2x2 { simd_float2 columns[2]{}; simd_float2& operator[](std::size_t i) { return columns[i]; } const simd_float2& operator[](std::size_t i) const { return columns[i]; } float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct simd_float3x3 { simd_float3 columns[3]{}; simd_float3& operator[](std::size_t i) { return columns[i]; } const simd_float3& operator[](std::size_t i) const { return columns[i]; } float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct simd_float4x4 { simd_float4 columns[4]{}; simd_float4x4() = default; template <typename _C0, typename _C1, typename _C2, typename _C3> simd_float4x4(const std::tuple<_C0, _C1, _C2, _C3>&) {} template <typename _A0, typename... _As> requires (sizeof...(_As) > 0 || (!std::is_same_v<std::decay_t<_A0>, simd_float4x4> && !requires(const _A0& _x) { _x._any_tag; })) simd_float4x4(const _A0&, const _As&...) {} simd_float4& operator[](std::size_t i) { return columns[i]; } const simd_float4& operator[](std::size_t i) const { return columns[i]; } float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
#endif
struct simd_double2x2 { simd_double2 columns[2]{}; simd_double2& operator[](std::size_t i) { return columns[i]; } const simd_double2& operator[](std::size_t i) const { return columns[i]; } double& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } double operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct simd_double3x3 { simd_double3 columns[3]{}; simd_double3x3() = default; template <typename _A> simd_double3x3(const _A&) {} simd_double3& operator[](std::size_t i) { return columns[i]; } const simd_double3& operator[](std::size_t i) const { return columns[i]; } double& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } double operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } friend simd_double3x3 operator*(const simd_double3x3& a, const simd_double3x3&) { return a; } friend simd_double3 operator*(const simd_double3x3&, const simd_double3& v) { return v; } };
struct simd_double4x4 { simd_double4 columns[4]{}; simd_double4& operator[](std::size_t i) { return columns[i]; } const simd_double4& operator[](std::size_t i) const { return columns[i]; } double& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } double operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct simd_quatf { simd_float4 vector{}; simd_quatf() = default; template <typename _A0, typename... _As> requires (sizeof...(_As) > 0 || (!std::is_same_v<std::decay_t<_A0>, simd_quatf> && !requires(const _A0& _x) { _x._any_tag; })) explicit simd_quatf(const _A0&, const _As&...) {} friend simd_quatf operator*(const simd_quatf& a, const simd_quatf&) { return a; } };
struct simd_quatd { simd_double4 vector{}; simd_quatd() = default; template <typename _A0, typename... _As> requires (sizeof...(_As) > 0 || (!std::is_same_v<std::decay_t<_A0>, simd_quatd> && !requires(const _A0& _x) { _x._any_tag; })) explicit simd_quatd(const _A0&, const _As&...) {} simd_quatd conjugate() const { return *this; } friend simd_quatd operator*(const simd_quatd& a, const simd_quatd&) { return a; } };
using matrix_float2x2 = simd_float2x2;
using matrix_float3x3 = simd_float3x3;
using matrix_float4x4 = simd_float4x4;
using matrix_double2x2 = simd_double2x2;
using matrix_double3x3 = simd_double3x3;
using matrix_double4x4 = simd_double4x4;
using vector_float2 = simd_float2;
using vector_float3 = simd_float3;
using vector_float4 = simd_float4;
using vector_double2 = simd_double2;
using vector_double3 = simd_double3;
using vector_double4 = simd_double4;
struct AudioStreamBasicDescription {
    Float64 mSampleRate = 0;
    AudioFormatID mFormatID = 0;
    AudioFormatFlags mFormatFlags = 0;
    std::uint32_t mBytesPerPacket = 0;
    std::uint32_t mFramesPerPacket = 0;
    std::uint32_t mBytesPerFrame = 0;
    std::uint32_t mChannelsPerFrame = 0;
    std::uint32_t mBitsPerChannel = 0;
    std::uint32_t mReserved = 0;
};
struct SMPTETime {
    std::int16_t mSubframes = 0;
    std::int16_t mSubframeDivisor = 0;
    std::uint32_t mCounter = 0;
    std::uint32_t mType = 0;
    std::uint32_t mFlags = 0;
    std::int16_t mHours = 0;
    std::int16_t mMinutes = 0;
    std::int16_t mSeconds = 0;
    std::int16_t mFrames = 0;
};
struct AudioTimeStamp {
    Float64 mSampleTime = 0;
    std::uint64_t mHostTime = 0;
    Float64 mRateScalar = 0;
    std::uint64_t mWordClockTime = 0;
    SMPTETime mSMPTETime{};
    std::uint32_t mFlags = 0;
    std::uint32_t mReserved = 0;
};
struct AudioStreamPacketDescription {
    std::int64_t mStartOffset = 0;
    std::uint32_t mVariableFramesInPacket = 0;
    std::uint32_t mDataByteSize = 0;
};
struct AudioBuffer {
    std::uint32_t mNumberChannels = 0;
    std::uint32_t mDataByteSize = 0;
    void* mData = nullptr;
};
struct AudioBufferList {
    std::uint32_t mNumberBuffers = 0;
    AudioBuffer mBuffers[1]{};
};
struct AudioComponentDescription {
    std::uint32_t componentType = 0;
    std::uint32_t componentSubType = 0;
    std::uint32_t componentManufacturer = 0;
    std::uint32_t componentFlags = 0;
    std::uint32_t componentFlagsMask = 0;
};
#endif
using CFIndex = long;
using CFOptionFlags = unsigned long;
using CFTypeID = unsigned long;
using CFHashCode = unsigned long;
using IMP = void*;
#ifndef FTLC_SWIFT_OBJC_CLASSES
using Protocol = void;
#endif
using Ivar = void*;
using Method = void*;
using objc_property_t = void*;

#ifndef NSNotFound
inline constexpr NSInteger NSNotFound = 0x7fffffffffffffffLL;
#endif
#ifndef NSIntegerMax
inline constexpr NSInteger NSIntegerMax = 0x7fffffffffffffffLL;
inline constexpr NSInteger NSIntegerMin = (-0x7fffffffffffffffLL - 1);
inline constexpr NSUInteger NSUIntegerMax = 0xffffffffffffffffULL;
#endif
#ifndef CGFLOAT_MAX
#define CGFLOAT_MAX 1.7976931348623157e+308
#define CGFLOAT_MIN 2.2250738585072014e-308
#endif
#ifndef NS_INLINE
#ifdef __cplusplus
#define NS_INLINE inline
#else
#define NS_INLINE static inline
#endif
#endif
#ifndef MIN
#define MIN(A, B) ((A) < (B) ? (A) : (B))
#endif
#ifndef MAX
#define MAX(A, B) ((A) > (B) ? (A) : (B))
#endif
#ifndef ABS
#define ABS(A) ((A) < 0 ? -(A) : (A))
#endif
#ifndef NSLocalizedString
#define NSLocalizedString(key, ...) (key)
#define NSLocalizedStringFromTable(key, ...) (key)
#define NSLocalizedStringFromTableInBundle(key, ...) (key)
#define NSLocalizedStringWithDefaultValue(key, ...) (key)
#endif
#ifndef NSAssert
#define NSAssert(cond, ...) ((void)(cond))
#define NSCAssert(cond, ...) ((void)(cond))
#define NSParameterAssert(cond) ((void)(cond))
#define NSCParameterAssert(cond) ((void)(cond))
#endif
#ifndef NS_RETURNS_RETAINED
#define NS_RETURNS_RETAINED
#define NS_RETURNS_NOT_RETAINED
#define NS_RETURNS_INNER_POINTER
#define NS_REQUIRES_SUPER
#define NS_DESIGNATED_INITIALIZER
#define NS_UNAVAILABLE
#define NS_SWIFT_NAME(...)
#define NS_SWIFT_UNAVAILABLE(...)
#define NS_SWIFT_NOTHROW
#define NS_NOESCAPE
#define NS_FORMAT_FUNCTION(F, A)
#define NS_REQUIRES_NIL_TERMINATION
#define NS_EXTENSIBLE_STRING_ENUM
#define NS_TYPED_ENUM
#define NS_TYPED_EXTENSIBLE_ENUM
#define NS_STRING_ENUM
#define NS_CLOSED_ENUM(_t, _n) NS_ENUM(_t, _n)
#define NS_ERROR_ENUM(_d, _n) NS_ENUM(NSInteger, _n)
#define CF_ENUM(_t, _n) NS_ENUM(_t, _n)
#define CF_OPTIONS(_t, _n) NS_OPTIONS(_t, _n)
#define IBOutlet
#define IBAction void
#define IBInspectable
#define IB_DESIGNABLE
#define NS_ROOT_CLASS
#define FOUNDATION_EXPORT extern
#define FOUNDATION_EXTERN extern
#define UIKIT_EXTERN extern
#define APPKIT_EXTERN extern
#include <Availability.h>
#include <os/lock.h>
#include <libkern/OSAtomic.h>
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#define __nullable
#define __nonnull
#define __kindof
#define __strong
#define __weak
#define __unsafe_unretained
#define __autoreleasing
#define __block
#define nullable
#define nonnull
#define _Nullable
#define _Nonnull
#define _Null_unspecified
#endif

// Geometry structs (exact arm64 macOS ABI layout: 2/4 doubles; pure aggregates in both Obj-C and Swift)
struct CGPoint {
    CGFloat x;
    CGFloat y;
#ifdef __cplusplus
    static const CGPoint zero;
    static constexpr CGPoint make() { return CGPoint{0, 0}; }
    static constexpr CGPoint make(CGFloat x_, CGFloat y_) { return CGPoint{x_, y_}; }
    template <typename _D> static constexpr CGPoint make(const _D&) { return CGPoint{0, 0}; }
    bool operator==(const CGPoint& o) const { return x == o.x && y == o.y; }
    bool operator!=(const CGPoint& o) const { return !(*this == o); }
    template <typename _T> CGPoint applying(const _T&) const { return *this; }
    template <typename _S> requires requires(const _S& s) { s.width; s.height; }
    CGPoint operator*(const _S& s) const { return CGPoint{x * s.width, y * s.height}; }
    CGPoint operator*(const CGPoint& o) const { return CGPoint{x * o.x, y * o.y}; }
#endif
};
struct CGSize {
    CGFloat width;
    CGFloat height;
#ifdef __cplusplus
    static const CGSize zero;
    static constexpr CGSize make() { return CGSize{0, 0}; }
    static constexpr CGSize make(CGFloat w_, CGFloat h_) { return CGSize{w_, h_}; }
    bool operator==(const CGSize& o) const { return width == o.width && height == o.height; }
    bool operator!=(const CGSize& o) const { return !(*this == o); }
    template <typename _T> CGSize applying(const _T&) const { return *this; }
    template <typename _A> requires requires { typename std::decay_t<_A>::_is_ftlc_dot; } void operator()(const _A&) const {}
#endif
};
struct CGRect {
    CGPoint origin;
    CGSize size;
#ifdef __cplusplus
    using _is_cg_rect = void;
    static const CGRect zero;
    static const CGRect null;
    static const CGRect infinite;
    static constexpr CGRect make() { return CGRect{CGPoint{0, 0}, CGSize{0, 0}}; }
    static constexpr CGRect make(CGPoint o, CGSize s) { return CGRect{o, s}; }
    template <typename _P> requires std::is_same_v<std::decay_t<_P>, CGPoint>
    static constexpr CGRect make(CGPoint o, _P s) { return CGRect{o, CGSize{s.x, s.y}}; }
    static constexpr CGRect make(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return CGRect{CGPoint{x, y}, CGSize{w, h}}; }
    CGFloat width() const { return size.width; }
    CGFloat height() const { return size.height; }
    CGFloat minX() const { return origin.x; }
    CGFloat midX() const { return origin.x + size.width * 0.5; }
    CGFloat maxX() const { return origin.x + size.width; }
    CGFloat minY() const { return origin.y; }
    CGFloat midY() const { return origin.y + size.height * 0.5; }
    CGFloat maxY() const { return origin.y + size.height; }
    bool isEmpty() const { return size.width <= 0 || size.height <= 0; }
    bool isNull() const { return false; }
    CGRect offsetBy(CGFloat dx, CGFloat dy) const { return CGRect{CGPoint{origin.x + dx, origin.y + dy}, size}; }
    CGRect insetBy(CGFloat dx, CGFloat dy) const { return CGRect{CGPoint{origin.x + dx, origin.y + dy}, CGSize{size.width - 2 * dx, size.height - 2 * dy}}; }
    template <typename _T> CGRect applying(const _T&) const { return *this; }
    template <typename _EI> CGRect inset(const _EI& insets) const {
        if constexpr (requires { insets.top; insets.left; insets.bottom; insets.right; }) {
            return CGRect{CGPoint{origin.x + insets.left, origin.y + insets.top}, CGSize{size.width - insets.left - insets.right, size.height - insets.top - insets.bottom}};
        } else {
            return *this;
        }
    }
    bool contains(CGPoint p) const { return p.x >= minX() && p.x <= maxX() && p.y >= minY() && p.y <= maxY(); }
    bool contains(CGRect r) const { return r.minX() >= minX() && r.maxX() <= maxX() && r.minY() >= minY() && r.maxY() <= maxY(); }
    bool intersects(CGRect r) const { return !(r.maxX() <= minX() || r.minX() >= maxX() || r.maxY() <= minY() || r.minY() >= maxY()); }
    CGRect intersection(CGRect r) const {
        if (isEmpty() || r.isEmpty() || !intersects(r)) return CGRect{CGPoint{0, 0}, CGSize{0, 0}};
        CGFloat x0 = origin.x > r.origin.x ? origin.x : r.origin.x;
        CGFloat y0 = origin.y > r.origin.y ? origin.y : r.origin.y;
        CGFloat x1 = maxX() < r.maxX() ? maxX() : r.maxX();
        CGFloat y1 = maxY() < r.maxY() ? maxY() : r.maxY();
        return CGRect{CGPoint{x0, y0}, CGSize{x1 - x0, y1 - y0}};
    }
    CGRect union_(CGRect r) const {
        if (isEmpty()) return r;
        if (r.isEmpty()) return *this;
        CGFloat x0 = origin.x < r.origin.x ? origin.x : r.origin.x;
        CGFloat y0 = origin.y < r.origin.y ? origin.y : r.origin.y;
        CGFloat x1 = maxX() > r.maxX() ? maxX() : r.maxX();
        CGFloat y1 = maxY() > r.maxY() ? maxY() : r.maxY();
        return CGRect{CGPoint{x0, y0}, CGSize{x1 - x0, y1 - y0}};
    }
    std::pair<CGRect, CGRect> divided(CGFloat amount, std::uint32_t edge) const {
        (void)edge;
        return {CGRect{origin, CGSize{amount, size.height}}, CGRect{CGPoint{origin.x + amount, origin.y}, CGSize{size.width - amount, size.height}}};
    }
    CGRect operator/(const CGSize& s) const {
        return CGRect{CGPoint{s.width ? origin.x / s.width : 0, s.height ? origin.y / s.height : 0},
                      CGSize{s.width ? size.width / s.width : 0, s.height ? size.height / s.height : 0}};
    }
    CGRect operator*(const CGSize& s) const {
        return CGRect{CGPoint{origin.x * s.width, origin.y * s.height}, CGSize{size.width * s.width, size.height * s.height}};
    }
    CGRect integral() const {
        CGFloat x0 = std::floor(origin.x), y0 = std::floor(origin.y);
        CGFloat x1 = std::ceil(origin.x + size.width), y1 = std::ceil(origin.y + size.height);
        return CGRect{CGPoint{x0, y0}, CGSize{x1 - x0, y1 - y0}};
    }
    template <typename... A> void fill(A&&...) const {}
    template <typename... A> void frame(A&&...) const {}
    template <typename... A> void clip(A&&...) const {}
    bool operator==(const CGRect& o) const { return origin == o.origin && size == o.size; }
    bool operator!=(const CGRect& o) const { return !(*this == o); }
#endif
};
#ifdef __cplusplus
inline const CGPoint CGPoint::zero{0, 0};
inline const CGSize CGSize::zero{0, 0};
inline const CGRect CGRect::zero{CGPoint{0, 0}, CGSize{0, 0}};
inline const CGRect CGRect::null{CGPoint{0, 0}, CGSize{0, 0}};
inline const CGRect CGRect::infinite{CGPoint{-1e30, -1e30}, CGSize{2e30, 2e30}};
#endif
struct CGVector {
    CGFloat dx;
    CGFloat dy;
};
struct UIEdgeInsets {
    CGFloat top;
    CGFloat left;
    CGFloat bottom;
    CGFloat right;
#ifdef __cplusplus
    static const UIEdgeInsets zero;
    friend bool operator==(long, const UIEdgeInsets&) { return false; }
    friend bool operator!=(long, const UIEdgeInsets&) { return true; }
    UIEdgeInsets& operator=(long) { return *this; }
    constexpr bool operator==(const UIEdgeInsets& o) const { return top == o.top && left == o.left && bottom == o.bottom && right == o.right; }
    constexpr bool operator!=(const UIEdgeInsets& o) const { return !(*this == o); }
#endif
};
#ifdef __cplusplus
inline const UIEdgeInsets UIEdgeInsets::zero{0, 0, 0, 0};
#endif
inline UIEdgeInsets UIEdgeInsetsMake(CGFloat top, CGFloat left, CGFloat bottom, CGFloat right) { return UIEdgeInsets{top, left, bottom, right}; }
inline bool UIEdgeInsetsEqualToEdgeInsets(UIEdgeInsets a, UIEdgeInsets b) { return a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right; }
inline const UIEdgeInsets UIEdgeInsetsZero{0, 0, 0, 0};
struct UIOffset {
    CGFloat horizontal;
    CGFloat vertical;
#ifdef __cplusplus
    static const UIOffset zero;
    constexpr bool operator==(const UIOffset& o) const { return horizontal == o.horizontal && vertical == o.vertical; }
    constexpr bool operator!=(const UIOffset& o) const { return !(*this == o); }
#endif
};
#ifdef __cplusplus
inline const UIOffset UIOffset::zero{0, 0};
#endif
inline UIOffset UIOffsetMake(CGFloat h, CGFloat v) { return UIOffset{h, v}; }
inline const UIOffset UIOffsetZero{0, 0};
struct NSDirectionalEdgeInsets {
    CGFloat top;
    CGFloat leading;
    CGFloat bottom;
    CGFloat trailing;
#ifdef __cplusplus
    static const NSDirectionalEdgeInsets zero;
    constexpr bool operator==(const NSDirectionalEdgeInsets& o) const { return top == o.top && leading == o.leading && bottom == o.bottom && trailing == o.trailing; }
    constexpr bool operator!=(const NSDirectionalEdgeInsets& o) const { return !(*this == o); }
#endif
};
#ifdef __cplusplus
inline const NSDirectionalEdgeInsets NSDirectionalEdgeInsets::zero{0, 0, 0, 0};
#endif
inline NSDirectionalEdgeInsets NSDirectionalEdgeInsetsMake(CGFloat top, CGFloat leading, CGFloat bottom, CGFloat trailing) { return NSDirectionalEdgeInsets{top, leading, bottom, trailing}; }
inline const NSDirectionalEdgeInsets NSDirectionalEdgeInsetsZero{0, 0, 0, 0};
struct CATransform3D {
    CGFloat m11, m12, m13, m14;
    CGFloat m21, m22, m23, m24;
    CGFloat m31, m32, m33, m34;
    CGFloat m41, m42, m43, m44;
};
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
    CATransform3D transform3D() const {
        return CATransform3D{a, b, 0, 0, c, d, 0, 0, 0, 0, 1, 0, tx, ty, 0, 1};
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
struct NSEdgeInsets {
    CGFloat top, left, bottom, right;
};
struct NSOperatingSystemVersion {
    NSInteger majorVersion;
    NSInteger minorVersion;
    NSInteger patchVersion;
};
struct MTLOrigin { NSUInteger x, y, z; };
struct MTLSize { NSUInteger width, height, depth; };
struct MTLRegion { MTLOrigin origin; MTLSize size; };
struct MTLViewport { double originX, originY, width, height, znear, zfar; };
struct MTLClearColor { double red, green, blue, alpha; };
inline MTLOrigin MTLOriginMake(NSUInteger x, NSUInteger y, NSUInteger z) { return MTLOrigin{x, y, z}; }
inline MTLSize MTLSizeMake(NSUInteger w, NSUInteger h, NSUInteger d) { return MTLSize{w, h, d}; }
inline MTLRegion MTLRegionMake1D(NSUInteger x, NSUInteger w) { return MTLRegion{{x, 0, 0}, {w, 1, 1}}; }
inline MTLRegion MTLRegionMake2D(NSUInteger x, NSUInteger y, NSUInteger w, NSUInteger h) { return MTLRegion{{x, y, 0}, {w, h, 1}}; }
inline MTLRegion MTLRegionMake3D(NSUInteger x, NSUInteger y, NSUInteger z, NSUInteger w, NSUInteger h, NSUInteger d) { return MTLRegion{{x, y, z}, {w, h, d}}; }
inline MTLClearColor MTLClearColorMake(double r, double g, double b, double a) { return MTLClearColor{r, g, b, a}; }
using MTLResourceOptions = NSUInteger;
inline constexpr MTLResourceOptions MTLResourceCPUCacheModeDefaultCache = 0;
inline constexpr MTLResourceOptions MTLResourceCPUCacheModeWriteCombined = 1;
inline constexpr MTLResourceOptions MTLResourceStorageModeShared = (0UL << 4);
inline constexpr MTLResourceOptions MTLResourceStorageModeManaged = (1UL << 4);
inline constexpr MTLResourceOptions MTLResourceStorageModePrivate = (2UL << 4);
inline constexpr MTLResourceOptions MTLResourceStorageModeMemoryless = (3UL << 4);
inline constexpr MTLResourceOptions MTLResourceHazardTrackingModeDefault = (0UL << 8);
inline constexpr MTLResourceOptions MTLResourceHazardTrackingModeUntracked = (1UL << 8);
inline constexpr MTLResourceOptions MTLResourceHazardTrackingModeTracked = (2UL << 8);
struct NSFastEnumerationState {
    unsigned long state;
    ::ftlc_objc::id* itemsPtr;
    unsigned long* mutationsPtr;
    unsigned long extra[5];
};
using NSZone = void;
using NSFontWeight = CGFloat;
inline constexpr NSFontWeight NSFontWeightUltraLight = -0.80;
inline constexpr NSFontWeight NSFontWeightThin = -0.60;
inline constexpr NSFontWeight NSFontWeightLight = -0.40;
inline constexpr NSFontWeight NSFontWeightRegular = 0.0;
inline constexpr NSFontWeight NSFontWeightMedium = 0.23;
inline constexpr NSFontWeight NSFontWeightSemibold = 0.30;
inline constexpr NSFontWeight NSFontWeightBold = 0.40;
inline constexpr NSFontWeight NSFontWeightHeavy = 0.56;
inline constexpr NSFontWeight NSFontWeightBlack = 0.62;

using NSPoint = CGPoint;
using NSSize = CGSize;
using NSRect = CGRect;
using NSPointPointer = NSPoint*;
using NSPointArray = NSPoint*;
using NSSizePointer = NSSize*;
using NSRectPointer = NSRect*;
using NSRectArray = NSRect*;
using NSRangePointer = NSRange*;
using CGColorRef = void*;
using CGColorSpaceRef = void*;
using CGContextRef = void*;
using CGImageRef = void*;
using CGPathRef = void*;
using CGMutablePathRef = void*;
using CGFontRef = void*;
using CGDataProviderRef = void*;
using CGGradientRef = void*;
using CGEventRef = void*;
using CGEventSourceRef = void*;
using CGDirectDisplayID = std::uint32_t;
using CGWindowID = std::uint32_t;
using CGGlyph = std::uint16_t;
using CGWindowLevel = std::int32_t;
using CGDisplayErr = std::int32_t;
using CGDisplayConfigRef = void*;
using CGDisplayCount = std::uint32_t;
using CGDisplayModeRef = void*;
using IOReturn = std::int32_t;
inline constexpr IOReturn kIOReturnSuccess = 0;
using RgnHandle = void*;
using WindowRef = void*;
inline Boolean IsSecureEventInputEnabled() {
    static auto fn = reinterpret_cast<Boolean (*)()>(::ftlc_objc::dlsym_default("IsSecureEventInputEnabled"));
    return fn ? fn() : 0;
}
inline OSStatus EnableSecureEventInput() {
    static auto fn = reinterpret_cast<OSStatus (*)()>(::ftlc_objc::dlsym_default("EnableSecureEventInput"));
    return fn ? fn() : 0;
}
inline OSStatus DisableSecureEventInput() {
    static auto fn = reinterpret_cast<OSStatus (*)()>(::ftlc_objc::dlsym_default("DisableSecureEventInput"));
    return fn ? fn() : 0;
}
inline double CACurrentMediaTime() {
    static auto fn = reinterpret_cast<double (*)()>(::ftlc_objc::dlsym_default("CACurrentMediaTime"));
    return fn ? fn() : 0.0;
}
#ifndef nil
#define nil nullptr
#endif
#ifndef Nil
#define Nil nullptr
#endif
using dispatch_queue_t = void*;
using dispatch_group_t = void*;
using dispatch_semaphore_t = void*;
using dispatch_source_t = void*;
using dispatch_data_t = void*;
using dispatch_time_t = std::uint64_t;
using dispatch_block_t = ::ftlc_objc::Block<void()>;
using os_log_t = void*;
struct ProcessSerialNumber {
    std::uint32_t highLongOfPSN;
    std::uint32_t lowLongOfPSN;
};
using ObjectType = ::ftlc_objc::id;
using KeyType = ::ftlc_objc::id;
using ValueType = ::ftlc_objc::id;
using T1 = ::ftlc_objc::id;
using T2 = ::ftlc_objc::id;
using T3 = ::ftlc_objc::id;

// GCD (libdispatch) wrappers via RTLD_DEFAULT
#ifndef DISPATCH_QUEUE_SERIAL
#define DISPATCH_QUEUE_SERIAL nullptr
#define DISPATCH_QUEUE_CONCURRENT ((void*)1)
#define DISPATCH_CURRENT_QUEUE_LABEL nullptr
#define DISPATCH_TIME_NOW 0ULL
#define DISPATCH_TIME_FOREVER (~0ULL)
#define NSEC_PER_SEC 1000000000ULL
#define NSEC_PER_MSEC 1000000ULL
#define NSEC_PER_USEC 1000ULL
#define DISPATCH_QUEUE_PRIORITY_HIGH 2
#define DISPATCH_QUEUE_PRIORITY_DEFAULT 0
#define DISPATCH_QUEUE_PRIORITY_LOW (-2)
#define DISPATCH_QUEUE_PRIORITY_BACKGROUND (-32768)
#endif
inline void dispatch_release(void*) {}
inline void dispatch_retain(void*) {}
inline const char* dispatch_queue_get_label(dispatch_queue_t q) {
    static auto fn = reinterpret_cast<const char* (*)(dispatch_queue_t)>(::ftlc_objc::dlsym_default("dispatch_queue_get_label"));
    return fn ? fn(q) : "";
}
inline dispatch_queue_t dispatch_get_main_queue() {
    static void* p = ::ftlc_objc::dlsym_default("_dispatch_main_q");
    return p;
}
inline dispatch_queue_t dispatch_get_global_queue(long identifier, unsigned long flags) {
    static auto fn = reinterpret_cast<dispatch_queue_t (*)(long, unsigned long)>(::ftlc_objc::dlsym_default("dispatch_get_global_queue"));
    return fn ? fn(identifier, flags) : nullptr;
}
inline dispatch_queue_t dispatch_queue_create(const char* label, void* attr) {
    static auto fn = reinterpret_cast<dispatch_queue_t (*)(const char*, void*)>(::ftlc_objc::dlsym_default("dispatch_queue_create"));
    return fn ? fn(label, attr) : nullptr;
}
inline dispatch_time_t dispatch_time(dispatch_time_t when, std::int64_t delta) {
    static auto fn = reinterpret_cast<dispatch_time_t (*)(dispatch_time_t, std::int64_t)>(::ftlc_objc::dlsym_default("dispatch_time"));
    return fn ? fn(when, delta) : 0;
}
inline dispatch_group_t dispatch_group_create() {
    static auto fn = reinterpret_cast<dispatch_group_t (*)()>(::ftlc_objc::dlsym_default("dispatch_group_create"));
    return fn ? fn() : nullptr;
}
inline void dispatch_group_enter(dispatch_group_t g) {
    static auto fn = reinterpret_cast<void (*)(dispatch_group_t)>(::ftlc_objc::dlsym_default("dispatch_group_enter"));
    if (fn && g) fn(g);
}
inline void dispatch_group_leave(dispatch_group_t g) {
    static auto fn = reinterpret_cast<void (*)(dispatch_group_t)>(::ftlc_objc::dlsym_default("dispatch_group_leave"));
    if (fn && g) fn(g);
}
inline long dispatch_group_wait(dispatch_group_t g, dispatch_time_t t) {
    static auto fn = reinterpret_cast<long (*)(dispatch_group_t, dispatch_time_t)>(::ftlc_objc::dlsym_default("dispatch_group_wait"));
    static auto dt = reinterpret_cast<dispatch_time_t (*)(dispatch_time_t, int64_t)>(::ftlc_objc::dlsym_default("dispatch_time"));
    if (t == ~0ULL && dt) t = dt(0, 100000000LL);
    return (fn && g) ? fn(g, t) : 0;
}
inline dispatch_semaphore_t dispatch_semaphore_create(long value) {
    static auto fn = reinterpret_cast<dispatch_semaphore_t (*)(long)>(::ftlc_objc::dlsym_default("dispatch_semaphore_create"));
    return fn ? fn(value) : nullptr;
}
inline long dispatch_semaphore_signal(dispatch_semaphore_t s) {
    static auto fn = reinterpret_cast<long (*)(dispatch_semaphore_t)>(::ftlc_objc::dlsym_default("dispatch_semaphore_signal"));
    return (fn && s) ? fn(s) : 0;
}
inline long dispatch_semaphore_wait(dispatch_semaphore_t s, dispatch_time_t t) {
    static auto fn = reinterpret_cast<long (*)(dispatch_semaphore_t, dispatch_time_t)>(::ftlc_objc::dlsym_default("dispatch_semaphore_wait"));
    static auto dt = reinterpret_cast<dispatch_time_t (*)(dispatch_time_t, int64_t)>(::ftlc_objc::dlsym_default("dispatch_time"));
    if (t == ~0ULL && dt) t = dt(0, 100000000LL);
    return (fn && s) ? fn(s, t) : 0;
}
extern "C" __attribute__((noinline)) inline void __ftlc_gcd_trampoline(void* ctx) {
    if (!ctx) return;
    auto* fn = static_cast<std::function<void()>*>(ctx);
    try { (*fn)(); } catch (...) {}
    delete fn;
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_gcd_trampoline, __ftlc_gcd_trampoline(reinterpret_cast<void*>(_v)))

template <typename F>
inline void dispatch_async(dispatch_queue_t, F&& block) {
    static auto fn = reinterpret_cast<void (*)(dispatch_queue_t, void*, void (*)(void*))>(
        ::ftlc_objc::dlsym_default("dispatch_async_f"));
    dispatch_queue_t mq = dispatch_get_main_queue();
    if (fn && mq) {
        auto* heap_fn = new std::function<void()>(std::forward<F>(block));
        fn(mq, heap_fn, reinterpret_cast<void (*)(void*)>(__ftlc_np_gcd_trampoline()));
    } else {
        block();
    }
}
extern "C" __attribute__((noinline)) inline void __ftlc_gcd_sync_trampoline(void* ctx) {
    if (!ctx) return;
    auto* fn = static_cast<std::function<void()>*>(ctx);
    try { (*fn)(); } catch (...) {}
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_gcd_sync_trampoline, __ftlc_gcd_sync_trampoline(reinterpret_cast<void*>(_v)))

template <typename F>
inline void dispatch_sync(dispatch_queue_t q, F&& block) {
    static auto fn = reinterpret_cast<void (*)(dispatch_queue_t, void*, void (*)(void*))>(
        ::ftlc_objc::dlsym_default("dispatch_sync_f"));
    if (fn && q && q != dispatch_get_main_queue()) {
        const char* cur = dispatch_queue_get_label(nullptr);
        const char* tgt = dispatch_queue_get_label(q);
        if (!cur || !tgt || std::strcmp(cur, tgt) != 0) {
            std::function<void()> f(std::forward<F>(block));
            fn(q, &f, reinterpret_cast<void (*)(void*)>(__ftlc_np_gcd_sync_trampoline()));
            return;
        }
    }
    block();
}
template <typename F>
inline void dispatch_barrier_async(dispatch_queue_t q, F&& block) {
    dispatch_async(q, std::forward<F>(block));
}
template <typename F>
inline void dispatch_barrier_sync(dispatch_queue_t q, F&& block) {
    dispatch_sync(q, std::forward<F>(block));
}

template <typename F>
inline void dispatch_after(dispatch_time_t when, dispatch_queue_t, F&& block) {
    static auto fn = reinterpret_cast<void (*)(dispatch_time_t, dispatch_queue_t, void*, void (*)(void*))>(
        ::ftlc_objc::dlsym_default("dispatch_after_f"));
    dispatch_queue_t mq = dispatch_get_main_queue();
    if (fn && mq) {
        auto* heap_fn = new std::function<void()>(std::forward<F>(block));
        fn(when, mq, heap_fn, reinterpret_cast<void (*)(void*)>(__ftlc_np_gcd_trampoline()));
    } else {
        block();
    }
}
template <typename F>
inline void dispatch_group_notify(dispatch_group_t, dispatch_queue_t, F&& block) { block(); }
template <typename F>
inline void dispatch_group_async(dispatch_group_t, dispatch_queue_t, F&& block) { block(); }
inline void dispatch_assert_queue(dispatch_queue_t) {}
inline void dispatch_assert_queue_not(dispatch_queue_t) {}
using dispatch_once_t = long;
template <typename F>
inline void dispatch_once(dispatch_once_t* pred, F&& block) {
    if (*pred == 0) { *pred = 1; block(); }
}
using dispatch_source_type_t = const void*;
#define DISPATCH_SOURCE_TYPE_TIMER (::ftlc_objc::dlsym_default("_dispatch_source_type_timer"))
#define DISPATCH_SOURCE_TYPE_READ (::ftlc_objc::dlsym_default("_dispatch_source_type_read"))
#define DISPATCH_SOURCE_TYPE_WRITE (::ftlc_objc::dlsym_default("_dispatch_source_type_write"))
#define DISPATCH_SOURCE_TYPE_VNODE (::ftlc_objc::dlsym_default("_dispatch_source_type_vnode"))
#define DISPATCH_SOURCE_TYPE_PROC (::ftlc_objc::dlsym_default("_dispatch_source_type_proc"))
#define DISPATCH_SOURCE_TYPE_SIGNAL (::ftlc_objc::dlsym_default("_dispatch_source_type_signal"))
#define DISPATCH_SOURCE_TYPE_DATA_ADD (::ftlc_objc::dlsym_default("_dispatch_source_type_data_add"))
#define DISPATCH_SOURCE_TYPE_DATA_OR (::ftlc_objc::dlsym_default("_dispatch_source_type_data_or"))
#define DISPATCH_VNODE_DELETE 0x1
#define DISPATCH_VNODE_WRITE 0x2
#define DISPATCH_VNODE_EXTEND 0x4
#define DISPATCH_VNODE_ATTRIB 0x8
#define DISPATCH_VNODE_LINK 0x10
#define DISPATCH_VNODE_RENAME 0x20
#define DISPATCH_VNODE_REVOKE 0x40
#define DISPATCH_PROC_EXIT 0x80000000U
template <typename Ret, typename... Args>
inline Ret __ftlc_gcd_ffi(const char* sym, Args... args) {
    const auto& a = ::ftlc_objc::ffi_detail::api();
    void* fn = ::ftlc_objc::dlsym_default(sym);
    if (!fn || !a.prep_cif || !a.call) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    constexpr unsigned N = static_cast<unsigned>(sizeof...(Args));
    void* types[N ? N : 1];
    void* vals[N ? N : 1];
    void* ptr_slots[N ? N : 1] = {};
    unsigned idx = 0;
    (void)std::initializer_list<int>{(::ftlc_objc::ffi_detail::bind_arg(a, false, args, types[idx], vals[idx], ptr_slots[idx]), ++idx, 0)...};
    ::ftlc_objc::ffi_detail::FfiCif cif{};
    void* rtype = std::is_void_v<Ret> ? a.t_void : ::ftlc_objc::ffi_detail::scalar_type<Ret>(a);
    if (a.prep_cif(&cif, 1, N, rtype, types) != 0) {
        if constexpr (!std::is_void_v<Ret>) return Ret{};
        else return;
    }
    if constexpr (std::is_void_v<Ret>) {
        a.call(&cif, fn, nullptr, vals);
    } else {
        alignas(16) std::uint64_t rbuf[2] = {};
        a.call(&cif, fn, rbuf, vals);
        Ret out{};
        std::memcpy(&out, rbuf, sizeof(Ret));
        return out;
    }
}

struct __ftlc_DispatchSourceCtx {
    std::function<void()> event_fn;
    std::function<void()> cancel_fn;
};
inline __ftlc_DispatchSourceCtx* __ftlc_ds_ctx(dispatch_source_t s) {
    static std::unordered_map<void*, __ftlc_DispatchSourceCtx*> map;
    auto it = map.find(s);
    if (it != map.end()) return it->second;
    auto* ctx = new __ftlc_DispatchSourceCtx{};
    map.emplace(s, ctx);
    __ftlc_gcd_ffi<void>("dispatch_set_context", static_cast<void*>(s), static_cast<void*>(ctx));
    return ctx;
}
extern "C" __attribute__((noinline)) inline void __ftlc_ds_event_trampoline(void* p) {
    if (!p) return;
    auto* ctx = static_cast<__ftlc_DispatchSourceCtx*>(p);
    try { if (ctx->event_fn) ctx->event_fn(); } catch (...) {}
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_ds_event_trampoline, __ftlc_ds_event_trampoline(reinterpret_cast<void*>(_v)))
extern "C" __attribute__((noinline)) inline void __ftlc_ds_cancel_trampoline(void* p) {
    if (!p) return;
    auto* ctx = static_cast<__ftlc_DispatchSourceCtx*>(p);
    try { if (ctx->cancel_fn) ctx->cancel_fn(); } catch (...) {}
}
FTLC_NATIVE_PTR_INLINE_VOID_CALL(__ftlc_np_ds_cancel_trampoline, __ftlc_ds_cancel_trampoline(reinterpret_cast<void*>(_v)))

inline dispatch_source_t dispatch_source_create(dispatch_source_type_t type, std::uintptr_t handle, unsigned long mask, dispatch_queue_t) {
    dispatch_queue_t mq = dispatch_get_main_queue();
    return __ftlc_gcd_ffi<dispatch_source_t>("dispatch_source_create", const_cast<void*>(type), handle, mask, mq);
}
inline void dispatch_source_set_timer(dispatch_source_t s, dispatch_time_t start, std::uint64_t interval, std::uint64_t leeway) {
    if (s) __ftlc_gcd_ffi<void>("dispatch_source_set_timer", s, start, interval, leeway);
}
template <typename F>
inline void dispatch_source_set_event_handler(dispatch_source_t s, F&& block) {
    if (!s) return;
    auto* ctx = __ftlc_ds_ctx(s);
    ctx->event_fn = std::forward<F>(block);
    __ftlc_gcd_ffi<void>("dispatch_source_set_event_handler_f", s, __ftlc_np_ds_event_trampoline());
}
template <typename F>
inline void dispatch_source_set_cancel_handler(dispatch_source_t s, F&& block) {
    if (!s) return;
    auto* ctx = __ftlc_ds_ctx(s);
    ctx->cancel_fn = std::forward<F>(block);
    __ftlc_gcd_ffi<void>("dispatch_source_set_cancel_handler_f", s, __ftlc_np_ds_cancel_trampoline());
}
inline void dispatch_source_cancel(dispatch_source_t s) {
    if (s) __ftlc_gcd_ffi<void>("dispatch_source_cancel", s);
}
inline void dispatch_resume(void* o) {
    if (o) __ftlc_gcd_ffi<void>("dispatch_resume", o);
}
inline void dispatch_suspend(void* o) {
    if (o) __ftlc_gcd_ffi<void>("dispatch_suspend", o);
}
inline void dispatch_source_merge_data(dispatch_source_t s, unsigned long v) {
    if (s) __ftlc_gcd_ffi<void>("dispatch_source_merge_data", s, v);
}
inline unsigned long dispatch_source_get_data(dispatch_source_t s) {
    return s ? __ftlc_gcd_ffi<unsigned long>("dispatch_source_get_data", s) : 0;
}
inline void dispatch_queue_set_specific(dispatch_queue_t q, const void* key, void* ctx, void (*destructor)(void*)) {
    static auto fn = reinterpret_cast<void (*)(dispatch_queue_t, const void*, void*, void (*)(void*))>(::ftlc_objc::dlsym_default("dispatch_queue_set_specific"));
    if (fn && q) fn(q, key, ctx, destructor);
}
inline void* dispatch_queue_get_specific(dispatch_queue_t q, const void* key) {
    static auto fn = reinterpret_cast<void* (*)(dispatch_queue_t, const void*)>(::ftlc_objc::dlsym_default("dispatch_queue_get_specific"));
    return (fn && q) ? fn(q, key) : nullptr;
}
inline void* dispatch_get_specific(const void* key) {
    static auto fn = reinterpret_cast<void* (*)(const void*)>(::ftlc_objc::dlsym_default("dispatch_get_specific"));
    return fn ? fn(key) : nullptr;
}
using NSModalResponse = NSInteger;
inline constexpr NSModalResponse NSModalResponseStop = -1000;
inline constexpr NSModalResponse NSModalResponseAbort = -1001;
inline constexpr NSModalResponse NSModalResponseContinue = -1002;
inline constexpr NSModalResponse NSModalResponseOK = 1;
inline constexpr NSModalResponse NSModalResponseCancel = 0;
inline constexpr NSModalResponse NSModalResponseAlertFirstButtonReturn = 1000;
inline constexpr NSModalResponse NSModalResponseAlertSecondButtonReturn = 1001;
inline constexpr NSModalResponse NSModalResponseAlertThirdButtonReturn = 1002;
inline constexpr NSModalResponse NSAlertFirstButtonReturn = 1000;
inline constexpr NSModalResponse NSAlertSecondButtonReturn = 1001;
inline constexpr NSModalResponse NSAlertThirdButtonReturn = 1002;
using NSControlStateValue = NSInteger;
inline constexpr NSControlStateValue NSControlStateValueMixed = -1;
inline constexpr NSControlStateValue NSControlStateValueOff = 0;
inline constexpr NSControlStateValue NSControlStateValueOn = 1;
using NSComparator = ::ftlc_objc::Block<long(::ftlc_objc::id, ::ftlc_objc::id)>;
using NSStringEncoding = NSUInteger;
inline constexpr NSStringEncoding NSASCIIStringEncoding = 1;
inline constexpr NSStringEncoding NSNEXTSTEPStringEncoding = 2;
inline constexpr NSStringEncoding NSJapaneseEUCStringEncoding = 3;
inline constexpr NSStringEncoding NSUTF8StringEncoding = 4;
inline constexpr NSStringEncoding NSISOLatin1StringEncoding = 5;
inline constexpr NSStringEncoding NSSymbolStringEncoding = 6;
inline constexpr NSStringEncoding NSNonLossyASCIIStringEncoding = 7;
inline constexpr NSStringEncoding NSShiftJISStringEncoding = 8;
inline constexpr NSStringEncoding NSISOLatin2StringEncoding = 9;
inline constexpr NSStringEncoding NSUnicodeStringEncoding = 10;
inline constexpr NSStringEncoding NSWindowsCP1251StringEncoding = 11;
inline constexpr NSStringEncoding NSWindowsCP1252StringEncoding = 12;
inline constexpr NSStringEncoding NSWindowsCP1253StringEncoding = 13;
inline constexpr NSStringEncoding NSWindowsCP1254StringEncoding = 14;
inline constexpr NSStringEncoding NSWindowsCP1250StringEncoding = 15;
inline constexpr NSStringEncoding NSISO2022JPStringEncoding = 21;
inline constexpr NSStringEncoding NSMacOSRomanStringEncoding = 30;
inline constexpr NSStringEncoding NSUTF16StringEncoding = 10;
inline constexpr NSStringEncoding NSUTF16BigEndianStringEncoding = 0x90000100U;
inline constexpr NSStringEncoding NSUTF16LittleEndianStringEncoding = 0x94000100U;
inline constexpr NSStringEncoding NSUTF32StringEncoding = 0x8c000100U;
inline constexpr NSStringEncoding NSUTF32BigEndianStringEncoding = 0x98000100U;
inline constexpr NSStringEncoding NSUTF32LittleEndianStringEncoding = 0x9c000100U;
inline constexpr long long NSPointerFunctionsWeakMemory = (5LL << 0);
using CTFontRef = void*;
using CTLineRef = void*;
using CTRunRef = void*;
using CTFramesetterRef = void*;
using CTFontDescriptorRef = void*;
using CFTypeRef = const void*;
using CFStringRef = const void*;
using CFMutableStringRef = void*;
using CFAllocatorRef = const void*;
using CFArrayRef = const void*;
using CFMutableArrayRef = void*;
using CFDictionaryRef = const void*;
using CFMutableDictionaryRef = void*;
using CFDataRef = const void*;
using CFURLRef = const void*;
using CFNumberRef = const void*;
using CFBooleanRef = const void*;
using CFErrorRef = void*;
using CFRunLoopRef = void*;
using CFRunLoopSourceRef = void*;
using CFRunLoopTimerRef = void*;
using CFBundleRef = void*;
using CFUUIDRef = const void*;
using CFNotificationCenterRef = void*;
using SecCertificateRef = void*;
using SecIdentityRef = void*;
using SecKeyRef = void*;
using SecTrustRef = void*;
using SecAccessRef = void*;
using SecKeychainItemRef = void*;
using SecKeychainRef = void*;
using SecCodeRef = void*;
using SecStaticCodeRef = void*;
inline CFStringRef __ftlc_cf_sym(const char* name) {
    auto* p = reinterpret_cast<CFStringRef*>(::ftlc_objc::dlsym_default(name));
    return p ? *p : nullptr;
}
#define kCFBundleExecutableKey (__ftlc_cf_sym("kCFBundleExecutableKey"))
#define kCFBundleIdentifierKey (__ftlc_cf_sym("kCFBundleIdentifierKey"))
#define kCFBundleNameKey (__ftlc_cf_sym("kCFBundleNameKey"))
#define kCFBundleVersionKey (__ftlc_cf_sym("kCFBundleVersionKey"))
#define kCFRunLoopDefaultMode (__ftlc_cf_sym("kCFRunLoopDefaultMode"))
#define kCFRunLoopCommonModes (__ftlc_cf_sym("kCFRunLoopCommonModes"))

using FSEventStreamRef = void*;
using ConstFSEventStreamRef = const void*;
using FSEventStreamEventId = std::uint64_t;
using FSEventStreamCreateFlags = std::uint32_t;
using FSEventStreamEventFlags = std::uint32_t;
struct FSEventStreamContext {
    CFIndex version;
    void* info;
    const void* (*retain)(const void*);
    void (*release)(const void*);
    CFStringRef (*copyDescription)(const void*);
};
using FSEventStreamCallback = void (*)(ConstFSEventStreamRef, void*, std::size_t, void*, const FSEventStreamEventFlags*, const FSEventStreamEventId*);
inline constexpr FSEventStreamEventId kFSEventStreamEventIdSinceNow = 0xFFFFFFFFFFFFFFFFULL;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagNone = 0x0;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagUseCFTypes = 0x1;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagNoDefer = 0x2;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagWatchRoot = 0x4;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagIgnoreSelf = 0x8;
inline constexpr FSEventStreamCreateFlags kFSEventStreamCreateFlagFileEvents = 0x10;
inline FSEventStreamRef FSEventStreamCreate(CFAllocatorRef alloc, FSEventStreamCallback cb, FSEventStreamContext* ctx, CFArrayRef paths, FSEventStreamEventId since, CFTimeInterval latency, FSEventStreamCreateFlags flags) {
    static auto fn = reinterpret_cast<FSEventStreamRef (*)(CFAllocatorRef, FSEventStreamCallback, FSEventStreamContext*, CFArrayRef, FSEventStreamEventId, CFTimeInterval, FSEventStreamCreateFlags)>(::ftlc_objc::dlsym_default("FSEventStreamCreate"));
    return fn ? fn(alloc, cb, ctx, paths, since, latency, flags) : nullptr;
}
inline void FSEventStreamScheduleWithRunLoop(FSEventStreamRef s, CFRunLoopRef rl, CFStringRef mode) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef, CFRunLoopRef, CFStringRef)>(::ftlc_objc::dlsym_default("FSEventStreamScheduleWithRunLoop"));
    if (fn && s) fn(s, rl, mode);
}
inline void FSEventStreamSetDispatchQueue(FSEventStreamRef s, void* q) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef, void*)>(::ftlc_objc::dlsym_default("FSEventStreamSetDispatchQueue"));
    if (fn && s) fn(s, q);
}
inline Boolean FSEventStreamStart(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<Boolean (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamStart"));
    return (fn && s) ? fn(s) : 0;
}
inline void FSEventStreamStop(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamStop"));
    if (fn && s) fn(s);
}
inline void FSEventStreamInvalidate(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamInvalidate"));
    if (fn && s) fn(s);
}
inline void FSEventStreamRelease(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamRelease"));
    if (fn && s) fn(s);
}

// CoreFoundation UTF-16 surrogate helpers & basic CF/CG/CT C runtime functions via RTLD_DEFAULT
inline Boolean CFStringIsSurrogateHighCharacter(UniChar c) { return (c >= 0xD800 && c <= 0xDBFF) ? 1 : 0; }
inline Boolean CFStringIsSurrogateLowCharacter(UniChar c) { return (c >= 0xDC00 && c <= 0xDFFF) ? 1 : 0; }
inline UTF32Char CFStringGetLongCharacterForSurrogatePair(UniChar high, UniChar low) {
    return ((static_cast<UTF32Char>(high) - 0xD800U) << 10) + (static_cast<UTF32Char>(low) - 0xDC00U) + 0x10000U;
}
inline Boolean CFStringGetSurrogatePairForLongCharacter(UTF32Char ch, UniChar* surrogates) {
    if (ch < 0x10000U || ch > 0x10FFFFU) { if (surrogates) surrogates[0] = static_cast<UniChar>(ch); return 0; }
    ch -= 0x10000U;
    if (surrogates) {
        surrogates[0] = static_cast<UniChar>((ch >> 10) + 0xD800U);
        surrogates[1] = static_cast<UniChar>((ch & 0x3FFU) + 0xDC00U);
    }
    return 1;
}
inline void CFRelease(CFTypeRef cf) {
    static auto fn = reinterpret_cast<void (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFRelease"));
    if (fn && cf) fn(cf);
}
inline CFTypeRef CFRetain(CFTypeRef cf) {
    static auto fn = reinterpret_cast<CFTypeRef (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFRetain"));
    return (fn && cf) ? fn(cf) : cf;
}
inline CFTypeRef CFAutorelease(CFTypeRef cf) {
    static auto fn = reinterpret_cast<CFTypeRef (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFAutorelease"));
    return (fn && cf) ? fn(cf) : cf;
}
inline Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    static auto fn = reinterpret_cast<Boolean (*)(CFTypeRef, CFTypeRef)>(::ftlc_objc::dlsym_default("CFEqual"));
    return fn ? fn(a, b) : (a == b);
}
inline CGColorSpaceRef CGColorSpaceCreateDeviceRGB() {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)()>(::ftlc_objc::dlsym_default("CGColorSpaceCreateDeviceRGB"));
    return fn ? fn() : nullptr;
}
inline CGColorSpaceRef CGColorSpaceCreateDeviceGray() {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)()>(::ftlc_objc::dlsym_default("CGColorSpaceCreateDeviceGray"));
    return fn ? fn() : nullptr;
}
inline CGColorSpaceRef CGColorSpaceCreateWithName(CFStringRef name) {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)(CFStringRef)>(::ftlc_objc::dlsym_default("CGColorSpaceCreateWithName"));
    return fn ? fn(name) : nullptr;
}
inline void CGColorSpaceRelease(CGColorSpaceRef cs) {
    static auto fn = reinterpret_cast<void (*)(CGColorSpaceRef)>(::ftlc_objc::dlsym_default("CGColorSpaceRelease"));
    if (fn && cs) fn(cs);
}
inline CGContextRef CGBitmapContextCreate(void* data, std::size_t w, std::size_t h, std::size_t bpc, std::size_t bpr, CGColorSpaceRef cs, std::uint32_t info) {
    static auto fn = reinterpret_cast<CGContextRef (*)(void*, std::size_t, std::size_t, std::size_t, std::size_t, CGColorSpaceRef, std::uint32_t)>(::ftlc_objc::dlsym_default("CGBitmapContextCreate"));
    return fn ? fn(data, w, h, bpc, bpr, cs, info) : nullptr;
}
inline CGImageRef CGBitmapContextCreateImage(CGContextRef ctx) {
    static auto fn = reinterpret_cast<CGImageRef (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextCreateImage"));
    return fn ? fn(ctx) : nullptr;
}
inline void CGContextRelease(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextRelease"));
    if (fn && ctx) fn(ctx);
}
inline void CGImageRelease(CGImageRef img) {
    static auto fn = reinterpret_cast<void (*)(CGImageRef)>(::ftlc_objc::dlsym_default("CGImageRelease"));
    if (fn && img) fn(img);
}
inline void CGContextDrawImage(CGContextRef ctx, CGRect rect, CGImageRef img) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextDrawImage");
    if (fn && ctx && img) ::ftlc_objc::c_call_ffi<void>(fn, ctx, rect, img);
}
inline void CGContextSaveGState(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextSaveGState"));
    if (fn) fn(ctx);
}
inline void CGContextRestoreGState(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextRestoreGState"));
    if (fn) fn(ctx);
}
inline void CGContextClearRect(CGContextRef ctx, CGRect rect) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextClearRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, rect);
}
inline void CGContextFillRect(CGContextRef ctx, CGRect rect) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextFillRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, rect);
}
inline void CGContextSetRGBFillColor(CGContextRef ctx, CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGContextSetRGBFillColor"));
    if (fn) fn(ctx, r, g, b, a);
}
inline void CGContextSetFillColorWithColor(CGContextRef ctx, CGColorRef c) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGColorRef)>(::ftlc_objc::dlsym_default("CGContextSetFillColorWithColor"));
    if (fn) fn(ctx, c);
}
inline void CGContextSetStrokeColorWithColor(CGContextRef ctx, CGColorRef c) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGColorRef)>(::ftlc_objc::dlsym_default("CGContextSetStrokeColorWithColor"));
    if (fn) fn(ctx, c);
}
inline void CGContextScaleCTM(CGContextRef ctx, CGFloat sx, CGFloat sy) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGContextScaleCTM"));
    if (fn) fn(ctx, sx, sy);
}
inline void CGContextTranslateCTM(CGContextRef ctx, CGFloat tx, CGFloat ty) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGContextTranslateCTM"));
    if (fn) fn(ctx, tx, ty);
}
inline void CGContextSetBlendMode(CGContextRef ctx, int mode) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, int)>(::ftlc_objc::dlsym_default("CGContextSetBlendMode"));
    if (fn) fn(ctx, mode);
}
inline void CGContextSetInterpolationQuality(CGContextRef ctx, int q) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, int)>(::ftlc_objc::dlsym_default("CGContextSetInterpolationQuality"));
    if (fn) fn(ctx, q);
}
inline void CGContextSetAllowsAntialiasing(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetAllowsAntialiasing"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetShouldAntialias(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetShouldAntialias"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetShouldSmoothFonts(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetShouldSmoothFonts"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetAllowsFontSmoothing(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetAllowsFontSmoothing"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetShouldSubpixelPositionFonts(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetShouldSubpixelPositionFonts"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetAllowsFontSubpixelPositioning(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetAllowsFontSubpixelPositioning"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetAllowsFontSubpixelQuantization(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetAllowsFontSubpixelQuantization"));
    if (fn) fn(ctx, b);
}
inline void CGContextSetShouldSubpixelQuantizeFonts(CGContextRef ctx, bool b) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, bool)>(::ftlc_objc::dlsym_default("CGContextSetShouldSubpixelQuantizeFonts"));
    if (fn) fn(ctx, b);
}
inline std::size_t CGImageGetWidth(CGImageRef img) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGImageRef)>(::ftlc_objc::dlsym_default("CGImageGetWidth"));
    return fn ? fn(img) : 0;
}
inline std::size_t CGImageGetHeight(CGImageRef img) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGImageRef)>(::ftlc_objc::dlsym_default("CGImageGetHeight"));
    return fn ? fn(img) : 0;
}
inline CGPoint CGEventGetLocation(CGEventRef ev) {
    static void* fn = ::ftlc_objc::dlsym_default("CGEventGetLocation");
    return (fn && ev) ? ::ftlc_objc::c_call_ffi<CGPoint>(fn, ev) : CGPoint{0.0, 0.0};
}
inline CGEventRef CGEventCreateMouseEvent(CGEventSourceRef src, std::uint32_t type, CGPoint pos, std::uint32_t btn) {
    static void* fn = ::ftlc_objc::dlsym_default("CGEventCreateMouseEvent");
    return fn ? ::ftlc_objc::c_call_ffi<CGEventRef>(fn, src, type, pos, btn) : nullptr;
}
inline CGMutablePathRef CGPathCreateMutable() {
    static auto fn = reinterpret_cast<CGMutablePathRef (*)()>(::ftlc_objc::dlsym_default("CGPathCreateMutable"));
    return fn ? fn() : nullptr;
}
inline CGPathRef CGPathCreateCopy(CGPathRef p) {
    static auto fn = reinterpret_cast<CGPathRef (*)(CGPathRef)>(::ftlc_objc::dlsym_default("CGPathCreateCopy"));
    return (fn && p) ? fn(p) : nullptr;
}
inline void CGPathRelease(CGPathRef p) {
    static auto fn = reinterpret_cast<void (*)(CGPathRef)>(::ftlc_objc::dlsym_default("CGPathRelease"));
    if (fn && p) fn(p);
}
inline void CGPathMoveToPoint(CGMutablePathRef p, const CGAffineTransform* m, CGFloat x, CGFloat y) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef, const CGAffineTransform*, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGPathMoveToPoint"));
    if (fn && p) fn(p, m, x, y);
}
inline void CGPathAddLineToPoint(CGMutablePathRef p, const CGAffineTransform* m, CGFloat x, CGFloat y) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef, const CGAffineTransform*, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGPathAddLineToPoint"));
    if (fn && p) fn(p, m, x, y);
}
inline void CGPathAddCurveToPoint(CGMutablePathRef p, const CGAffineTransform* m, CGFloat cp1x, CGFloat cp1y, CGFloat cp2x, CGFloat cp2y, CGFloat x, CGFloat y) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef, const CGAffineTransform*, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGPathAddCurveToPoint"));
    if (fn && p) fn(p, m, cp1x, cp1y, cp2x, cp2y, x, y);
}
inline void CGPathAddQuadCurveToPoint(CGMutablePathRef p, const CGAffineTransform* m, CGFloat cpx, CGFloat cpy, CGFloat x, CGFloat y) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef, const CGAffineTransform*, CGFloat, CGFloat, CGFloat, CGFloat)>(::ftlc_objc::dlsym_default("CGPathAddQuadCurveToPoint"));
    if (fn && p) fn(p, m, cpx, cpy, x, y);
}
inline void CGPathAddRect(CGMutablePathRef p, const CGAffineTransform* m, CGRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("CGPathAddRect");
    if (fn && p) ::ftlc_objc::c_call_ffi<void>(fn, p, m, r);
}
inline void CGPathAddArc(CGMutablePathRef p, const CGAffineTransform* m, CGFloat x, CGFloat y, CGFloat r, CGFloat sa, CGFloat ea, bool cw) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef, const CGAffineTransform*, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat, bool)>(::ftlc_objc::dlsym_default("CGPathAddArc"));
    if (fn && p) fn(p, m, x, y, r, sa, ea, cw);
}
inline void CGPathCloseSubpath(CGMutablePathRef p) {
    static auto fn = reinterpret_cast<void (*)(CGMutablePathRef)>(::ftlc_objc::dlsym_default("CGPathCloseSubpath"));
    if (fn && p) fn(p);
}
inline void NSDivideRect(NSRect inRect, NSRect* slice, NSRect* rem, CGFloat amount, NSUInteger edge) {
    static void* fn = ::ftlc_objc::dlsym_default("NSDivideRect");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, inRect, slice, rem, amount, edge);
}
inline void NSRectFillUsingOperation(NSRect r, NSUInteger op) {
    static void* fn = ::ftlc_objc::dlsym_default("NSRectFillUsingOperation");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r, op);
}

inline constexpr CGPoint CGPointZero{0.0, 0.0};
inline constexpr CGSize CGSizeZero{0.0, 0.0};
inline constexpr CGRect CGRectZero{{0.0, 0.0}, {0.0, 0.0}};
inline constexpr CGRect CGRectNull{{__builtin_huge_val(), __builtin_huge_val()}, {0.0, 0.0}};
inline constexpr CGRect CGRectInfinite{{-__builtin_huge_val(), -__builtin_huge_val()}, {__builtin_huge_val(), __builtin_huge_val()}};
inline constexpr NSPoint NSZeroPoint{0.0, 0.0};
inline constexpr NSSize NSZeroSize{0.0, 0.0};
inline constexpr NSRect NSZeroRect{{0.0, 0.0}, {0.0, 0.0}};
inline constexpr NSRange NSZeroRange{0, 0};
inline constexpr NSEdgeInsets NSEdgeInsetsZero{0.0, 0.0, 0.0, 0.0};
inline constexpr CGAffineTransform CGAffineTransformIdentity{1.0, 0.0, 0.0, 1.0, 0.0, 0.0};

inline CGPoint CGPointMake(CGFloat x, CGFloat y) { return CGPoint{x, y}; }
inline CGSize CGSizeMake(CGFloat w, CGFloat h) { return CGSize{w, h}; }
inline CGRect CGRectMake(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return CGRect{{x, y}, {w, h}}; }
inline NSPoint NSMakePoint(CGFloat x, CGFloat y) { return NSPoint{x, y}; }
inline NSSize NSMakeSize(CGFloat w, CGFloat h) { return NSSize{w, h}; }
inline NSRect NSMakeRect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return NSRect{{x, y}, {w, h}}; }
inline NSEdgeInsets NSEdgeInsetsMake(CGFloat top, CGFloat left, CGFloat bottom, CGFloat right) {
    return NSEdgeInsets{top, left, bottom, right};
}
inline CGFloat NSWidth(NSRect r) { return r.size.width; }
inline CGFloat NSHeight(NSRect r) { return r.size.height; }
inline CGFloat NSMinX(NSRect r) { return r.origin.x; }
inline CGFloat NSMinY(NSRect r) { return r.origin.y; }
inline CGFloat NSMidX(NSRect r) { return r.origin.x + r.size.width * 0.5; }
inline CGFloat NSMidY(NSRect r) { return r.origin.y + r.size.height * 0.5; }
inline CGFloat NSMaxX(NSRect r) { return r.origin.x + r.size.width; }
inline CGFloat NSMaxY(NSRect r) { return r.origin.y + r.size.height; }
inline CGFloat CGRectGetWidth(CGRect r) { return r.size.width; }
inline CGFloat CGRectGetHeight(CGRect r) { return r.size.height; }
inline CGFloat CGRectGetMinX(CGRect r) { return r.origin.x; }
inline CGFloat CGRectGetMinY(CGRect r) { return r.origin.y; }
inline CGFloat CGRectGetMidX(CGRect r) { return r.origin.x + r.size.width * 0.5; }
inline CGFloat CGRectGetMidY(CGRect r) { return r.origin.y + r.size.height * 0.5; }
inline CGFloat CGRectGetMaxX(CGRect r) { return r.origin.x + r.size.width; }
inline CGFloat CGRectGetMaxY(CGRect r) { return r.origin.y + r.size.height; }
inline bool NSIsEmptyRect(NSRect r) { return r.size.width <= 0.0 || r.size.height <= 0.0; }
inline bool CGRectIsEmpty(CGRect r) { return NSIsEmptyRect(r); }
inline bool NSEqualPoints(NSPoint a, NSPoint b) { return a.x == b.x && a.y == b.y; }
inline bool CGPointEqualToPoint(CGPoint a, CGPoint b) { return NSEqualPoints(a, b); }
inline bool NSEqualSizes(NSSize a, NSSize b) { return a.width == b.width && a.height == b.height; }
inline bool CGSizeEqualToSize(CGSize a, CGSize b) { return NSEqualSizes(a, b); }
inline bool NSEqualRects(NSRect a, NSRect b) { return NSEqualPoints(a.origin, b.origin) && NSEqualSizes(a.size, b.size); }
inline bool CGRectEqualToRect(CGRect a, CGRect b) { return NSEqualRects(a, b); }
inline bool NSPointInRect(NSPoint p, NSRect r) {
    return p.x >= r.origin.x && p.x < NSMaxX(r) && p.y >= r.origin.y && p.y < NSMaxY(r);
}
inline bool CGRectContainsPoint(CGRect r, CGPoint p) { return NSPointInRect(p, r); }
inline NSRect NSOffsetRect(NSRect r, CGFloat dx, CGFloat dy) {
    return NSMakeRect(r.origin.x + dx, r.origin.y + dy, r.size.width, r.size.height);
}
inline CGRect CGRectOffset(CGRect r, CGFloat dx, CGFloat dy) { return NSOffsetRect(r, dx, dy); }
inline NSRect NSInsetRect(NSRect r, CGFloat dx, CGFloat dy) {
    return NSMakeRect(r.origin.x + dx, r.origin.y + dy, r.size.width - 2.0 * dx, r.size.height - 2.0 * dy);
}
inline CGRect CGRectInset(CGRect r, CGFloat dx, CGFloat dy) { return NSInsetRect(r, dx, dy); }
inline bool NSIntersectsRect(NSRect a, NSRect b) {
    return !NSIsEmptyRect(a) && !NSIsEmptyRect(b) &&
           NSMaxX(a) > NSMinX(b) && NSMaxX(b) > NSMinX(a) &&
           NSMaxY(a) > NSMinY(b) && NSMaxY(b) > NSMinY(a);
}
inline bool CGRectIntersectsRect(CGRect a, CGRect b) { return NSIntersectsRect(a, b); }
inline NSRect NSIntersectionRect(NSRect a, NSRect b) {
    if (!NSIntersectsRect(a, b)) return NSZeroRect;
    CGFloat x0 = a.origin.x > b.origin.x ? a.origin.x : b.origin.x;
    CGFloat y0 = a.origin.y > b.origin.y ? a.origin.y : b.origin.y;
    CGFloat x1 = NSMaxX(a) < NSMaxX(b) ? NSMaxX(a) : NSMaxX(b);
    CGFloat y1 = NSMaxY(a) < NSMaxY(b) ? NSMaxY(a) : NSMaxY(b);
    return NSMakeRect(x0, y0, x1 - x0, y1 - y0);
}
inline CGRect CGRectIntersection(CGRect a, CGRect b) { return NSIntersectionRect(a, b); }
inline NSRect NSUnionRect(NSRect a, NSRect b) {
    if (NSIsEmptyRect(a)) return b;
    if (NSIsEmptyRect(b)) return a;
    CGFloat x0 = a.origin.x < b.origin.x ? a.origin.x : b.origin.x;
    CGFloat y0 = a.origin.y < b.origin.y ? a.origin.y : b.origin.y;
    CGFloat x1 = NSMaxX(a) > NSMaxX(b) ? NSMaxX(a) : NSMaxX(b);
    CGFloat y1 = NSMaxY(a) > NSMaxY(b) ? NSMaxY(a) : NSMaxY(b);
    return NSMakeRect(x0, y0, x1 - x0, y1 - y0);
}
inline CGRect CGRectUnion(CGRect a, CGRect b) { return NSUnionRect(a, b); }
inline NSRect NSIntegralRect(NSRect r) {
    if (NSIsEmptyRect(r)) return NSZeroRect;
    CGFloat x0 = std::floor(r.origin.x);
    CGFloat y0 = std::floor(r.origin.y);
    CGFloat x1 = std::ceil(NSMaxX(r));
    CGFloat y1 = std::ceil(NSMaxY(r));
    return NSMakeRect(x0, y0, x1 - x0, y1 - y0);
}
inline NSUInteger NSMaxRange(NSRange r) { return r.location + r.length; }
inline bool NSLocationInRange(NSUInteger loc, NSRange r) { return loc >= r.location && (loc - r.location) < r.length; }
inline bool NSEqualRanges(NSRange a, NSRange b) { return a.location == b.location && a.length == b.length; }
#ifdef FTLC_SWIFT_OBJC_CLASSES
template <std::same_as<NSRect> _R> inline NSRect operator*(const _R& r, double s) { return NSRect{{r.origin.x * s, r.origin.y * s}, {r.size.width * s, r.size.height * s}}; }
template <std::same_as<NSRect> _R> inline NSRect operator*(double s, const _R& r) { return r * s; }
template <std::same_as<NSRect> _R> inline NSRect operator/(const _R& r, double s) { return NSRect{{r.origin.x / s, r.origin.y / s}, {r.size.width / s, r.size.height / s}}; }
template <std::same_as<NSRect> _R> inline NSRect& operator*=(_R& r, double s) { r = r * s; return r; }
template <std::same_as<NSPoint> _P> inline NSPoint operator*(const _P& p, double s) { return NSPoint{p.x * s, p.y * s}; }
template <std::same_as<NSPoint> _P> inline NSPoint operator*(double s, const _P& p) { return p * s; }
template <std::same_as<NSPoint> _P> inline NSPoint operator/(const _P& p, double s) { return NSPoint{p.x / s, p.y / s}; }
template <std::same_as<NSPoint> _P> inline NSPoint operator+(const _P& a, const _P& b) { return NSPoint{a.x + b.x, a.y + b.y}; }
template <std::same_as<NSPoint> _P> inline NSPoint operator-(const _P& a, const _P& b) { return NSPoint{a.x - b.x, a.y - b.y}; }
template <std::same_as<NSSize> _S> inline NSSize operator*(const _S& z, double s) { return NSSize{z.width * s, z.height * s}; }
template <std::same_as<NSSize> _S> inline NSSize operator*(double s, const _S& z) { return z * s; }
template <std::same_as<NSSize> _S> inline NSSize operator/(const _S& z, double s) { return NSSize{z.width / s, z.height / s}; }
template <std::same_as<NSSize> _S> inline NSSize operator+(const _S& a, const _S& b) { return NSSize{a.width + b.width, a.height + b.height}; }
template <std::same_as<NSSize> _S> inline NSSize operator-(const _S& a, const _S& b) { return NSSize{a.width - b.width, a.height - b.height}; }
inline NSPoint abs(const NSPoint& p) { return NSPoint{p.x < 0 ? -p.x : p.x, p.y < 0 ? -p.y : p.y}; }
inline NSSize abs(const NSSize& z) { return NSSize{z.width < 0 ? -z.width : z.width, z.height < 0 ? -z.height : z.height}; }
#endif

// Real Apple AppKit/Foundation C functions resolved lazily via RTLD_DEFAULT
inline int NSApplicationMain(int argc, const char* argv[]) {
    ::ftlc_objc::load_framework("/System/Library/Frameworks/Cocoa.framework/Cocoa");
    static auto fn = reinterpret_cast<int (*)(int, const char*[])>(::ftlc_objc::dlsym_default("NSApplicationMain"));
    return fn ? fn(argc, argv) : 1;
}
inline int UIApplicationMain(int argc, char* argv[], ::ftlc_objc::id principalClassName, ::ftlc_objc::id delegateClassName) {
    static auto fn = reinterpret_cast<int (*)(int, char*[], ::ftlc_objc::id, ::ftlc_objc::id)>(::ftlc_objc::dlsym_default("UIApplicationMain"));
    return fn ? fn(argc, argv, principalClassName, delegateClassName) : 1;
}
inline CGContextRef UIGraphicsGetCurrentContext() {
    static auto fn = reinterpret_cast<CGContextRef (*)()>(::ftlc_objc::dlsym_default("UIGraphicsGetCurrentContext"));
    return fn ? fn() : nullptr;
}
inline void UIGraphicsPushContext(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("UIGraphicsPushContext"));
    if (fn) fn(ctx);
}
inline void UIGraphicsPopContext() {
    static auto fn = reinterpret_cast<void (*)()>(::ftlc_objc::dlsym_default("UIGraphicsPopContext"));
    if (fn) fn();
}
inline void UIGraphicsBeginImageContext(CGSize size) {
    static auto fn = reinterpret_cast<void (*)(CGSize)>(::ftlc_objc::dlsym_default("UIGraphicsBeginImageContext"));
    if (fn) fn(size);
}
inline void UIGraphicsBeginImageContextWithOptions(CGSize size, bool opaque, CGFloat scale) {
    static auto fn = reinterpret_cast<void (*)(CGSize, bool, CGFloat)>(::ftlc_objc::dlsym_default("UIGraphicsBeginImageContextWithOptions"));
    if (fn) fn(size, opaque, scale);
}
inline ::ftlc_objc::id UIGraphicsGetImageFromCurrentImageContext() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("UIGraphicsGetImageFromCurrentImageContext"));
    return fn ? fn() : nullptr;
}
inline void UIGraphicsEndImageContext() {
    static auto fn = reinterpret_cast<void (*)()>(::ftlc_objc::dlsym_default("UIGraphicsEndImageContext"));
    if (fn) fn();
}
inline void UIRectFill(CGRect rect) {
    static auto fn = reinterpret_cast<void (*)(CGRect)>(::ftlc_objc::dlsym_default("UIRectFill"));
    if (fn) fn(rect);
}
inline void UIRectFrame(CGRect rect) {
    static auto fn = reinterpret_cast<void (*)(CGRect)>(::ftlc_objc::dlsym_default("UIRectFrame"));
    if (fn) fn(rect);
}
inline void UIRectClip(CGRect rect) {
    static auto fn = reinterpret_cast<void (*)(CGRect)>(::ftlc_objc::dlsym_default("UIRectClip"));
    if (fn) fn(rect);
}
inline ::ftlc_objc::id UIImagePNGRepresentation(::ftlc_objc::id img) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::id)>(::ftlc_objc::dlsym_default("UIImagePNGRepresentation"));
    return fn ? fn(img) : nullptr;
}
inline ::ftlc_objc::id UIImageJPEGRepresentation(::ftlc_objc::id img, CGFloat q) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::id, CGFloat)>(::ftlc_objc::dlsym_default("UIImageJPEGRepresentation"));
    return fn ? fn(img, q) : nullptr;
}
#ifndef FTLC_CFSTREAMCLIENTCONTEXT_DEFINED
#define FTLC_CFSTREAMCLIENTCONTEXT_DEFINED
typedef void* CFReadStreamRef;
typedef void* CFWriteStreamRef;
typedef struct CFStreamClientContext {
    long version;
    void* info;
    void* (*retain)(void* info);
    void (*release)(void* info);
    void* (*copyDescription)(void* info);
} CFStreamClientContext;
#endif
#ifndef FTLC_MKMAPRECT_DEFINED
#define FTLC_MKMAPRECT_DEFINED
struct MKMapPoint { double x = 0; double y = 0; };
struct MKMapSize { double width = 0; double height = 0; };
struct MKCoordinateSpan { double latitudeDelta = 0; double longitudeDelta = 0; };
struct MKCoordinateRegion {
    CLLocationCoordinate2D center{};
    MKCoordinateSpan span{};
    MKCoordinateRegion() = default;
    MKCoordinateRegion(CLLocationCoordinate2D c, MKCoordinateSpan s) : center(c), span(s) {}
    MKCoordinateRegion(CLLocationCoordinate2D c, double latMeters, double lonMeters) : center(c), span{latMeters / 111000.0, lonMeters / 111000.0} {}
};
struct MKMapRect {
    MKMapPoint origin{};
    MKMapSize size{};
    MKMapRect() = default;
    MKMapRect(MKMapPoint o, MKMapSize s) : origin(o), size(s) {}
    explicit MKMapRect(const MKCoordinateRegion&) {}
};
using MKZoomScale = CGFloat;
#ifndef __FILE_NAME__
#define __FILE_NAME__ __FILE__
#endif
inline std::uint16_t OSReadLittleInt16(const volatile void* base, std::uintptr_t off) {
    std::uint16_t v = 0; std::memcpy(&v, reinterpret_cast<const char*>(const_cast<const void*>(base)) + off, 2); return v;
}
inline std::uint32_t OSReadLittleInt32(const volatile void* base, std::uintptr_t off) {
    std::uint32_t v = 0; std::memcpy(&v, reinterpret_cast<const char*>(const_cast<const void*>(base)) + off, 4); return v;
}
inline std::uint64_t OSReadLittleInt64(const volatile void* base, std::uintptr_t off) {
    std::uint64_t v = 0; std::memcpy(&v, reinterpret_cast<const char*>(const_cast<const void*>(base)) + off, 8); return v;
}
inline std::uint16_t OSReadBigInt16(const volatile void* base, std::uintptr_t off) {
    return __builtin_bswap16(OSReadLittleInt16(base, off));
}
inline std::uint32_t OSReadBigInt32(const volatile void* base, std::uintptr_t off) {
    return __builtin_bswap32(OSReadLittleInt32(base, off));
}
inline std::uint64_t OSReadBigInt64(const volatile void* base, std::uintptr_t off) {
    return __builtin_bswap64(OSReadLittleInt64(base, off));
}
inline void* CGGradientCreateWithColors(CGColorSpaceRef space, CFArrayRef colors, const CGFloat* locs) { (void)space; (void)colors; (void)locs; return nullptr; }
inline void* CGGradientCreateWithColorComponents(CGColorSpaceRef space, const CGFloat* comps, const CGFloat* locs, std::size_t count) { (void)space; (void)comps; (void)locs; (void)count; return nullptr; }
inline void CGGradientRelease(const void* g) { (void)g; }
inline void CGContextDrawLinearGradient(CGContextRef ctx, const void* g, CGPoint s, CGPoint e, std::uint32_t opt) { (void)ctx; (void)g; (void)s; (void)e; (void)opt; }
inline void CGContextDrawRadialGradient(CGContextRef ctx, const void* g, CGPoint sc, CGFloat sr, CGPoint ec, CGFloat er, std::uint32_t opt) { (void)ctx; (void)g; (void)sc; (void)sr; (void)ec; (void)er; (void)opt; }
inline void CGContextFillEllipseInRect(CGContextRef ctx, CGRect r) { (void)ctx; (void)r; }
inline void CGContextStrokeEllipseInRect(CGContextRef ctx, CGRect r) { (void)ctx; (void)r; }
inline void CGContextAddEllipseInRect(CGContextRef ctx, CGRect r) { (void)ctx; (void)r; }
#ifndef kNilOptions
inline constexpr unsigned long kNilOptions = 0;
#endif
inline CGAffineTransform CGAffineTransformMakeRotation(CGFloat a) { return CGAffineTransform{std::cos(a), std::sin(a), -std::sin(a), std::cos(a), 0, 0}; }
inline CGAffineTransform CGAffineTransformMakeScale(CGFloat sx, CGFloat sy) { return CGAffineTransform{sx, 0, 0, sy, 0, 0}; }
inline CGAffineTransform CGAffineTransformMakeTranslation(CGFloat tx, CGFloat ty) { return CGAffineTransform{1, 0, 0, 1, tx, ty}; }
inline CGAffineTransform CGAffineTransformRotate(CGAffineTransform t, CGFloat a) { (void)a; return t; }
inline CGAffineTransform CGAffineTransformScale(CGAffineTransform t, CGFloat sx, CGFloat sy) { t.a *= sx; t.d *= sy; return t; }
inline CGAffineTransform CGAffineTransformTranslate(CGAffineTransform t, CGFloat tx, CGFloat ty) { t.tx += tx; t.ty += ty; return t; }
inline CGAffineTransform CGAffineTransformConcat(CGAffineTransform t1, CGAffineTransform t2) { (void)t2; return t1; }
inline bool CGAffineTransformIsIdentity(CGAffineTransform t) { return t.a == 1 && t.b == 0 && t.c == 0 && t.d == 1 && t.tx == 0 && t.ty == 0; }
#ifndef UIApplicationDidChangeStatusBarOrientationNotification
inline ::ftlc_objc::id UIApplicationDidChangeStatusBarOrientationNotification = ::ftlc_objc::ns_string("UIApplicationDidChangeStatusBarOrientationNotification");
inline ::ftlc_objc::id UIApplicationWillChangeStatusBarOrientationNotification = ::ftlc_objc::ns_string("UIApplicationWillChangeStatusBarOrientationNotification");
inline ::ftlc_objc::id UIApplicationDidReceiveMemoryWarningNotification = ::ftlc_objc::ns_string("UIApplicationDidReceiveMemoryWarningNotification");
inline ::ftlc_objc::id UIApplicationDidEnterBackgroundNotification = ::ftlc_objc::ns_string("UIApplicationDidEnterBackgroundNotification");
inline ::ftlc_objc::id UIApplicationWillEnterForegroundNotification = ::ftlc_objc::ns_string("UIApplicationWillEnterForegroundNotification");
inline ::ftlc_objc::id UIApplicationDidBecomeActiveNotification = ::ftlc_objc::ns_string("UIApplicationDidBecomeActiveNotification");
inline ::ftlc_objc::id UIApplicationWillResignActiveNotification = ::ftlc_objc::ns_string("UIApplicationWillResignActiveNotification");
inline ::ftlc_objc::id UIApplicationWillTerminateNotification = ::ftlc_objc::ns_string("UIApplicationWillTerminateNotification");
#endif
#ifndef NSTimeIntervalSince1970
inline constexpr double NSTimeIntervalSince1970 = 978307200.0;
#endif
#ifndef UIInterfaceOrientationMaskPortrait
inline constexpr unsigned long UIInterfaceOrientationMaskPortrait = (1UL << 1);
inline constexpr unsigned long UIInterfaceOrientationMaskLandscapeLeft = (1UL << 4);
inline constexpr unsigned long UIInterfaceOrientationMaskLandscapeRight = (1UL << 3);
inline constexpr unsigned long UIInterfaceOrientationMaskPortraitUpsideDown = (1UL << 2);
inline constexpr unsigned long UIInterfaceOrientationMaskLandscape = (UIInterfaceOrientationMaskLandscapeLeft | UIInterfaceOrientationMaskLandscapeRight);
inline constexpr unsigned long UIInterfaceOrientationMaskAll = (UIInterfaceOrientationMaskPortrait | UIInterfaceOrientationMaskLandscapeLeft | UIInterfaceOrientationMaskLandscapeRight | UIInterfaceOrientationMaskPortraitUpsideDown);
inline constexpr unsigned long UIInterfaceOrientationMaskAllButUpsideDown = (UIInterfaceOrientationMaskPortrait | UIInterfaceOrientationMaskLandscapeLeft | UIInterfaceOrientationMaskLandscapeRight);
#endif
#ifndef UIPopoverArrowDirectionAny
inline constexpr long long UIPopoverArrowDirectionAny = static_cast<long long>((1UL << 0) | (1UL << 1) | (1UL << 2) | (1UL << 3));
inline constexpr long long UIPopoverArrowDirectionUnknown = static_cast<long long>(~0UL);
#endif
#ifndef FTLC_AUDIOUNIT_SHIMS
#define FTLC_AUDIOUNIT_SHIMS
using AudioComponent = void*;
using AudioComponentInstance = void*;
using AudioUnit = AudioComponentInstance;
using AudioUnitPropertyID = std::uint32_t;
using AudioUnitScope = std::uint32_t;
using AudioUnitElement = std::uint32_t;
using AURenderCallback = OSStatus (*)(void*, long*, const AudioTimeStamp*, std::uint32_t, std::uint32_t, AudioBufferList*);
struct AURenderCallbackStruct {
    AURenderCallback inputProc = nullptr;
    void* inputProcRefCon = nullptr;
};
inline constexpr std::uint32_t kAudioUnitType_Output = 0x61756F75u;
inline constexpr std::uint32_t kAudioUnitSubType_RemoteIO = 0x72696F63u;
inline constexpr std::uint32_t kAudioUnitSubType_VoiceProcessingIO = 0x7670696Fu;
inline constexpr std::uint32_t kAudioUnitSubType_GenericOutput = 0x67656E72u;
inline constexpr std::uint32_t kAudioUnitManufacturer_Apple = 0x6170706Cu;
inline constexpr AudioUnitScope kAudioUnitScope_Global = 0;
inline constexpr AudioUnitScope kAudioUnitScope_Input = 1;
inline constexpr AudioUnitScope kAudioUnitScope_Output = 2;
inline constexpr AudioUnitPropertyID kAudioUnitProperty_StreamFormat = 8;
inline constexpr AudioUnitPropertyID kAudioUnitProperty_MaximumFramesPerSlice = 14;
inline constexpr AudioUnitPropertyID kAudioUnitProperty_SetRenderCallback = 23;
inline constexpr AudioUnitPropertyID kAudioUnitProperty_ShouldAllocateBuffer = 24;
inline constexpr AudioUnitPropertyID kAudioOutputUnitProperty_EnableIO = 2003;
inline constexpr AudioUnitPropertyID kAudioOutputUnitProperty_SetInputCallback = 2005;
inline constexpr AudioUnitPropertyID kAUVoiceIOProperty_BypassVoiceProcessing = 2100;
inline constexpr AudioUnitPropertyID kAUVoiceIOProperty_VoiceProcessingEnableAGC = 2101;
inline constexpr AudioUnitPropertyID kAUVoiceIOProperty_MuteOutput = 2104;
inline constexpr std::uint32_t kAudioFormatFlagIsFloat = (1U << 0);
inline constexpr std::uint32_t kAudioFormatFlagIsBigEndian = (1U << 1);
inline constexpr std::uint32_t kAudioFormatFlagIsSignedInteger = (1U << 2);
inline constexpr std::uint32_t kAudioFormatFlagIsPacked = (1U << 3);
inline constexpr std::uint32_t kAudioFormatFlagIsAlignedHigh = (1U << 4);
inline constexpr std::uint32_t kAudioFormatFlagIsNonInterleaved = (1U << 5);
inline constexpr std::uint32_t kAudioFormatFlagIsNonMixable = (1U << 6);
inline constexpr std::uint32_t kLinearPCMFormatFlagIsFloat = kAudioFormatFlagIsFloat;
inline constexpr std::uint32_t kLinearPCMFormatFlagIsBigEndian = kAudioFormatFlagIsBigEndian;
inline constexpr std::uint32_t kLinearPCMFormatFlagIsSignedInteger = kAudioFormatFlagIsSignedInteger;
inline constexpr std::uint32_t kLinearPCMFormatFlagIsPacked = kAudioFormatFlagIsPacked;
inline constexpr std::uint32_t kLinearPCMFormatFlagIsNonInterleaved = kAudioFormatFlagIsNonInterleaved;
extern "C" AudioComponent AudioComponentFindNext(AudioComponent, const AudioComponentDescription*);
template <typename _C, typename _D> inline AudioComponent AudioComponentFindNext(_C c, const _D& d) {
    AudioComponent ac = nullptr;
    if constexpr (!std::is_same_v<std::decay_t<_C>, std::nullopt_t>) ac = static_cast<AudioComponent>(c);
    if constexpr (std::is_pointer_v<std::decay_t<_D>>) return AudioComponentFindNext(ac, d);
    else return AudioComponentFindNext(ac, &d);
}
extern "C" OSStatus AudioComponentInstanceNew(AudioComponent, AudioComponentInstance*);
template <typename _I> inline OSStatus AudioComponentInstanceNew(AudioComponent c, _I& out) { return AudioComponentInstanceNew(c, reinterpret_cast<AudioComponentInstance*>(&out)); }
extern "C" OSStatus AudioComponentInstanceDispose(AudioComponentInstance);
extern "C" OSStatus AudioUnitSetProperty(AudioUnit, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, const void*, std::uint32_t);
template <typename _V> requires (!std::is_pointer_v<std::decay_t<_V>>)
inline OSStatus AudioUnitSetProperty(AudioUnit u, AudioUnitPropertyID p, AudioUnitScope s, AudioUnitElement e, const _V& v, std::uint32_t sz) {
    return AudioUnitSetProperty(u, p, s, e, static_cast<const void*>(&v), sz);
}
extern "C" OSStatus AudioUnitGetProperty(AudioUnit, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, void*, std::uint32_t*);
template <typename _V, typename _S> requires (!std::is_pointer_v<std::decay_t<_V>> || !std::is_pointer_v<std::decay_t<_S>>)
inline OSStatus AudioUnitGetProperty(AudioUnit u, AudioUnitPropertyID p, AudioUnitScope s, AudioUnitElement e, _V& v, _S& sz) {
    void* vp = nullptr;
    if constexpr (std::is_pointer_v<std::decay_t<_V>>) vp = const_cast<void*>(static_cast<const void*>(v));
    else vp = const_cast<void*>(static_cast<const void*>(&v));
    std::uint32_t tmp_sz = 0;
    std::uint32_t* sp = &tmp_sz;
    if constexpr (std::is_pointer_v<std::decay_t<_S>>) sp = sz;
    else { tmp_sz = static_cast<std::uint32_t>(sz); }
    return AudioUnitGetProperty(u, p, s, e, vp, sp);
}
extern "C" OSStatus AudioUnitInitialize(AudioUnit);
extern "C" OSStatus AudioUnitUninitialize(AudioUnit);
extern "C" OSStatus AudioOutputUnitStart(AudioUnit);
extern "C" OSStatus AudioOutputUnitStop(AudioUnit);
extern "C" OSStatus AudioUnitRender(AudioUnit, long*, const AudioTimeStamp*, std::uint32_t, std::uint32_t, AudioBufferList*);
#endif
#ifndef IOPOL_TYPE_DISK
#define IOPOL_TYPE_DISK 0
#define IOPOL_SCOPE_PROCESS 0
#define IOPOL_SCOPE_THREAD 1
#define IOPOL_SCOPE_DARWIN_BG 2
#define IOPOL_DEFAULT 0
#define IOPOL_IMPORTANT 1
#define IOPOL_STANDARD 5
#define IOPOL_UTILITY 4
#define IOPOL_THROTTLE 3
#define IOPOL_PASSIVE 2
#endif
extern "C" int setiopolicy_np(int, int, int);
extern "C" int getiopolicy_np(int, int);
extern "C" int fclonefileat(int, int, const char*, std::uint32_t);
extern "C" int clonefile(const char*, const char*, std::uint32_t);
using copyfile_flags_t = std::uint32_t;
using copyfile_state_t = void*;
inline constexpr copyfile_flags_t COPYFILE_ACL = (1u << 0);
inline constexpr copyfile_flags_t COPYFILE_STAT = (1u << 1);
inline constexpr copyfile_flags_t COPYFILE_XATTR = (1u << 2);
inline constexpr copyfile_flags_t COPYFILE_DATA = (1u << 3);
inline constexpr copyfile_flags_t COPYFILE_SECURITY = (COPYFILE_STAT | COPYFILE_ACL);
inline constexpr copyfile_flags_t COPYFILE_METADATA = (COPYFILE_SECURITY | COPYFILE_XATTR);
inline constexpr copyfile_flags_t COPYFILE_ALL = (COPYFILE_METADATA | COPYFILE_DATA);
extern "C" int fcopyfile(int, int, copyfile_state_t, copyfile_flags_t);
extern "C" int copyfile(const char*, const char*, copyfile_state_t, copyfile_flags_t);
using CCCryptorRef = void*;
using CCOperation = std::uint32_t;
using CCAlgorithm = std::uint32_t;
using CCMode = std::uint32_t;
using CCPadding = std::uint32_t;
using CCCryptorStatus = std::int32_t;
using CCOptions = std::uint32_t;
using CCModeOptions = std::uint32_t;
inline constexpr CCAlgorithm kCCAlgorithmAES128 = 0;
inline constexpr CCMode kCCModeECB = 1;
inline constexpr CCMode kCCModeCBC = 2;
inline constexpr CCMode kCCModeCFB = 3;
inline constexpr CCMode kCCModeCTR = 4;
inline constexpr CCPadding ccNoPadding = 0;
inline constexpr CCPadding ccPKCS7Padding = 1;
inline constexpr CCOptions kCCOptionECBMode = 0x0002;
inline constexpr CCModeOptions kCCModeOptionCTR_BE = 0x0002;
extern "C" CCCryptorStatus CCCryptorCreate(CCOperation, CCAlgorithm, CCOptions, const void*, std::size_t, const void*, CCCryptorRef*);
extern "C" CCCryptorStatus CCCryptorCreateWithMode(CCOperation, CCMode, CCAlgorithm, CCPadding, const void*, const void*, std::size_t, const void*, std::size_t, int, CCModeOptions, CCCryptorRef*);
extern "C" CCCryptorStatus CCCryptorUpdate(CCCryptorRef, const void*, std::size_t, void*, std::size_t, std::size_t*);
template <typename _M> requires (!std::is_pointer_v<std::decay_t<_M>>)
inline CCCryptorStatus CCCryptorUpdate(CCCryptorRef c, const void* in, std::size_t inLen, void* out, std::size_t outAvail, _M& moved) {
    std::size_t tmp = 0;
    CCCryptorStatus st = CCCryptorUpdate(c, in, inLen, out, outAvail, &tmp);
    moved = static_cast<_M>(tmp);
    return st;
}
template <typename _M> requires (!std::is_same_v<std::decay_t<_M>, std::size_t>)
inline CCCryptorStatus CCCryptorUpdate(CCCryptorRef c, const void* in, std::size_t inLen, void* out, std::size_t outAvail, _M* moved) {
    std::size_t tmp = 0;
    CCCryptorStatus st = CCCryptorUpdate(c, in, inLen, out, outAvail, &tmp);
    if (moved) *moved = static_cast<_M>(tmp);
    return st;
}
extern "C" CCCryptorStatus CCCryptorFinal(CCCryptorRef, void*, std::size_t, std::size_t*);
extern "C" CCCryptorStatus CCCryptorRelease(CCCryptorRef);
extern "C" CCCryptorStatus CCCryptorReset(CCCryptorRef, const void*);
#ifndef CLOCK_UPTIME_RAW
#define CLOCK_UPTIME_RAW 8
#endif
#ifndef CLOCK_MONOTONIC_RAW
#define CLOCK_MONOTONIC_RAW 4
#endif
#ifndef F_FULLFSYNC
#define F_FULLFSYNC 51
#endif
extern "C" std::uint64_t clock_gettime_nsec_np(int);
#ifndef kCFStringTokenizerUnitWord
inline constexpr unsigned long kCFStringTokenizerUnitWord = 0;
inline constexpr unsigned long kCFStringTokenizerUnitSentence = 1;
inline constexpr unsigned long kCFStringTokenizerUnitParagraph = 2;
inline constexpr unsigned long kCFStringTokenizerUnitLineBreak = 3;
inline constexpr unsigned long kCFStringTokenizerUnitWordBoundary = 4;
inline constexpr unsigned long kCFStringTokenizerAttributeLatinTranscription = 1UL << 16;
inline constexpr unsigned long kCFStringTokenizerAttributeLanguage = 1UL << 17;
#endif
using CFStringTokenizerRef = void*;
using CFStringTokenizerTokenType = unsigned long;
extern "C" CFStringTokenizerRef CFStringTokenizerCreate(CFAllocatorRef, CFStringRef, std::pair<long, long>, unsigned long, void*);
extern "C" CFStringTokenizerTokenType CFStringTokenizerAdvanceToNextToken(CFStringTokenizerRef);
// CFStringTokenizerGetCurrentTokenRange declared after CFRange below
using CFLocaleRef = void*;
extern "C" CFLocaleRef CFLocaleCopyCurrent();
#ifndef OS_SPINLOCK_INIT
using OSSpinLock = std::int32_t;
#define OS_SPINLOCK_INIT 0
#endif
using DarwinBoolean = bool;
inline constexpr long kvImageNoError = 0;
inline constexpr long kvImageNoFlags = 0;
inline constexpr long kvImageHighQualityResampling = 8;
inline constexpr long kvImageEdgeExtend = 8;
inline constexpr long kvImageBackgroundColorFill = 16;
inline constexpr int COMPRESSION_LZ4 = 0x100;
inline constexpr int COMPRESSION_ZLIB = 0x205;
inline constexpr int COMPRESSION_LZMA = 0x306;
inline constexpr int COMPRESSION_LZFSE = 0x801;
inline constexpr int COMPRESSION_LZ4_RAW = 0x101;
inline constexpr int COMPRESSION_STREAM_ENCODE = 0;
inline constexpr int COMPRESSION_STREAM_DECODE = 1;
inline constexpr int COMPRESSION_STREAM_OK = 0;
inline constexpr int COMPRESSION_STREAM_END = 1;
inline constexpr int COMPRESSION_STREAM_ERROR = -1;
inline constexpr int COMPRESSION_STREAM_FINALIZE = 1;
inline constexpr long kLAPolicyDeviceOwnerAuthenticationWithBiometrics = 1;
inline constexpr long kLAPolicyDeviceOwnerAuthentication = 2;
inline constexpr std::uint32_t kTimePitchParam_Rate = 0;
inline constexpr std::uint32_t kTimePitchParam_Pitch = 1;
inline constexpr std::uint32_t kMultiChannelMixerParam_Volume = 0;
inline constexpr std::uint32_t kMultiChannelMixerParam_Enable = 1;
inline constexpr std::uint32_t kMultiChannelMixerParam_Pan = 2;
using AUGraph = void*;
using AUNode = std::int32_t;
extern "C" OSStatus NewAUGraph(AUGraph*);
extern "C" OSStatus DisposeAUGraph(AUGraph);
extern "C" OSStatus AUGraphOpen(AUGraph);
extern "C" OSStatus AUGraphClose(AUGraph);
extern "C" OSStatus AUGraphInitialize(AUGraph);
extern "C" OSStatus AUGraphUninitialize(AUGraph);
extern "C" OSStatus AUGraphStart(AUGraph);
extern "C" OSStatus AUGraphStop(AUGraph);
extern "C" OSStatus AUGraphIsRunning(AUGraph, Boolean*);
template <typename _B> requires (!std::is_pointer_v<std::decay_t<_B>>)
inline OSStatus AUGraphIsRunning(AUGraph g, _B& out) { Boolean b = 0; OSStatus st = AUGraphIsRunning(g, &b); out = static_cast<_B>(b); return st; }
extern "C" OSStatus AUGraphAddNode(AUGraph, const AudioComponentDescription*, AUNode*);
template <typename _N> inline OSStatus AUGraphAddNode(AUGraph g, const AudioComponentDescription& d, _N& n) { AUNode tmp = 0; OSStatus st = AUGraphAddNode(g, &d, &tmp); n = static_cast<_N>(tmp); return st; }
extern "C" OSStatus AUGraphNodeInfo(AUGraph, AUNode, AudioComponentDescription*, AudioUnit*);
template <typename _D, typename _U> inline OSStatus AUGraphNodeInfo(AUGraph g, AUNode n, _D&& d, _U& u) {
    AudioComponentDescription* dp = nullptr;
    if constexpr (std::is_pointer_v<std::decay_t<_D>>) dp = d;
    AudioUnit tmp = nullptr;
    OSStatus st = AUGraphNodeInfo(g, n, dp, &tmp);
    if constexpr (std::is_assignable_v<_U&, AudioUnit>) u = tmp;
    return st;
}
extern "C" OSStatus AUGraphConnectNodeInput(AUGraph, AUNode, std::uint32_t, AUNode, std::uint32_t);
extern "C" OSStatus AudioUnitSetParameter(AudioUnit, std::uint32_t, AudioUnitScope, AudioUnitElement, float, std::uint32_t);
inline constexpr std::uint32_t kAUNBandEQParam_GlobalGain = 0;
inline constexpr std::uint32_t kAUNBandEQParam_BypassBand = 1000;
inline constexpr std::uint32_t kAUNBandEQParam_FilterType = 2000;
inline constexpr std::uint32_t kAUNBandEQParam_Frequency = 3000;
inline constexpr std::uint32_t kAUNBandEQParam_Gain = 4000;
inline constexpr std::uint32_t kAUNBandEQParam_Bandwidth = 5000;
extern "C" std::size_t compression_encode_scratch_buffer_size(int);
extern "C" std::size_t compression_decode_scratch_buffer_size(int);
extern "C" std::size_t compression_encode_buffer(std::uint8_t*, std::size_t, const std::uint8_t*, std::size_t, void*, int);
extern "C" std::size_t compression_decode_buffer(std::uint8_t*, std::size_t, const std::uint8_t*, std::size_t, void*, int);
inline const std::string CTRadioAccessTechnologyGPRS = "CTRadioAccessTechnologyGPRS";
inline const std::string CTRadioAccessTechnologyEdge = "CTRadioAccessTechnologyEdge";
inline const std::string CTRadioAccessTechnologyWCDMA = "CTRadioAccessTechnologyWCDMA";
inline const std::string CTRadioAccessTechnologyHSDPA = "CTRadioAccessTechnologyHSDPA";
inline const std::string CTRadioAccessTechnologyHSUPA = "CTRadioAccessTechnologyHSUPA";
inline const std::string CTRadioAccessTechnologyCDMA1x = "CTRadioAccessTechnologyCDMA1x";
inline const std::string CTRadioAccessTechnologyCDMAEVDORev0 = "CTRadioAccessTechnologyCDMAEVDORev0";
inline const std::string CTRadioAccessTechnologyCDMAEVDORevA = "CTRadioAccessTechnologyCDMAEVDORevA";
inline const std::string CTRadioAccessTechnologyCDMAEVDORevB = "CTRadioAccessTechnologyCDMAEVDORevB";
inline const std::string CTRadioAccessTechnologyeHRPD = "CTRadioAccessTechnologyeHRPD";
inline const std::string CTRadioAccessTechnologyLTE = "CTRadioAccessTechnologyLTE";
inline const std::string CTRadioAccessTechnologyNRNSA = "CTRadioAccessTechnologyNRNSA";
inline const std::string CTRadioAccessTechnologyNR = "CTRadioAccessTechnologyNR";
extern "C" void* object_setClass(void* obj, void* cls);
#ifndef FTLC_COMMONCRYPTO_SHIMS
#define FTLC_COMMONCRYPTO_SHIMS
using CCStatus = std::int32_t;
using CCCryptorStatus = std::int32_t;
using CC_LONG = std::uint32_t;
inline constexpr int CC_MD5_DIGEST_LENGTH = 16;
inline constexpr int CC_SHA512_DIGEST_LENGTH = 64;
inline constexpr std::uint32_t kCCPRFHmacAlgSHA1 = 1;
inline constexpr std::uint32_t kCCPRFHmacAlgSHA224 = 2;
inline constexpr std::uint32_t kCCPRFHmacAlgSHA384 = 4;
inline constexpr std::uint32_t kCCPRFHmacAlgSHA512 = 5;
inline unsigned char* CC_MD5(const void* data, CC_LONG len, unsigned char* md) { (void)data; (void)len; if (md) std::memset(md, 0, CC_MD5_DIGEST_LENGTH); return md; }
inline unsigned char* CC_SHA512(const void* data, CC_LONG len, unsigned char* md) { (void)data; (void)len; if (md) std::memset(md, 0, CC_SHA512_DIGEST_LENGTH); return md; }
inline CCStatus CCRandomGenerateBytes(void* bytes, std::size_t count) { if (bytes && count) std::memset(bytes, 0, count); return 0; }
#endif
#ifndef FTLC_IMAGEIO_SHIMS
#define FTLC_IMAGEIO_SHIMS
typedef const void* CGImageSourceRef;
typedef void* CGImageDestinationRef;
inline const void* kCGImageSourceShouldCache = nullptr;
inline const void* kCGImageSourceShouldCacheImmediately = nullptr;
inline const void* kCGImageSourceShouldAllowFloat = nullptr;
inline const void* kCGImageSourceCreateThumbnailWithTransform = nullptr;
inline const void* kCGImageSourceCreateThumbnailFromImageIfAbsent = nullptr;
inline const void* kCGImageSourceCreateThumbnailFromImageAlways = nullptr;
inline const void* kCGImageSourceThumbnailMaxPixelSize = nullptr;
inline const void* kCGImagePropertyPixelWidth = nullptr;
inline const void* kCGImagePropertyPixelHeight = nullptr;
inline const void* kCGImagePropertyOrientation = nullptr;
inline CGImageSourceRef CGImageSourceCreateWithData(const void*, const void*) { return nullptr; }
template <typename _O = const void*>
inline CGImageSourceRef CGImageSourceCreateWithURL(const void*, _O) { return nullptr; }
inline std::size_t CGImageSourceGetCount(CGImageSourceRef) { return 0; }
inline CGImageRef CGImageSourceCreateImageAtIndex(CGImageSourceRef, std::size_t, const void*) { return nullptr; }
inline CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef, std::size_t, const void*) { return nullptr; }
inline CFDictionaryRef CGImageSourceCopyPropertiesAtIndex(CGImageSourceRef, std::size_t, const void*) { return nullptr; }
#endif
#ifndef kCMClockRef_DEFINED
#define kCMClockRef_DEFINED
inline void* CMClockGetHostTimeClock() { return nullptr; }
inline CMTime CMClockGetTime(const void*) { return CMTime{}; }
inline double CMClockGetAnchorTime(const void*, CMTime*, CMTime*) { return 0.0; }
typedef void* CMTimebaseRef;
template <typename _A, typename _B, typename _C>
inline std::int32_t CMTimebaseCreateWithSourceClock(const _A&, const _B&, const _C&) { return 0; }
template <typename _A, typename _B, typename _C>
inline std::int32_t CMTimebaseCreateWithMasterClock(const _A&, const _B&, const _C&) { return 0; }
inline std::int32_t CMTimebaseSetRate(CMTimebaseRef, double) { return 0; }
inline std::int32_t CMTimebaseSetTime(CMTimebaseRef, CMTime) { return 0; }
inline CMTime CMTimebaseGetTime(CMTimebaseRef) { return CMTime{}; }
#endif
#ifndef kSystemSoundID_Vibrate
inline constexpr std::uint32_t kSystemSoundID_Vibrate = 4095;
inline void AudioServicesPlaySystemSound(std::uint32_t sid) { (void)sid; }
inline void AudioServicesPlayAlertSound(std::uint32_t sid) { (void)sid; }
inline void AudioServicesPlaySystemSoundWithCompletion(std::uint32_t sid, const auto& cb) { (void)sid; (void)cb; }
inline std::int32_t AudioServicesCreateSystemSoundID(const void* url, std::uint32_t* out) { (void)url; if (out) *out = 0; return 0; }
inline std::int32_t AudioServicesDisposeSystemSoundID(std::uint32_t sid) { (void)sid; return 0; }
#endif
#endif

inline ::ftlc_objc::id NSStringFromClass(::ftlc_objc::Class cls) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::Class)>(::ftlc_objc::dlsym_default("NSStringFromClass"));
    return fn ? fn(cls) : nullptr;
}
#ifdef FTLC_SWIFT_OBJC_CLASSES
template <typename _A> requires std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>
inline std::string NSStringFromClass(const _A&) { return ""; }
#endif
inline ::ftlc_objc::Class NSClassFromString(::ftlc_objc::id name) {
    static auto fn = reinterpret_cast<::ftlc_objc::Class (*)(::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSClassFromString"));
    return fn ? fn(name) : nullptr;
}
inline ::ftlc_objc::Class NSClassFromString(const std::string& name) {
    return NSClassFromString(::ftlc_objc::ns_string(name.c_str()));
}
inline ::ftlc_objc::id NSStringFromSelector(::ftlc_objc::SEL sel) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::SEL)>(::ftlc_objc::dlsym_default("NSStringFromSelector"));
    return fn ? fn(sel) : nullptr;
}
inline ::ftlc_objc::SEL NSSelectorFromString(::ftlc_objc::id name) {
    static auto fn = reinterpret_cast<::ftlc_objc::SEL (*)(::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSSelectorFromString"));
    return fn ? fn(name) : nullptr;
}
inline ::ftlc_objc::SEL NSSelectorFromString(const std::string& name) {
    return NSSelectorFromString(::ftlc_objc::ns_string(name.c_str()));
}
inline ::ftlc_objc::id NSStringFromRect(NSRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("NSStringFromRect");
    return fn ? ::ftlc_objc::c_call_ffi<::ftlc_objc::id>(fn, r) : nullptr;
}
inline ::ftlc_objc::id NSStringFromPoint(NSPoint p) {
    static void* fn = ::ftlc_objc::dlsym_default("NSStringFromPoint");
    return fn ? ::ftlc_objc::c_call_ffi<::ftlc_objc::id>(fn, p) : nullptr;
}
inline ::ftlc_objc::id NSStringFromSize(NSSize s) {
    static void* fn = ::ftlc_objc::dlsym_default("NSStringFromSize");
    return fn ? ::ftlc_objc::c_call_ffi<::ftlc_objc::id>(fn, s) : nullptr;
}
inline ::ftlc_objc::id NSStringFromRange(NSRange r) {
    static void* fn = ::ftlc_objc::dlsym_default("NSStringFromRange");
    return fn ? ::ftlc_objc::c_call_ffi<::ftlc_objc::id>(fn, r) : nullptr;
}
inline NSRect NSRectFromString(::ftlc_objc::id s) {
    static void* fn = ::ftlc_objc::dlsym_default("NSRectFromString");
    return (fn && s) ? ::ftlc_objc::c_call_ffi<NSRect>(fn, s) : NSZeroRect;
}
#ifdef FTLC_SWIFT_OBJC_CLASSES
inline NSRect NSRectFromString(const std::string& s) { return NSRectFromString(::ftlc_bridge::to_objc(s)); }
#endif
inline NSPoint NSPointFromString(::ftlc_objc::id s) {
    static void* fn = ::ftlc_objc::dlsym_default("NSPointFromString");
    return (fn && s) ? ::ftlc_objc::c_call_ffi<NSPoint>(fn, s) : NSZeroPoint;
}
#ifdef FTLC_SWIFT_OBJC_CLASSES
inline NSPoint NSPointFromString(const std::string& s) { return NSPointFromString(::ftlc_bridge::to_objc(s)); }
#endif
inline NSSize NSSizeFromString(::ftlc_objc::id s) {
    static void* fn = ::ftlc_objc::dlsym_default("NSSizeFromString");
    return (fn && s) ? ::ftlc_objc::c_call_ffi<NSSize>(fn, s) : NSZeroSize;
}
#ifdef FTLC_SWIFT_OBJC_CLASSES
inline NSSize NSSizeFromString(const std::string& s) { return NSSizeFromString(::ftlc_bridge::to_objc(s)); }
#endif
inline NSRange NSRangeFromString(::ftlc_objc::id s) {
    static void* fn = ::ftlc_objc::dlsym_default("NSRangeFromString");
    return (fn && s) ? ::ftlc_objc::c_call_ffi<NSRange>(fn, s) : NSZeroRange;
}
#ifdef FTLC_SWIFT_OBJC_CLASSES
inline NSRange NSRangeFromString(const std::string& s) { return NSRangeFromString(::ftlc_bridge::to_objc(s)); }
#endif
inline ::ftlc_objc::id NSHomeDirectory() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("NSHomeDirectory"));
    return fn ? fn() : nullptr;
}
inline ::ftlc_objc::id NSTemporaryDirectory() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("NSTemporaryDirectory"));
    return fn ? fn() : nullptr;
}
inline ::ftlc_objc::id NSUserName() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("NSUserName"));
    return fn ? fn() : nullptr;
}
inline ::ftlc_objc::id NSSearchPathForDirectoriesInDomains(NSUInteger dir, NSUInteger mask, BOOL expand) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(NSUInteger, NSUInteger, signed char)>(
        ::ftlc_objc::dlsym_default("NSSearchPathForDirectoriesInDomains"));
    return fn ? fn(dir, mask, expand ? 1 : 0) : nullptr;
}
inline void NSBeep() {
    static auto fn = reinterpret_cast<void (*)()>(::ftlc_objc::dlsym_default("NSBeep"));
    if (fn) fn();
}
inline void NSRectFill(NSRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("NSRectFill");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r);
}
inline void NSFrameRect(NSRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("NSFrameRect");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r);
}
inline void NSFrameRectWithWidth(NSRect r, CGFloat w) {
    static void* fn = ::ftlc_objc::dlsym_default("NSFrameRectWithWidth");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r, w);
}
inline void NSFrameRectWithWidthUsingOperation(NSRect r, CGFloat w, NSUInteger op) {
    static void* fn = ::ftlc_objc::dlsym_default("NSFrameRectWithWidthUsingOperation");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r, w, op);
}
template <typename... Args>
inline void NSLog(::ftlc_objc::id fmt, Args... args) {
    ::ftlc_objc::id s = sizeof...(Args) > 0
                            ? ::ftlc_objc::msg_send_varargs<::ftlc_objc::id>(FTLC_CLASS("NSString"), FTLC_SEL("stringWithFormat:"), fmt, args...)
                            : fmt;
    const char* u = s ? ::ftlc_objc::msg_send<const char*>(s, FTLC_SEL("UTF8String")) : "(null)";
    std::fprintf(stderr, "%s\n", u ? u : "(null)");
}

// Include auto-generated SDK classes, protocols, enums, and extern symbols if on include path
#define FTLC_SDK_PROBE 1
#if defined(FTLC_SDK_PROBE) && __has_include("AppleSDK_c_types.hpp")
#include "AppleSDK_c_types.hpp"
#endif
#if defined(FTLC_SDK_PROBE) && !defined(FTLC_SWIFT_OBJC_CLASSES) && __has_include("AppleSDK_gen.hpp")
#include "AppleSDK_gen.hpp"
#endif

// Additional Apple framework C types, constants, and lazy RTLD_DEFAULT wrappers
using NSWindowLevel = NSInteger;
inline constexpr NSWindowLevel NSNormalWindowLevel = 0;
inline constexpr NSWindowLevel NSFloatingWindowLevel = 3;
inline constexpr NSWindowLevel NSSubmenuWindowLevel = 3;
inline constexpr NSWindowLevel NSTornOffMenuWindowLevel = 3;
inline constexpr NSWindowLevel NSMainMenuWindowLevel = 24;
inline constexpr NSWindowLevel NSStatusWindowLevel = 25;
inline constexpr NSWindowLevel NSModalPanelWindowLevel = 8;
inline constexpr NSWindowLevel NSPopUpMenuWindowLevel = 101;
inline constexpr NSWindowLevel NSScreenSaverWindowLevel = 1000;
inline constexpr float NSLayoutPriorityRequired = 1000.0f;
inline constexpr float NSLayoutPriorityDefaultHigh = 750.0f;
inline constexpr float NSLayoutPriorityDragThatCanResizeWindow = 510.0f;
inline constexpr float NSLayoutPriorityWindowSizeStayPut = 500.0f;
inline constexpr float NSLayoutPriorityDragThatCannotResizeWindow = 490.0f;
inline constexpr float NSLayoutPriorityDefaultLow = 250.0f;
inline constexpr float NSLayoutPriorityFittingSizeCompression = 50.0f;
inline constexpr NSInteger NSLayoutAttributeNotAnAttribute = 0;
inline constexpr NSUInteger NSTouchTypeMaskDirect = (1UL << 0);
inline constexpr NSUInteger NSTouchTypeMaskIndirect = (1UL << 1);
inline constexpr float NSTouchBarItemPriorityHigh = 1000.0f;
inline constexpr float NSTouchBarItemPriorityNormal = 0.0f;
inline constexpr float NSTouchBarItemPriorityLow = -1000.0f;
inline constexpr NSUInteger NSRegularExpressionSearch = 1024UL;
inline constexpr unsigned long long NSEventMaskLeftMouseDown = (1ULL << 1);
inline constexpr unsigned long long NSEventMaskLeftMouseUp = (1ULL << 2);
inline constexpr unsigned long long NSEventMaskRightMouseDown = (1ULL << 3);
inline constexpr unsigned long long NSEventMaskRightMouseUp = (1ULL << 4);
inline constexpr unsigned long long NSEventMaskMouseMoved = (1ULL << 5);
inline constexpr unsigned long long NSEventMaskLeftMouseDragged = (1ULL << 6);
inline constexpr unsigned long long NSEventMaskRightMouseDragged = (1ULL << 7);
inline constexpr unsigned long long NSEventMaskKeyDown = (1ULL << 10);
inline constexpr unsigned long long NSEventMaskKeyUp = (1ULL << 11);
inline constexpr unsigned long long NSEventMaskFlagsChanged = (1ULL << 12);
inline constexpr unsigned long long NSEventMaskAny = ~0ULL;
inline constexpr double NSAppKitVersionNumber = 2575.0;
using NSModalSession = void*;
struct NSDecimal {
    signed int _exponent : 8;
    unsigned int _length : 4;
    unsigned int _isNegative : 1;
    unsigned int _isCompact : 1;
    unsigned int _reserved : 18;
    unsigned short _mantissa[8];
};
inline constexpr NSInteger NSURLErrorTimedOut = -1001;
inline constexpr NSInteger kCFURLErrorNetworkConnectionLost = -1005;
#define NSURLUbiquitousItemDownloadingStatusNotDownloaded (::ftlc_objc::ns_string("NSURLUbiquitousItemDownloadingStatusNotDownloaded"))
#define NSAccessibilityButtonRole (::ftlc_objc::ns_string("AXButton"))
#define NSAccessibilityRadioButtonRole (::ftlc_objc::ns_string("AXRadioButton"))
#define NSAccessibilityStaticTextRole (::ftlc_objc::ns_string("AXStaticText"))
#define NSAccessibilityTextAreaRole (::ftlc_objc::ns_string("AXTextArea"))
#define NSDictionaryOfVariableBindings(...) (::ftlc_objc::ns_dict())
inline bool NSContainsRect(NSRect a, NSRect b) {
    return !NSIsEmptyRect(b) && NSMinX(a) <= NSMinX(b) && NSMinY(a) <= NSMinY(b) &&
           NSMaxX(a) >= NSMaxX(b) && NSMaxY(a) >= NSMaxY(b);
}
inline bool NSMouseInRect(NSPoint p, NSRect r, bool flipped) {
    (void)flipped;
    return NSPointInRect(p, r);
}
inline void NSRectClip(NSRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("NSRectClip");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, r);
}
inline NSRange NSUnionRange(NSRange a, NSRange b) {
    NSUInteger start = a.location < b.location ? a.location : b.location;
    NSUInteger end = NSMaxRange(a) > NSMaxRange(b) ? NSMaxRange(a) : NSMaxRange(b);
    return NSRange{start, end - start};
}
inline NSRange NSIntersectionRange(NSRange a, NSRange b) {
    NSUInteger start = a.location > b.location ? a.location : b.location;
    NSUInteger end = NSMaxRange(a) < NSMaxRange(b) ? NSMaxRange(a) : NSMaxRange(b);
    return end > start ? NSRange{start, end - start} : NSRange{0, 0};
}
inline ::ftlc_objc::id NSFullUserName() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("NSFullUserName"));
    return fn ? fn() : nullptr;
}
inline ::ftlc_objc::id NSAllocateObject(::ftlc_objc::Class cls, NSUInteger extra, NSZone* z) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::Class, NSUInteger, NSZone*)>(::ftlc_objc::dlsym_default("NSAllocateObject"));
    return fn ? fn(cls, extra, z) : nullptr;
}
inline void NSSetUncaughtExceptionHandler(void (*handler)(::ftlc_objc::id)) {
    static auto fn = reinterpret_cast<void (*)(void (*)(::ftlc_objc::id))>(::ftlc_objc::dlsym_default("NSSetUncaughtExceptionHandler"));
    if (fn) fn(handler);
}
inline void NSShowAnimationEffect(NSUInteger effect, NSPoint center, NSSize size, ::ftlc_objc::id delegate, ::ftlc_objc::SEL sel, void* ctx) {
    static void* fn = ::ftlc_objc::dlsym_default("NSShowAnimationEffect");
    if (fn) ::ftlc_objc::c_call_ffi<void>(fn, effect, center, size, delegate, sel, ctx);
}
inline void NSAccessibilityPostNotification(::ftlc_objc::id elem, ::ftlc_objc::id notif) {
    static auto fn = reinterpret_cast<void (*)(::ftlc_objc::id, ::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSAccessibilityPostNotification"));
    if (fn) fn(elem, notif);
}
inline ::ftlc_objc::id NSAccessibilityRoleDescriptionForUIElement(::ftlc_objc::id elem) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSAccessibilityRoleDescriptionForUIElement"));
    return fn ? fn(elem) : nullptr;
}

// CoreFoundation extras
struct CFRange {
    CFIndex location;
    CFIndex length;
    operator std::pair<long, long>() const { return {static_cast<long>(location), static_cast<long>(length)}; }
};
inline CFRange CFRangeMake(CFIndex loc, CFIndex len) { return CFRange{loc, len}; }
extern "C" CFRange CFStringTokenizerGetCurrentTokenRange(CFStringTokenizerRef);
using CFPropertyListRef = const void*;
using CFAttributedStringRef = const void*;
struct CFDictionaryKeyCallBacks {
    CFIndex version;
    const void* (*retain)(CFAllocatorRef, const void*);
    void (*release)(CFAllocatorRef, const void*);
    CFStringRef (*copyDescription)(const void*);
    Boolean (*equal)(const void*, const void*);
    CFHashCode (*hash)(const void*);
};
struct CFDictionaryValueCallBacks {
    CFIndex version;
    const void* (*retain)(CFAllocatorRef, const void*);
    void (*release)(CFAllocatorRef, const void*);
    CFStringRef (*copyDescription)(const void*);
    Boolean (*equal)(const void*, const void*);
};
#define kCFTypeDictionaryKeyCallBacks (*reinterpret_cast<const CFDictionaryKeyCallBacks*>(::ftlc_objc::dlsym_default("kCFTypeDictionaryKeyCallBacks")))
#define kCFTypeDictionaryValueCallBacks (*reinterpret_cast<const CFDictionaryValueCallBacks*>(::ftlc_objc::dlsym_default("kCFTypeDictionaryValueCallBacks")))
#define kCFBooleanTrue (*reinterpret_cast<const CFBooleanRef*>(::ftlc_objc::dlsym_default("kCFBooleanTrue")))
#define kCFBooleanFalse (*reinterpret_cast<const CFBooleanRef*>(::ftlc_objc::dlsym_default("kCFBooleanFalse")))
#define kUTTypeUTF8PlainText (__ftlc_cf_sym("kUTTypeUTF8PlainText"))
inline CFIndex CFArrayGetCount(CFArrayRef arr) {
    static auto fn = reinterpret_cast<CFIndex (*)(CFArrayRef)>(::ftlc_objc::dlsym_default("CFArrayGetCount"));
    return (fn && arr) ? fn(arr) : 0;
}
inline ::ftlc_objc::AnyVoidPtr CFArrayGetValueAtIndex(CFArrayRef arr, CFIndex idx) {
    static auto fn = reinterpret_cast<const void* (*)(CFArrayRef, CFIndex)>(::ftlc_objc::dlsym_default("CFArrayGetValueAtIndex"));
    return (fn && arr) ? fn(arr, idx) : nullptr;
}
inline ::ftlc_objc::AnyVoidPtr CFDictionaryGetValue(CFDictionaryRef d, const void* key) {
    static auto fn = reinterpret_cast<const void* (*)(CFDictionaryRef, const void*)>(::ftlc_objc::dlsym_default("CFDictionaryGetValue"));
    return (fn && d) ? fn(d, key) : nullptr;
}
inline void CFDictionarySetValue(CFMutableDictionaryRef d, const void* key, const void* val) {
    static auto fn = reinterpret_cast<void (*)(CFMutableDictionaryRef, const void*, const void*)>(::ftlc_objc::dlsym_default("CFDictionarySetValue"));
    if (fn && d) fn(d, key, val);
}
inline void CFDictionaryApplyFunction(CFDictionaryRef d, void (*applier)(const void*, const void*, void*), void* ctx) {
    static auto fn = reinterpret_cast<void (*)(CFDictionaryRef, void (*)(const void*, const void*, void*), void*)>(::ftlc_objc::dlsym_default("CFDictionaryApplyFunction"));
    if (fn && d) fn(d, applier, ctx);
}
inline CFIndex CFStringGetLength(CFStringRef s) {
    static auto fn = reinterpret_cast<CFIndex (*)(CFStringRef)>(::ftlc_objc::dlsym_default("CFStringGetLength"));
    return (fn && s) ? fn(s) : 0;
}
inline const UniChar* CFStringGetCharactersPtr(CFStringRef s) {
    static auto fn = reinterpret_cast<const UniChar* (*)(CFStringRef)>(::ftlc_objc::dlsym_default("CFStringGetCharactersPtr"));
    return (fn && s) ? fn(s) : nullptr;
}
inline CFURLRef CFURLCreateWithFileSystemPath(CFAllocatorRef alloc, CFStringRef path, CFIndex style, Boolean isDir) {
    static auto fn = reinterpret_cast<CFURLRef (*)(CFAllocatorRef, CFStringRef, CFIndex, Boolean)>(::ftlc_objc::dlsym_default("CFURLCreateWithFileSystemPath"));
    return fn ? fn(alloc, path, style, isDir) : nullptr;
}
inline CFRunLoopRef CFRunLoopGetMain() {
    static auto fn = reinterpret_cast<CFRunLoopRef (*)()>(::ftlc_objc::dlsym_default("CFRunLoopGetMain"));
    return fn ? fn() : nullptr;
}
inline CFRunLoopRef CFRunLoopGetCurrent() {
    static auto fn = reinterpret_cast<CFRunLoopRef (*)()>(::ftlc_objc::dlsym_default("CFRunLoopGetCurrent"));
    return fn ? fn() : nullptr;
}
inline void CFRunLoopRun() {
    static auto fn = reinterpret_cast<void (*)()>(::ftlc_objc::dlsym_default("CFRunLoopRun"));
    if (fn) fn();
}
inline std::int32_t CFRunLoopRunInMode(CFStringRef mode, CFTimeInterval secs, Boolean retAfterSource) {
    static auto fn = reinterpret_cast<std::int32_t (*)(CFStringRef, CFTimeInterval, Boolean)>(::ftlc_objc::dlsym_default("CFRunLoopRunInMode"));
    return fn ? fn(mode, secs, retAfterSource) : 0;
}
inline CFTimeInterval CFRunLoopTimerGetInterval(CFRunLoopTimerRef t) {
    static auto fn = reinterpret_cast<CFTimeInterval (*)(CFRunLoopTimerRef)>(::ftlc_objc::dlsym_default("CFRunLoopTimerGetInterval"));
    return (fn && t) ? fn(t) : 0.0;
}
inline CFIndex CFNumberGetType(CFNumberRef n) {
    static auto fn = reinterpret_cast<CFIndex (*)(CFNumberRef)>(::ftlc_objc::dlsym_default("CFNumberGetType"));
    return (fn && n) ? fn(n) : 0;
}
inline CFHashCode CFHash(CFTypeRef cf) {
    static auto fn = reinterpret_cast<CFHashCode (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFHash"));
    return (fn && cf) ? fn(cf) : 0;
}
inline CFBundleRef CFBundleCreate(CFAllocatorRef alloc, CFURLRef url) {
    static auto fn = reinterpret_cast<CFBundleRef (*)(CFAllocatorRef, CFURLRef)>(::ftlc_objc::dlsym_default("CFBundleCreate"));
    return fn ? fn(alloc, url) : nullptr;
}
inline void* CFBundleGetFunctionPointerForName(CFBundleRef b, CFStringRef name) {
    static auto fn = reinterpret_cast<void* (*)(CFBundleRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFBundleGetFunctionPointerForName"));
    return (fn && b) ? fn(b, name) : nullptr;
}
inline CFTypeRef CFBridgingRetain(::ftlc_objc::id x) { return x ? CFRetain(x) : nullptr; }
inline ::ftlc_objc::id CFBridgingRelease(CFTypeRef x) { return const_cast<void*>(x); }
inline CFAbsoluteTime CFAbsoluteTimeGetCurrent() {
    static auto fn = reinterpret_cast<CFAbsoluteTime (*)()>(::ftlc_objc::dlsym_default("CFAbsoluteTimeGetCurrent"));
    return fn ? fn() : 0.0;
}

// CoreGraphics / CoreText / QuartzCore / Metal / CoreVideo / FSEvents extras
using CGKeyCode = std::uint16_t;
inline constexpr CGWindowID kCGNullWindowID = 0;
#define kCGWindowBounds (__ftlc_cf_sym("kCGWindowBounds"))
#define kCGWindowName (__ftlc_cf_sym("kCGWindowName"))
inline constexpr std::uint32_t kCGEventLeftMouseDown = 1;
inline constexpr std::uint32_t kCGEventLeftMouseUp = 2;
inline constexpr std::uint32_t kCGEventFlagsChanged = 12;
inline constexpr std::uint64_t kCGEventFlagMaskControl = 0x00040000ULL;
inline constexpr std::uint64_t kCGEventFlagMaskAlternate = 0x00080000ULL;
inline constexpr std::uint64_t kCGEventFlagMaskCommand = 0x00100000ULL;
inline constexpr std::uint32_t kCGBitmapByteOrder32Host = (2U << 12);
inline ::ftlc_objc::AnyVoidPtr CGBitmapContextGetData(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void* (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetData"));
    return (fn && ctx) ? fn(ctx) : nullptr;
}
inline std::size_t CGBitmapContextGetBytesPerRow(CGContextRef ctx) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetBytesPerRow"));
    return (fn && ctx) ? fn(ctx) : 0;
}
inline std::size_t CGBitmapContextGetHeight(CGContextRef ctx) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetHeight"));
    return (fn && ctx) ? fn(ctx) : 0;
}
inline std::uint32_t CGBitmapInfoMake(std::uint32_t alpha, std::uint32_t comp, std::uint32_t byteOrder, std::uint32_t pixelFormat) {
    return alpha | comp | byteOrder | pixelFormat;
}
inline void CGContextClipToRect(CGContextRef ctx, CGRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextClipToRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, r);
}
inline void CGContextStrokeRect(CGContextRef ctx, CGRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextStrokeRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, r);
}
inline CGAffineTransform CGContextGetCTM(CGContextRef ctx) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextGetCTM");
    return (fn && ctx) ? ::ftlc_objc::c_call_ffi<CGAffineTransform>(fn, ctx) : CGAffineTransformIdentity;
}
inline void CGContextFillPath(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextFillPath"));
    if (fn) fn(ctx);
}
inline CGColorSpaceRef CGColorSpaceCreateLab(const CGFloat wp[3], const CGFloat bp[3], const CGFloat range[4]) {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)(const CGFloat[3], const CGFloat[3], const CGFloat[4])>(::ftlc_objc::dlsym_default("CGColorSpaceCreateLab"));
    return fn ? fn(wp, bp, range) : nullptr;
}
inline void CGDataProviderRelease(CGDataProviderRef p) {
    static auto fn = reinterpret_cast<void (*)(CGDataProviderRef)>(::ftlc_objc::dlsym_default("CGDataProviderRelease"));
    if (fn && p) fn(p);
}
inline CGDirectDisplayID CGMainDisplayID() {
    static auto fn = reinterpret_cast<CGDirectDisplayID (*)()>(::ftlc_objc::dlsym_default("CGMainDisplayID"));
    return fn ? fn() : 0;
}
inline std::uint32_t CGDisplayModelNumber(CGDirectDisplayID d) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CGDisplayModelNumber"));
    return fn ? fn(d) : 0;
}
template <typename CB>
inline CGDisplayErr CGDisplayRegisterReconfigurationCallback(CB cb, void* info) {
    static auto fn = reinterpret_cast<CGDisplayErr (*)(void*, void*)>(::ftlc_objc::dlsym_default("CGDisplayRegisterReconfigurationCallback"));
    return fn ? fn(reinterpret_cast<void*>(cb), info) : 0;
}
inline std::uint64_t CGEventGetFlags(CGEventRef ev) {
    static auto fn = reinterpret_cast<std::uint64_t (*)(CGEventRef)>(::ftlc_objc::dlsym_default("CGEventGetFlags"));
    return fn ? fn(ev) : 0;
}
inline void CGEventSetFlags(CGEventRef ev, std::uint64_t flags) {
    static auto fn = reinterpret_cast<void (*)(CGEventRef, std::uint64_t)>(::ftlc_objc::dlsym_default("CGEventSetFlags"));
    if (fn) fn(ev, flags);
}
inline void CGEventSetIntegerValueField(CGEventRef ev, std::uint32_t field, std::int64_t val) {
    static auto fn = reinterpret_cast<void (*)(CGEventRef, std::uint32_t, std::int64_t)>(::ftlc_objc::dlsym_default("CGEventSetIntegerValueField"));
    if (fn) fn(ev, field, val);
}
inline CGColorSpaceRef CGImageGetColorSpace(CGImageRef img) {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)(CGImageRef)>(::ftlc_objc::dlsym_default("CGImageGetColorSpace"));
    return (fn && img) ? fn(img) : nullptr;
}
inline void CGPathAddRoundedRect(CGMutablePathRef p, const CGAffineTransform* m, CGRect r, CGFloat cw, CGFloat ch) {
    static void* fn = ::ftlc_objc::dlsym_default("CGPathAddRoundedRect");
    if (fn && p) ::ftlc_objc::c_call_ffi<void>(fn, p, m, r, cw, ch);
}
inline CGPathRef CGPathCreateWithEllipseInRect(CGRect r, const CGAffineTransform* m) {
    static void* fn = ::ftlc_objc::dlsym_default("CGPathCreateWithEllipseInRect");
    return fn ? ::ftlc_objc::c_call_ffi<CGPathRef>(fn, r, m) : nullptr;
}
#define kCTLigatureAttributeName (__ftlc_cf_sym("kCTLigatureAttributeName"))
#define kCTFontFeatureTypeIdentifierKey (__ftlc_cf_sym("kCTFontFeatureTypeIdentifierKey"))
inline Boolean CTFontGetGlyphsForCharacters(CTFontRef f, const UniChar* chars, CGGlyph* glyphs, CFIndex count) {
    static auto fn = reinterpret_cast<Boolean (*)(CTFontRef, const UniChar*, CGGlyph*, CFIndex)>(::ftlc_objc::dlsym_default("CTFontGetGlyphsForCharacters"));
    return (fn && f) ? fn(f, chars, glyphs, count) : 0;
}
template <typename _C, typename _G>
requires (!std::is_same_v<std::decay_t<_C>, UniChar> || !std::is_same_v<std::decay_t<_G>, CGGlyph>)
inline Boolean CTFontGetGlyphsForCharacters(CTFontRef f, const _C* chars, _G* glyphs, CFIndex count) {
    if (!f || !chars || !glyphs || count <= 0) return 0;
    std::vector<UniChar> u(static_cast<std::size_t>(count));
    std::vector<CGGlyph> g(static_cast<std::size_t>(count), 0);
    for (CFIndex i = 0; i < count; ++i) u[static_cast<std::size_t>(i)] = static_cast<UniChar>(chars[i]);
    Boolean r = CTFontGetGlyphsForCharacters(f, u.data(), g.data(), count);
    for (CFIndex i = 0; i < count; ++i) glyphs[i] = static_cast<_G>(g[static_cast<std::size_t>(i)]);
    return r;
}
inline CGAffineTransform CTFontGetMatrix(CTFontRef f) {
    static void* fn = ::ftlc_objc::dlsym_default("CTFontGetMatrix");
    return (fn && f) ? ::ftlc_objc::c_call_ffi<CGAffineTransform>(fn, f) : CGAffineTransformIdentity;
}
inline CGFontRef CTFontCopyGraphicsFont(CTFontRef f, CTFontDescriptorRef* attrs) {
    static auto fn = reinterpret_cast<CGFontRef (*)(CTFontRef, CTFontDescriptorRef*)>(::ftlc_objc::dlsym_default("CTFontCopyGraphicsFont"));
    return (fn && f) ? fn(f, attrs) : nullptr;
}
inline CTFontDescriptorRef CTFontCopyFontDescriptor(CTFontRef f) {
    static auto fn = reinterpret_cast<CTFontDescriptorRef (*)(CTFontRef)>(::ftlc_objc::dlsym_default("CTFontCopyFontDescriptor"));
    return (fn && f) ? fn(f) : nullptr;
}
inline CFArrayRef CTFontCopyFeatures(CTFontRef f) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CTFontRef)>(::ftlc_objc::dlsym_default("CTFontCopyFeatures"));
    return (fn && f) ? fn(f) : nullptr;
}
inline CGRect CTLineGetImageBounds(CTLineRef line, CGContextRef ctx) {
    static void* fn = ::ftlc_objc::dlsym_default("CTLineGetImageBounds");
    return (fn && line) ? ::ftlc_objc::c_call_ffi<CGRect>(fn, line, ctx) : CGRectZero;
}
inline CFArrayRef CTLineGetGlyphRuns(CTLineRef line) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CTLineRef)>(::ftlc_objc::dlsym_default("CTLineGetGlyphRuns"));
    return (fn && line) ? fn(line) : nullptr;
}
inline void CTLineDraw(CTLineRef line, CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CTLineRef, CGContextRef)>(::ftlc_objc::dlsym_default("CTLineDraw"));
    if (fn && line && ctx) fn(line, ctx);
}
inline CFDictionaryRef CTRunGetAttributes(CTRunRef run) {
    static auto fn = reinterpret_cast<CFDictionaryRef (*)(CTRunRef)>(::ftlc_objc::dlsym_default("CTRunGetAttributes"));
    return (fn && run) ? fn(run) : nullptr;
}
inline CATransform3D CATransform3DMakeRotation(CGFloat a, CGFloat x, CGFloat y, CGFloat z) {
    static void* fn = ::ftlc_objc::dlsym_default("CATransform3DMakeRotation");
    return fn ? ::ftlc_objc::c_call_ffi<CATransform3D>(fn, a, x, y, z) : CATransform3D{};
}
inline CATransform3D CATransform3DMakeTranslation(CGFloat tx, CGFloat ty, CGFloat tz) {
    static void* fn = ::ftlc_objc::dlsym_default("CATransform3DMakeTranslation");
    return fn ? ::ftlc_objc::c_call_ffi<CATransform3D>(fn, tx, ty, tz) : CATransform3D{};
}
inline CATransform3D CATransform3DMakeScale(CGFloat sx, CGFloat sy, CGFloat sz) {
    static void* fn = ::ftlc_objc::dlsym_default("CATransform3DMakeScale");
    return fn ? ::ftlc_objc::c_call_ffi<CATransform3D>(fn, sx, sy, sz) : CATransform3D{};
}
inline CATransform3D CATransform3DTranslate(CATransform3D t, CGFloat tx, CGFloat ty, CGFloat tz) { t.m41 += tx; t.m42 += ty; t.m43 += tz; return t; }
inline CATransform3D CATransform3DScale(CATransform3D t, CGFloat sx, CGFloat sy, CGFloat sz) { t.m11 *= sx; t.m22 *= sy; t.m33 *= sz; return t; }
inline CATransform3D CATransform3DRotate(CATransform3D t, CGFloat, CGFloat, CGFloat, CGFloat) { return t; }
inline CATransform3D CATransform3DInvert(CATransform3D t) { return t; }
inline bool CATransform3DEqualToTransform(CATransform3D, CATransform3D) { return true; }
struct vImage_CGImageFormat {
    std::uint32_t bitsPerComponent = 8;
    std::uint32_t bitsPerPixel = 32;
    CGColorSpaceRef colorSpace = nullptr;
    CGBitmapInfo bitmapInfo = 0;
    std::uint32_t version = 0;
    const CGFloat* decode = nullptr;
    int renderingIntent = 0;
};
inline constexpr long kvImageGetTempBufferSize = 1;
extern "C" CGFloat CTFontGetAscent(CTFontRef);
extern "C" CGFloat CTFontGetDescent(CTFontRef);
extern "C" CGFloat CTFontGetLeading(CTFontRef);
extern "C" CGFloat CTFontGetSize(CTFontRef);
extern "C" std::int32_t CMTimeCompare(CMTime, CMTime);
extern "C" CMTime CMTimeAdd(CMTime, CMTime);
extern "C" CMTime CMTimeSubtract(CMTime, CMTime);
extern "C" CMTime CMTimeMinimum(CMTime, CMTime);
extern "C" CMTime CMTimeMaximum(CMTime, CMTime);
struct CAFrameRateRange { float minimum, maximum, preferred; };
inline CAFrameRateRange CAFrameRateRangeMake(float mn, float mx, float pref) { return CAFrameRateRange{mn, mx, pref}; }
#define kCALineCapRound (::ftlc_objc::ns_string("round"))
#define kCAGravityResize (::ftlc_objc::ns_string("resize"))
#define kCAGravityResizeAspectFill (::ftlc_objc::ns_string("resizeAspectFill"))
struct MTLScissorRect { NSUInteger x, y, width, height; };
#define MTKTextureLoaderOptionTextureStorageMode (::ftlc_objc::ns_string("MTKTextureLoaderOptionTextureStorageMode"))
using CVReturn = std::int32_t;
using CVDisplayLinkRef = void*;
inline void FSEventStreamFlushSync(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamFlushSync"));
    if (fn && s) fn(s);
}
inline FSEventStreamEventId FSEventStreamFlushAsync(FSEventStreamRef s) {
    static auto fn = reinterpret_cast<FSEventStreamEventId (*)(FSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamFlushAsync"));
    return (fn && s) ? fn(s) : 0;
}
inline void FSEventStreamUnscheduleFromRunLoop(FSEventStreamRef s, CFRunLoopRef rl, CFStringRef mode) {
    static auto fn = reinterpret_cast<void (*)(FSEventStreamRef, CFRunLoopRef, CFStringRef)>(::ftlc_objc::dlsym_default("FSEventStreamUnscheduleFromRunLoop"));
    if (fn && s) fn(s, rl, mode);
}

// Security / CommonCrypto / Carbon / LaunchServices / SystemConfiguration / OpenDirectory / UserNotifications / GCD extras
using AuthorizationRef = void*;
using SecPolicyRef = void*;
using SecKeyAlgorithm = CFStringRef;
inline constexpr OSStatus errSecSuccess = 0;
#define kSecClass (__ftlc_cf_sym("kSecClass"))
#define kSecValueData (__ftlc_cf_sym("kSecValueData"))
#define kSecRandomDefault (nullptr)
inline constexpr CFOptionFlags kSecRevocationCRLMethod = (1UL << 1);
inline SecCertificateRef SecCertificateCreateWithData(CFAllocatorRef alloc, CFDataRef data) {
    static auto fn = reinterpret_cast<SecCertificateRef (*)(CFAllocatorRef, CFDataRef)>(::ftlc_objc::dlsym_default("SecCertificateCreateWithData"));
    return fn ? fn(alloc, data) : nullptr;
}
inline CFDataRef SecCertificateCopyData(SecCertificateRef cert) {
    static auto fn = reinterpret_cast<CFDataRef (*)(SecCertificateRef)>(::ftlc_objc::dlsym_default("SecCertificateCopyData"));
    return (fn && cert) ? fn(cert) : nullptr;
}
inline SecKeyRef SecCertificateCopyKey(SecCertificateRef cert) {
    static auto fn = reinterpret_cast<SecKeyRef (*)(SecCertificateRef)>(::ftlc_objc::dlsym_default("SecCertificateCopyKey"));
    return (fn && cert) ? fn(cert) : nullptr;
}
inline OSStatus SecItemCopyMatching(CFDictionaryRef q, CFTypeRef* res) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFDictionaryRef, CFTypeRef*)>(::ftlc_objc::dlsym_default("SecItemCopyMatching"));
    return fn ? fn(q, res) : -1;
}
inline OSStatus SecItemAdd(CFDictionaryRef attrs, CFTypeRef* res) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFDictionaryRef, CFTypeRef*)>(::ftlc_objc::dlsym_default("SecItemAdd"));
    return fn ? fn(attrs, res) : -1;
}
inline OSStatus SecTrustCreateWithCertificates(CFTypeRef certs, CFTypeRef policies, SecTrustRef* trust) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFTypeRef, CFTypeRef, SecTrustRef*)>(::ftlc_objc::dlsym_default("SecTrustCreateWithCertificates"));
    return fn ? fn(certs, policies, trust) : -1;
}
inline bool SecTrustEvaluateWithError(SecTrustRef trust, CFErrorRef* err) {
    static auto fn = reinterpret_cast<bool (*)(SecTrustRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecTrustEvaluateWithError"));
    return (fn && trust) ? fn(trust, err) : false;
}
inline constexpr int CC_SHA1_DIGEST_LENGTH = 20;
inline constexpr int CC_SHA256_DIGEST_LENGTH = 32;
struct CC_SHA256_CTX { std::uint32_t count[2]; std::uint32_t hash[8]; std::uint32_t wbuf[16]; };
inline int CC_SHA256_Init(CC_SHA256_CTX* c) {
    static auto fn = reinterpret_cast<int (*)(CC_SHA256_CTX*)>(::ftlc_objc::dlsym_default("CC_SHA256_Init"));
    return fn ? fn(c) : 0;
}
inline int CC_SHA256_Update(CC_SHA256_CTX* c, const void* data, std::uint32_t len) {
    static auto fn = reinterpret_cast<int (*)(CC_SHA256_CTX*, const void*, std::uint32_t)>(::ftlc_objc::dlsym_default("CC_SHA256_Update"));
    return fn ? fn(c, data, len) : 0;
}
inline int CC_SHA256_Final(unsigned char* md, CC_SHA256_CTX* c) {
    static auto fn = reinterpret_cast<int (*)(unsigned char*, CC_SHA256_CTX*)>(::ftlc_objc::dlsym_default("CC_SHA256_Final"));
    return fn ? fn(md, c) : 0;
}
inline constexpr std::uint32_t kCCPBKDF2 = 2;
using TISInputSourceRef = void*;
inline CFArrayRef TISCreateInputSourceList(CFDictionaryRef props, Boolean includeAll) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CFDictionaryRef, Boolean)>(::ftlc_objc::dlsym_default("TISCreateInputSourceList"));
    return fn ? fn(props, includeAll) : nullptr;
}
using EventHotKeyRef = void*;
struct RGBColor { std::uint16_t red, green, blue; };
inline constexpr OSType typeRGBColor = 0x63524742U;
inline constexpr OSType kInternetEventClass = 0x4755524CU;
inline constexpr OSType kEventParamReason = 0x7768793FU;
inline constexpr OSType keySenderAuditTokenAttr = 0x746F6B6EU;
inline constexpr std::uint32_t NX_DEVICELCTLKEYMASK = 0x00000001U;
inline constexpr std::uint32_t kLSRolesAll = 0xFFFFFFFFU;
#define kLSQuarantineAgentNameKey (__ftlc_cf_sym("kLSQuarantineAgentNameKey"))
inline OSStatus LSSetDefaultHandlerForURLScheme(CFStringRef scheme, CFStringRef bundleId) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFStringRef, CFStringRef)>(::ftlc_objc::dlsym_default("LSSetDefaultHandlerForURLScheme"));
    return fn ? fn(scheme, bundleId) : -1;
}
inline CFArrayRef LSCopyApplicationURLsForBundleIdentifier(CFStringRef bundleId, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CFStringRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("LSCopyApplicationURLsForBundleIdentifier"));
    return fn ? fn(bundleId, err) : nullptr;
}
using SCDynamicStoreRef = void*;
inline constexpr std::uint32_t kODNodeTypeLocalNodes = 0x2200;
inline constexpr NSUInteger UNNotificationCategoryOptionNone = 0;
using dispatch_queue_attr_t = void*;
using dispatch_io_t = void*;
using dispatch_source_proc_flags_t = unsigned long;
#define DISPATCH_APPLY_AUTO nullptr
#ifndef QOS_CLASS_UTILITY
#define QOS_CLASS_UTILITY 0x11
#endif
template <typename D = void*>
inline dispatch_data_t dispatch_data_create(const void* buf, std::size_t size, dispatch_queue_t q, D&&) {
    static auto fn = reinterpret_cast<dispatch_data_t (*)(const void*, std::size_t, dispatch_queue_t, void*)>(::ftlc_objc::dlsym_default("dispatch_data_create"));
    return fn ? fn(buf, size, q, nullptr) : nullptr;
}
inline std::size_t dispatch_data_get_size(dispatch_data_t data) {
    static auto fn = reinterpret_cast<std::size_t (*)(dispatch_data_t)>(::ftlc_objc::dlsym_default("dispatch_data_get_size"));
    return (fn && data) ? fn(data) : 0;
}
inline long dispatch_wait(void* obj, dispatch_time_t timeout) {
    static auto fn = reinterpret_cast<long (*)(void*, dispatch_time_t)>(::ftlc_objc::dlsym_default("dispatch_wait"));
    return fn ? fn(obj, timeout) : 0;
}
template <typename F>
inline void dispatch_notify(void*, dispatch_queue_t, F&& block) { block(); }

// Sweep 17 Apple SDK C extras (Accessibility, Carbon/HIToolbox, CoreFoundation, CoreGraphics, CoreText, QuartzCore, Security, CommonCrypto, LaunchServices, SystemConfiguration, GCD)
using AXUIElementRef = void*;
#define kAXPositionAttribute (__ftlc_cf_sym("kAXPositionAttribute"))
#define kAXSizeAttribute (__ftlc_cf_sym("kAXSizeAttribute"))
#define kAXTitleAttribute (__ftlc_cf_sym("kAXTitleAttribute"))
inline std::int32_t AXUIElementCopyAttributeValue(AXUIElementRef elem, CFStringRef attr, CFTypeRef* val) {
    static auto fn = reinterpret_cast<std::int32_t (*)(AXUIElementRef, CFStringRef, CFTypeRef*)>(::ftlc_objc::dlsym_default("AXUIElementCopyAttributeValue"));
    return fn ? fn(elem, attr, val) : -1;
}
inline std::int32_t AXUIElementCopyAttributeValue(AXUIElementRef elem, CFStringRef attr, std::optional<CFTypeRef>& val) {
    CFTypeRef tmp = nullptr;
    std::int32_t rc = AXUIElementCopyAttributeValue(elem, attr, &tmp);
    if (tmp) val = tmp;
    return rc;
}
template <typename _V>
requires (!__is_same(__remove_cvref(_V), CFTypeRef*) && !__is_same(__remove_cvref(_V), std::optional<CFTypeRef>))
inline std::int32_t AXUIElementCopyAttributeValue(AXUIElementRef elem, CFStringRef attr, _V&&) {
    CFTypeRef tmp = nullptr;
    return AXUIElementCopyAttributeValue(elem, attr, &tmp);
}
using CFMachPortRef = void*;
using NSToolTipTag = NSInteger;
using UniCharCount = unsigned long;
struct UCKeyboardLayout { std::uint16_t keyLayoutHeaderFormat; std::uint16_t keyLayoutDataVersion; std::uint32_t keyLayoutFeatureInfoOffset; std::uint32_t keyboardTypeCount; };
struct EventHotKeyID { OSType signature; std::uint32_t id; };
inline constexpr OSStatus noErr = 0;
inline constexpr std::uint32_t alphaLock = 0x0400;
inline constexpr std::uint16_t kContextualAlternatesType = 36;
inline TISInputSourceRef TISCopyCurrentKeyboardInputSource() {
    static auto fn = reinterpret_cast<TISInputSourceRef (*)()>(::ftlc_objc::dlsym_default("TISCopyCurrentKeyboardInputSource"));
    return fn ? fn() : nullptr;
}
#define kTISPropertyInputSourceID (__ftlc_cf_sym("kTISPropertyInputSourceID"))
#define kTISPropertyUnicodeKeyLayoutData (__ftlc_cf_sym("kTISPropertyUnicodeKeyLayoutData"))
#define kTISPropertyLocalizedName (__ftlc_cf_sym("kTISPropertyLocalizedName"))
#define kTISPropertyInputSourceCategory (__ftlc_cf_sym("kTISPropertyInputSourceCategory"))
inline void CFStringGetCharacters(CFStringRef s, CFRange range, UniChar* buf) {
    static void* fn = ::ftlc_objc::dlsym_default("CFStringGetCharacters");
    if (fn && s) ::ftlc_objc::c_call_ffi<void>(fn, s, range, buf);
}
inline Boolean CFStringHasPrefix(CFStringRef s, CFStringRef prefix) {
    static auto fn = reinterpret_cast<Boolean (*)(CFStringRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFStringHasPrefix"));
    return (fn && s && prefix) ? fn(s, prefix) : 0;
}
inline CFRange CFStringGetRangeOfComposedCharactersAtIndex(CFStringRef s, CFIndex idx) {
    static void* fn = ::ftlc_objc::dlsym_default("CFStringGetRangeOfComposedCharactersAtIndex");
    return (fn && s) ? ::ftlc_objc::c_call_ffi<CFRange>(fn, s, idx) : CFRange{idx, 1};
}
inline const char* CFStringGetCStringPtr(CFStringRef s, std::uint32_t enc) {
    static auto fn = reinterpret_cast<const char* (*)(CFStringRef, std::uint32_t)>(::ftlc_objc::dlsym_default("CFStringGetCStringPtr"));
    return (fn && s) ? fn(s, enc) : nullptr;
}
inline CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef alloc, CFIndex cap, const CFDictionaryKeyCallBacks* kcb, const CFDictionaryValueCallBacks* vcb) {
    static auto fn = reinterpret_cast<CFMutableDictionaryRef (*)(CFAllocatorRef, CFIndex, const CFDictionaryKeyCallBacks*, const CFDictionaryValueCallBacks*)>(::ftlc_objc::dlsym_default("CFDictionaryCreateMutable"));
    return fn ? fn(alloc, cap, kcb, vcb) : nullptr;
}
inline CFIndex CFDictionaryGetCount(CFDictionaryRef d) {
    static auto fn = reinterpret_cast<CFIndex (*)(CFDictionaryRef)>(::ftlc_objc::dlsym_default("CFDictionaryGetCount"));
    return (fn && d) ? fn(d) : 0;
}
inline CFDataRef CFDataCreate(CFAllocatorRef alloc, const UInt8* bytes, CFIndex len) {
    static auto fn = reinterpret_cast<CFDataRef (*)(CFAllocatorRef, const UInt8*, CFIndex)>(::ftlc_objc::dlsym_default("CFDataCreate"));
    return fn ? fn(alloc, bytes, len) : nullptr;
}
inline void CFRunLoopWakeUp(CFRunLoopRef rl) {
    static auto fn = reinterpret_cast<void (*)(CFRunLoopRef)>(::ftlc_objc::dlsym_default("CFRunLoopWakeUp"));
    if (fn && rl) fn(rl);
}
inline void CFRunLoopStop(CFRunLoopRef rl) {
    static auto fn = reinterpret_cast<void (*)(CFRunLoopRef)>(::ftlc_objc::dlsym_default("CFRunLoopStop"));
    if (fn && rl) fn(rl);
}
template <typename F>
inline void CFRunLoopPerformBlock(CFRunLoopRef, CFTypeRef, F&& block) { block(); }
inline CFTypeID CFGetTypeID(CFTypeRef cf) {
    static auto fn = reinterpret_cast<CFTypeID (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFGetTypeID"));
    return (fn && cf) ? fn(cf) : 0;
}
using CC_LONG = std::uint32_t;
inline unsigned char* CC_SHA1(const void* data, CC_LONG len, unsigned char* md) {
    static auto fn = reinterpret_cast<unsigned char* (*)(const void*, CC_LONG, unsigned char*)>(::ftlc_objc::dlsym_default("CC_SHA1"));
    return fn ? fn(data, len, md) : md;
}
inline constexpr std::uint32_t kCCPRFHmacAlgSHA256 = 3;
inline constexpr std::size_t kCCBlockSizeAES128 = 16;
inline constexpr CATransform3D CATransform3DIdentity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
inline CATransform3D CATransform3DConcat(CATransform3D a, CATransform3D b) {
    static void* fn = ::ftlc_objc::dlsym_default("CATransform3DConcat");
    return fn ? ::ftlc_objc::c_call_ffi<CATransform3D>(fn, a, b) : a;
}
#define kCAGravityResizeAspect (::ftlc_objc::ns_string("resizeAspect"))
#define kCAFillRuleEvenOdd (::ftlc_objc::ns_string("even-odd"))
#define kCAEmitterLayerPoint (::ftlc_objc::ns_string("point"))
inline CFArrayRef CGWindowListCopyWindowInfo(std::uint32_t option, CGWindowID relTo) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(std::uint32_t, CGWindowID)>(::ftlc_objc::dlsym_default("CGWindowListCopyWindowInfo"));
    return fn ? fn(option, relTo) : nullptr;
}
inline bool CGRectMakeWithDictionaryRepresentation(CFDictionaryRef d, CGRect* r) {
    static auto fn = reinterpret_cast<bool (*)(CFDictionaryRef, CGRect*)>(::ftlc_objc::dlsym_default("CGRectMakeWithDictionaryRepresentation"));
    return (fn && d && r) ? fn(d, r) : false;
}
inline bool CGRectIsNull(CGRect r) { return std::isinf(r.origin.x) || std::isinf(r.origin.y); }
using CGImageDestinationRef = void*;
inline CGImageRef CGImageCreate(std::size_t w, std::size_t h, std::size_t bpc, std::size_t bpp, std::size_t bpr, CGColorSpaceRef cs, std::uint32_t info, CGDataProviderRef prov, const CGFloat* decode, bool interp, int intent) {
    static auto fn = reinterpret_cast<CGImageRef (*)(std::size_t, std::size_t, std::size_t, std::size_t, std::size_t, CGColorSpaceRef, std::uint32_t, CGDataProviderRef, const CGFloat*, bool, int)>(::ftlc_objc::dlsym_default("CGImageCreate"));
    return fn ? fn(w, h, bpc, bpp, bpr, cs, info, prov, decode, interp, intent) : nullptr;
}
inline void CGFontRelease(CGFontRef f) {
    static auto fn = reinterpret_cast<void (*)(CGFontRef)>(::ftlc_objc::dlsym_default("CGFontRelease"));
    if (fn && f) fn(f);
}
inline bool CGFontGetGlyphAdvances(CGFontRef f, const CGGlyph* glyphs, std::size_t cnt, int* advances) {
    static auto fn = reinterpret_cast<bool (*)(CGFontRef, const CGGlyph*, std::size_t, int*)>(::ftlc_objc::dlsym_default("CGFontGetGlyphAdvances"));
    return (fn && f) ? fn(f, glyphs, cnt, advances) : false;
}
inline void CGEventSetDoubleValueField(CGEventRef ev, std::uint32_t field, double val) {
    static auto fn = reinterpret_cast<void (*)(CGEventRef, std::uint32_t, double)>(::ftlc_objc::dlsym_default("CGEventSetDoubleValueField"));
    if (fn && ev) fn(ev, field, val);
}
inline double CGEventGetDoubleValueField(CGEventRef ev, std::uint32_t field) {
    static auto fn = reinterpret_cast<double (*)(CGEventRef, std::uint32_t)>(::ftlc_objc::dlsym_default("CGEventGetDoubleValueField"));
    return (fn && ev) ? fn(ev, field) : 0.0;
}
inline void CGEventPost(std::uint32_t tap, CGEventRef ev) {
    static auto fn = reinterpret_cast<void (*)(std::uint32_t, CGEventRef)>(::ftlc_objc::dlsym_default("CGEventPost"));
    if (fn && ev) fn(tap, ev);
}
inline CGEventRef CGEventCreateKeyboardEvent(CGEventSourceRef src, CGKeyCode vkey, bool keyDown) {
    static auto fn = reinterpret_cast<CGEventRef (*)(CGEventSourceRef, CGKeyCode, bool)>(::ftlc_objc::dlsym_default("CGEventCreateKeyboardEvent"));
    return fn ? fn(src, vkey, keyDown) : nullptr;
}
inline CGEventRef CGEventCreateCopy(CGEventRef ev) {
    static auto fn = reinterpret_cast<CGEventRef (*)(CGEventRef)>(::ftlc_objc::dlsym_default("CGEventCreateCopy"));
    return (fn && ev) ? fn(ev) : nullptr;
}
inline std::uint32_t CGDisplayVendorNumber(CGDirectDisplayID d) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CGDisplayVendorNumber"));
    return fn ? fn(d) : 0;
}
inline void CGContextStrokePath(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextStrokePath"));
    if (fn && ctx) fn(ctx);
}
inline void CGContextSetLineWidth(CGContextRef ctx, CGFloat w) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat)>(::ftlc_objc::dlsym_default("CGContextSetLineWidth"));
    if (fn && ctx) fn(ctx, w);
}
inline void CGContextSetLineCap(CGContextRef ctx, int cap) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, int)>(::ftlc_objc::dlsym_default("CGContextSetLineCap"));
    if (fn && ctx) fn(ctx, cap);
}
inline void CGContextSetFillColorSpace(CGContextRef ctx, CGColorSpaceRef cs) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGColorSpaceRef)>(::ftlc_objc::dlsym_default("CGContextSetFillColorSpace"));
    if (fn && ctx) fn(ctx, cs);
}
inline void CGContextSetFillColor(CGContextRef ctx, const CGFloat* comps) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, const CGFloat*)>(::ftlc_objc::dlsym_default("CGContextSetFillColor"));
    if (fn && ctx) fn(ctx, comps);
}
inline void CGContextSelectFont(CGContextRef ctx, const char* name, CGFloat size, int enc) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, const char*, CGFloat, int)>(::ftlc_objc::dlsym_default("CGContextSelectFont"));
    if (fn && ctx) fn(ctx, name, size, enc);
}
inline CGContextRef CGContextRetain(CGContextRef ctx) {
    static auto fn = reinterpret_cast<CGContextRef (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextRetain"));
    return (fn && ctx) ? fn(ctx) : ctx;
}
inline CGAffineTransform CGContextGetTextMatrix(CGContextRef ctx) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextGetTextMatrix");
    return (fn && ctx) ? ::ftlc_objc::c_call_ffi<CGAffineTransform>(fn, ctx) : CGAffineTransformIdentity;
}
inline CGAffineTransform CGAffineTransformInvert(CGAffineTransform t) {
    static void* fn = ::ftlc_objc::dlsym_default("CGAffineTransformInvert");
    return fn ? ::ftlc_objc::c_call_ffi<CGAffineTransform>(fn, t) : t;
}
inline constexpr std::uint64_t kCGEventFlagMaskSecondaryFn = 0x00800000ULL;
#define kCGColorBlack (__ftlc_cf_sym("kCGColorBlack"))
#define kCTFontFeatureSelectorIdentifierKey (__ftlc_cf_sym("kCTFontFeatureSelectorIdentifierKey"))
#define kCTFontAttributeName (__ftlc_cf_sym("kCTFontAttributeName"))
inline const CGGlyph* CTRunGetGlyphsPtr(CTRunRef run) {
    static auto fn = reinterpret_cast<const CGGlyph* (*)(CTRunRef)>(::ftlc_objc::dlsym_default("CTRunGetGlyphsPtr"));
    return (fn && run) ? fn(run) : nullptr;
}
inline CFIndex CTRunGetGlyphCount(CTRunRef run) {
    static auto fn = reinterpret_cast<CFIndex (*)(CTRunRef)>(::ftlc_objc::dlsym_default("CTRunGetGlyphCount"));
    return (fn && run) ? fn(run) : 0;
}
inline CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef s) {
    static auto fn = reinterpret_cast<CTLineRef (*)(CFAttributedStringRef)>(::ftlc_objc::dlsym_default("CTLineCreateWithAttributedString"));
    return (fn && s) ? fn(s) : nullptr;
}
inline CTFontRef CTFontCreateCopyWithAttributes(CTFontRef f, CGFloat size, const CGAffineTransform* m, CTFontDescriptorRef attr) {
    static auto fn = reinterpret_cast<CTFontRef (*)(CTFontRef, CGFloat, const CGAffineTransform*, CTFontDescriptorRef)>(::ftlc_objc::dlsym_default("CTFontCreateCopyWithAttributes"));
    return (fn && f) ? fn(f, size, m, attr) : nullptr;
}
#define kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256 (__ftlc_cf_sym("kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256"))
#define kSecReturnAttributes (__ftlc_cf_sym("kSecReturnAttributes"))
#define kSecOIDX509V1ValidityNotAfter (__ftlc_cf_sym("kSecOIDX509V1ValidityNotAfter"))
#define kSecClassIdentity (__ftlc_cf_sym("kSecClassIdentity"))
#define kSecAttrLabel (__ftlc_cf_sym("kSecAttrLabel"))
inline int SecRandomCopyBytes(void* rnd, std::size_t count, void* bytes) {
    static auto fn = reinterpret_cast<int (*)(void*, std::size_t, void*)>(::ftlc_objc::dlsym_default("SecRandomCopyBytes"));
    return fn ? fn(rnd, count, bytes) : -1;
}
inline SecPolicyRef SecPolicyCreateRevocation(CFOptionFlags flags) {
    static auto fn = reinterpret_cast<SecPolicyRef (*)(CFOptionFlags)>(::ftlc_objc::dlsym_default("SecPolicyCreateRevocation"));
    return fn ? fn(flags) : nullptr;
}
inline SecPolicyRef SecPolicyCreateBasicX509() {
    static auto fn = reinterpret_cast<SecPolicyRef (*)()>(::ftlc_objc::dlsym_default("SecPolicyCreateBasicX509"));
    return fn ? fn() : nullptr;
}
inline OSStatus SecKeychainItemDelete(SecKeychainItemRef item) {
    static auto fn = reinterpret_cast<OSStatus (*)(SecKeychainItemRef)>(::ftlc_objc::dlsym_default("SecKeychainItemDelete"));
    return fn ? fn(item) : -1;
}
inline OSStatus SecIdentityCopyPrivateKey(SecIdentityRef idRef, SecKeyRef* key) {
    static auto fn = reinterpret_cast<OSStatus (*)(SecIdentityRef, SecKeyRef*)>(::ftlc_objc::dlsym_default("SecIdentityCopyPrivateKey"));
    return fn ? fn(idRef, key) : -1;
}
inline CFStringRef SecCertificateCopyLongDescription(CFAllocatorRef alloc, SecCertificateRef cert, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFAllocatorRef, SecCertificateRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecCertificateCopyLongDescription"));
    return fn ? fn(alloc, cert, err) : nullptr;
}
inline OSStatus SecCertificateCopyCommonName(SecCertificateRef cert, CFStringRef* name) {
    static auto fn = reinterpret_cast<OSStatus (*)(SecCertificateRef, CFStringRef*)>(::ftlc_objc::dlsym_default("SecCertificateCopyCommonName"));
    return fn ? fn(cert, name) : -1;
}
inline SCDynamicStoreRef SCDynamicStoreCreate(CFAllocatorRef alloc, CFStringRef name, void* callout, void* ctx) {
    static auto fn = reinterpret_cast<SCDynamicStoreRef (*)(CFAllocatorRef, CFStringRef, void*, void*)>(::ftlc_objc::dlsym_default("SCDynamicStoreCreate"));
    return fn ? fn(alloc, name, callout, ctx) : nullptr;
}
inline CFPropertyListRef SCDynamicStoreCopyValue(SCDynamicStoreRef store, CFStringRef key) {
    static auto fn = reinterpret_cast<CFPropertyListRef (*)(SCDynamicStoreRef, CFStringRef)>(::ftlc_objc::dlsym_default("SCDynamicStoreCopyValue"));
    return (fn && store) ? fn(store, key) : nullptr;
}
#define kODRecordTypeUsers (::ftlc_objc::ns_string("dsRecTypeStandard:Users"))
#define kLSQuarantineAgentBundleIdentifierKey (__ftlc_cf_sym("kLSQuarantineAgentBundleIdentifierKey"))
inline CFStringRef LSCopyDefaultRoleHandlerForContentType(CFStringRef contentType, std::uint32_t roles) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFStringRef, std::uint32_t)>(::ftlc_objc::dlsym_default("LSCopyDefaultRoleHandlerForContentType"));
    return fn ? fn(contentType, roles) : nullptr;
}
inline CFURLRef LSCopyDefaultApplicationURLForURL(CFURLRef inURL, std::uint32_t roles, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFURLRef (*)(CFURLRef, std::uint32_t, CFErrorRef*)>(::ftlc_objc::dlsym_default("LSCopyDefaultApplicationURLForURL"));
    return fn ? fn(inURL, roles, err) : nullptr;
}
struct AuthorizationItem { const char* name; std::size_t valueLength; void* value; std::uint32_t flags; };
#define kAuthorizationEmptyEnvironment nullptr
inline constexpr OSType kAEShutDown = 0x73687574U;
inline constexpr OSType kAEGetURL = 0x4755524CU;
inline constexpr std::uint32_t NX_DEVICERCTLKEYMASK = 0x00002000U;
inline constexpr std::uint32_t NX_DEVICELALTKEYMASK = 0x00000020U;
inline constexpr NSInteger NSUnderlineByWord = 0x8000;
inline constexpr NSInteger NSLayoutAttributeFirstBaseline = 12;
inline constexpr NSInteger NSLayoutAttributeBaseline = 11;
#define NSURLTypeIdentifierKey (::ftlc_objc::ns_string("NSURLTypeIdentifierKey"))
inline constexpr NSTimeInterval NSEventDurationForever = 1.7976931348623157e+308;
inline constexpr double NSAppKitVersionNumber10_8 = 1187.0;
struct NSAffineTransformStruct { CGFloat m11, m12, m21, m22, tX, tY; };
inline void NSDecimalRound(NSDecimal* result, const NSDecimal* num, NSInteger scale, NSUInteger mode) {
    static auto fn = reinterpret_cast<void (*)(NSDecimal*, const NSDecimal*, NSInteger, NSUInteger)>(::ftlc_objc::dlsym_default("NSDecimalRound"));
    if (fn) fn(result, num, scale, mode);
}
template <typename _D, typename _M> requires (!std::is_same_v<std::decay_t<_D>, NSDecimal>)
inline void NSDecimalRound(_D*, const _D*, NSInteger, _M) {}
inline CFStringRef FSEventStreamCopyDescription(ConstFSEventStreamRef s) {
    static auto fn = reinterpret_cast<CFStringRef (*)(ConstFSEventStreamRef)>(::ftlc_objc::dlsym_default("FSEventStreamCopyDescription"));
    return (fn && s) ? fn(s) : nullptr;
}
inline constexpr unsigned long DISPATCH_PROC_FORK = 0x40000000UL;
inline constexpr unsigned long DISPATCH_IO_STREAM = 0;
inline constexpr unsigned long DISPATCH_IO_STOP = 0x1;
using dispatch_function_t = void (*)(void*);
inline dispatch_queue_attr_t dispatch_queue_attr_make_with_qos_class(dispatch_queue_attr_t attr, unsigned int qos, int rel_pri) {
    static auto fn = reinterpret_cast<dispatch_queue_attr_t (*)(dispatch_queue_attr_t, unsigned int, int)>(::ftlc_objc::dlsym_default("dispatch_queue_attr_make_with_qos_class"));
    return fn ? fn(attr, qos, rel_pri) : nullptr;
}
template <typename F>
inline void dispatch_write(int, dispatch_data_t, dispatch_queue_t, F&&) {}
template <typename F>
inline void dispatch_apply(std::size_t n, dispatch_queue_t, F&& block) {
    for (std::size_t i = 0; i < n; ++i) block(i);
}

// Sweep 18 Apple SDK C extras
using CGEventMask = std::uint64_t;
using EventHandlerRef = void*;
inline constexpr std::uint32_t optionKey = 0x0800;
inline constexpr std::uint16_t kContextualAlternatesOffSelector = 1;
inline constexpr std::uint32_t kCurrentProcess = 2;
inline constexpr CFIndex kCFNotFound = -1;
inline constexpr std::uint32_t kCCEncrypt = 0;
inline constexpr OSType kAERestart = 0x72737461U;
inline constexpr std::uint32_t NX_DEVICELCMDKEYMASK = 0x00000008U;
inline constexpr std::uint32_t NX_DEVICERCMDKEYMASK = 0x00000010U;
inline constexpr std::uint32_t NX_DEVICERALTKEYMASK = 0x00000040U;
inline constexpr unsigned long DISPATCH_PROC_EXEC = 0x20000000UL;
inline constexpr std::uint32_t kAXValueCGPointType = 1;
#define kAXPressAction (__ftlc_cf_sym("kAXPressAction"))
#define kAuthorizationRightExecute "system.privilege.admin"
#define kCGWindowAlpha (__ftlc_cf_sym("kCGWindowAlpha"))
#define kCGImagePropertyDPIWidth (__ftlc_cf_sym("kCGImagePropertyDPIWidth"))
#define kCGColorSpaceSRGB (__ftlc_cf_sym("kCGColorSpaceSRGB"))
#define kSecReturnRef (__ftlc_cf_sym("kSecReturnRef"))
#define kSecReturnData (__ftlc_cf_sym("kSecReturnData"))
#define kSecPropertyKeyValue (__ftlc_cf_sym("kSecPropertyKeyValue"))
#define kSecMatchLimitAll (__ftlc_cf_sym("kSecMatchLimitAll"))
#define kSecAttrAccessible (__ftlc_cf_sym("kSecAttrAccessible"))
#define kODAttributeTypeRecordName (::ftlc_objc::ns_string("dsAttrTypeStandard:RecordName"))
#define kLSQuarantineDataURLKey (__ftlc_cf_sym("kLSQuarantineDataURLKey"))
inline ::ftlc_objc::AnyVoidPtr TISGetInputSourceProperty(TISInputSourceRef src, CFStringRef key) {
    static auto fn = reinterpret_cast<void* (*)(TISInputSourceRef, CFStringRef)>(::ftlc_objc::dlsym_default("TISGetInputSourceProperty"));
    return (fn && src) ? fn(src, key) : nullptr;
}
inline const UInt8* CFDataGetBytePtr(CFDataRef d) {
    static auto fn = reinterpret_cast<const UInt8* (*)(CFDataRef)>(::ftlc_objc::dlsym_default("CFDataGetBytePtr"));
    return (fn && d) ? fn(d) : nullptr;
}
template <typename _A> requires (std::is_same_v<std::decay_t<_A>, ::swiftrt::Any>)
inline const UInt8* CFDataGetBytePtr(const _A&) { return nullptr; }
inline CFStringRef CFStringCreateWithCharacters(CFAllocatorRef alloc, const UniChar* chars, CFIndex n) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFAllocatorRef, const UniChar*, CFIndex)>(::ftlc_objc::dlsym_default("CFStringCreateWithCharacters"));
    return fn ? fn(alloc, chars, n) : nullptr;
}
inline Boolean CFRunLoopTimerDoesRepeat(CFRunLoopTimerRef t) {
    static auto fn = reinterpret_cast<Boolean (*)(CFRunLoopTimerRef)>(::ftlc_objc::dlsym_default("CFRunLoopTimerDoesRepeat"));
    return (fn && t) ? fn(t) : 0;
}
inline CFTypeID CFDictionaryGetTypeID() {
    static auto fn = reinterpret_cast<CFTypeID (*)()>(::ftlc_objc::dlsym_default("CFDictionaryGetTypeID"));
    return fn ? fn() : 0;
}
inline CFMutableDictionaryRef CFDictionaryCreateMutableCopy(CFAllocatorRef alloc, CFIndex cap, CFDictionaryRef d) {
    static auto fn = reinterpret_cast<CFMutableDictionaryRef (*)(CFAllocatorRef, CFIndex, CFDictionaryRef)>(::ftlc_objc::dlsym_default("CFDictionaryCreateMutableCopy"));
    return fn ? fn(alloc, cap, d) : nullptr;
}
inline bool SecKeyIsAlgorithmSupported(SecKeyRef key, std::uint32_t op, SecKeyAlgorithm alg) {
    static auto fn = reinterpret_cast<bool (*)(SecKeyRef, std::uint32_t, SecKeyAlgorithm)>(::ftlc_objc::dlsym_default("SecKeyIsAlgorithmSupported"));
    return (fn && key) ? fn(key, op, alg) : false;
}
template <typename _Alg>
requires requires { typename std::decay_t<_Alg>::_is_ftlc_dot; }
inline bool SecKeyIsAlgorithmSupported(SecKeyRef key, std::uint32_t op, const _Alg&) {
    return SecKeyIsAlgorithmSupported(key, op, nullptr);
}
inline bool SecKeyVerifySignature(SecKeyRef key, SecKeyAlgorithm alg, CFDataRef signedData, CFDataRef sig, CFErrorRef* err) {
    static auto fn = reinterpret_cast<bool (*)(SecKeyRef, SecKeyAlgorithm, CFDataRef, CFDataRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecKeyVerifySignature"));
    return (fn && key) ? fn(key, alg, signedData, sig, err) : false;
}
template <typename _Alg, typename _Err>
requires (requires { typename std::decay_t<_Alg>::_is_ftlc_dot; } || std::is_same_v<std::decay_t<_Err>, std::nullopt_t>)
inline bool SecKeyVerifySignature(SecKeyRef key, const _Alg& alg, CFDataRef signedData, CFDataRef sig, _Err&& err) {
    SecKeyAlgorithm real_alg = nullptr;
    if constexpr (std::is_convertible_v<_Alg, SecKeyAlgorithm>) real_alg = alg;
    CFErrorRef* real_err = nullptr;
    if constexpr (std::is_convertible_v<_Err, CFErrorRef*>) real_err = err;
    return SecKeyVerifySignature(key, real_alg, signedData, sig, real_err);
}
inline CFDataRef SecKeyCreateSignature(SecKeyRef key, SecKeyAlgorithm alg, CFDataRef data, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFDataRef (*)(SecKeyRef, SecKeyAlgorithm, CFDataRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecKeyCreateSignature"));
    return (fn && key) ? fn(key, alg, data, err) : nullptr;
}
template <typename _Alg, typename _Err>
requires (requires { typename std::decay_t<_Alg>::_is_ftlc_dot; } || std::is_same_v<std::decay_t<_Err>, std::nullopt_t>)
inline CFDataRef SecKeyCreateSignature(SecKeyRef key, const _Alg& alg, CFDataRef data, _Err&& err) {
    SecKeyAlgorithm real_alg = nullptr;
    if constexpr (std::is_convertible_v<_Alg, SecKeyAlgorithm>) real_alg = alg;
    CFErrorRef* real_err = nullptr;
    if constexpr (std::is_convertible_v<_Err, CFErrorRef*>) real_err = err;
    return SecKeyCreateSignature(key, real_alg, data, real_err);
}
inline OSStatus SecIdentityCopyCertificate(SecIdentityRef idRef, SecCertificateRef* cert) {
    static auto fn = reinterpret_cast<OSStatus (*)(SecIdentityRef, SecCertificateRef*)>(::ftlc_objc::dlsym_default("SecIdentityCopyCertificate"));
    return fn ? fn(idRef, cert) : -1;
}
inline CFStringRef SecCopyErrorMessageString(OSStatus st, void* res) {
    static auto fn = reinterpret_cast<CFStringRef (*)(OSStatus, void*)>(::ftlc_objc::dlsym_default("SecCopyErrorMessageString"));
    return fn ? fn(st, res) : nullptr;
}
inline CFDictionaryRef SecCertificateCopyValues(SecCertificateRef cert, CFArrayRef keys, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFDictionaryRef (*)(SecCertificateRef, CFArrayRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecCertificateCopyValues"));
    return (fn && cert) ? fn(cert, keys, err) : nullptr;
}
inline SecKeyRef SecKeyCreateWithData(CFDataRef keyData, CFDictionaryRef attrs, CFErrorRef* err) {
    static auto fn = reinterpret_cast<SecKeyRef (*)(CFDataRef, CFDictionaryRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecKeyCreateWithData"));
    return fn ? fn(keyData, attrs, err) : nullptr;
}
template <typename _Err>
requires (std::is_same_v<std::decay_t<_Err>, std::nullopt_t> || std::is_same_v<std::decay_t<_Err>, void*> || requires(const _Err& e) { e.has_value(); })
inline SecKeyRef SecKeyCreateWithData(CFDataRef keyData, CFDictionaryRef attrs, _Err&&) {
    return SecKeyCreateWithData(keyData, attrs, nullptr);
}
inline CFStringRef CFXMLCreateStringByUnescapingEntities(CFAllocatorRef alloc, CFStringRef str, CFDictionaryRef entities) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFAllocatorRef, CFStringRef, CFDictionaryRef)>(::ftlc_objc::dlsym_default("CFXMLCreateStringByUnescapingEntities"));
    return fn ? fn(alloc, str, entities) : nullptr;
}
template <typename _A, typename _E>
requires (std::is_same_v<std::decay_t<_A>, std::nullopt_t> || std::is_same_v<std::decay_t<_E>, std::nullopt_t>)
inline CFStringRef CFXMLCreateStringByUnescapingEntities(const _A& alloc, CFStringRef str, const _E& entities) {
    CFAllocatorRef a = nullptr;
    if constexpr (std::is_convertible_v<_A, CFAllocatorRef>) a = alloc;
    CFDictionaryRef e = nullptr;
    if constexpr (std::is_convertible_v<_E, CFDictionaryRef>) e = entities;
    return CFXMLCreateStringByUnescapingEntities(a, str, e);
}
inline CFStringRef CFStringConvertEncodingToIANACharSetName(std::uint32_t enc) {
    static auto fn = reinterpret_cast<CFStringRef (*)(std::uint32_t)>(::ftlc_objc::dlsym_default("CFStringConvertEncodingToIANACharSetName"));
    return fn ? fn(enc) : nullptr;
}
inline std::uint32_t CFStringConvertNSStringEncodingToEncoding(unsigned long enc) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(unsigned long)>(::ftlc_objc::dlsym_default("CFStringConvertNSStringEncodingToEncoding"));
    return fn ? fn(enc) : 0;
}
inline void* CGWindowListCreateImage(CGRect bounds, std::uint32_t listOpt, std::uint32_t winID, std::uint32_t imgOpt) {
    static void* fn = ::ftlc_objc::dlsym_default("CGWindowListCreateImage");
    return fn ? ::ftlc_objc::c_call_ffi<void*>(fn, bounds, listOpt, winID, imgOpt) : nullptr;
}
inline CFDataRef SecCertificateCopySerialNumberData(SecCertificateRef cert, CFErrorRef* err) {
    static auto fn = reinterpret_cast<CFDataRef (*)(SecCertificateRef, CFErrorRef*)>(::ftlc_objc::dlsym_default("SecCertificateCopySerialNumberData"));
    return (fn && cert) ? fn(cert, err) : nullptr;
}
inline CFStringRef SCDynamicStoreCopyLocalHostName(SCDynamicStoreRef store) {
    static auto fn = reinterpret_cast<CFStringRef (*)(SCDynamicStoreRef)>(::ftlc_objc::dlsym_default("SCDynamicStoreCopyLocalHostName"));
    return fn ? fn(store) : nullptr;
}
inline OSStatus LSSetDefaultRoleHandlerForContentType(CFStringRef contentType, std::uint32_t roles, CFStringRef bundleId) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFStringRef, std::uint32_t, CFStringRef)>(::ftlc_objc::dlsym_default("LSSetDefaultRoleHandlerForContentType"));
    return fn ? fn(contentType, roles, bundleId) : -1;
}
inline OSStatus LSCanURLAcceptURL(CFURLRef itemURL, CFURLRef targetURL, std::uint32_t roles, std::uint32_t flags, Boolean* accepts) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFURLRef, CFURLRef, std::uint32_t, std::uint32_t, Boolean*)>(::ftlc_objc::dlsym_default("LSCanURLAcceptURL"));
    return fn ? fn(itemURL, targetURL, roles, flags, accepts) : -1;
}
inline void CTFontDrawGlyphs(CTFontRef f, const CGGlyph* glyphs, const CGPoint* pos, std::size_t count, CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CTFontRef, const CGGlyph*, const CGPoint*, std::size_t, CGContextRef)>(::ftlc_objc::dlsym_default("CTFontDrawGlyphs"));
    if (fn && f) fn(f, glyphs, pos, count, ctx);
}
template <typename _GA, typename _PA> requires (requires(const _GA& g) { g.items; } || requires(const _PA& p) { p.items; })
inline void CTFontDrawGlyphs(CTFontRef f, const _GA& glyphs, const _PA& pos, std::size_t count, CGContextRef ctx) {
    const CGGlyph* gp = nullptr;
    const CGPoint* pp = nullptr;
    if constexpr (requires { glyphs.items; }) {
        if constexpr (std::is_same_v<typename std::decay_t<_GA>::value_type, CGGlyph>) gp = glyphs.items.data();
    } else if constexpr (std::is_convertible_v<_GA, const CGGlyph*>) {
        gp = glyphs;
    }
    if constexpr (requires { pos.items; }) {
        if constexpr (std::is_same_v<typename std::decay_t<_PA>::value_type, CGPoint>) pp = pos.items.data();
    } else if constexpr (std::is_convertible_v<_PA, const CGPoint*>) {
        pp = pos;
    }
    if (gp && pp) CTFontDrawGlyphs(f, gp, pp, count, ctx);
}
inline void CTRunGetPositions(CTRunRef run, CFRange r, CGPoint* buf) {
    static void* fn = ::ftlc_objc::dlsym_default("CTRunGetPositions");
    if (fn && run) ::ftlc_objc::c_call_ffi<void>(fn, run, r, buf);
}
inline void CTRunGetGlyphs(CTRunRef run, CFRange r, CGGlyph* buf) {
    static void* fn = ::ftlc_objc::dlsym_default("CTRunGetGlyphs");
    if (fn && run) ::ftlc_objc::c_call_ffi<void>(fn, run, r, buf);
}
inline void CTRunGetAdvances(CTRunRef run, CFRange r, CGSize* buf) {
    static void* fn = ::ftlc_objc::dlsym_default("CTRunGetAdvances");
    if (fn && run) ::ftlc_objc::c_call_ffi<void>(fn, run, r, buf);
}
inline CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, std::uint32_t orient, const CGGlyph* glyphs, CGRect* rects, CFIndex cnt) {
    static void* fn = ::ftlc_objc::dlsym_default("CTFontGetBoundingRectsForGlyphs");
    return (fn && f) ? ::ftlc_objc::c_call_ffi<CGRect>(fn, f, orient, glyphs, rects, cnt) : CGRectZero;
}
template <typename _GA> requires requires(const _GA& g) { g.items; }
inline CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, std::uint32_t orient, const _GA& glyphs, CGRect* rects, CFIndex cnt) {
    return CTFontGetBoundingRectsForGlyphs(f, orient, glyphs.items.data(), rects, cnt);
}
template <typename _GA> requires requires(const _GA& g) { g.items; }
inline CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, std::uint32_t orient, const _GA& glyphs, std::nullopt_t, CFIndex cnt) {
    return CTFontGetBoundingRectsForGlyphs(f, orient, glyphs.items.data(), nullptr, cnt);
}
template <typename _O, typename _G, typename _R> requires (!std::is_same_v<std::decay_t<_O>, std::uint32_t> || std::is_same_v<std::decay_t<_R>, std::nullopt_t>)
inline CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, const _O&, const _G& glyphs, const _R& rects, CFIndex cnt) {
    const CGGlyph* gp = nullptr;
    if constexpr (requires { glyphs.items; }) gp = glyphs.items.data(); else gp = glyphs;
    CGRect* rp = nullptr;
    if constexpr (!std::is_same_v<std::decay_t<_R>, std::nullopt_t> && !std::is_integral_v<std::decay_t<_R>>) rp = rects;
    return CTFontGetBoundingRectsForGlyphs(f, 0U, gp, rp, cnt);
}
inline bool CGRectContainsRect(CGRect a, CGRect b) { return NSContainsRect(a, b); }
inline CGImageDestinationRef CGImageDestinationCreateWithURL(CFURLRef url, CFStringRef type, std::size_t count, CFDictionaryRef opts) {
    static auto fn = reinterpret_cast<CGImageDestinationRef (*)(CFURLRef, CFStringRef, std::size_t, CFDictionaryRef)>(::ftlc_objc::dlsym_default("CGImageDestinationCreateWithURL"));
    return fn ? fn(url, type, count, opts) : nullptr;
}
inline void CGImageDestinationAddImage(CGImageDestinationRef dst, CGImageRef img, CFDictionaryRef props) {
    static auto fn = reinterpret_cast<void (*)(CGImageDestinationRef, CGImageRef, CFDictionaryRef)>(::ftlc_objc::dlsym_default("CGImageDestinationAddImage"));
    if (fn && dst) fn(dst, img, props);
}
inline void CGImageDestinationAddImage(CGImageDestinationRef dst, CGImageRef img, std::nullopt_t) {
    CGImageDestinationAddImage(dst, img, static_cast<CFDictionaryRef>(nullptr));
}
inline std::uint32_t CGDisplaySerialNumber(CGDirectDisplayID d) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CGDisplaySerialNumber"));
    return fn ? fn(d) : 0;
}
inline CGDisplayModeRef CGDisplayCopyDisplayMode(CGDirectDisplayID d) {
    static auto fn = reinterpret_cast<CGDisplayModeRef (*)(CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CGDisplayCopyDisplayMode"));
    return fn ? fn(d) : nullptr;
}
inline CFUUIDRef CGDisplayCreateUUIDFromDisplayID(CGDirectDisplayID d) {
    static auto fn = reinterpret_cast<CFUUIDRef (*)(CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CGDisplayCreateUUIDFromDisplayID"));
    return fn ? fn(d) : nullptr;
}
inline CFStringRef CFUUIDCreateString(CFAllocatorRef a, CFUUIDRef u) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFAllocatorRef, CFUUIDRef)>(::ftlc_objc::dlsym_default("CFUUIDCreateString"));
    return fn ? fn(a, u) : nullptr;
}
inline CGDataProviderRef CGDataProviderCreateWithCFData(CFDataRef d) {
    static auto fn = reinterpret_cast<CGDataProviderRef (*)(CFDataRef)>(::ftlc_objc::dlsym_default("CGDataProviderCreateWithCFData"));
    return fn ? fn(d) : nullptr;
}
inline void CGContextShowGlyphsAtPositions(CGContextRef ctx, const CGGlyph* glyphs, const CGPoint* pos, std::size_t cnt) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, const CGGlyph*, const CGPoint*, std::size_t)>(::ftlc_objc::dlsym_default("CGContextShowGlyphsAtPositions"));
    if (fn && ctx) fn(ctx, glyphs, pos, cnt);
}
inline void CGContextSetTextDrawingMode(CGContextRef ctx, int mode) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, int)>(::ftlc_objc::dlsym_default("CGContextSetTextDrawingMode"));
    if (fn && ctx) fn(ctx, mode);
}
inline CGRect CGContextGetClipBoundingBox(CGContextRef ctx) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextGetClipBoundingBox");
    return (fn && ctx) ? ::ftlc_objc::c_call_ffi<CGRect>(fn, ctx) : CGRectZero;
}
inline void CGContextEOClip(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextEOClip"));
    if (fn && ctx) fn(ctx);
}
inline void CGContextConcatCTM(CGContextRef ctx, CGAffineTransform t) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextConcatCTM");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, t);
}
inline CGColorRef CGColorGetConstantColor(CFStringRef name) {
    static auto fn = reinterpret_cast<CGColorRef (*)(CFStringRef)>(::ftlc_objc::dlsym_default("CGColorGetConstantColor"));
    return fn ? fn(name) : nullptr;
}
inline CGAffineTransform CGAffineTransformMake(CGFloat a, CGFloat b, CGFloat c, CGFloat d, CGFloat tx, CGFloat ty) {
    return CGAffineTransform{a, b, c, d, tx, ty};
}
inline unsigned char* CC_SHA256(const void* data, CC_LONG len, unsigned char* md) {
    static auto fn = reinterpret_cast<unsigned char* (*)(const void*, CC_LONG, unsigned char*)>(::ftlc_objc::dlsym_default("CC_SHA256"));
    return fn ? fn(data, len, md) : md;
}
inline int CCKeyDerivationPBKDF(std::uint32_t alg, const char* pass, std::size_t passLen, const std::uint8_t* salt, std::size_t saltLen, std::uint32_t prf, unsigned int rounds, std::uint8_t* derived, std::size_t derivedLen) {
    static auto fn = reinterpret_cast<int (*)(std::uint32_t, const char*, std::size_t, const std::uint8_t*, std::size_t, std::uint32_t, unsigned int, std::uint8_t*, std::size_t)>(::ftlc_objc::dlsym_default("CCKeyDerivationPBKDF"));
    return fn ? fn(alg, pass, passLen, salt, saltLen, prf, rounds, derived, derivedLen) : -1;
}
template <typename _SC> requires __is_same(_SC, signed char)
inline int CCKeyDerivationPBKDF(std::uint32_t alg, const _SC* pass, std::size_t passLen, const std::uint8_t* salt, std::size_t saltLen, std::uint32_t prf, unsigned int rounds, std::uint8_t* derived, std::size_t derivedLen) {
    return CCKeyDerivationPBKDF(alg, reinterpret_cast<const char*>(pass), passLen, salt, saltLen, prf, rounds, derived, derivedLen);
}
inline unsigned int CCCalibratePBKDF(std::uint32_t alg, std::size_t passLen, std::size_t saltLen, std::uint32_t prf, std::size_t derivedLen, std::uint32_t msec) {
    static auto fn = reinterpret_cast<unsigned int (*)(std::uint32_t, std::size_t, std::size_t, std::uint32_t, std::size_t, std::uint32_t)>(::ftlc_objc::dlsym_default("CCCalibratePBKDF"));
    return fn ? fn(alg, passLen, saltLen, prf, derivedLen, msec) : 10000U;
}
struct AuthorizationRights { std::uint32_t count; AuthorizationItem* items; };
inline OSStatus AuthorizationCreate(const AuthorizationRights* rights, const void* env, std::uint32_t flags, AuthorizationRef* auth) {
    static auto fn = reinterpret_cast<OSStatus (*)(const AuthorizationRights*, const void*, std::uint32_t, AuthorizationRef*)>(::ftlc_objc::dlsym_default("AuthorizationCreate"));
    return fn ? fn(rights, env, flags, auth) : -1;
}
inline AXUIElementRef AXUIElementCreateApplication(int pid) {
    static auto fn = reinterpret_cast<AXUIElementRef (*)(int)>(::ftlc_objc::dlsym_default("AXUIElementCreateApplication"));
    return fn ? fn(pid) : nullptr;
}
inline long NSDecimalCompare(const NSDecimal* a, const NSDecimal* b) {
    static auto fn = reinterpret_cast<long (*)(const NSDecimal*, const NSDecimal*)>(::ftlc_objc::dlsym_default("NSDecimalCompare"));
    return fn ? fn(a, b) : 0;
}
inline void NSAccessibilityPostNotificationWithUserInfo(::ftlc_objc::id elem, ::ftlc_objc::id notif, ::ftlc_objc::id info) {
    static auto fn = reinterpret_cast<void (*)(::ftlc_objc::id, ::ftlc_objc::id, ::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSAccessibilityPostNotificationWithUserInfo"));
    if (fn) fn(elem, notif, info);
}
template <typename F = void*>
inline dispatch_io_t dispatch_io_create(unsigned long type, int fd, dispatch_queue_t q, F&&) {
    static auto fn = reinterpret_cast<dispatch_io_t (*)(unsigned long, int, dispatch_queue_t, void*)>(::ftlc_objc::dlsym_default("dispatch_io_create"));
    return fn ? fn(type, fd, q, nullptr) : nullptr;
}
inline void dispatch_io_close(dispatch_io_t ch, unsigned long flags) {
    static auto fn = reinterpret_cast<void (*)(dispatch_io_t, unsigned long)>(::ftlc_objc::dlsym_default("dispatch_io_close"));
    if (fn && ch) fn(ch, flags);
}
template <typename F = void*>
inline void dispatch_io_write(dispatch_io_t, long long, dispatch_data_t, dispatch_queue_t, F&&) {}

// Sweep 19 Apple SDK C extras
using CVOptionFlags = std::uint64_t;
struct CVSMPTETime {
    std::int16_t subframes, subframeDivisor;
    std::uint32_t counter, type, flags;
    std::int16_t hours, minutes, seconds, frames;
};
struct CVTimeStamp {
    std::uint32_t version;
    std::int32_t videoTimeScale;
    std::int64_t videoTime;
    std::uint64_t hostTime;
    double rateScalar;
    std::int64_t videoRefreshPeriod;
    CVSMPTETime smpteTime;
    std::uint64_t flags;
    std::uint64_t reserved;
};
struct EventTypeSpec { std::uint32_t eventClass; std::uint32_t eventKind; };
inline constexpr std::uint16_t kUCKeyActionDisplay = 3;
inline constexpr OSStatus errAuthorizationSuccess = 0;
inline constexpr std::uint32_t cmdKey = 0x0100;
inline constexpr std::uint32_t NX_SECONDARYFNMASK = 0x00800000U;
inline constexpr std::uint32_t kProcessTransformToUIElementApplication = 4;
inline constexpr std::int32_t kODMatchEqualTo = 0x2001;
inline constexpr std::uint32_t kCGEventKeyDown = 10;
inline constexpr std::uint64_t kCGEventFlagMaskHelp = 0x00400000ULL;
inline constexpr std::int32_t kCGDockWindowLevel = 20;
inline constexpr std::int32_t kCCSuccess = 0;
inline constexpr std::uint32_t kCCDecrypt = 1;
inline constexpr std::uint32_t kCCAlgorithmAES = 0;
inline constexpr OSType kAEReallyLogOut = 0x726C676FU;
inline constexpr unsigned long long NSActivityUserInitiatedAllowingIdleSystemSleep = (0x00FFFFFFULL | (1ULL << 20));
inline constexpr unsigned long DISPATCH_PROC_SIGNAL = 0x08000000UL;
#define kSecMatchLimit (__ftlc_cf_sym("kSecMatchLimit"))
#define kSecMatchLimitOne (__ftlc_cf_sym("kSecMatchLimitOne"))
#define kSecClassGenericPassword (__ftlc_cf_sym("kSecClassGenericPassword"))
#define kSecClassCertificate (__ftlc_cf_sym("kSecClassCertificate"))
#define kTISCategoryKeyboardInputSource (__ftlc_cf_sym("kTISCategoryKeyboardInputSource"))
#define kLSQuarantineTimeStampKey (__ftlc_cf_sym("kLSQuarantineTimeStampKey"))
#define kCTForegroundColorAttributeName (__ftlc_cf_sym("kCTForegroundColorAttributeName"))
#define kCGWindowIsOnscreen (__ftlc_cf_sym("kCGWindowIsOnscreen"))
#define kCGImagePropertyDPIHeight (__ftlc_cf_sym("kCGImagePropertyDPIHeight"))
#define kCFPreferencesCurrentApplication (__ftlc_cf_sym("kCFPreferencesCurrentApplication"))
#define kAXMenuBarAttribute (__ftlc_cf_sym("kAXMenuBarAttribute"))
#define NSAccessibilityTabGroupRole (::ftlc_objc::ns_string("AXTabGroup"))
inline bool CGImageDestinationFinalize(CGImageDestinationRef dst) {
    static auto fn = reinterpret_cast<bool (*)(CGImageDestinationRef)>(::ftlc_objc::dlsym_default("CGImageDestinationFinalize"));
    return (fn && dst) ? fn(dst) : false;
}
inline void CGContextSetTextMatrix(CGContextRef ctx, CGAffineTransform t) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextSetTextMatrix");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, t);
}
inline void CGContextClipToRects(CGContextRef ctx, const CGRect* rects, std::size_t count) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, const CGRect*, std::size_t)>(::ftlc_objc::dlsym_default("CGContextClipToRects"));
    if (fn && ctx) fn(ctx, rects, count);
}
inline void CGContextAddRect(CGContextRef ctx, CGRect r) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextAddRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, r);
}
inline bool CGPreflightListenEventAccess() {
    static auto fn = reinterpret_cast<bool (*)()>(::ftlc_objc::dlsym_default("CGPreflightListenEventAccess"));
    return fn ? fn() : false;
}
inline std::int64_t CGEventGetIntegerValueField(CGEventRef ev, std::uint32_t field) {
    static auto fn = reinterpret_cast<std::int64_t (*)(CGEventRef, std::uint32_t)>(::ftlc_objc::dlsym_default("CGEventGetIntegerValueField"));
    return (fn && ev) ? fn(ev, field) : 0;
}
inline void CGDisplayModeRelease(CGDisplayModeRef mode) {
    static auto fn = reinterpret_cast<void (*)(CGDisplayModeRef)>(::ftlc_objc::dlsym_default("CGDisplayModeRelease"));
    if (fn && mode) fn(mode);
}
inline double CGDisplayModeGetRefreshRate(CGDisplayModeRef mode) {
    static auto fn = reinterpret_cast<double (*)(CGDisplayModeRef)>(::ftlc_objc::dlsym_default("CGDisplayModeGetRefreshRate"));
    return (fn && mode) ? fn(mode) : 60.0;
}
inline const CFIndex* CTRunGetStringIndicesPtr(CTRunRef run) {
    static auto fn = reinterpret_cast<const CFIndex* (*)(CTRunRef)>(::ftlc_objc::dlsym_default("CTRunGetStringIndicesPtr"));
    return (fn && run) ? fn(run) : nullptr;
}
inline void CTRunGetStringIndices(CTRunRef run, CFRange r, CFIndex* buf) {
    static void* fn = ::ftlc_objc::dlsym_default("CTRunGetStringIndices");
    if (fn && run) ::ftlc_objc::c_call_ffi<void>(fn, run, r, buf);
}
inline std::uint32_t CTRunGetStatus(CTRunRef run) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CTRunRef)>(::ftlc_objc::dlsym_default("CTRunGetStatus"));
    return (fn && run) ? fn(run) : 0U;
}
inline CFRange CTRunGetStringRange(CTRunRef run) {
    static void* fn = ::ftlc_objc::dlsym_default("CTRunGetStringRange");
    return (fn && run) ? ::ftlc_objc::c_call_ffi<CFRange>(fn, run) : CFRange{0, 0};
}
inline void CFRunLoopRemoveSource(CFRunLoopRef rl, CFRunLoopSourceRef src, CFStringRef mode) {
    static auto fn = reinterpret_cast<void (*)(CFRunLoopRef, CFRunLoopSourceRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFRunLoopRemoveSource"));
    if (fn && rl) fn(rl, src, mode);
}
inline Boolean UAZoomEnabled() {
    static auto fn = reinterpret_cast<Boolean (*)()>(::ftlc_objc::dlsym_default("UAZoomEnabled"));
    return fn ? fn() : 0;
}
inline std::uint32_t GetCurrentKeyModifiers() {
    static auto fn = reinterpret_cast<std::uint32_t (*)()>(::ftlc_objc::dlsym_default("GetCurrentKeyModifiers"));
    return fn ? fn() : 0;
}
inline OSStatus SecTrustCopyAnchorCertificates(CFArrayRef* anchors) {
    static auto fn = reinterpret_cast<OSStatus (*)(CFArrayRef*)>(::ftlc_objc::dlsym_default("SecTrustCopyAnchorCertificates"));
    return fn ? fn(anchors) : -1;
}
inline CFDataRef SecCertificateCopyNormalizedSubjectSequence(SecCertificateRef cert) {
    static auto fn = reinterpret_cast<CFDataRef (*)(SecCertificateRef)>(::ftlc_objc::dlsym_default("SecCertificateCopyNormalizedSubjectSequence"));
    return (fn && cert) ? fn(cert) : nullptr;
}
inline OSStatus AuthorizationCopyRights(AuthorizationRef auth, const AuthorizationRights* rights, const void* env, std::uint32_t flags, AuthorizationRights** authorized) {
    static auto fn = reinterpret_cast<OSStatus (*)(AuthorizationRef, const AuthorizationRights*, const void*, std::uint32_t, AuthorizationRights**)>(::ftlc_objc::dlsym_default("AuthorizationCopyRights"));
    return fn ? fn(auth, rights, env, flags, authorized) : -1;
}
inline Boolean AXValueGetValue(CFTypeRef val, std::uint32_t type, void* ptr) {
    static auto fn = reinterpret_cast<Boolean (*)(CFTypeRef, std::uint32_t, void*)>(::ftlc_objc::dlsym_default("AXValueGetValue"));
    return (fn && val) ? fn(val, type, ptr) : 0;
}
template <typename _T>
requires (!std::is_pointer_v<std::decay_t<_T>>)
inline Boolean AXValueGetValue(CFTypeRef val, std::uint32_t type, _T& out) {
    return AXValueGetValue(val, type, static_cast<void*>(&out));
}
inline std::int32_t AXUIElementPerformAction(AXUIElementRef elem, CFStringRef action) {
    static auto fn = reinterpret_cast<std::int32_t (*)(AXUIElementRef, CFStringRef)>(::ftlc_objc::dlsym_default("AXUIElementPerformAction"));
    return (fn && elem) ? fn(elem, action) : -1;
}

// Sweep 20 Apple SDK C extras
using CGEventTapProxy = void*;
inline constexpr std::uint32_t controlKey = 0x1000;
inline constexpr std::uint32_t kCCOptionPKCS7Padding = 0x0001;
inline constexpr std::uint32_t kProcessTransformToForegroundApplication = 1;
inline constexpr std::uint32_t kEventClassKeyboard = 0x6B657962U;
inline constexpr OSType kCoreEventClass = 0x61657674U;
inline constexpr CVReturn kCVReturnSuccess = 0;
inline constexpr std::uint32_t kCGEventKeyUp = 11;
inline constexpr std::uint64_t kCGEventFlagMaskNumericPad = 0x00200000ULL;
inline constexpr OSStatus errAuthorizationCanceled = -60006;
#define CGEventMaskBit(eventType) ((CGEventMask)1ULL << (eventType))
#define kAXChildrenAttribute (__ftlc_cf_sym("kAXChildrenAttribute"))
#define kAXIdentifierAttribute (__ftlc_cf_sym("kAXIdentifierAttribute"))
#define kSecAttrSynchronizableAny (__ftlc_cf_sym("kSecAttrSynchronizableAny"))
#define kSecAttrSubject (__ftlc_cf_sym("kSecAttrSubject"))
#define kSecAttrService (__ftlc_cf_sym("kSecAttrService"))
#define kODAttributeTypeStandardOnly (::ftlc_objc::ns_string("dsAttributesStandardAll"))
#define kLSQuarantineTypeKey (__ftlc_cf_sym("kLSQuarantineTypeKey"))
#define kCGWindowNumber (__ftlc_cf_sym("kCGWindowNumber"))
#define kCGImagePropertyPNGDictionary (__ftlc_cf_sym("kCGImagePropertyPNGDictionary"))
#define kCGColorSpaceExtendedSRGB (__ftlc_cf_sym("kCGColorSpaceExtendedSRGB"))
#define kCGColorSpaceExtendedDisplayP3 (__ftlc_cf_sym("kCGColorSpaceExtendedDisplayP3"))
#define SUUpdaterWillRestartNotification (::ftlc_objc::ns_string("SUUpdaterWillRestartNotification"))
inline std::uint8_t LMGetKbdType() {
    static auto fn = reinterpret_cast<std::uint8_t (*)()>(::ftlc_objc::dlsym_default("LMGetKbdType"));
    return fn ? fn() : 40;
}
inline CFDataRef SecCertificateCopyNormalizedIssuerSequence(SecCertificateRef cert) {
    static auto fn = reinterpret_cast<CFDataRef (*)(SecCertificateRef)>(::ftlc_objc::dlsym_default("SecCertificateCopyNormalizedIssuerSequence"));
    return (fn && cert) ? fn(cert) : nullptr;
}
inline CVReturn CVDisplayLinkCreateWithActiveCGDisplays(CVDisplayLinkRef* link) {
    static auto fn = reinterpret_cast<CVReturn (*)(CVDisplayLinkRef*)>(::ftlc_objc::dlsym_default("CVDisplayLinkCreateWithActiveCGDisplays"));
    return fn ? fn(link) : -1;
}
template <typename _CB>
inline CVReturn CVDisplayLinkSetOutputCallback(CVDisplayLinkRef link, _CB cb, void* info) {
    using _Fn = CVReturn (*)(CVDisplayLinkRef, const CVTimeStamp*, const CVTimeStamp*, CVOptionFlags, CVOptionFlags*, void*);
    static auto fn = reinterpret_cast<CVReturn (*)(CVDisplayLinkRef, _Fn, void*)>(::ftlc_objc::dlsym_default("CVDisplayLinkSetOutputCallback"));
    return (fn && link) ? fn(link, reinterpret_cast<_Fn>(cb), info) : -1;
}
inline CFStringRef CTFontCopyFamilyName(CTFontRef f) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CTFontRef)>(::ftlc_objc::dlsym_default("CTFontCopyFamilyName"));
    return (fn && f) ? fn(f) : nullptr;
}
inline void CGEventKeyboardSetUnicodeString(CGEventRef ev, UniCharCount len, const UniChar* str) {
    static auto fn = reinterpret_cast<void (*)(CGEventRef, UniCharCount, const UniChar*)>(::ftlc_objc::dlsym_default("CGEventKeyboardSetUnicodeString"));
    if (fn && ev) fn(ev, len, str);
}
inline void CGContextSetFont(CGContextRef ctx, CGFontRef f) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFontRef)>(::ftlc_objc::dlsym_default("CGContextSetFont"));
    if (fn && ctx) fn(ctx, f);
}
inline void CGContextSetFontSize(CGContextRef ctx, CGFloat sz) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat)>(::ftlc_objc::dlsym_default("CGContextSetFontSize"));
    if (fn && ctx) fn(ctx, sz);
}
inline std::size_t CGBitmapContextGetWidth(CGContextRef ctx) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetWidth"));
    return (fn && ctx) ? fn(ctx) : 0;
}
inline CFIndex CFStringCompare(CFStringRef a, CFStringRef b, CFOptionFlags opts) {
    static auto fn = reinterpret_cast<CFIndex (*)(CFStringRef, CFStringRef, CFOptionFlags)>(::ftlc_objc::dlsym_default("CFStringCompare"));
    return (fn && a && b) ? fn(a, b, opts) : 0;
}
inline void CFPreferencesSetAppValue(CFStringRef key, CFPropertyListRef val, CFStringRef appId) {
    static auto fn = reinterpret_cast<void (*)(CFStringRef, CFPropertyListRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFPreferencesSetAppValue"));
    if (fn) fn(key, val, appId);
}
inline Boolean CFPreferencesAppSynchronize(CFStringRef appId) {
    static auto fn = reinterpret_cast<Boolean (*)(CFStringRef)>(::ftlc_objc::dlsym_default("CFPreferencesAppSynchronize"));
    return fn ? fn(appId) : 0;
}
inline CFPropertyListRef CFPreferencesCopyAppValue(CFStringRef key, CFStringRef appId) {
    static auto fn = reinterpret_cast<CFPropertyListRef (*)(CFStringRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFPreferencesCopyAppValue"));
    return fn ? fn(key, appId) : nullptr;
}
inline void CFMachPortInvalidate(CFMachPortRef port) {
    static auto fn = reinterpret_cast<void (*)(CFMachPortRef)>(::ftlc_objc::dlsym_default("CFMachPortInvalidate"));
    if (fn && port) fn(port);
}
inline OSStatus AuthorizationFree(AuthorizationRef auth, std::uint32_t flags) {
    static auto fn = reinterpret_cast<OSStatus (*)(AuthorizationRef, std::uint32_t)>(::ftlc_objc::dlsym_default("AuthorizationFree"));
    return fn ? fn(auth, flags) : 0;
}

// Sweep 21 Apple SDK C extras
inline constexpr std::uint32_t shiftKey = 0x0200;
inline constexpr std::uint32_t kUCKeyTranslateNoDeadKeysMask = 1;
inline constexpr unsigned long NSMapTableStrongMemory = 0;
inline constexpr OSType keyDirectObject = 0x2D2D2D2DU;
inline constexpr std::uint32_t kUAZoomFocusTypeInsertionPoint = 1;
inline constexpr std::uint32_t kEventHotKeyPressed = 5;
inline constexpr std::uint64_t kCGEventFlagMaskNonCoalesced = 0x00000100ULL;
inline constexpr OSType kAEQuitApplication = 0x71756974U;
#define kSecAttrAccount (__ftlc_cf_sym("kSecAttrAccount"))
#define kODAttributeTypeUserShell (::ftlc_objc::ns_string("dsAttrTypeStandard:UserShell"))
#define kLSQuarantineTypeOtherDownload (__ftlc_cf_sym("kLSQuarantineTypeOtherDownload"))
#define kCGWindowOwnerName (__ftlc_cf_sym("kCGWindowOwnerName"))
#define kCGImagePropertyPNGInterlaceType (__ftlc_cf_sym("kCGImagePropertyPNGInterlaceType"))
inline std::int32_t CCCrypt(std::uint32_t op, std::uint32_t alg, std::uint32_t opts, const void* key, std::size_t keyLen, const void* iv, const void* dataIn, std::size_t dataInLen, void* dataOut, std::size_t dataOutAvail, std::size_t* dataOutMoved) {
    static auto fn = reinterpret_cast<std::int32_t (*)(std::uint32_t, std::uint32_t, std::uint32_t, const void*, std::size_t, const void*, const void*, std::size_t, void*, std::size_t, std::size_t*)>(::ftlc_objc::dlsym_default("CCCrypt"));
    return fn ? fn(op, alg, opts, key, keyLen, iv, dataIn, dataInLen, dataOut, dataOutAvail, dataOutMoved) : -1;
}
inline OSStatus UCKeyTranslate(const UCKeyboardLayout* layout, std::uint16_t vk, std::uint16_t action, std::uint32_t modState, std::uint32_t kbdType, std::uint32_t opts, std::uint32_t* deadState, UniCharCount maxLen, UniCharCount* actualLen, UniChar* unicodeStr) {
    static auto fn = reinterpret_cast<OSStatus (*)(const UCKeyboardLayout*, std::uint16_t, std::uint16_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t*, UniCharCount, UniCharCount*, UniChar*)>(::ftlc_objc::dlsym_default("UCKeyTranslate"));
    return fn ? fn(layout, vk, action, modState, kbdType, opts, deadState, maxLen, actualLen, unicodeStr) : -1;
}
template <typename _L> requires __is_same(_L, long)
inline OSStatus UCKeyTranslate(const UCKeyboardLayout* layout, std::uint16_t vk, std::uint16_t action, std::uint32_t modState, std::uint32_t kbdType, std::uint32_t opts, std::uint32_t* deadState, _L maxLen, _L* actualLen, UniChar* unicodeStr) {
    UniCharCount alen = actualLen ? static_cast<UniCharCount>(*actualLen) : 0;
    OSStatus rc = UCKeyTranslate(layout, vk, action, modState, kbdType, opts, deadState, static_cast<UniCharCount>(maxLen), &alen, unicodeStr);
    if (actualLen) *actualLen = static_cast<long>(alen);
    return rc;
}
template <typename _Len, typename _Buf>
inline OSStatus UCKeyTranslate(const UCKeyboardLayout* layout, std::uint16_t vk, std::uint16_t action, std::uint32_t modState, std::uint32_t kbdType, std::uint32_t opts, std::uint32_t& deadState, UniCharCount maxLen, _Len& actualLen, _Buf& unicodeStr) {
    UniCharCount alen = static_cast<UniCharCount>(actualLen);
    UniChar* ptr = nullptr;
    if constexpr (requires { unicodeStr.items.data(); }) ptr = unicodeStr.items.data();
    else if constexpr (std::is_pointer_v<std::decay_t<_Buf>>) ptr = unicodeStr;
    OSStatus st = UCKeyTranslate(layout, vk, action, modState, kbdType, opts, &deadState, maxLen, &alen, ptr);
    actualLen = static_cast<_Len>(alen);
    return st;
}
inline OSStatus TransformProcessType(const ProcessSerialNumber* psn, std::uint32_t state) {
    static auto fn = reinterpret_cast<OSStatus (*)(const ProcessSerialNumber*, std::uint32_t)>(::ftlc_objc::dlsym_default("TransformProcessType"));
    return fn ? fn(psn, state) : -1;
}
inline CVReturn CVDisplayLinkSetCurrentCGDisplay(CVDisplayLinkRef link, CGDirectDisplayID displayID) {
    static auto fn = reinterpret_cast<CVReturn (*)(CVDisplayLinkRef, CGDirectDisplayID)>(::ftlc_objc::dlsym_default("CVDisplayLinkSetCurrentCGDisplay"));
    return (fn && link) ? fn(link, displayID) : -1;
}
inline CVReturn CVDisplayLinkStart(CVDisplayLinkRef link) {
    static auto fn = reinterpret_cast<CVReturn (*)(CVDisplayLinkRef)>(::ftlc_objc::dlsym_default("CVDisplayLinkStart"));
    return (fn && link) ? fn(link) : -1;
}
inline CVReturn CVDisplayLinkStop(CVDisplayLinkRef link) {
    static auto fn = reinterpret_cast<CVReturn (*)(CVDisplayLinkRef)>(::ftlc_objc::dlsym_default("CVDisplayLinkStop"));
    return (fn && link) ? fn(link) : -1;
}
inline void CVDisplayLinkRelease(CVDisplayLinkRef link) {
    static auto fn = reinterpret_cast<void (*)(CVDisplayLinkRef)>(::ftlc_objc::dlsym_default("CVDisplayLinkRelease"));
    if (fn && link) fn(link);
}
inline void CGEventTapEnable(CFMachPortRef tap, bool enable) {
    static auto fn = reinterpret_cast<void (*)(CFMachPortRef, bool)>(::ftlc_objc::dlsym_default("CGEventTapEnable"));
    if (fn && tap) fn(tap, enable);
}
inline CGEventSourceRef CGEventSourceCreate(std::int32_t stateID) {
    static auto fn = reinterpret_cast<CGEventSourceRef (*)(std::int32_t)>(::ftlc_objc::dlsym_default("CGEventSourceCreate"));
    return fn ? fn(stateID) : nullptr;
}
inline std::uint32_t CGEventGetType(CGEventRef ev) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CGEventRef)>(::ftlc_objc::dlsym_default("CGEventGetType"));
    return (fn && ev) ? fn(ev) : 0;
}
inline CGEventRef CGEventCreate(CGEventSourceRef src) {
    static auto fn = reinterpret_cast<CGEventRef (*)(CGEventSourceRef)>(::ftlc_objc::dlsym_default("CGEventCreate"));
    return fn ? fn(src) : nullptr;
}
inline const CGFloat* CGColorGetComponents(CGColorRef c) {
    static auto fn = reinterpret_cast<const CGFloat* (*)(CGColorRef)>(::ftlc_objc::dlsym_default("CGColorGetComponents"));
    return (fn && c) ? fn(c) : nullptr;
}
inline CGColorSpaceRef CGColorGetColorSpace(CGColorRef c) {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)(CGColorRef)>(::ftlc_objc::dlsym_default("CGColorGetColorSpace"));
    return (fn && c) ? fn(c) : nullptr;
}
inline std::int32_t AXUIElementGetAttributeValueCount(AXUIElementRef elem, CFStringRef attr, CFIndex* count) {
    static auto fn = reinterpret_cast<std::int32_t (*)(AXUIElementRef, CFStringRef, CFIndex*)>(::ftlc_objc::dlsym_default("AXUIElementGetAttributeValueCount"));
    return (fn && elem) ? fn(elem, attr, count) : -1;
}
inline std::int32_t AXUIElementCopyAttributeValues(AXUIElementRef elem, CFStringRef attr, CFIndex idx, CFIndex maxVals, CFArrayRef* vals) {
    static auto fn = reinterpret_cast<std::int32_t (*)(AXUIElementRef, CFStringRef, CFIndex, CFIndex, CFArrayRef*)>(::ftlc_objc::dlsym_default("AXUIElementCopyAttributeValues"));
    return (fn && elem) ? fn(elem, attr, idx, maxVals, vals) : -1;
}

// Sweep 22 Apple SDK C extras
inline constexpr OSType keySenderPIDAttr = 0x73706964U;
#define kSecAttrAccessGroup (__ftlc_cf_sym("kSecAttrAccessGroup"))
#define kCGWindowLayer (__ftlc_cf_sym("kCGWindowLayer"))
inline void* GetEventDispatcherTarget() {
    static auto fn = reinterpret_cast<void* (*)()>(::ftlc_objc::dlsym_default("GetEventDispatcherTarget"));
    return fn ? fn() : nullptr;
}
inline OSStatus UnregisterEventHotKey(EventHotKeyRef hk) {
    static auto fn = reinterpret_cast<OSStatus (*)(EventHotKeyRef)>(::ftlc_objc::dlsym_default("UnregisterEventHotKey"));
    return fn ? fn(hk) : 0;
}
inline OSStatus UAZoomChangeFocus(const CGRect* inHighlightRect, const CGRect* inFocusRect, std::uint32_t inType) {
    static auto fn = reinterpret_cast<OSStatus (*)(const CGRect*, const CGRect*, std::uint32_t)>(::ftlc_objc::dlsym_default("UAZoomChangeFocus"));
    return fn ? fn(inHighlightRect, inFocusRect, inType) : 0;
}
inline std::uint32_t CTFontGetSymbolicTraits(CTFontRef f) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CTFontRef)>(::ftlc_objc::dlsym_default("CTFontGetSymbolicTraits"));
    return (fn && f) ? fn(f) : 0;
}
inline CFDictionaryRef CGSessionCopyCurrentDictionary() {
    static auto fn = reinterpret_cast<CFDictionaryRef (*)()>(::ftlc_objc::dlsym_default("CGSessionCopyCurrentDictionary"));
    return fn ? fn() : nullptr;
}
inline void CGEventSetType(CGEventRef ev, std::uint32_t type) {
    static auto fn = reinterpret_cast<void (*)(CGEventRef, std::uint32_t)>(::ftlc_objc::dlsym_default("CGEventSetType"));
    if (fn && ev) fn(ev, type);
}
inline CGFloat CGColorGetAlpha(CGColorRef c) {
    static auto fn = reinterpret_cast<CGFloat (*)(CGColorRef)>(::ftlc_objc::dlsym_default("CGColorGetAlpha"));
    return (fn && c) ? fn(c) : 1.0;
}

// Sweep 23 Apple SDK C extras
inline constexpr OSType keyOriginalAddressAttr = 0x6F726164U;
#define kSecAttrSynchronizable (__ftlc_cf_sym("kSecAttrSynchronizable"))
#define kCGSessionOnConsoleKey (__ftlc_cf_sym("kCGSessionOnConsoleKey"))
using CGEventTapCallBack = CGEventRef (*)(CGEventTapProxy, std::uint32_t, CGEventRef, void*);
inline OSStatus RegisterEventHotKey(std::uint32_t code, std::uint32_t mods, EventHotKeyID id, void* target, std::uint32_t opts, EventHotKeyRef* outRef) {
    static void* fn = ::ftlc_objc::dlsym_default("RegisterEventHotKey");
    return fn ? ::ftlc_objc::c_call_ffi<OSStatus>(fn, code, mods, id, target, opts, outRef) : -1;
}

// Sweep 24 Apple SDK C extras & NSValue boxing overloads
inline constexpr OSType typeKernelProcessID = 0x6B706964U;
inline constexpr int kStylisticAlternativesType = 35;
enum { ok = 1 };
using EventHandlerCallRef = void*;
using EventRef = void*;
inline void CGColorRelease(CGColorRef c) {
    static auto fn = reinterpret_cast<void (*)(CGColorRef)>(::ftlc_objc::dlsym_default("CGColorRelease"));
    if (fn && c) fn(c);
}
inline CFRunLoopSourceRef CFMachPortCreateRunLoopSource(CFAllocatorRef alloc, CFMachPortRef port, CFIndex order) {
    static auto fn = reinterpret_cast<CFRunLoopSourceRef (*)(CFAllocatorRef, CFMachPortRef, CFIndex)>(::ftlc_objc::dlsym_default("CFMachPortCreateRunLoopSource"));
    return fn ? fn(alloc, port, order) : nullptr;
}
inline CFMachPortRef CGEventTapCreate(std::uint32_t tap, std::uint32_t place, std::uint32_t opts, std::uint64_t eventsOfInterest, CGEventTapCallBack cb, void* userInfo) {
    static auto fn = reinterpret_cast<CFMachPortRef (*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t, CGEventTapCallBack, void*)>(::ftlc_objc::dlsym_default("CGEventTapCreate"));
    return fn ? fn(tap, place, opts, eventsOfInterest, cb, userInfo) : nullptr;
}
#define kIOPMACPowerKey "AC Power"
inline CFStringRef IOPSGetProvidingPowerSourceType(CFTypeRef snapshot) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("IOPSGetProvidingPowerSourceType"));
    return fn ? fn(snapshot) : nullptr;
}
// CoreServices Text Encoding Converter (Carbon TEC)
using TextEncoding = std::uint32_t;
using TextEncodingBase = std::uint32_t;
using TextEncodingVariant = std::uint32_t;
using TextEncodingFormat = std::uint32_t;
using TECObjectRef = void*;
using ByteCount = unsigned long;
using ConstTextPtr = const unsigned char*;
using TextPtr = unsigned char*;
inline constexpr TextEncodingBase kTextEncodingUnicodeDefault = 0x0100;
inline constexpr TextEncodingVariant kTextEncodingDefaultVariant = 0;
inline constexpr TextEncodingVariant kUnicodeHFSPlusDecompVariant = 8;
inline constexpr TextEncodingVariant kUnicodeHFSPlusCompVariant = 9;
inline constexpr TextEncodingFormat kTextEncodingDefaultFormat = 0;
inline constexpr TextEncodingFormat kUnicode16BitFormat = 0;
inline constexpr OSStatus kTECOutputBufferFullStatus = -8785;
inline constexpr OSStatus kTECPartialCharErr = -8756;
inline TextEncoding CreateTextEncoding(TextEncodingBase base, TextEncodingVariant var, TextEncodingFormat fmt) {
    static auto fn = reinterpret_cast<TextEncoding (*)(TextEncodingBase, TextEncodingVariant, TextEncodingFormat)>(::ftlc_objc::dlsym_default("CreateTextEncoding"));
    return fn ? fn(base, var, fmt) : ((fmt << 26) | (var << 16) | base);
}
inline OSStatus TECCreateConverter(TECObjectRef* conv, TextEncoding inputEnc, TextEncoding outputEnc) {
    static auto fn = reinterpret_cast<OSStatus (*)(TECObjectRef*, TextEncoding, TextEncoding)>(::ftlc_objc::dlsym_default("TECCreateConverter"));
    return fn ? fn(conv, inputEnc, outputEnc) : -1;
}
inline OSStatus TECConvertText(TECObjectRef conv, ConstTextPtr inBuf, ByteCount inLen, ByteCount* actualIn, TextPtr outBuf, ByteCount outLen, ByteCount* actualOut) {
    static auto fn = reinterpret_cast<OSStatus (*)(TECObjectRef, ConstTextPtr, ByteCount, ByteCount*, TextPtr, ByteCount, ByteCount*)>(::ftlc_objc::dlsym_default("TECConvertText"));
    return fn ? fn(conv, inBuf, inLen, actualIn, outBuf, outLen, actualOut) : -1;
}
inline OSStatus TECDisposeConverter(TECObjectRef conv) {
    static auto fn = reinterpret_cast<OSStatus (*)(TECObjectRef)>(::ftlc_objc::dlsym_default("TECDisposeConverter"));
    return fn ? fn(conv) : 0;
}
inline ::ftlc_objc::id MTLCreateSystemDefaultDevice() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("MTLCreateSystemDefaultDevice"));
    return fn ? fn() : nullptr;
}
inline ::ftlc_objc::id MTLCopyAllDevices() {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)()>(::ftlc_objc::dlsym_default("MTLCopyAllDevices"));
    return fn ? fn() : nullptr;
}
// Sweep 25 Apple SDK C extras (Carbon Events, IOKit Power, CoreFoundation, CoreGraphics, Foundation HFS)
inline constexpr OSType kEventParamDirectObject = 0x2D2D2D2DU;
inline constexpr OSType typeEventHotKeyID = 0x686B6964U;
inline constexpr OSStatus eventNotHandledErr = -9874;
using EventHandlerProcPtr = OSStatus (*)(EventHandlerCallRef, EventRef, void*);
using EventHandlerUPP = EventHandlerProcPtr;
inline OSStatus InstallEventHandler(void* target, EventHandlerUPP handler, std::uint32_t numTypes, const EventTypeSpec* list, void* userData, EventHandlerRef* outRef) {
    static auto fn = reinterpret_cast<OSStatus (*)(void*, EventHandlerUPP, std::uint32_t, const EventTypeSpec*, void*, EventHandlerRef*)>(::ftlc_objc::dlsym_default("InstallEventHandler"));
    return fn ? fn(target, handler, numTypes, list, userData, outRef) : -1;
}
inline OSStatus GetEventParameter(EventRef ev, OSType name, OSType desiredType, OSType* actualType, std::size_t bufSize, std::size_t* actualSize, void* outData) {
    static auto fn = reinterpret_cast<OSStatus (*)(EventRef, OSType, OSType, OSType*, std::size_t, std::size_t*, void*)>(::ftlc_objc::dlsym_default("GetEventParameter"));
    return fn ? fn(ev, name, desiredType, actualType, bufSize, actualSize, outData) : -1;
}
inline CFRunLoopSourceRef IOPSCreateLimitedPowerNotification(void (*cb)(void*), void* ctx) {
    static auto fn = reinterpret_cast<CFRunLoopSourceRef (*)(void (*)(void*), void*)>(::ftlc_objc::dlsym_default("IOPSCreateLimitedPowerNotification"));
    return fn ? fn(cb, ctx) : nullptr;
}
inline void CFRunLoopAddSource(CFRunLoopRef rl, CFRunLoopSourceRef src, CFStringRef mode) {
    static auto fn = reinterpret_cast<void (*)(CFRunLoopRef, CFRunLoopSourceRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFRunLoopAddSource"));
    if (fn && rl && src) fn(rl, src, mode);
}
#define NSProcessInfoPowerStateDidChangeNotification (__ftlc_cf_sym("NSProcessInfoPowerStateDidChangeNotification"))
inline ::ftlc_objc::id NSFileTypeForHFSTypeCode(OSType code) {
    static auto fn = reinterpret_cast<::ftlc_objc::id (*)(OSType)>(::ftlc_objc::dlsym_default("NSFileTypeForHFSTypeCode"));
    return fn ? fn(code) : nullptr;
}
inline OSType NSHFSTypeCodeFromFileType(::ftlc_objc::id fileType) {
    static auto fn = reinterpret_cast<OSType (*)(::ftlc_objc::id)>(::ftlc_objc::dlsym_default("NSHFSTypeCodeFromFileType"));
    return fn ? fn(fileType) : 0;
}
inline int CGFontGetUnitsPerEm(CGFontRef f) {
    static auto fn = reinterpret_cast<int (*)(CGFontRef)>(::ftlc_objc::dlsym_default("CGFontGetUnitsPerEm"));
    return (fn && f) ? fn(f) : 1000;
}
inline CGColorRef CGColorCreate(CGColorSpaceRef cs, const CGFloat* components) {
    static auto fn = reinterpret_cast<CGColorRef (*)(CGColorSpaceRef, const CGFloat*)>(::ftlc_objc::dlsym_default("CGColorCreate"));
    return fn ? fn(cs, components) : nullptr;
}
inline CGColorRef CGColorCreateCopyWithAlpha(CGColorRef color, CGFloat alpha) {
    static auto fn = reinterpret_cast<CGColorRef (*)(CGColorRef, CGFloat)>(::ftlc_objc::dlsym_default("CGColorCreateCopyWithAlpha"));
    return (fn && color) ? fn(color, alpha) : nullptr;
}
inline void CFDictionaryGetKeysAndValues(CFDictionaryRef d, const void** keys, const void** values) {
    static auto fn = reinterpret_cast<void (*)(CFDictionaryRef, const void**, const void**)>(::ftlc_objc::dlsym_default("CFDictionaryGetKeysAndValues"));
    if (fn && d) fn(d, keys, values);
}
// Sweep 26 Apple SDK C extras (IOKit Power Sources, CoreGraphics, Carbon TEC)
inline constexpr TextEncodingFormat kUnicodeUTF16Format = 0;
inline CFTypeRef IOPSCopyPowerSourcesInfo() {
    static auto fn = reinterpret_cast<CFTypeRef (*)()>(::ftlc_objc::dlsym_default("IOPSCopyPowerSourcesInfo"));
    return fn ? fn() : nullptr;
}
inline CFArrayRef IOPSCopyPowerSourcesList(CFTypeRef blob) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("IOPSCopyPowerSourcesList"));
    return fn ? fn(blob) : nullptr;
}
inline CFDictionaryRef IOPSGetPowerSourceDescription(CFTypeRef blob, CFTypeRef ps) {
    static auto fn = reinterpret_cast<CFDictionaryRef (*)(CFTypeRef, CFTypeRef)>(::ftlc_objc::dlsym_default("IOPSGetPowerSourceDescription"));
    return fn ? fn(blob, ps) : nullptr;
}
inline CGImageRef CGImageRetain(CGImageRef image) {
    static auto fn = reinterpret_cast<CGImageRef (*)(CGImageRef)>(::ftlc_objc::dlsym_default("CGImageRetain"));
    return (fn && image) ? fn(image) : image;
}
inline void CGContextClipToMask(CGContextRef ctx, CGRect rect, CGImageRef mask) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextClipToMask");
    if (fn && ctx && mask) ::ftlc_objc::c_call_ffi<void>(fn, ctx, rect, mask);
}
inline std::size_t CGColorGetNumberOfComponents(CGColorRef color) {
    static auto fn = reinterpret_cast<std::size_t (*)(CGColorRef)>(::ftlc_objc::dlsym_default("CGColorGetNumberOfComponents"));
    return (fn && color) ? fn(color) : 0;
}
inline void CGContextSetAlpha(CGContextRef ctx, CGFloat alpha) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef, CGFloat)>(::ftlc_objc::dlsym_default("CGContextSetAlpha"));
    if (fn && ctx) fn(ctx, alpha);
}
using CFMutableAttributedStringRef = void*;
inline constexpr NSInteger NSUnderlinePatternSolid = 0x0000;
inline constexpr NSInteger NSUnderlinePatternDot = 0x0100;
inline constexpr NSInteger NSUnderlinePatternDash = 0x0200;
inline constexpr NSInteger NSUnderlinePatternDashDot = 0x0300;
inline constexpr NSInteger NSUnderlinePatternDashDotDot = 0x0400;
// Sweep 27 Apple SDK C extras (CoreFoundation, CoreText, CoreGraphics, IOKit Power, Foundation)
struct CFArrayCallBacks {
    CFIndex version;
    const void* (*retain)(CFAllocatorRef, const void*);
    void (*release)(CFAllocatorRef, const void*);
    CFStringRef (*copyDescription)(const void*);
    Boolean (*equal)(const void*, const void*);
};
inline CFStringRef CFCopyDescription(CFTypeRef cf) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFTypeRef)>(::ftlc_objc::dlsym_default("CFCopyDescription"));
    return (fn && cf) ? fn(cf) : nullptr;
}
inline Boolean CFNumberGetValue(CFNumberRef num, CFIndex theType, void* valuePtr) {
    static auto fn = reinterpret_cast<Boolean (*)(CFNumberRef, CFIndex, void*)>(::ftlc_objc::dlsym_default("CFNumberGetValue"));
    return (fn && num) ? fn(num, theType, valuePtr) : 0;
}
#define kIOPSTypeKey "Type"
#define kIOPSInternalBatteryType "InternalBattery"
#define kIOPSUPSType "UPS"
#define kIOPSCurrentCapacityKey "Current Capacity"
#define kIOPSIsChargingKey "Is Charging"
#define kIOPSTimeToFullChargeKey "Time to Full Charge"
#define kIOPSTimeToEmptyKey "Time to Empty"
#define kIOPSPowerSourceStateKey "Power Source State"
inline void* NSZoneFromPointer(const void*) { return nullptr; }
using CTFrameRef = void*;
inline CTFramesetterRef CTFramesetterCreateWithAttributedString(CFAttributedStringRef s) {
    static auto fn = reinterpret_cast<CTFramesetterRef (*)(CFAttributedStringRef)>(::ftlc_objc::dlsym_default("CTFramesetterCreateWithAttributedString"));
    return (fn && s) ? fn(s) : nullptr;
}
template <typename _A = CFDictionaryRef, typename _R = CFRange*>
inline CGSize CTFramesetterSuggestFrameSizeWithConstraints(CTFramesetterRef fs, CFRange range, _A attrs, CGSize constraints, _R fitRange) {
    static void* fn = ::ftlc_objc::dlsym_default("CTFramesetterSuggestFrameSizeWithConstraints");
    CFDictionaryRef ap = nullptr;
    CFRange* rp = nullptr;
    if constexpr (std::is_convertible_v<_A, CFDictionaryRef>) ap = attrs;
    if constexpr (std::is_convertible_v<_R, CFRange*>) rp = fitRange;
    return (fn && fs) ? ::ftlc_objc::c_call_ffi<CGSize>(fn, fs, range, ap, constraints, rp) : CGSize{0, 0};
}
template <typename _A = CFDictionaryRef>
inline CTFrameRef CTFramesetterCreateFrame(CTFramesetterRef fs, CFRange range, CGPathRef path, _A attrs) {
    static void* fn = ::ftlc_objc::dlsym_default("CTFramesetterCreateFrame");
    CFDictionaryRef ap = nullptr;
    if constexpr (std::is_convertible_v<_A, CFDictionaryRef>) ap = attrs;
    return (fn && fs) ? ::ftlc_objc::c_call_ffi<CTFrameRef>(fn, fs, range, path, ap) : nullptr;
}
inline void CTFrameDraw(CTFrameRef frame, CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CTFrameRef, CGContextRef)>(::ftlc_objc::dlsym_default("CTFrameDraw"));
    if (fn && frame && ctx) fn(frame, ctx);
}
inline CGRect CGRectApplyAffineTransform(CGRect r, CGAffineTransform t) {
    static void* fn = ::ftlc_objc::dlsym_default("CGRectApplyAffineTransform");
    return fn ? ::ftlc_objc::c_call_ffi<CGRect>(fn, r, t) : r;
}
inline int CGColorSpaceGetModel(CGColorSpaceRef cs) {
    static auto fn = reinterpret_cast<int (*)(CGColorSpaceRef)>(::ftlc_objc::dlsym_default("CGColorSpaceGetModel"));
    return (fn && cs) ? fn(cs) : -1;
}
inline void CGContextBeginTransparencyLayerWithRect(CGContextRef ctx, CGRect rect, CFDictionaryRef aux) {
    static void* fn = ::ftlc_objc::dlsym_default("CGContextBeginTransparencyLayerWithRect");
    if (fn && ctx) ::ftlc_objc::c_call_ffi<void>(fn, ctx, rect, aux);
}
inline void CGContextEndTransparencyLayer(CGContextRef ctx) {
    static auto fn = reinterpret_cast<void (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGContextEndTransparencyLayer"));
    if (fn && ctx) fn(ctx);
}
inline CGColorSpaceRef CGBitmapContextGetColorSpace(CGContextRef ctx) {
    static auto fn = reinterpret_cast<CGColorSpaceRef (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetColorSpace"));
    return (fn && ctx) ? fn(ctx) : nullptr;
}
inline CFStringRef CFStringCreateWithSubstring(CFAllocatorRef alloc, CFStringRef str, CFRange range) {
    static void* fn = ::ftlc_objc::dlsym_default("CFStringCreateWithSubstring");
    return (fn && str) ? ::ftlc_objc::c_call_ffi<CFStringRef>(fn, alloc, str, range) : nullptr;
}
inline CFStringRef CFStringCreateCopy(CFAllocatorRef alloc, CFStringRef str) {
    static auto fn = reinterpret_cast<CFStringRef (*)(CFAllocatorRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFStringCreateCopy"));
    return (fn && str) ? fn(alloc, str) : nullptr;
}
inline CFArrayRef CFArrayCreate(CFAllocatorRef alloc, const void** values, CFIndex numValues, const CFArrayCallBacks* cbs) {
    static auto fn = reinterpret_cast<CFArrayRef (*)(CFAllocatorRef, const void**, CFIndex, const CFArrayCallBacks*)>(::ftlc_objc::dlsym_default("CFArrayCreate"));
    return fn ? fn(alloc, values, numValues, cbs) : nullptr;
}
inline CFMutableArrayRef CFArrayCreateMutable(CFAllocatorRef alloc, CFIndex capacity, const CFArrayCallBacks* cbs) {
    static auto fn = reinterpret_cast<CFMutableArrayRef (*)(CFAllocatorRef, CFIndex, const CFArrayCallBacks*)>(::ftlc_objc::dlsym_default("CFArrayCreateMutable"));
    return fn ? fn(alloc, capacity, cbs) : nullptr;
}
inline void CFArrayAppendValue(CFMutableArrayRef arr, const void* value) {
    static auto fn = reinterpret_cast<void (*)(CFMutableArrayRef, const void*)>(::ftlc_objc::dlsym_default("CFArrayAppendValue"));
    if (fn && arr) fn(arr, value);
}
inline void CFArrayRemoveValueAtIndex(CFMutableArrayRef arr, CFIndex idx) {
    static auto fn = reinterpret_cast<void (*)(CFMutableArrayRef, CFIndex)>(::ftlc_objc::dlsym_default("CFArrayRemoveValueAtIndex"));
    if (fn && arr) fn(arr, idx);
}
inline void CFArrayRemoveAllValues(CFMutableArrayRef arr) {
    static auto fn = reinterpret_cast<void (*)(CFMutableArrayRef)>(::ftlc_objc::dlsym_default("CFArrayRemoveAllValues"));
    if (fn && arr) fn(arr);
}
inline void CFArrayReplaceValues(CFMutableArrayRef arr, CFRange range, const void** newValues, CFIndex newCount) {
    static void* fn = ::ftlc_objc::dlsym_default("CFArrayReplaceValues");
    if (fn && arr) ::ftlc_objc::c_call_ffi<void>(fn, arr, range, newValues, newCount);
}
inline CFMutableStringRef CFStringCreateMutableWithExternalCharactersNoCopy(CFAllocatorRef alloc, UniChar* chars, CFIndex numChars, CFIndex capacity, CFAllocatorRef externalCharactersAllocator) {
    static auto fn = reinterpret_cast<CFMutableStringRef (*)(CFAllocatorRef, UniChar*, CFIndex, CFIndex, CFAllocatorRef)>(::ftlc_objc::dlsym_default("CFStringCreateMutableWithExternalCharactersNoCopy"));
    return fn ? fn(alloc, chars, numChars, capacity, externalCharactersAllocator) : nullptr;
}
inline void CFStringSetExternalCharactersNoCopy(CFMutableStringRef str, UniChar* chars, CFIndex length, CFIndex capacity) {
    static auto fn = reinterpret_cast<void (*)(CFMutableStringRef, UniChar*, CFIndex, CFIndex)>(::ftlc_objc::dlsym_default("CFStringSetExternalCharactersNoCopy"));
    if (fn && str) fn(str, chars, length, capacity);
}
inline void CFStringAppendCharacters(CFMutableStringRef str, const UniChar* chars, CFIndex numChars) {
    static auto fn = reinterpret_cast<void (*)(CFMutableStringRef, const UniChar*, CFIndex)>(::ftlc_objc::dlsym_default("CFStringAppendCharacters"));
    if (fn && str) fn(str, chars, numChars);
}
inline void CFStringAppend(CFMutableStringRef str, CFStringRef appended) {
    static auto fn = reinterpret_cast<void (*)(CFMutableStringRef, CFStringRef)>(::ftlc_objc::dlsym_default("CFStringAppend"));
    if (fn && str) fn(str, appended);
}
inline CFAllocatorRef _ftlc_kCFAllocatorNull() {
    static const auto* p = reinterpret_cast<const CFAllocatorRef*>(::ftlc_objc::dlsym_default("kCFAllocatorNull"));
    return p ? *p : nullptr;
}
#ifndef kCFAllocatorNull
#define kCFAllocatorNull (_ftlc_kCFAllocatorNull())
#endif
// QuickDraw StyleItem enum constant imported transitively by <Cocoa/Cocoa.h> -> <ApplicationServices/QD/QuickdrawTypes.h>
enum { extend = 0x40 };
inline CFDictionaryRef CFDictionaryCreate(CFAllocatorRef alloc, const void** keys, const void** values, CFIndex numValues, const CFDictionaryKeyCallBacks* kcb, const CFDictionaryValueCallBacks* vcb) {
    static auto fn = reinterpret_cast<CFDictionaryRef (*)(CFAllocatorRef, const void**, const void**, CFIndex, const CFDictionaryKeyCallBacks*, const CFDictionaryValueCallBacks*)>(::ftlc_objc::dlsym_default("CFDictionaryCreate"));
    return fn ? fn(alloc, keys, values, numValues, kcb, vcb) : nullptr;
}
inline constexpr std::uint32_t kCGImageByteOrder32Host = (2U << 12);
inline std::uint32_t CGBitmapContextGetBitmapInfo(CGContextRef ctx) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(CGContextRef)>(::ftlc_objc::dlsym_default("CGBitmapContextGetBitmapInfo"));
    return (fn && ctx) ? fn(ctx) : 0;
}
namespace ftlc_objc {
extern "C++" {
inline id ns_number(CGSize v) {
    static Class cls = get_class("NSValue");
    static SEL s_fn = sel("valueWithSize:");
    return msg_send<id>(cls, s_fn, v);
}
inline id ns_number(CGRect v) {
    static Class cls = get_class("NSValue");
    static SEL s_fn = sel("valueWithRect:");
    return msg_send<id>(cls, s_fn, v);
}
inline id ns_number(CGPoint v) {
    static Class cls = get_class("NSValue");
    static SEL s_fn = sel("valueWithPoint:");
    return msg_send<id>(cls, s_fn, v);
}
}
inline id ns_number(NSRange v) {
    static Class cls = get_class("NSValue");
    static SEL s_fn = sel("valueWithRange:");
    return msg_send<id>(cls, s_fn, v);
}
}  // namespace ftlc_objc

inline const CFStringRef kCGWindowOwnerPID = nullptr;
using OptionBits = std::uint32_t;

inline std::int64_t vImageBoxConvolve_ARGB8888(const void*, const void*, void*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, const void*, std::uint32_t) { return 0; }
template <typename _VB1, typename _VB2>
inline std::int64_t vImageBoxConvolve_ARGB8888(const _VB1&, const _VB2&, void*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, const void*, std::uint32_t) { return 0; }
using vDSP_Length = std::uint64_t;
inline constexpr std::uint32_t kAudioFormatFlagsNativeEndian = 0;
template <typename _A = CGFloat*, typename _D = CGFloat*, typename _L = CGFloat*>
inline double CTLineGetTypographicBounds(const void* line, _A ascent, _D descent, _L leading) {
    static auto fn = reinterpret_cast<double (*)(const void*, CGFloat*, CGFloat*, CGFloat*)>(::ftlc_objc::dlsym_default("CTLineGetTypographicBounds"));
    CGFloat* ap = nullptr; CGFloat* dp = nullptr; CGFloat* lp = nullptr;
    if constexpr (std::is_convertible_v<_A, CGFloat*>) ap = ascent;
    if constexpr (std::is_convertible_v<_D, CGFloat*>) dp = descent;
    if constexpr (std::is_convertible_v<_L, CGFloat*>) lp = leading;
    return (fn && line) ? fn(line, ap, dp, lp) : 0.0;
}
#include <sys/utsname.h>
template <typename _A = CFAllocatorRef, typename _E = CFDictionaryRef, typename _O = void**>
inline std::int32_t CMVideoFormatDescriptionCreate(_A, std::uint32_t, std::int32_t, std::int32_t, _E, _O) { return 0; }
template <typename _A = CFAllocatorRef, typename _I = void*, typename _O = void**>
inline std::int32_t CMVideoFormatDescriptionCreateForImageBuffer(_A, _I, _O) { return 0; }
inline CMVideoDimensions CMVideoFormatDescriptionGetDimensions(const void*) { return {0, 0}; }
template <typename... _A> inline std::int32_t CMSampleBufferCreateReadyWithImageBuffer(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CMSampleBufferCreateForImageBuffer(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CVPixelBufferCreateWithBytes(_A&&...) { return 0; }
#ifndef kCGColorSpaceDisplayP3
#define kCGColorSpaceDisplayP3 (::ftlc_objc::ns_string("kCGColorSpaceDisplayP3"))
#endif
inline void* CMSampleBufferGetImageBuffer(const void*) { return nullptr; }
inline void* CTTypesetterCreateWithAttributedString(const void*) { return nullptr; }
inline void* CTTypesetterCreateLine(const void*, CFRange) { return nullptr; }
inline void* CTTypesetterCreateLineWithOffset(const void*, CFRange, double) { return nullptr; }
template <typename _T = const void*>
inline void* CTLineCreateTruncatedLine(const void*, double, std::uint32_t, _T) { return nullptr; }
inline CFRange CTLineGetStringRange(const void*) { return CFRange{0, 0}; }
inline CGRect CTLineGetBoundsWithOptions(const void*, unsigned long) { return CGRect{CGPoint{0, 0}, CGSize{0, 0}}; }
inline double CTLineGetTrailingWhitespaceWidth(const void*) { return 0.0; }
inline ::CMTime CMTimeConvertScale(::CMTime t, std::int32_t, std::uint32_t) { return t; }
#ifndef kCGImagePropertyTIFFDictionary
#define kCGImagePropertyTIFFDictionary (::ftlc_objc::ns_string("TIFF"))
#define kCGImagePropertyTIFFTileWidth (::ftlc_objc::ns_string("TileWidth"))
#define kCGImagePropertyTIFFTileLength (::ftlc_objc::ns_string("TileLength"))
#endif
template <typename _O = const void*>
inline CFDictionaryRef CGImageSourceCopyProperties(const void*, _O = nullptr) { return nullptr; }
inline constexpr int kFFTRadix2 = 0;
using vDSP_Stride = long;
inline void* vDSP_create_fftsetup(unsigned long, int) { return nullptr; }
inline void vDSP_destroy_fftsetup(void*) {}
template <typename... _A> inline void vDSP_hann_window(_A&&...) {}
template <typename... _A> inline void vDSP_vadd(_A&&...) {}
inline const void* kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2 = nullptr;
template <typename _U, typename _L = CFStringRef>
inline void* CTFontCreateUIFontForLanguage(_U, CGFloat, _L = nullptr) { return nullptr; }
#ifndef kCTFontWeightTrait
#define kCTFontWeightTrait (::ftlc_objc::ns_string("NSCTFontWeightTrait"))
#endif
inline constexpr int kNumberSpacingType = 6;
inline constexpr int kMonospacedNumbersSelector = 0;
inline constexpr int kProportionalNumbersSelector = 1;
#ifndef kCTFontOpenTypeFeatureTag
#define kCTFontOpenTypeFeatureTag (::ftlc_objc::ns_string("CTFeatureOpenTypeTag"))
#define kCTFontOpenTypeFeatureValue (::ftlc_objc::ns_string("CTFeatureOpenTypeValue"))
#endif
#ifndef kCGImagePropertyAPNGDelayTime
#define kCGImagePropertyAPNGDelayTime (::ftlc_objc::ns_string("DelayTime"))
#define kCGImagePropertyAPNGUnclampedDelayTime (::ftlc_objc::ns_string("UnclampedDelayTime"))
#define kCGImagePropertyAPNGLoopCount (::ftlc_objc::ns_string("LoopCount"))
#endif
inline constexpr std::uint32_t kCMMediaType_Video = 0x76696465;
inline constexpr std::uint32_t kCMMediaType_Audio = 0x736f756e;
inline constexpr std::uint32_t kAudioChannelLayoutTag_Mono = (100U << 16) | 1U;
inline constexpr std::uint32_t kAudioChannelLayoutTag_Stereo = (101U << 16) | 2U;
template <typename _F> inline std::uint32_t CMFormatDescriptionGetMediaType(const _F&) { return 0; }
template <typename... _A> inline std::int32_t CMAudioFormatDescriptionCreate(_A&&...) { return 0; }
inline constexpr std::uint32_t kAudioUnitType_FormatConverter = 0x61756663;
inline constexpr std::uint32_t kAudioUnitSubType_AUConverter = 0x636f6e76;
inline constexpr std::uint32_t kAudioUnitSubType_AUiPodTimeOther = 0x6970746f;
template <typename... _A> inline std::int32_t AUGraphSetNodeInputCallback(_A&&...) { return 0; }
inline int statfs(const std::string& p, struct statfs* b) { return ::statfs(p.c_str(), b); }
using FFTRadix = int;
inline constexpr std::uint32_t kvImageARGB8888 = 0;
inline constexpr std::uint32_t kvImage420Yp8_Cb8_Cr8 = 0;
inline const void* kvImage_YpCbCrToARGBMatrix_ITU_R_709_2 = nullptr;
template <typename... _A> inline long vImageScale_Planar8(_A&&...) { return 0; }
template <typename... _A> inline long vImageConvert_420Yp8_Cb8_Cr8ToARGB8888(_A&&...) { return 0; }
template <typename... _A> inline long vImageUnpremultiplyData_RGBA8888(_A&&...) { return 0; }
template <typename... _A> inline long vImageUnpremultiplyData_ARGB8888(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CMSampleBufferCreate(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CMSampleBufferGetSampleTimingInfoArray(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CMSampleBufferCreateCopyWithNewTiming(_A&&...) { return 0; }
#ifndef kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding
#define kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding (::ftlc_objc::ns_string("ResetDecoderBeforeDecoding"))
#endif
#ifndef kCVPixelBufferPoolMinimumBufferCountKey
#define kCVPixelBufferPoolMinimumBufferCountKey (::ftlc_objc::ns_string("MinimumBufferCount"))
#define kCVPixelBufferPoolAllocationThresholdKey (::ftlc_objc::ns_string("AllocationThreshold"))
#endif
#ifndef kCGImagePropertyAPNGFrameInfoArray
#define kCGImagePropertyAPNGFrameInfoArray (::ftlc_objc::ns_string("FrameInfo"))
#endif
#ifndef kCGImagePropertyMakerAppleDictionary
#define kCGImagePropertyMakerAppleDictionary (::ftlc_objc::ns_string("{MakerApple}"))
#endif
inline void* CTFontDescriptorCreateCopyWithAttributes(const void* d, const void*) { return const_cast<void*>(d); }
#ifndef kCTFontTraitsAttribute
#define kCTFontTraitsAttribute (::ftlc_objc::ns_string("NSCTFontTraitsAttribute"))
#endif
template <typename... _A> inline long vImageConvert_YpCbCrToARGB_GenerateConversion(_A&&...) { return 0; }
template <typename... _A> inline long vImageConvert_ARGBToYpCbCr_GenerateConversion(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(_A&&...) { return 0; }
inline constexpr std::uint32_t kAudioUnitType_Mixer = 0x61756d78;
inline constexpr std::uint32_t kAudioUnitSubType_MultiChannelMixer = 0x6d636d78;
inline constexpr std::uint32_t kAudioUnitType_Effect = 0x61756678;
inline constexpr std::uint32_t kAudioUnitSubType_NBandEQ = 0x6e626571;
inline constexpr std::int32_t kCVReturnWouldExceedAllocationThreshold = -6689;
inline constexpr std::uint32_t kAudioConverterPropertyPerformDownmix = 0x646d6978;
inline constexpr std::uint32_t kConverterPrimeMethod_None = 2;
inline constexpr std::uint32_t kAudioConverterPrimeMethod = 0x70726d6d;
template <typename... _A> inline std::int32_t AudioConverterNew(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t AudioConverterDispose(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t AudioConverterSetProperty(_A&&...) { return 0; }
template <typename... _A> inline std::int32_t AudioConverterFillComplexBuffer(_A&&...) { return 0; }
inline bool VTIsHardwareDecodeSupported(std::uint32_t) { return true; }
using CMItemCount = long;
struct AudioChannelLayout { std::uint32_t mChannelLayoutTag = 0; std::uint32_t mChannelBitmap = 0; std::uint32_t mNumberChannelDescriptions = 0; };
template <typename... _A> inline std::int32_t CMAudioSampleBufferCreateReadyWithPacketDescriptions(_A&&...) { return 0; }
inline constexpr double kCLDistanceFilterNone = -1.0;
using uLong = unsigned long;
using Bytef = unsigned char;
inline uLong compressBound(uLong n) { return n + (n >> 12) + (n >> 14) + 11; }
inline int compress2(Bytef*, uLong*, const Bytef*, uLong, int) { return 0; }
template <typename _B> inline std::int32_t AUGraphIsRunning(void*, _B* out) { if (out) *out = 0; return 0; }
#ifndef kCTForegroundColorFromContextAttributeName
#define kCTForegroundColorFromContextAttributeName (::ftlc_objc::ns_string("CTForegroundColorFromContext"))
#endif
inline void CTRunDraw(const void*, CGContextRef, CFRange) {}
template <typename... _A> inline int compression_stream_init(_A&&...) { return 0; }
template <typename... _A> inline int compression_stream_process(_A&&...) { return 0; }
template <typename... _A> inline int compression_stream_destroy(_A&&...) { return 0; }
inline CFIndex CTTypesetterSuggestLineBreak(const void*, CFIndex, double) { return 0; }
inline CFIndex CTTypesetterSuggestClusterBreak(const void*, CFIndex, double) { return 0; }
template <typename _O = void*>
inline void* CGImageDestinationCreateWithData(void*, CFStringRef, std::size_t, _O = nullptr) { return nullptr; }
inline constexpr CFIndex kCTRunDelegateVersion1 = 1;
#ifndef kCTRunDelegateAttributeName
#define kCTRunDelegateAttributeName (::ftlc_objc::ns_string("CTRunDelegate"))
#endif
#ifndef kCGImageDestinationLossyCompressionQuality
#define kCGImageDestinationLossyCompressionQuality (::ftlc_objc::ns_string("kCGImageDestinationLossyCompressionQuality"))
#endif
inline constexpr unsigned long NSHashTableObjectPointerPersonality = 512;
inline constexpr std::uint32_t kvImageDoNotTile = 16;
inline constexpr std::uint32_t kvImageTruncateKernel = 8;
inline constexpr std::uint32_t kCVPixelFormatType_420YpCbCr8BiPlanarFullRange = 0x34323066;
inline constexpr std::uint32_t kCMVideoCodecType_MPEG4Video = 0x6d703476;
inline constexpr struct { double latitude; double longitude; } kCLLocationCoordinate2DInvalid{-180.0, -180.0};
inline double CMTimebaseGetRate(const void*) { return 1.0; }
template <typename _S = CGFloat*>
inline double CTLineGetOffsetForStringIndex(const void*, CFIndex, _S) { return 0.0; }
inline CFIndex CTLineGetStringIndexForPosition(const void*, CGPoint) { return 0; }
inline constexpr std::uint32_t kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange = 0x34323076;
inline constexpr std::uint32_t kCVPixelFormatType_420YpCbCr8VideoRange_8A_TriPlanar = 0x76306138;
struct vImage_YpCbCrPixelRange { int Yp_bias = 0, CbCr_bias = 0, YpRangeMax = 255, CbCrRangeMax = 255, YpMax = 255, YpMin = 0, CbCrMax = 255, CbCrMin = 0; };
template <typename... A> inline std::int64_t vImagePremultiplyData_Planar8(A&&...) { return 0; }
template <typename... A> inline std::int64_t vImageMatrixMultiply_ARGB8888(A&&...) { return 0; }
inline int uname(struct utsname& u) { return ::uname(&u); }
inline constexpr std::uint32_t kCMVideoCodecType_AV1 = 0x61763031;
inline constexpr CFIndex kCTRunDelegateCurrentVersion = 1;
inline const AudioStreamBasicDescription* CMAudioFormatDescriptionGetStreamBasicDescription(const void*) { return nullptr; }
inline constexpr std::int32_t vDSP_HANN_NORM = 2;
template <typename... A> inline void vDSP_vsmul(A&&...) {}
template <typename... A> inline void vDSP_vmul(A&&...) {}
template <typename... A> inline void vDSP_vflt16(A&&...) {}
template <typename... A> inline void vDSP_vclr(A&&...) {}
template <typename... A> inline std::int64_t vImageConvert_ARGB8888To420Yp8_CbCr8(A&&...) { return 0; }
template <typename... A> inline std::int64_t vImageBuffer_InitWithCGImage(A&&...) { return 0; }
inline double UIScreenScale() { return 2.0; }
inline CGAffineTransform CATransform3DGetAffineTransform(CATransform3D t) {
    return CGAffineTransform{t.m11, t.m12, t.m21, t.m22, t.m41, t.m42};
}
inline CATransform3D CATransform3DMakeAffineTransform(CGAffineTransform t) {
    CATransform3D r = CATransform3DIdentity;
    r.m11 = t.a; r.m12 = t.b; r.m21 = t.c; r.m22 = t.d; r.m41 = t.tx; r.m42 = t.ty;
    return r;
}
inline bool CATransform3DIsIdentity(CATransform3D t) {
    return t.m11 == 1 && t.m22 == 1 && t.m33 == 1 && t.m44 == 1 && t.m41 == 0 && t.m42 == 0 && t.m43 == 0;
}
using CCHmacAlgorithm = std::uint32_t;
inline constexpr std::uint32_t kCCHmacAlgSHA1 = 0;
inline constexpr std::uint32_t kCCHmacAlgMD5 = 1;
inline constexpr std::uint32_t kCCHmacAlgSHA256 = 2;
inline constexpr std::uint32_t kCCHmacAlgSHA384 = 3;
inline constexpr std::uint32_t kCCHmacAlgSHA512 = 4;
inline constexpr std::uint32_t kCCHmacAlgSHA224 = 5;
template <typename... A> inline void CCHmac(A&&...) {}
inline CGPoint CGPointApplyAffineTransform(CGPoint p, CGAffineTransform t) {
    return CGPoint{t.a * p.x + t.c * p.y + t.tx, t.b * p.x + t.d * p.y + t.ty};
}
inline CGSize CGSizeApplyAffineTransform(CGSize s, CGAffineTransform t) {
    return CGSize{t.a * s.width + t.c * s.height, t.b * s.width + t.d * s.height};
}
inline std::uint32_t CGImageGetAlphaInfo(const void* img) {
    static auto fn = reinterpret_cast<std::uint32_t (*)(const void*)>(::ftlc_objc::dlsym_default("CGImageGetAlphaInfo"));
    return (fn && img) ? fn(img) : 0;
}
inline const CFArrayCallBacks kCFTypeArrayCallBacks{0, nullptr, nullptr, nullptr, nullptr};
struct CFAllocatorContext {
    CFIndex version;
    void* info;
    const void* (*retain)(const void*);
    void (*release)(const void*);
    CFStringRef (*copyDescription)(const void*);
    void* (*allocate)(CFIndex, CFOptionFlags, void*);
    void* (*reallocate)(void*, CFIndex, CFOptionFlags, void*);
    void (*deallocate)(void*, void*);
    CFIndex (*preferredSize)(CFIndex, CFOptionFlags, void*);
};
inline void CFAllocatorGetContext(CFAllocatorRef, CFAllocatorContext*) {}
inline CFAllocatorRef CFAllocatorCreate(CFAllocatorRef, CFAllocatorContext*) { return nullptr; }
struct CTRunDelegateCallbacks {
    CFIndex version = 0;
    void (*dealloc)(void*) = nullptr;
    CGFloat (*getAscent)(void*) = nullptr;
    CGFloat (*getDescent)(void*) = nullptr;
    CGFloat (*getWidth)(void*) = nullptr;
    CTRunDelegateCallbacks() = default;
    template <typename... _A> CTRunDelegateCallbacks(const _A&...) {}
};
inline void* CTRunDelegateCreate(const CTRunDelegateCallbacks*, void*) { return nullptr; }
using SSLConnectionRef = const void*;
using SSLContextRef = void*;
using SSLReadFunc = OSStatus (*)(SSLConnectionRef, void*, std::size_t*);
using SSLWriteFunc = OSStatus (*)(SSLConnectionRef, const void*, std::size_t*);
inline dispatch_queue_t dispatch_get_current_queue() { return nullptr; }
template <typename... A> inline Boolean CFReadStreamSetClient(A&&...) { return 0; }
template <typename... A> inline void CFReadStreamClose(A&&...) {}
template <typename... A> inline Boolean CFReadStreamOpen(A&&...) { return 0; }
template <typename... A> inline Boolean CFReadStreamHasBytesAvailable(A&&...) { return 0; }
template <typename... A> inline CFIndex CFReadStreamRead(A&&...) { return 0; }
template <typename... A> inline void CFReadStreamScheduleWithRunLoop(A&&...) {}
template <typename... A> inline void CFReadStreamUnscheduleFromRunLoop(A&&...) {}
template <typename... A> inline Boolean CFReadStreamSetProperty(A&&...) { return 0; }
template <typename... A> inline CFTypeRef CFReadStreamCopyProperty(A&&...) { return nullptr; }
template <typename... A> inline CFIndex CFReadStreamGetStatus(A&&...) { return 0; }
template <typename... A> inline CFErrorRef CFReadStreamCopyError(A&&...) { return nullptr; }
template <typename... A> inline Boolean CFWriteStreamSetClient(A&&...) { return 0; }
template <typename... A> inline void CFWriteStreamClose(A&&...) {}
template <typename... A> inline Boolean CFWriteStreamOpen(A&&...) { return 0; }
template <typename... A> inline Boolean CFWriteStreamCanAcceptBytes(A&&...) { return 0; }
template <typename... A> inline CFIndex CFWriteStreamWrite(A&&...) { return 0; }
template <typename... A> inline void CFWriteStreamScheduleWithRunLoop(A&&...) {}
template <typename... A> inline void CFWriteStreamUnscheduleFromRunLoop(A&&...) {}
template <typename... A> inline Boolean CFWriteStreamSetProperty(A&&...) { return 0; }
template <typename... A> inline CFTypeRef CFWriteStreamCopyProperty(A&&...) { return nullptr; }
template <typename... A> inline CFIndex CFWriteStreamGetStatus(A&&...) { return 0; }
template <typename... A> inline CFErrorRef CFWriteStreamCopyError(A&&...) { return nullptr; }
template <typename... A> inline void CFStreamCreatePairWithSocket(A&&...) {}
template <typename... A> inline void CFStreamCreatePairWithSocketToHost(A&&...) {}
using CFSocketNativeHandle = int;
inline const CFStringRef kCFStreamSSLAllowsAnyRoot = nullptr;
inline const CFStringRef kCFStreamSSLAllowsExpiredRoots = nullptr;
inline const CFStringRef kCFStreamSSLAllowsExpiredCertificates = nullptr;
inline const CFStringRef kCFStreamSSLValidatesCertificateChain = nullptr;
inline const CFStringRef kCFStreamSSLPeerName = nullptr;
inline const CFStringRef kCFStreamSSLCertificates = nullptr;
inline const CFStringRef kCFStreamSSLIsServer = nullptr;
inline const CFStringRef kCFStreamSSLLevel = nullptr;
inline const CFStringRef kCFStreamPropertySSLSettings = nullptr;
inline const CFStringRef kCFStreamPropertySSLContext = nullptr;
inline const CFStringRef kCFStreamPropertyShouldCloseNativeSocket = nullptr;
inline const CFStringRef kCFStreamSocketSecurityLevelNegotiatedSSL = nullptr;
inline const CFStringRef kCFStreamNetworkServiceType = nullptr;
inline const CFStringRef kCFStreamNetworkServiceTypeVoIP = nullptr;
inline constexpr int VM_MEMORY_COREGRAPHICS_DATA = 42;
#ifndef VM_MAKE_TAG
#define VM_MAKE_TAG(id) ((int)((unsigned int)(id) << 24))
#endif
#ifndef NSFontAttributeName
#define NSFontAttributeName (::ftlc_objc::ns_string("NSFont"))
#define NSForegroundColorAttributeName (::ftlc_objc::ns_string("NSColor"))
#define NSBackgroundColorAttributeName (::ftlc_objc::ns_string("NSBackgroundColor"))
#define NSParagraphStyleAttributeName (::ftlc_objc::ns_string("NSParagraphStyle"))
#define NSKernAttributeName (::ftlc_objc::ns_string("NSKern"))
#define NSUnderlineStyleAttributeName (::ftlc_objc::ns_string("NSUnderline"))
#define NSStrikethroughStyleAttributeName (::ftlc_objc::ns_string("NSStrikethrough"))
#define NSLinkAttributeName (::ftlc_objc::ns_string("NSLink"))
#define NSAttachmentAttributeName (::ftlc_objc::ns_string("NSAttachment"))
#define NSBaselineOffsetAttributeName (::ftlc_objc::ns_string("NSBaselineOffset"))
#endif
inline bool UIInterfaceOrientationIsPortrait(long o) { return o == 1 || o == 2; }
inline bool UIInterfaceOrientationIsLandscape(long o) { return o == 3 || o == 4; }
#include "darwin/objc/runtime.h"
extern "C" void* objc_msgSend(void*, void*, ...);
inline void CGContextMoveToPoint(CGContextRef, CGFloat, CGFloat) {}
inline void CGContextAddLineToPoint(CGContextRef, CGFloat, CGFloat) {}
inline void CGContextAddCurveToPoint(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat) {}
inline void CGContextAddQuadCurveToPoint(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat) {}
inline void CGContextAddArc(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat, int) {}
inline void CGContextAddArcToPoint(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat) {}
inline void CGContextAddPath(CGContextRef, CGPathRef) {}
inline void CGContextBeginPath(CGContextRef) {}
inline void CGContextSetLineJoin(CGContextRef, int) {}
inline void CGContextSetMiterLimit(CGContextRef, CGFloat) {}
inline void CGContextClosePath(CGContextRef) {}
inline CGColorRef CGColorRetain(CGColorRef c) { return c; }
inline bool CGRectIsInfinite(CGRect) { return false; }
inline CGRect CGRectStandardize(CGRect r) {
    if (r.size.width < 0) { r.origin.x += r.size.width; r.size.width = -r.size.width; }
    if (r.size.height < 0) { r.origin.y += r.size.height; r.size.height = -r.size.height; }
    return r;
}
inline void CGContextEOFillPath(CGContextRef) {}
inline void CGContextClip(CGContextRef) {}
inline void CGContextRotateCTM(CGContextRef, CGFloat) {}
inline void CGContextDrawPath(CGContextRef, int) {}
inline void CGContextSetLineDash(CGContextRef, CGFloat, const CGFloat*, std::size_t) {}
inline void CGContextSetShadowWithColor(CGContextRef, CGSize, CGFloat, CGColorRef) {}
inline void CGContextSetShadow(CGContextRef, CGSize, CGFloat) {}
inline CGRect CGRectIntegral(CGRect r) { return r; }
inline void* CGImageGetDataProvider(CGImageRef) { return nullptr; }
inline std::size_t CGImageGetBytesPerRow(CGImageRef) { return 0; }
inline std::size_t CGImageGetBitsPerComponent(CGImageRef) { return 8; }
inline std::size_t CGImageGetBitsPerPixel(CGImageRef) { return 32; }
inline void* CGDataProviderCopyData(void*) { return nullptr; }
typedef void* VTSessionRef;
inline constexpr double UIWindowLevelStatusBar = 1000.0;
inline constexpr double UIWindowLevelNormal = 0.0;
inline constexpr double UIWindowLevelAlert = 2000.0;
inline constexpr double UIFontWeightUltraLight = -0.8;
inline constexpr double UIFontWeightThin = -0.6;
inline constexpr double UIFontWeightLight = -0.4;
inline constexpr double UIFontWeightRegular = 0.0;
inline constexpr double UIFontWeightMedium = 0.23;
inline constexpr double UIFontWeightSemibold = 0.3;
inline constexpr double UIFontWeightBold = 0.4;
inline constexpr double UIFontWeightHeavy = 0.56;
inline constexpr double UIFontWeightBlack = 0.62;
inline void dispatch_set_target_queue(void*, void*) {}
inline std::int32_t OSAtomicIncrement32(volatile std::int32_t* p) { return __sync_add_and_fetch(p, 1); }
inline std::int32_t OSAtomicDecrement32(volatile std::int32_t* p) { return __sync_sub_and_fetch(p, 1); }
inline std::int32_t OSAtomicAdd32(std::int32_t v, volatile std::int32_t* p) { return __sync_add_and_fetch(p, v); }
inline std::int64_t OSAtomicIncrement64(volatile std::int64_t* p) { return __sync_add_and_fetch(p, 1); }
inline std::int64_t OSAtomicDecrement64(volatile std::int64_t* p) { return __sync_sub_and_fetch(p, 1); }
inline std::int64_t OSAtomicAdd64(std::int64_t v, volatile std::int64_t* p) { return __sync_add_and_fetch(p, v); }
inline ::ftlc_objc::id NSStringFromCGSize(CGSize) { return ::ftlc_objc::ns_string(""); }
inline ::ftlc_objc::id NSStringFromCGRect(CGRect) { return ::ftlc_objc::ns_string(""); }
inline ::ftlc_objc::id NSStringFromCGPoint(CGPoint) { return ::ftlc_objc::ns_string(""); }
inline ::ftlc_objc::id NSStringFromUIEdgeInsets(UIEdgeInsets) { return ::ftlc_objc::ns_string(""); }
inline CGRect UIEdgeInsetsInsetRect(CGRect r, UIEdgeInsets i) {
    return CGRect{CGPoint{r.origin.x + i.left, r.origin.y + i.top}, CGSize{r.size.width - i.left - i.right, r.size.height - i.top - i.bottom}};
}
#ifndef __FTLC_CVPIXELBUFFER_HELPERS__
#define __FTLC_CVPIXELBUFFER_HELPERS__ 1
inline std::uint32_t CVPixelBufferGetPixelFormatType(const void*) { return 0; }
inline std::size_t CVPixelBufferGetWidth(const void*) { return 0; }
inline std::size_t CVPixelBufferGetHeight(const void*) { return 0; }
inline std::size_t CVPixelBufferGetBytesPerRow(const void*) { return 0; }
inline std::size_t CVPixelBufferGetDataSize(const void*) { return 0; }
inline std::size_t CVPixelBufferGetWidthOfPlane(const void*, std::size_t) { return 0; }
inline std::size_t CVPixelBufferGetHeightOfPlane(const void*, std::size_t) { return 0; }
inline std::size_t CVPixelBufferGetBytesPerRowOfPlane(const void*, std::size_t) { return 0; }
inline void* CVPixelBufferGetBaseAddress(const void*) { return nullptr; }
inline void* CVPixelBufferGetBaseAddressOfPlane(const void*, std::size_t) { return nullptr; }
inline int CVPixelBufferLockBaseAddress(const void*, std::uint64_t) { return 0; }
inline int CVPixelBufferUnlockBaseAddress(const void*, std::uint64_t) { return 0; }
inline bool CVPixelBufferIsPlanar(const void*) { return false; }
inline std::size_t CVPixelBufferGetPlaneCount(const void*) { return 0; }
inline void CVPixelBufferRelease(const void*) {}
inline void* CVPixelBufferRetain(void* p) { return p; }
#ifndef kCVPixelFormatType_32BGRA
#define kCVPixelFormatType_32BGRA 0x42475241U
#define kCVPixelFormatType_32ARGB 0x00000020U
#define kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange 0x34323076U
#define kCVPixelFormatType_420YpCbCr8BiPlanarFullRange 0x34323066U
#endif
#ifndef kCVPixelBufferLock_ReadOnly
#define kCVPixelBufferLock_ReadOnly 1ULL
#endif
#endif
inline CFStringRef CFURLCreateStringByAddingPercentEscapes(void*, CFStringRef s, CFStringRef, CFStringRef, std::uint32_t) { return s; }
template <typename... _A> inline void* CFRunLoopObserverCreateWithHandler(_A&&...) { return nullptr; }
template <typename _M> inline void CFRunLoopAddObserver(void*, void*, const _M&) {}
template <typename _M> inline void CFRunLoopRemoveObserver(void*, void*, const _M&) {}
#ifndef AVLayerVideoGravityResizeAspectFill
#define AVLayerVideoGravityResizeAspectFill (::ftlc_objc::ns_string("AVLayerVideoGravityResizeAspectFill"))
#define AVLayerVideoGravityResizeAspect (::ftlc_objc::ns_string("AVLayerVideoGravityResizeAspect"))
#define AVLayerVideoGravityResize (::ftlc_objc::ns_string("AVLayerVideoGravityResize"))
#define AVCaptureSessionPresetPhoto (::ftlc_objc::ns_string("AVCaptureSessionPresetPhoto"))
#define AVCaptureSessionPresetHigh (::ftlc_objc::ns_string("AVCaptureSessionPresetHigh"))
#define AVCaptureSessionPresetMedium (::ftlc_objc::ns_string("AVCaptureSessionPresetMedium"))
#define AVCaptureSessionPresetLow (::ftlc_objc::ns_string("AVCaptureSessionPresetLow"))
#define AVCaptureSessionPreset1280x720 (::ftlc_objc::ns_string("AVCaptureSessionPreset1280x720"))
#define AVCaptureSessionPreset1920x1080 (::ftlc_objc::ns_string("AVCaptureSessionPreset1920x1080"))
#endif
#ifndef kCFNull
#define kCFNull ((void*)nullptr)
#endif
#ifndef kCVPixelBufferPixelFormatTypeKey
#define kCVPixelBufferPixelFormatTypeKey (::ftlc_objc::ns_string("PixelFormatType"))
#define kCVPixelBufferWidthKey (::ftlc_objc::ns_string("Width"))
#define kCVPixelBufferHeightKey (::ftlc_objc::ns_string("Height"))
#define kCVPixelBufferIOSurfacePropertiesKey (::ftlc_objc::ns_string("IOSurfaceProperties"))
#define kCVPixelBufferMetalCompatibilityKey (::ftlc_objc::ns_string("MetalCompatibility"))
#define kCVPixelBufferCGImageCompatibilityKey (::ftlc_objc::ns_string("CGImageCompatibility"))
#define kCVPixelBufferCGBitmapContextCompatibilityKey (::ftlc_objc::ns_string("CGBitmapContextCompatibility"))
#define kCVPixelBufferBytesPerRowAlignmentKey (::ftlc_objc::ns_string("BytesPerRowAlignment"))
#endif
#ifndef UIDeviceOrientationDidChangeNotification
#define UIDeviceOrientationDidChangeNotification (::ftlc_objc::ns_string("UIDeviceOrientationDidChangeNotification"))
#endif
#ifndef UIKeyboardWillChangeFrameNotification
#define UIKeyboardWillChangeFrameNotification (::ftlc_objc::ns_string("UIKeyboardWillChangeFrameNotification"))
#define UIKeyboardDidChangeFrameNotification (::ftlc_objc::ns_string("UIKeyboardDidChangeFrameNotification"))
#define UIKeyboardWillShowNotification (::ftlc_objc::ns_string("UIKeyboardWillShowNotification"))
#define UIKeyboardWillHideNotification (::ftlc_objc::ns_string("UIKeyboardWillHideNotification"))
#define UIKeyboardAnimationDurationUserInfoKey (::ftlc_objc::ns_string("UIKeyboardAnimationDurationUserInfoKey"))
#define UIKeyboardAnimationCurveUserInfoKey (::ftlc_objc::ns_string("UIKeyboardAnimationCurveUserInfoKey"))
#define UIKeyboardFrameEndUserInfoKey (::ftlc_objc::ns_string("UIKeyboardFrameEndUserInfoKey"))
#define UIKeyboardFrameBeginUserInfoKey (::ftlc_objc::ns_string("UIKeyboardFrameBeginUserInfoKey"))
#endif
inline CGPathRef CGPathCreateCopyByStrokingPath(CGPathRef, const CGAffineTransform*, CGFloat, int, int, CGFloat) { return nullptr; }
#ifndef __FTLC_UIRETURNKEY_DEFINED__
#define __FTLC_UIRETURNKEY_DEFINED__ 1
#define UIReturnKeyNext 4LL
#define UIReturnKeyDone 9LL
#define UIReturnKeyGo 1LL
#define UIReturnKeySend 7LL
#define UIReturnKeySearch 6LL
#endif
#ifndef __FTLC_NSLINEBREAK_DEFINED__
#define __FTLC_NSLINEBREAK_DEFINED__ 1
#define NSLineBreakByWordWrapping 0LL
#define NSLineBreakByCharWrapping 1LL
#define NSLineBreakByClipping 2LL
#define NSLineBreakByTruncatingHead 3LL
#define NSLineBreakByTruncatingTail 4LL
#define NSLineBreakByTruncatingMiddle 5LL
#endif


inline void objc_removeAssociatedObjects(void* obj) {
    static auto fn = reinterpret_cast<void (*)(void*)>(::ftlc_objc::dlsym_default("objc_removeAssociatedObjects"));
    if (fn) fn(obj);
}
inline double CTFontGetCapHeight(const void* font) {
    static auto fn = reinterpret_cast<double (*)(const void*)>(::ftlc_objc::dlsym_default("CTFontGetCapHeight"));
    return (fn && font) ? fn(font) : 0.0;
}
inline CFStringRef CGImageSourceGetType(const void* src) {
    static auto fn = reinterpret_cast<CFStringRef (*)(const void*)>(::ftlc_objc::dlsym_default("CGImageSourceGetType"));
    return (fn && src) ? fn(src) : nullptr;
}
inline int SecRandomCopyBytes(std::nullopt_t, std::size_t count, void* bytes) {
    return SecRandomCopyBytes(nullptr, count, bytes);
}
template <typename... A> inline void os_log(A&&...) {}
inline constexpr int COMPRESSION_STATUS_OK = 0;
inline constexpr int COMPRESSION_STATUS_END = 1;
inline constexpr int COMPRESSION_STATUS_ERROR = -1;
inline CFStringRef CTFontCopyPostScriptName(const void* font) {
    static auto fn = reinterpret_cast<CFStringRef (*)(const void*)>(::ftlc_objc::dlsym_default("CTFontCopyPostScriptName"));
    return (fn && font) ? fn(font) : nullptr;
}
inline double CTFontGetAdvancesForGlyphs(const void* font, int orientation, const void* glyphs, void* advances, long count) {
    static auto fn = reinterpret_cast<double (*)(const void*, int, const void*, void*, long)>(::ftlc_objc::dlsym_default("CTFontGetAdvancesForGlyphs"));
    return (fn && font) ? fn(font, orientation, glyphs, advances, count) : 0.0;
}
inline double CTFontGetAdvancesForGlyphs(const void* font, int orientation, const void* glyphs, std::nullopt_t, long count) {
    return CTFontGetAdvancesForGlyphs(font, orientation, glyphs, static_cast<void*>(nullptr), count);
}
inline CGPathRef CTFontCreatePathForGlyph(const void* font, std::uint16_t glyph, const CGAffineTransform* matrix) {
    static auto fn = reinterpret_cast<CGPathRef (*)(const void*, std::uint16_t, const CGAffineTransform*)>(::ftlc_objc::dlsym_default("CTFontCreatePathForGlyph"));
    return (fn && font) ? fn(font, glyph, matrix) : nullptr;
}
inline CTFontRef CTFontCreateWithFontDescriptor(const void* desc, double size, const CGAffineTransform* matrix) {
    static auto fn = reinterpret_cast<CTFontRef (*)(const void*, double, const CGAffineTransform*)>(::ftlc_objc::dlsym_default("CTFontCreateWithFontDescriptor"));
    return (fn && desc) ? fn(desc, size, matrix) : nullptr;
}
inline CTFontRef CTFontCreateWithFontDescriptor(const void* desc, double size, std::nullopt_t) {
    return CTFontCreateWithFontDescriptor(desc, size, static_cast<const CGAffineTransform*>(nullptr));
}
inline CGPathRef CTFontCreatePathForGlyph(const void* font, std::uint16_t glyph, std::nullopt_t) {
    return CTFontCreatePathForGlyph(font, glyph, static_cast<const CGAffineTransform*>(nullptr));
}
template <typename... _A> inline void vDSP_vfill(_A&&...) {}
template <typename... _A> inline void vDSP_vsub(_A&&...) {}
template <typename... _A> inline void vDSP_vclip(_A&&...) {}
template <typename... _A> inline long vImageConvert_BGRA8888toRGB565(_A&&...) { return 0; }
template <typename... _A> inline long vImageScale_ARGB8888(_A&&...) { return 0; }
template <typename... _A> inline long vImageBuffer_Init(_A&&...) { return 0; }
template <typename... _A> inline int CVMetalTextureCacheCreate(_A&&...) { return 0; }
template <typename... _A> inline int CVMetalTextureCacheCreateTextureFromImage(_A&&...) { return 0; }
template <typename... _A> inline void* CVMetalTextureGetTexture(_A&&...) { return nullptr; }
struct SCNVector3 { float x = 0, y = 0, z = 0; SCNVector3() = default; SCNVector3(float a, float b, float c) : x(a), y(b), z(c) {} };
#ifndef kCIInputAspectRatioKey
#define kCIInputAspectRatioKey (::ftlc_objc::ns_string("inputAspectRatio"))
#endif
inline void nw_connection_cancel(void*) {}
inline void mt_stream_closed(void*, std::uint64_t, std::uint64_t) {}
template <typename... _A> inline std::uint32_t mt_engine_abi_version(_A&&...) { return 0; }
template <typename... _A> inline void* mt_engine_create(_A&&...) { return nullptr; }
template <typename... _A> inline void mt_engine_set_route_memory(_A&&...) {}
template <typename... _A> inline void mt_engine_set_stream_host(_A&&...) {}
template <typename... _A> inline std::uint64_t mt_engine_next_request_id(_A&&...) { return 0; }
template <typename... _A> inline std::uint64_t mt_session_create(_A&&...) { return 0; }
template <typename... _A> inline void mt_session_set_transport(_A&&...) {}
template <typename... _A> inline void mt_session_set_auth_token_ready(_A&&...) {}
template <typename... _A> inline void mt_session_set_online(_A&&...) {}
template <typename... _A> inline void mt_session_await_lead(_A&&...) {}
template <typename... _A> inline void mt_session_drain(_A&&...) {}
template <typename... _A> inline void mt_session_cancel(_A&&...) {}
template <typename... _A> inline void mt_session_decide_retry(_A&&...) {}
template <typename... _A> inline void mt_session_fail_request(_A&&...) {}
template <typename... _A> inline void mt_session_set_auth_key(_A&&...) {}
template <typename... _A> inline void mt_session_offer_temporary_key(_A&&...) {}
template <typename... _A> inline void mt_session_update_environment(_A&&...) {}
template <typename... _A> inline void mt_session_set_obfuscation_dc_id(_A&&...) {}
template <typename... _A> inline void mt_session_invalidate_initialization(_A&&...) {}
template <typename... _A> inline void mt_session_use_telegram_web(_A&&...) {}
template <typename... _A> inline void mt_session_destroy(_A&&...) {}
template <typename... _A> inline std::uint64_t mt_session_send(_A&&...) { return 0; }
template <typename... _A> inline void mt_session_poll(_A&&...) {}
template <typename _A, typename _B> inline CMTimeRange CMTimeRangeMake(const _A&, const _B&) { return {}; }
#if TARGET_OS_IPHONE
inline constexpr long long CMAttitudeReferenceFrameXArbitraryCorrectedZVertical = 2;
inline constexpr long long CMAttitudeReferenceFrameXMagneticNorthZVertical = 4;
inline constexpr long long CMAttitudeReferenceFrameXTrueNorthZVertical = 8;
inline constexpr unsigned long kCFRunLoopAfterWaiting = 1UL << 6;
#endif
template <typename... _A> inline void* vImageCreateCGImageFromBuffer(_A&&...) { return nullptr; }
inline const char* tinyasr_version() { return "0.0"; }
template <typename... _A> inline const char* tinyasr_session_lang(_A&&...) { return "en"; }
template <typename... _A> inline void* tinyasr_session_new(_A&&...) { return nullptr; }
template <typename... _A> inline int tinyasr_session_finish(_A&&...) { return 0; }
template <typename... _A> inline int tinyasr_chunk_ms(_A&&...) { return 0; }
template <typename... _A> inline int tinyasr_lang_count(_A&&...) { return 0; }
template <typename... _A> inline void tinyasr_set_parallel_for(_A&&...) {}
template <typename... _A> inline float tinyasr_file_progress(_A&&...) { return 0.0f; }
template <typename... _A> inline void* tinyasr_file_new(_A&&...) { return nullptr; }
template <typename... _A> inline void tinyasr_file_free(_A&&...) {}
template <typename... _A> inline int tinyasr_file_next(_A&&...) { return 0; }
template <typename... _A> inline void tinyasr_session_free(_A&&...) {}
template <typename... _A> inline int tinylid_num_languages(_A&&...) { return 0; }
template <typename... _A> inline const char* tinylid_language(_A&&...) { return "en"; }
template <typename... _A> inline void* SecAccessControlCreateWithFlags(_A&&...) { return nullptr; }
inline constexpr std::uint8_t MTFramingAbridged = 0;
inline constexpr std::uint8_t MTTransportAuto = 0;
inline constexpr std::uint8_t MTEventKindReleased = 0;
inline constexpr std::uint8_t MTNetworkUsageCellular = 1;
inline constexpr std::uint8_t MTProxyKindNone = 0;
struct MTWebEndpoint { const void* data = nullptr; std::size_t len = 0; MTWebEndpoint() = default; template <typename... _A> MTWebEndpoint(const _A&...) {} };
template <typename... _A> inline std::size_t mt_buffer_length(_A&&...) { return 0; }
template <typename... _A> inline const std::uint8_t* mt_buffer_data(_A&&...) { return nullptr; }
template <typename... _A> inline unsigned int CTFontGetUnitsPerEm(_A&&...) { return 1000; }
#ifndef AVEncoderBitRatePerChannelKey
#define AVEncoderBitRatePerChannelKey (::ftlc_objc::ns_string("AVEncoderBitRatePerChannelKey"))
#endif
inline constexpr std::uint32_t kCVPixelFormatType_64RGBAHalf = 0x52476841U;
template <typename... _A> inline Boolean CFDictionaryGetValueIfPresent(_A&&...) { return 0; }
inline constexpr std::int32_t kCMPersistentTrackID_Invalid = 0;
inline constexpr std::uint32_t kCMAttachmentMode_ShouldPropagate = 1;
#ifndef kCVImageBufferColorPrimariesKey
#define kCVImageBufferColorPrimariesKey (::ftlc_objc::ns_string("CVImageBufferColorPrimaries"))
#endif
#ifndef kCVImageBufferColorPrimaries_P3_D65
#define kCVImageBufferColorPrimaries_P3_D65 (::ftlc_objc::ns_string("P3_D65"))
#endif
#ifndef kCVImageBufferYCbCrMatrix_ITU_R_601_4
#define kCVImageBufferYCbCrMatrix_ITU_R_601_4 (::ftlc_objc::ns_string("ITU_R_601_4"))
#endif
#ifndef kCVImageBufferYCbCrMatrix_ITU_R_709_2
#define kCVImageBufferYCbCrMatrix_ITU_R_709_2 (::ftlc_objc::ns_string("ITU_R_709_2"))
#endif
#ifndef kCVImageBufferYCbCrMatrix_ITU_R_2020
#define kCVImageBufferYCbCrMatrix_ITU_R_2020 (::ftlc_objc::ns_string("ITU_R_2020"))
#endif
#ifndef kCVImageBufferTransferFunctionKey
#define kCVImageBufferTransferFunctionKey (::ftlc_objc::ns_string("CVImageBufferTransferFunction"))
#endif
#ifndef kCVBufferPropagatedAttachmentsKey
#define kCVBufferPropagatedAttachmentsKey (::ftlc_objc::ns_string("PropagatedAttachments"))
#endif
#ifndef kCIInputSharpnessKey
#define kCIInputSharpnessKey (::ftlc_objc::ns_string("inputSharpness"))
#endif
#ifndef kCGImagePropertyHEICSUnclampedDelayTime
#define kCGImagePropertyHEICSUnclampedDelayTime (::ftlc_objc::ns_string("UnclampedDelayTime"))
#endif
#ifndef kCGImagePropertyHEICSDelayTime
#define kCGImagePropertyHEICSDelayTime (::ftlc_objc::ns_string("DelayTime"))
#endif
#ifndef kIOSurfaceColorSpace
#define kIOSurfaceColorSpace (::ftlc_objc::ns_string("IOSurfaceColorSpace"))
#endif
#ifndef kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms
#define kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms (::ftlc_objc::ns_string("SampleDescriptionExtensionAtoms"))
#endif
#if TARGET_OS_IPHONE
inline constexpr unsigned long MTLPixelFormatRG16Float = 65;
#endif
struct MPSScaleTransform { double scaleX = 1.0, scaleY = 1.0, translateX = 0.0, translateY = 0.0; MPSScaleTransform() = default; MPSScaleTransform(double sx, double sy, double tx, double ty) : scaleX(sx), scaleY(sy), translateX(tx), translateY(ty) {} };
#ifndef kCMSampleBufferAttachmentKey_DroppedFrameReason
#define kCMSampleBufferAttachmentKey_DroppedFrameReason (::ftlc_objc::ns_string("DroppedFrameReason"))
#endif
#ifndef kCGImagePropertyHEICSDictionary
#define kCGImagePropertyHEICSDictionary (::ftlc_objc::ns_string("{HEICS}"))
#endif
#ifndef kIOSurfaceHeight
#define kIOSurfaceHeight (::ftlc_objc::ns_string("IOSurfaceHeight"))
#define kIOSurfaceBytesPerElement (::ftlc_objc::ns_string("IOSurfaceBytesPerElement"))
#define kIOSurfaceBytesPerRow (::ftlc_objc::ns_string("IOSurfaceBytesPerRow"))
#define kIOSurfaceAllocSize (::ftlc_objc::ns_string("IOSurfaceAllocSize"))
#define kIOSurfacePixelFormat (::ftlc_objc::ns_string("IOSurfacePixelFormat"))
#endif
template <typename... _A> inline void mt_session_destroy(_A&&...) {}
template <typename... _A> inline void mt_engine_set_network(_A&&...) {}
template <typename... _A> inline void mt_engine_set_network_available(_A&&...) {}
template <typename... _A> inline void mt_engine_reset_connections(_A&&...) {}
template <typename... _A> inline std::uint64_t mt_session_send(_A&&...) { return 0; }
template <typename... _A> inline void mt_session_set_addresses(_A&&...) {}
template <typename... _A> inline void mt_session_set_proxy(_A&&...) {}
template <typename... _A> inline void mt_session_set_paused(_A&&...) {}
template <typename... _A> inline void mt_stream_opened(_A&&...) {}
template <typename... _A> inline void mt_session_set_web_endpoint(_A&&...) {}
template <typename... _A> inline void mt_buffer_free(_A&&...) {}
inline constexpr std::int32_t MTProxyKindWeb = 2;
inline constexpr std::int32_t MTProxyKindMTProxy = 1;
inline constexpr std::int32_t MTProxyKindSocks5 = 0;
template <typename... _A> inline void* VTCompressionSessionGetPixelBufferPool(_A&&...) { return nullptr; }
template <typename... _A> inline void IOSurfaceSetValue(_A&&...) {}
template <typename... _A> inline CMTime CMSampleBufferGetDecodeTimeStamp(_A&&...) { return CMTime{}; }
template <typename... _A> inline std::int32_t CMSampleBufferCopyPCMDataIntoAudioBufferList(_A&&...) { return 0; }
template <typename _Q, typename _V> inline _V simd_act(const _Q&, const _V& v) { return v; }
template <typename _V> inline float simd_dot(const _V&, const _V&) { return 0.0f; }
template <typename... _A> inline bool CGColorSpaceUsesITUR_2100TF(_A&&...) { return false; }
#ifndef kCVImageBufferYCbCrMatrixKey
#define kCVImageBufferYCbCrMatrixKey (::ftlc_objc::ns_string("CVImageBufferYCbCrMatrix"))
#endif
template <typename... _A> inline bool CTFontManagerRegisterGraphicsFont(_A&&...) { return true; }
template <typename... _A> inline CTFontRef CTFontCreateWithGraphicsFont(_A&&...) { return nullptr; }
inline constexpr int kVTCouldNotFindVideoEncoderErr = -12908;
template <typename... _A> inline int VTCreateCGImageFromCVPixelBuffer(_A&&...) { return 0; }
template <typename... _A> inline CGPoint VNImagePointForNormalizedPoint(_A&&...) { return CGPoint{0, 0}; }
template <typename... _A> inline std::uint32_t CMFormatDescriptionGetMediaSubType(_A&&...) { return 0; }
template <typename... _A> inline CFDictionaryRef CMFormatDescriptionGetExtensions(_A&&...) { return nullptr; }
template <typename... _A> inline CFPropertyListRef CMFormatDescriptionGetExtension(_A&&...) { return nullptr; }
template <typename... _A> inline bool CMFormatDescriptionEqual(_A&&...) { return false; }
template <typename... _A> inline const AudioChannelLayout* CMAudioFormatDescriptionGetChannelLayout(_A&&...) { return nullptr; }
template <typename... _A> inline long vImageCopyBuffer(_A&&...) { return 0; }
template <typename... _A> inline long vImageFloodFill_Planar8(_A&&...) { return 0; }
#ifndef kCIInputContrastKey
#define kCIInputContrastKey (::ftlc_objc::ns_string("inputContrast"))
#define kCIInputMaskImageKey (::ftlc_objc::ns_string("inputMaskImage"))
#endif
#ifndef kIOSurfaceWidth
#define kIOSurfaceWidth (::ftlc_objc::ns_string("IOSurfaceWidth"))
#endif
#if TARGET_OS_IPHONE
inline constexpr std::uint64_t MTLPixelFormatRGBA8Unorm = 70;
#endif
#ifndef _SYS_NAMELEN
#define _SYS_NAMELEN 256
#endif
template <typename... _A> inline void* tinylid_load(_A&&...) { return nullptr; }
template <typename... _A> inline const char* tinyasr_file_lang(_A&&...) { return nullptr; }
inline const simd_double3x3 matrix_identity_double3x3{};
inline const simd_float4x4 matrix_identity_float4x4{};
using CCPBKDFAlgorithm = std::uint32_t;
using CCPseudoRandomAlgorithm = std::uint32_t;
struct SCNMatrix4 { float m[16]{}; };
template <typename... _A> inline SCNMatrix4 SCNMatrix4Translate(_A&&...) { return {}; }
template <typename... _A> inline SCNMatrix4 SCNMatrix4Scale(_A&&...) { return {}; }
template <typename... _A> inline SCNMatrix4 SCNMatrix4Rotate(_A&&...) { return {}; }
template <typename... _A> inline void debugPrint(_A&&...) {}
#ifndef AVChannelLayoutKey
#define AVChannelLayoutKey (::ftlc_objc::ns_string("AVChannelLayoutKey"))
#endif
template <typename... _A> inline void CFRunLoopAddTimer(_A&&...) {}
template <typename... _A> inline CTFontRef CTFontCreateForString(_A&&...) { return nullptr; }
template <typename... _A> inline long vImageConvert_ARGB8888To420Yp8_Cb8_Cr8(_A&&...) { return 0; }
template <typename... _A> inline long vImageExtractChannel_ARGB8888(_A&&...) { return 0; }
template <typename... _A> inline void CVMetalTextureCacheFlush(_A&&...) {}
template <typename... _A> inline int VTCopySupportedPropertyDictionaryForEncoder(_A&&...) { return 0; }
template <typename... _A> inline CGRect VNImageRectForNormalizedRect(_A&&...) { return CGRect{0, 0, 0, 0}; }
struct SCNVector4 { float x = 0, y = 0, z = 0, w = 0; };
inline SCNVector4 SCNVector4Make(float x, float y, float z, float w) { return {x, y, z, w}; }
struct MPSImageHistogramInfo { std::uint32_t numberOfHistogramEntries = 256; bool histogramForAlpha = false; simd_float4 minPixelValue{}; simd_float4 maxPixelValue{}; };
#ifndef kCIInputBackgroundImageKey
#define kCIInputBackgroundImageKey (::ftlc_objc::ns_string("inputBackgroundImage"))
#endif
#ifndef kVTProfileLevel_HEVC_Main_AutoLevel
#define kVTProfileLevel_HEVC_Main_AutoLevel (::ftlc_objc::ns_string("HEVC_Main_AutoLevel"))
#endif
struct nw_parameters_configure_protocol_block_t {
    nw_parameters_configure_protocol_block_t() = default;
    template <typename _F> nw_parameters_configure_protocol_block_t(const _F&) {}
    template <typename... _A> void operator()(_A&&...) const {}
};
using __DispatchData = void*;
inline void* _nw_content_context_default_message = nullptr;
inline constexpr int nw_connection_state_waiting = 1;
inline constexpr int nw_connection_state_preparing = 2;
inline constexpr int nw_connection_state_ready = 3;
inline constexpr int nw_connection_state_failed = 4;
inline constexpr int nw_connection_state_cancelled = 5;
template <typename... _A> inline void* nw_parameters_create(_A&&...) { return nullptr; }
template <typename... _A> inline void* nw_parameters_create_secure_tcp(_A&&...) { return nullptr; }
template <typename... _A> inline void* nw_connection_create(_A&&...) { return nullptr; }
template <typename... _A> inline void nw_connection_set_queue(_A&&...) {}
template <typename... _A> inline void nw_connection_set_state_changed_handler(_A&&...) {}
template <typename... _A> inline void nw_connection_start(_A&&...) {}
template <typename... _A> inline void* nw_tcp_create_options(_A&&...) { return nullptr; }
template <typename... _A> inline void* nw_parameters_copy_default_protocol_stack(_A&&...) { return nullptr; }
template <typename... _A> inline void nw_protocol_stack_set_transport_protocol(_A&&...) {}
template <typename... _A> inline void* nw_endpoint_create_host(_A&&...) { return nullptr; }
template <typename... _A> inline void nw_connection_send(_A&&...) {}
template <typename... _A> inline void nw_connection_receive(_A&&...) {}
template <typename... _A> inline void* nw_error_copy_cf_error(_A&&...) { return nullptr; }
template <typename... _A> inline int nw_error_get_error_domain(_A&&...) { return 0; }
template <typename... _A> inline int nw_error_get_error_code(_A&&...) { return 0; }
template <typename... _A> inline std::string CFErrorCopyDescription(_A&&...) { return {}; }
template <typename... _A> inline std::int64_t CFDataGetLength(_A&&...) { return 0; }
template <typename... _A> inline std::uint32_t notify_get_state(_A&&...) { return 0; }
inline constexpr std::uint32_t kvImageNoAllocate = 16;
template <typename... _A> inline CMTime CMClockMakeHostTimeFromSystemUnits(_A&&...) { return {}; }
template <typename... _A> inline void* CVBufferCopyAttachment(_A&&...) { return nullptr; }
inline const void* kCVImageBufferCGColorSpaceKey = nullptr;
template <typename... _A> inline CGColorSpaceRef CGColorSpaceCreateExtended(_A&&...) { return nullptr; }
inline const char* zlibVersion() { return "1.2.12"; }
template <typename... _A> inline OSStatus CMSampleBufferGetSampleTimingInfo(_A&&...) { return 0; }
inline constexpr std::uint32_t kCVPixelFormatType_OneComponent8 = 0x4C303038U;
inline constexpr std::uint32_t kAudioConverterPropertyChannelMixMap = 0x63686D78U;
inline constexpr int NOTIFY_TOKEN_INVALID = -1;
inline float UIAnimationDragCoefficient() { return 1.0f; }
inline constexpr std::int64_t UIKeyboardTypeASCIICapableNumberPad = 11;
#ifndef MKLaunchOptionsDirectionsModeWalking
inline const std::string MKLaunchOptionsDirectionsModeWalking{"MKLaunchOptionsDirectionsModeWalking"};
inline const std::string MKLaunchOptionsDirectionsModeTransit{"MKLaunchOptionsDirectionsModeTransit"};
inline const std::string MKLaunchOptionsDirectionsModeDriving{"MKLaunchOptionsDirectionsModeDriving"};
#endif

#endif  // FTLC_FW_COCOA_HPP
