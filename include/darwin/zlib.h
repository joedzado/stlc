#pragma once
#include <cstddef>
#include <cstdint>
#include "ftlc_objc.hpp"

using Bytef = unsigned char;
using uInt = unsigned int;
using uLong = unsigned long;
using uLongf = unsigned long;
using voidpf = void*;

struct z_stream_s {
    const Bytef* next_in;
    uInt avail_in;
    uLong total_in;
    Bytef* next_out;
    uInt avail_out;
    uLong total_out;
    const char* msg;
    void* state;
    void* (*zalloc)(void*, uInt, uInt);
    void (*zfree)(void*, void*);
    void* opaque;
    int data_type;
    uLong adler;
    uLong reserved;
};
using z_stream = z_stream_s;
using z_streamp = z_stream*;

#define ZLIB_VERSION "1.2.12"
#define Z_NO_FLUSH 0
#define Z_SYNC_FLUSH 2
#define Z_FINISH 4
#define Z_OK 0
#define Z_STREAM_END 1
#define Z_NEED_DICT 2
#define Z_ERRNO (-1)
#define Z_STREAM_ERROR (-2)
#define Z_DATA_ERROR (-3)
#define Z_MEM_ERROR (-4)
#define Z_BUF_ERROR (-5)
#define Z_VERSION_ERROR (-6)
#define Z_NO_COMPRESSION 0
#define Z_BEST_SPEED 1
#define Z_BEST_COMPRESSION 9
#define Z_DEFAULT_COMPRESSION (-1)
#define Z_DEFAULT_STRATEGY 0
#define Z_DEFLATED 8
#define Z_NULL 0
#define MAX_WBITS 15

namespace ftlc_zlib {
inline void* sym(const char* name) {
    static void* lib = ::ftlc_objc::load_framework("/usr/lib/libz.1.dylib");
    return lib ? ::ftlc_objc::dlsym(lib, name) : ::ftlc_objc::dlsym_default(name);
}
}
inline int inflateInit2_(z_streamp s, int wb, const char* v, int sz) {
    static auto f = reinterpret_cast<int(*)(z_streamp, int, const char*, int)>(ftlc_zlib::sym("inflateInit2_"));
    return f ? f(s, wb, v, sz) : Z_ERRNO;
}
inline int inflateInit_(z_streamp s, const char* v, int sz) {
    static auto f = reinterpret_cast<int(*)(z_streamp, const char*, int)>(ftlc_zlib::sym("inflateInit_"));
    return f ? f(s, v, sz) : Z_ERRNO;
}
inline int inflate(z_streamp s, int fl) {
    static auto f = reinterpret_cast<int(*)(z_streamp, int)>(ftlc_zlib::sym("inflate"));
    return f ? f(s, fl) : Z_ERRNO;
}
inline int inflateEnd(z_streamp s) {
    static auto f = reinterpret_cast<int(*)(z_streamp)>(ftlc_zlib::sym("inflateEnd"));
    return f ? f(s) : Z_OK;
}
inline int deflateInit2_(z_streamp s, int lvl, int meth, int wb, int ml, int strat, const char* v, int sz) {
    static auto f = reinterpret_cast<int(*)(z_streamp, int, int, int, int, int, const char*, int)>(ftlc_zlib::sym("deflateInit2_"));
    return f ? f(s, lvl, meth, wb, ml, strat, v, sz) : Z_ERRNO;
}
inline int deflateInit_(z_streamp s, int lvl, const char* v, int sz) {
    static auto f = reinterpret_cast<int(*)(z_streamp, int, const char*, int)>(ftlc_zlib::sym("deflateInit_"));
    return f ? f(s, lvl, v, sz) : Z_ERRNO;
}
inline int deflate(z_streamp s, int fl) {
    static auto f = reinterpret_cast<int(*)(z_streamp, int)>(ftlc_zlib::sym("deflate"));
    return f ? f(s, fl) : Z_ERRNO;
}
inline int deflateEnd(z_streamp s) {
    static auto f = reinterpret_cast<int(*)(z_streamp)>(ftlc_zlib::sym("deflateEnd"));
    return f ? f(s) : Z_OK;
}
inline uLong crc32(uLong crc, const Bytef* buf, uInt len) {
    static auto f = reinterpret_cast<uLong(*)(uLong, const Bytef*, uInt)>(ftlc_zlib::sym("crc32"));
    return f ? f(crc, buf, len) : 0;
}
#define inflateInit(s) inflateInit_((s), ZLIB_VERSION, (int)sizeof(z_stream))
#define inflateInit2(s, w) inflateInit2_((s), (w), ZLIB_VERSION, (int)sizeof(z_stream))
#define deflateInit(s, l) deflateInit_((s), (l), ZLIB_VERSION, (int)sizeof(z_stream))
#define deflateInit2(s, l, m, w, ml, st) deflateInit2_((s), (l), (m), (w), (ml), (st), ZLIB_VERSION, (int)sizeof(z_stream))
