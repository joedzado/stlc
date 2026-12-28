#pragma once
#include <cstdint>

inline bool OSAtomicCompareAndSwapPtrBarrier(void* oldv, void* newv, void* volatile* theValue) {
    return __atomic_compare_exchange_n(theValue, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
inline bool OSAtomicCompareAndSwapPtr(void* oldv, void* newv, void* volatile* theValue) {
    return OSAtomicCompareAndSwapPtrBarrier(oldv, newv, theValue);
}
inline bool OSAtomicCompareAndSwap32Barrier(std::int32_t oldv, std::int32_t newv, volatile std::int32_t* theValue) {
    return __atomic_compare_exchange_n(theValue, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
inline bool OSAtomicCompareAndSwap64Barrier(std::int64_t oldv, std::int64_t newv, volatile std::int64_t* theValue) {
    return __atomic_compare_exchange_n(theValue, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
inline std::int32_t OSAtomicIncrement32Barrier(volatile std::int32_t* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
inline std::int32_t OSAtomicDecrement32Barrier(volatile std::int32_t* p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
inline std::int64_t OSAtomicIncrement64Barrier(volatile std::int64_t* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
inline std::int64_t OSAtomicDecrement64Barrier(volatile std::int64_t* p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
inline void OSMemoryBarrier() { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
