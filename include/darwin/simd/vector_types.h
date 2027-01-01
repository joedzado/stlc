#pragma once
#include <cstdint>

#ifndef __FTLC_SIMD_TYPES_DEFINED__
#define __FTLC_SIMD_TYPES_DEFINED__ 1

using simd_float1 = float;
using simd_double1 = double;
using simd_int1 = std::int32_t;
using simd_uint1 = std::uint32_t;

struct alignas(8) simd_float2 {
    float x = 0, y = 0;
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    simd_float2& operator*=(float s) { x *= s; y *= s; return *this; }
    simd_float2& operator*=(simd_float2 o) { x *= o.x; y *= o.y; return *this; }
    simd_float2& operator/=(float s) { x /= s; y /= s; return *this; }
    simd_float2& operator+=(simd_float2 o) { x += o.x; y += o.y; return *this; }
    simd_float2& operator-=(simd_float2 o) { x -= o.x; y -= o.y; return *this; }
};

struct simd_float3_raw {
    float x = 0, y = 0, z = 0;
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    simd_float3_raw& operator=(float s) { x = y = z = s; return *this; }
    simd_float3_raw& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    simd_float3_raw& operator*=(simd_float3_raw o) { x *= o.x; y *= o.y; z *= o.z; return *this; }
    simd_float3_raw& operator/=(float s) { x /= s; y /= s; z /= s; return *this; }
    simd_float3_raw& operator+=(simd_float3_raw o) { x += o.x; y += o.y; z += o.z; return *this; }
    simd_float3_raw& operator-=(simd_float3_raw o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};

struct alignas(16) simd_float3 {
    union {
        struct { float x, y, z, _pad; };
        struct { float r, g, b, _pad2; };
        struct { simd_float2 xy; float _z2, _pad3; };
        struct { simd_float3_raw xyz; float _pad4; };
    };
    simd_float3() : x(0), y(0), z(0), _pad(0) {}
    simd_float3(float a, float b, float c, float d = 0) : x(a), y(b), z(c), _pad(d) {}
    simd_float3(simd_float3_raw v) : x(v.x), y(v.y), z(v.z), _pad(0) {}
    operator simd_float3_raw() const { return {x, y, z}; }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    simd_float3& operator=(float s) { x = y = z = s; return *this; }
    simd_float3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    simd_float3& operator*=(simd_float3 o) { x *= o.x; y *= o.y; z *= o.z; return *this; }
    simd_float3& operator/=(float s) { x /= s; y /= s; z /= s; return *this; }
    simd_float3& operator+=(simd_float3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    simd_float3& operator-=(simd_float3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};

struct alignas(16) simd_float4 {
    union {
        struct { float x, y, z, w; };
        struct { float r, g, b, a; };
        struct { simd_float3_raw xyz; float _w3; };
        struct { simd_float3_raw rgb; float _a3; };
        struct { simd_float2 xy; simd_float2 zw; };
    };
    simd_float4() : x(0), y(0), z(0), w(0) {}
    simd_float4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    simd_float4(simd_float3_raw v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    simd_float4(simd_float3 v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    simd_float4& operator=(float s) { x = y = z = w = s; return *this; }
    simd_float4& operator*=(float s) { x *= s; y *= s; z *= s; w *= s; return *this; }
    simd_float4& operator*=(simd_float4 o) { x *= o.x; y *= o.y; z *= o.z; w *= o.w; return *this; }
    simd_float4& operator/=(float s) { x /= s; y /= s; z /= s; w /= s; return *this; }
    simd_float4& operator+=(simd_float4 o) { x += o.x; y += o.y; z += o.z; w += o.w; return *this; }
    simd_float4& operator-=(simd_float4 o) { x -= o.x; y -= o.y; z -= o.z; w -= o.w; return *this; }
};

struct alignas(8) simd_int2 { std::int32_t x = 0, y = 0; };
struct alignas(16) simd_int4 { std::int32_t x = 0, y = 0, z = 0, w = 0; };
struct alignas(8) simd_uint2 { std::uint32_t x = 0, y = 0; };
struct alignas(16) simd_uint3 { std::uint32_t x = 0, y = 0, z = 0, _pad = 0; };
struct alignas(16) simd_uint4 { std::uint32_t x = 0, y = 0, z = 0, w = 0; };
struct alignas(16) simd_double2 { double x = 0, y = 0; double& operator[](int i) { return (&x)[i]; } double operator[](int i) const { return (&x)[i]; } };
struct alignas(32) simd_double3 { double x = 0, y = 0, z = 0; double& operator[](int i) { return (&x)[i]; } double operator[](int i) const { return (&x)[i]; } };
struct alignas(16) simd_double4 { double x = 0, y = 0, z = 0, w = 0; double& operator[](int i) { return (&x)[i]; } double operator[](int i) const { return (&x)[i]; } };
struct alignas(4) simd_uchar4 { std::uint8_t x = 0, y = 0, z = 0, w = 0; };

using vector_float2 = simd_float2;
using vector_float3 = simd_float3;
using vector_float4 = simd_float4;
using vector_int2 = simd_int2;
using vector_int4 = simd_int4;
using vector_uint2 = simd_uint2;
using vector_uint3 = simd_uint3;
using vector_uint4 = simd_uint4;
using vector_double2 = simd_double2;
using vector_double4 = simd_double4;
using vector_uchar4 = simd_uchar4;
inline simd_float4 vector4(float x, float y, float z, float w) { return simd_float4{x, y, z, w}; }
inline simd_float4 vector4(simd_float3 v, float w) { return simd_float4{v.x, v.y, v.z, w}; }
inline float simd_mix(float a, float b, float t) { return a + (b - a) * t; }
inline double simd_mix(double a, double b, double t) { return a + (b - a) * t; }
inline simd_float2 simd_mix(simd_float2 a, simd_float2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
inline simd_float3 simd_mix(simd_float3 a, simd_float3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
inline simd_float4 simd_mix(simd_float4 a, simd_float4 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t}; }
inline simd_float4 simd_mix(simd_float4 a, simd_float4 b, simd_float4 t) { return {a.x + (b.x - a.x) * t.x, a.y + (b.y - a.y) * t.y, a.z + (b.z - a.z) * t.z, a.w + (b.w - a.w) * t.w}; }
inline simd_float3 simd_mix(simd_float3 a, simd_float3 b, simd_float3 t) { return {a.x + (b.x - a.x) * t.x, a.y + (b.y - a.y) * t.y, a.z + (b.z - a.z) * t.z}; }
inline simd_float2 simd_mix(simd_float2 a, simd_float2 b, simd_float2 t) { return {a.x + (b.x - a.x) * t.x, a.y + (b.y - a.y) * t.y}; }

struct alignas(16) simd_float2x2 { simd_float2 columns[2]{}; simd_float2& operator[](std::size_t i) { return columns[i]; } const simd_float2& operator[](std::size_t i) const { return columns[i]; } float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct alignas(16) simd_float3x3 { simd_float3 columns[3]{}; simd_float3& operator[](std::size_t i) { return columns[i]; } const simd_float3& operator[](std::size_t i) const { return columns[i]; } float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; } float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; } };
struct alignas(16) simd_float4x4 {
    simd_float4 columns[4]{};
    simd_float4x4() = default;
    template <typename _A0, typename... _As>
    requires (sizeof...(_As) > 0 || (!__is_same(std::decay_t<_A0>, simd_float4x4) && !requires(const _A0& _x) { _x._any_tag; }))
    simd_float4x4(const _A0&, const _As&...) {}
    simd_float4& operator[](std::size_t i) { return columns[i]; }
    const simd_float4& operator[](std::size_t i) const { return columns[i]; }
    float& operator[](std::size_t c, std::size_t r) { return columns[c][r]; }
    float operator[](std::size_t c, std::size_t r) const { return columns[c][r]; }
};
using matrix_float2x2 = simd_float2x2;
using matrix_float3x3 = simd_float3x3;
using matrix_float4x4 = simd_float4x4;

inline simd_float2 simd_make_float2(float x, float y) { return {x, y}; }
inline simd_float3 simd_make_float3(float x, float y, float z) { return {x, y, z, 0.0f}; }
inline simd_float4 simd_make_float4(float x, float y, float z, float w) { return {x, y, z, w}; }
inline simd_uint2 simd_make_uint2(std::uint32_t x, std::uint32_t y) { return {x, y}; }
inline simd_uint4 simd_make_uint4(std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t w) { return {x, y, z, w}; }
inline simd_int2 simd_make_int2(std::int32_t x, std::int32_t y) { return {x, y}; }
inline simd_uchar4 simd_make_uchar4(std::uint8_t x, std::uint8_t y, std::uint8_t z, std::uint8_t w) { return {x, y, z, w}; }
inline float simd_dot(simd_float2 a, simd_float2 b) { return a.x * b.x + a.y * b.y; }
inline float simd_dot(simd_float3 a, simd_float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float simd_dot(simd_float4 a, simd_float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline double simd_dot(simd_double2 a, simd_double2 b) { return a.x * b.x + a.y * b.y; }
inline double simd_dot(simd_double4 a, simd_double4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline simd_float2 operator+(simd_float2 a, simd_float2 b) { return {a.x+b.x, a.y+b.y}; }
inline simd_float2 operator-(simd_float2 a, simd_float2 b) { return {a.x-b.x, a.y-b.y}; }
inline simd_float2 operator*(simd_float2 a, float s) { return {a.x*s, a.y*s}; }
inline simd_float2 operator*(float s, simd_float2 a) { return {a.x*s, a.y*s}; }
inline simd_float2 operator*(simd_float2 a, simd_float2 b) { return {a.x*b.x, a.y*b.y}; }
inline simd_float2 operator/(simd_float2 a, float s) { return {a.x/s, a.y/s}; }
inline simd_float2 operator/(float s, simd_float2 a) { return {s/a.x, s/a.y}; }
inline simd_float2 operator/(double s, simd_float2 a) { return {static_cast<float>(s)/a.x, static_cast<float>(s)/a.y}; }
inline simd_float2 operator/(simd_float2 a, double s) { return {a.x/static_cast<float>(s), a.y/static_cast<float>(s)}; }
inline simd_float2 operator*(double s, simd_float2 a) { return {static_cast<float>(s)*a.x, static_cast<float>(s)*a.y}; }
inline simd_float2 operator*(simd_float2 a, double s) { return {a.x*static_cast<float>(s), a.y*static_cast<float>(s)}; }
inline simd_float2 operator/(simd_float2 a, simd_float2 b) { return {a.x/b.x, a.y/b.y}; }
inline simd_float3 operator+(simd_float3 a, simd_float3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline simd_float3 operator-(simd_float3 a, simd_float3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline simd_float3 operator*(simd_float3 a, float s) { return {a.x*s, a.y*s, a.z*s}; }
inline simd_float3 operator*(float s, simd_float3 a) { return {a.x*s, a.y*s, a.z*s}; }
inline simd_float3 operator*(simd_float3 a, simd_float3 b) { return {a.x*b.x, a.y*b.y, a.z*b.z}; }
inline simd_float3 operator/(simd_float3 a, float s) { return {a.x/s, a.y/s, a.z/s}; }
inline simd_float3 operator+(simd_float3_raw a, simd_float3_raw b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline simd_float3 operator-(simd_float3_raw a, simd_float3_raw b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline simd_float3 operator*(simd_float3_raw a, float s) { return {a.x*s, a.y*s, a.z*s}; }
inline simd_float3 operator*(float s, simd_float3_raw a) { return {a.x*s, a.y*s, a.z*s}; }
inline simd_float3 operator/(simd_float3_raw a, float s) { return {a.x/s, a.y/s, a.z/s}; }
inline simd_float4 operator+(simd_float4 a, simd_float4 b) { return {a.x+b.x, a.y+b.y, a.z+b.z, a.w+b.w}; }
inline simd_float4 operator-(simd_float4 a, simd_float4 b) { return {a.x-b.x, a.y-b.y, a.z-b.z, a.w-b.w}; }
inline simd_float4 operator*(simd_float4 a, float s) { return {a.x*s, a.y*s, a.z*s, a.w*s}; }
inline simd_float4 operator*(float s, simd_float4 a) { return {a.x*s, a.y*s, a.z*s, a.w*s}; }
inline simd_float4 operator*(simd_float4 a, simd_float4 b) { return {a.x*b.x, a.y*b.y, a.z*b.z, a.w*b.w}; }
inline simd_float4 operator/(simd_float4 a, float s) { return {a.x/s, a.y/s, a.z/s, a.w/s}; }
inline bool simd_equal(simd_float2 a, simd_float2 b) { return a.x == b.x && a.y == b.y; }
inline bool simd_equal(simd_float3 a, simd_float3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
inline bool simd_equal(simd_float4 a, simd_float4 b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w; }
inline bool simd_equal(simd_uint2 a, simd_uint2 b) { return a.x == b.x && a.y == b.y; }
inline bool simd_equal(simd_int2 a, simd_int2 b) { return a.x == b.x && a.y == b.y; }

#endif  // __FTLC_SIMD_TYPES_DEFINED__
