#pragma once
#include <cstddef>
#ifndef PAGE_SIZE
#define PAGE_SIZE 16384
#endif
#ifndef PAGE_MASK
#define PAGE_MASK (PAGE_SIZE - 1)
#endif
#ifndef vm_page_size
inline std::size_t vm_page_size = 16384;
#endif
