#pragma once
#include <stdint.h>
#ifndef OS_UNFAIR_LOCK_INIT
typedef struct os_unfair_lock_s { uint32_t _os_unfair_lock_opaque; } os_unfair_lock;
typedef os_unfair_lock* os_unfair_lock_t;
#define OS_UNFAIR_LOCK_INIT {0}
static inline void os_unfair_lock_lock(os_unfair_lock_t lock) {
    if (!lock) return;
    while (__atomic_exchange_n(&lock->_os_unfair_lock_opaque, 1u, __ATOMIC_ACQUIRE) != 0) {}
}
static inline void os_unfair_lock_unlock(os_unfair_lock_t lock) {
    if (!lock) return;
    __atomic_store_n(&lock->_os_unfair_lock_opaque, 0u, __ATOMIC_RELEASE);
}
static inline int os_unfair_lock_trylock(os_unfair_lock_t lock) {
    if (!lock) return 1;
    return __atomic_exchange_n(&lock->_os_unfair_lock_opaque, 1u, __ATOMIC_ACQUIRE) == 0;
}
static inline void os_unfair_lock_assert_owner(const os_unfair_lock* lock) { (void)lock; }
static inline void os_unfair_lock_assert_not_owner(const os_unfair_lock* lock) { (void)lock; }
#endif
