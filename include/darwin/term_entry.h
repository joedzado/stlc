#pragma once
#include <term.h>
#include <dlfcn.h>
#undef NUM_BOOLEANS
#undef NUM_NUMBERS
#undef NUM_STRINGS
#define NUM_BOOLEANS(tp) ((int)((tp)->num_Booleans))
#define NUM_NUMBERS(tp) ((int)((tp)->num_Numbers))
#define NUM_STRINGS(tp) ((int)((tp)->num_Strings))
static inline char* __ftlc_nc_name(const char* sym, int i) {
    auto** arr = static_cast<char**>(dlsym(RTLD_DEFAULT, sym));
    if (!arr || i < 0 || !arr[i]) return const_cast<char*>("");
    return arr[i];
}
#define ExtBoolname(tp, i, names) __ftlc_nc_name("boolnames", (i))
#define ExtNumname(tp, i, names) __ftlc_nc_name("numnames", (i))
#define ExtStrname(tp, i, names) __ftlc_nc_name("strnames", (i))
static char* const boolnames[1] = {nullptr};
static char* const numnames[1] = {nullptr};
static char* const strnames[1] = {nullptr};
