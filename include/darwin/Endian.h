#pragma once
#include <cstdint>
#include <libkern/OSByteOrder.h>

inline std::uint16_t EndianU16_BtoN(std::uint16_t v) { return OSSwapBigToHostInt16(v); }
inline std::uint16_t EndianU16_NtoB(std::uint16_t v) { return OSSwapHostToBigInt16(v); }
inline std::uint32_t EndianU32_BtoN(std::uint32_t v) { return OSSwapBigToHostInt32(v); }
inline std::uint32_t EndianU32_NtoB(std::uint32_t v) { return OSSwapHostToBigInt32(v); }
inline std::uint64_t EndianU64_BtoN(std::uint64_t v) { return OSSwapBigToHostInt64(v); }
inline std::uint64_t EndianU64_NtoB(std::uint64_t v) { return OSSwapHostToBigInt64(v); }
inline std::int16_t EndianS16_BtoN(std::int16_t v) { return static_cast<std::int16_t>(OSSwapBigToHostInt16(static_cast<std::uint16_t>(v))); }
inline std::int32_t EndianS32_BtoN(std::int32_t v) { return static_cast<std::int32_t>(OSSwapBigToHostInt32(static_cast<std::uint32_t>(v))); }
inline std::uint16_t EndianU16_LtoN(std::uint16_t v) { return v; }
inline std::uint32_t EndianU32_LtoN(std::uint32_t v) { return v; }
inline std::uint64_t EndianU64_LtoN(std::uint64_t v) { return v; }
