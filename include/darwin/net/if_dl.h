#pragma once
#include <cstddef>
#include <sys/types.h>

// Exact XNU arm64 ABI layout: sizeof(sockaddr_dl) == 20, offsetof(sdl_data) == 8
struct sockaddr_dl {
    unsigned char sdl_len;
    unsigned char sdl_family;
    unsigned short sdl_index;
    unsigned char sdl_type;
    unsigned char sdl_nlen;
    unsigned char sdl_alen;
    unsigned char sdl_slen;
    char sdl_data[12];
};

#define LLADDR(s) ((char*)(s) + offsetof(struct sockaddr_dl, sdl_data) + (s)->sdl_nlen)
