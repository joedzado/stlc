#pragma once
#include <cstring>
inline int apr_base64_encode_len(int len) { return ((len + 2) / 3) * 4 + 1; }
inline int apr_base64_decode_len(const char* bufcoded) { return static_cast<int>(std::strlen(bufcoded)) * 3 / 4 + 4; }
inline int apr_base64_encode_binary(char* encoded, const unsigned char* string, int len) {
    static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int i = 0, o = 0;
    while (i < len) {
        unsigned int a = string[i++];
        unsigned int b = (i < len) ? string[i++] : 0;
        unsigned int c = (i < len) ? string[i++] : 0;
        unsigned int t = (a << 16) | (b << 8) | c;
        encoded[o++] = kB64[(t >> 18) & 63];
        encoded[o++] = kB64[(t >> 12) & 63];
        encoded[o++] = (i > len + 1) ? '=' : kB64[(t >> 6) & 63];
        encoded[o++] = (i > len) ? '=' : kB64[t & 63];
    }
    encoded[o] = '\0';
    return o + 1;
}
inline int apr_base64_encode(char* encoded, const char* string, int len) {
    return apr_base64_encode_binary(encoded, reinterpret_cast<const unsigned char*>(string), len);
}
inline int apr_base64_decode_binary(unsigned char* bufplain, const char* bufcoded) {
    auto val = [](unsigned char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    int o = 0;
    unsigned int acc = 0;
    int bits = 0;
    for (const char* p = bufcoded; *p && *p != '='; ++p) {
        int v = val(static_cast<unsigned char>(*p));
        if (v < 0) continue;
        acc = (acc << 6) | static_cast<unsigned int>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bufplain[o++] = static_cast<unsigned char>((acc >> bits) & 0xFF);
        }
    }
    return o;
}
inline int apr_base64_decode(char* bufplain, const char* bufcoded) {
    return apr_base64_decode_binary(reinterpret_cast<unsigned char*>(bufplain), bufcoded);
}
