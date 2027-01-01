#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t OSSpinLock;
#define OS_SPINLOCK_INIT 0

void OSSpinLockLock(volatile OSSpinLock* __lock);
bool OSSpinLockTry(volatile OSSpinLock* __lock);
void OSSpinLockUnlock(volatile OSSpinLock* __lock);

int32_t OSAtomicAdd32(int32_t __theAmount, volatile int32_t* __theValue);
int32_t OSAtomicAdd32Barrier(int32_t __theAmount, volatile int32_t* __theValue);
int64_t OSAtomicAdd64(int64_t __theAmount, volatile int64_t* __theValue);
int64_t OSAtomicAdd64Barrier(int64_t __theAmount, volatile int64_t* __theValue);
int32_t OSAtomicIncrement32(volatile int32_t* __theValue);
int32_t OSAtomicIncrement32Barrier(volatile int32_t* __theValue);
int32_t OSAtomicDecrement32(volatile int32_t* __theValue);
int32_t OSAtomicDecrement32Barrier(volatile int32_t* __theValue);
int64_t OSAtomicIncrement64(volatile int64_t* __theValue);
int64_t OSAtomicIncrement64Barrier(volatile int64_t* __theValue);
int64_t OSAtomicDecrement64(volatile int64_t* __theValue);
int64_t OSAtomicDecrement64Barrier(volatile int64_t* __theValue);
bool OSAtomicCompareAndSwap32(int32_t __oldValue, int32_t __newValue, volatile int32_t* __theValue);
bool OSAtomicCompareAndSwap32Barrier(int32_t __oldValue, int32_t __newValue, volatile int32_t* __theValue);
bool OSAtomicCompareAndSwap64(int64_t __oldValue, int64_t __newValue, volatile int64_t* __theValue);
bool OSAtomicCompareAndSwap64Barrier(int64_t __oldValue, int64_t __newValue, volatile int64_t* __theValue);
bool OSAtomicCompareAndSwapPtr(void* __oldValue, void* __newValue, void* volatile* __theValue);
bool OSAtomicCompareAndSwapPtrBarrier(void* __oldValue, void* __newValue, void* volatile* __theValue);
void OSMemoryBarrier(void);

#ifdef __cplusplus
}
#endif
