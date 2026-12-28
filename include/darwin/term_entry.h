#pragma once
#include <term.h>
#undef NUM_BOOLEANS
#undef NUM_NUMBERS
#undef NUM_STRINGS
#define NUM_BOOLEANS(tp) ((int)((tp)->num_Booleans))
#define NUM_NUMBERS(tp) ((int)((tp)->num_Numbers))
#define NUM_STRINGS(tp) ((int)((tp)->num_Strings))
#define ExtBoolname(tp, i, names) ((names)[i])
#define ExtNumname(tp, i, names) ((names)[i])
#define ExtStrname(tp, i, names) ((names)[i])
static char* const boolnames[64] = {nullptr};
static char* const numnames[64] = {nullptr};
static char* const strnames[512] = {nullptr};
