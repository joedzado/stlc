#pragma once
#ifndef DARWIN_COMPAT_H
#define DARWIN_COMPAT_H

#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif

#include <fcntl.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifndef __DARWIN_STRUCT_STAT64
#define st_birthtimespec st_ctimespec
#endif

#ifndef O_EXLOCK
#define O_EXLOCK 0x00000020
#endif
#ifndef O_SHLOCK
#define O_SHLOCK 0x00000010
#endif
#ifndef P_tmpdir
#define P_tmpdir "/var/tmp/"
#endif
#ifndef LOG_MASK
#define LOG_MASK(pri) (1 << (pri))
#endif
#ifndef LOG_UPTO
#define LOG_UPTO(pri) ((1 << ((pri) + 1)) - 1)
#endif
#ifndef LOG_DEBUG
#define LOG_DEBUG 7
#endif
#ifndef OPEN_MAX
#define OPEN_MAX 10240
#endif
#ifndef VDSUSP
#define VDSUSP 11
#endif
#ifndef _PATH_DEFPATH
#define _PATH_DEFPATH "/usr/bin:/bin"
#endif
#ifndef _PATH_BSHELL
#define _PATH_BSHELL "/bin/sh"
#endif
#ifndef _PATH_STDPATH
#define _PATH_STDPATH "/usr/bin:/bin:/usr/sbin:/sbin"
#endif
#ifndef P_CONTROLT
#define P_CONTROLT 0x00000002
#endif
#ifndef AF_LINK
#define AF_LINK 18
#endif
#ifndef SOL_LOCAL
#define SOL_LOCAL 0
#endif
#ifndef LOCAL_PEERTOKEN
#define LOCAL_PEERTOKEN 0x006
#endif
#ifndef RENAME_SWAP
#define RENAME_SWAP 0x00000002
#endif
#ifndef RENAME_EXCL
#define RENAME_EXCL 0x00000004
#endif
#ifndef ENOPOLICY
#define ENOPOLICY 108
#endif
#ifndef ENOTCAPABLE
#define ENOTCAPABLE 109
#endif
#ifndef ENOATTR
#define ENOATTR 93
#endif
#ifndef EQFULL
#define EQFULL 106
#endif
#ifndef VSTATUS
#define VSTATUS 18
#endif
#ifndef _POSIX_OPEN_MAX
#define _POSIX_OPEN_MAX 20
#endif
#ifndef POSIX_SPAWN_CLOEXEC_DEFAULT
#define POSIX_SPAWN_CLOEXEC_DEFAULT 0x4000
#endif
#ifndef POSIX_SPAWN_SETEXEC
#define POSIX_SPAWN_SETEXEC 0x0040
#endif
#ifndef MAXCOMLEN
#define MAXCOMLEN 16
#endif
#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN 256
#endif
#ifndef O_EVTONLY
#define O_EVTONLY 0x00008000
#endif
#ifndef MNT_ROOTFS
#define MNT_ROOTFS 0x00004000
#endif
#ifndef CTL_NET
#define CTL_NET 4
#endif
#ifndef PF_ROUTE
#define PF_ROUTE 17
#endif
#ifndef NET_RT_IFLIST2
#define NET_RT_IFLIST2 6
#endif
#ifndef XATTR_NOFOLLOW
#define XATTR_NOFOLLOW 0x0001
#endif
#ifndef OS_LOG_TYPE_DEBUG
#define OS_LOG_TYPE_DEBUG 0x02
#define os_log_with_type(log, type, ...) ((void)0)
#endif
#ifndef NSRectToCGRect
#define NSRectToCGRect(r) (r)
#define NSRectFromCGRect(r) (r)
#define NSPointToCGPoint(p) (p)
#define NSPointFromCGPoint(p) (p)
#define NSSizeToCGSize(s) (s)
#define NSSizeFromCGSize(s) (s)
#endif
#ifndef NSMapTableObjectPointerPersonality
#define NSMapTableObjectPointerPersonality (1UL << 9)
#endif
#ifndef NSAssert2
#define NSAssert1(cond, ...) ((void)(cond))
#define NSAssert2(cond, ...) ((void)(cond))
#define NSAssert3(cond, ...) ((void)(cond))
#define NSAssert4(cond, ...) ((void)(cond))
#define NSAssert5(cond, ...) ((void)(cond))
#define NSCAssert1(cond, ...) ((void)(cond))
#define NSCAssert2(cond, ...) ((void)(cond))
#endif
#ifndef KERN_PROCARGS2
#define KERN_PROCARGS2 49
#endif
#ifndef KERN_BOOTTIME
#define KERN_BOOTTIME 21
#endif
#ifndef PROC_PIDTASKALLINFO
#define PROC_PIDTASKALLINFO 2
#endif
#ifndef PROC_PIDLISTFDS
#define PROC_PIDLISTFDS 1
#endif
#ifndef PROC_PIDLISTFILEPORTS
#define PROC_PIDLISTFILEPORTS 13
#endif
#ifndef NSDragOperationEvery
#define NSDragOperationEvery (~0UL)
#endif
#ifndef LONG_LONG_MIN
#define LONG_LONG_MIN (-9223372036854775807LL - 1)
#endif
#ifndef LONG_LONG_MAX
#define LONG_LONG_MAX 9223372036854775807LL
#endif
#ifndef ULONG_LONG_MAX
#define ULONG_LONG_MAX 18446744073709551615ULL
#endif
#ifndef OSSwapLittleToHostInt16
#define OSSwapLittleToHostInt16(x) ((uint16_t)(x))
#define OSSwapLittleToHostInt32(x) ((uint32_t)(x))
#define OSSwapLittleToHostInt64(x) ((uint64_t)(x))
#define OSSwapHostToLittleInt16(x) ((uint16_t)(x))
#define OSSwapHostToLittleInt32(x) ((uint32_t)(x))
#define OSSwapHostToLittleInt64(x) ((uint64_t)(x))
#define OSSwapBigToHostInt16(x) __builtin_bswap16((uint16_t)(x))
#define OSSwapBigToHostInt32(x) __builtin_bswap32((uint32_t)(x))
#define OSSwapBigToHostInt64(x) __builtin_bswap64((uint64_t)(x))
#define OSSwapHostToBigInt16(x) __builtin_bswap16((uint16_t)(x))
#define OSSwapHostToBigInt32(x) __builtin_bswap32((uint32_t)(x))
#define OSSwapHostToBigInt64(x) __builtin_bswap64((uint64_t)(x))
#endif
#ifndef OS_UNFAIR_LOCK_INIT
#include <os/lock.h>
#endif
#ifndef WCOREDUMP
#define WCOREDUMP(x) (((x) & 0200) != 0)
#endif
#ifndef iswascii
#define iswascii(c) (((unsigned int)(c)) <= 0x7FU)
#endif
#ifndef NS_AVAILABLE_MAC
#define NS_AVAILABLE_MAC(...)
#define NS_AVAILABLE(...)
#define NS_DEPRECATED_MAC(...)
#define NS_DEPRECATED(...)
#define NS_SWIFT_SENDABLE
#define NS_SWIFT_NONISOLATED
#define NS_SWIFT_UI_ACTOR
#endif
#ifndef __cplusplus
#ifndef _Atomic
#define _Atomic(T) T
#endif
#endif

#ifdef __cplusplus
extern "C" {
struct termios;
struct winsize;
int openpty(int*, int*, char*, struct termios*, struct winsize*);
}
#ifndef __OBJC__
#define __OBJC__ 1
#endif
#ifndef CF_EXTERN_C_BEGIN
#define CF_EXTERN_C_BEGIN extern "C" {
#define CF_EXTERN_C_END }
#endif
#else
#ifndef CF_EXTERN_C_BEGIN
#define CF_EXTERN_C_BEGIN
#define CF_EXTERN_C_END
#endif
#endif

#ifndef FOUNDATION_EXTERN
#define FOUNDATION_EXTERN extern
#endif
#ifndef APPKIT_EXTERN
#define APPKIT_EXTERN extern
#endif
#ifndef NS_ASSUME_NONNULL_BEGIN
#define NS_ASSUME_NONNULL_BEGIN
#define NS_ASSUME_NONNULL_END
#endif
#ifndef NS_ENUM
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#define NS_ENUM(_type, _name) enum _name : _type _name; enum _name : _type
#else
#define NS_ENUM(_type, _name) _type _name; enum : _type
#endif
#endif
#ifndef NS_OPTIONS
#define NS_OPTIONS(_type, _name) _type _name; enum : _type
#endif
#ifndef NS_CLOSED_ENUM
#define NS_CLOSED_ENUM(_type, _name) NS_ENUM(_type, _name)
#endif
#ifndef CF_ENUM
#define CF_ENUM(_type, _name) NS_ENUM(_type, _name)
#endif
#ifndef CF_OPTIONS
#define CF_OPTIONS(_type, _name) NS_OPTIONS(_type, _name)
#endif
#ifndef NS_INLINE
#ifdef __cplusplus
#define NS_INLINE inline
#else
#define NS_INLINE static inline
#endif
#endif
#ifndef NS_NOESCAPE
#define NS_NOESCAPE
#endif
#ifndef NS_WARN_UNUSED_RESULT
#define NS_WARN_UNUSED_RESULT
#endif
#ifndef NS_VALID_UNTIL_END_OF_SCOPE
#define NS_VALID_UNTIL_END_OF_SCOPE
#endif
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#ifndef __bridge
#define __bridge
#define __bridge_retained
#define __bridge_transfer
#endif
#ifndef YES
#define YES true
#endif
#ifndef NO
#define NO false
#endif
#ifndef isnumber
#define isnumber(c) isdigit((unsigned char)(c))
#endif
#ifndef restrict
#define restrict __restrict__
#endif
#ifndef _Thread_local
#define _Thread_local thread_local
#endif
#ifndef __auto_type
#define __auto_type auto
#endif
#ifndef FOUNDATION_EXPORT
#define FOUNDATION_EXPORT extern
#endif
#ifndef __builtin_available
#define __builtin_available(...) 1
#endif
#ifndef CF_RETURNS_RETAINED
#define CF_RETURNS_RETAINED
#define CF_RETURNS_NOT_RETAINED
#define CF_CONSUMED
#endif
#ifndef __Check_Compile_Time
#define __Check_Compile_Time(expr) static_assert(expr, #expr)
#endif
#ifndef sin_len
#define sin_len sin_zero[0]
#define sin6_len sin6_flowinfo
#endif
#ifdef __cplusplus
extern "C" int pthread_main_np(void);
#else
int pthread_main_np(void);
#endif
#ifndef htonll
#define htonll(x) __builtin_bswap64((uint64_t)(x))
#define ntohll(x) __builtin_bswap64((uint64_t)(x))
#endif
#ifdef __cplusplus
#include <memory>
#include <type_traits>
template <typename T> inline bool operator==(long, const std::shared_ptr<T>& p) { return !p; }
template <typename T> inline bool operator!=(long, const std::shared_ptr<T>& p) { return static_cast<bool>(p); }
template <typename T> inline bool operator==(const std::shared_ptr<T>& p, long) { return !p; }
template <typename T> inline bool operator!=(const std::shared_ptr<T>& p, long) { return static_cast<bool>(p); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline T atomic_fetch_or(T* obj, U val) { return __atomic_fetch_or(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline T atomic_fetch_and(T* obj, U val) { return __atomic_fetch_and(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline T atomic_fetch_add(T* obj, U val) { return __atomic_fetch_add(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline T atomic_fetch_sub(T* obj, U val) { return __atomic_fetch_sub(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline bool atomic_compare_exchange_strong(T* obj, T* expected, U desired) {
    T des = static_cast<T>(desired);
    return __atomic_compare_exchange_n(obj, expected, des, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline bool atomic_compare_exchange_strong_explicit(T* obj, T* expected, U desired, M succ, M fail) {
    T des = static_cast<T>(desired);
    return __atomic_compare_exchange_n(obj, expected, des, false, static_cast<int>(succ), static_cast<int>(fail));
}
template <typename T, typename U> requires (!std::is_class_v<T>)
inline bool atomic_compare_exchange_weak(T* obj, T* expected, U desired) {
    T des = static_cast<T>(desired);
    return __atomic_compare_exchange_n(obj, expected, des, true, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline bool atomic_compare_exchange_weak_explicit(T* obj, T* expected, U desired, M succ, M fail) {
    T des = static_cast<T>(desired);
    return __atomic_compare_exchange_n(obj, expected, des, true, static_cast<int>(succ), static_cast<int>(fail));
}
template <typename T> requires (!std::is_class_v<T>)
inline T atomic_load(const T* obj) { return __atomic_load_n(obj, __ATOMIC_SEQ_CST); }
template <typename T, typename M> requires (!std::is_class_v<T>)
inline T atomic_load_explicit(const T* obj, M order) { return __atomic_load_n(obj, static_cast<int>(order)); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline void atomic_store(T* obj, U val) { __atomic_store_n(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline void atomic_store_explicit(T* obj, U val, M order) { __atomic_store_n(obj, static_cast<T>(val), static_cast<int>(order)); }
template <typename T, typename U> requires (!std::is_class_v<T>)
inline T atomic_exchange(T* obj, U val) { return __atomic_exchange_n(obj, static_cast<T>(val), __ATOMIC_SEQ_CST); }
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline T atomic_exchange_explicit(T* obj, U val, M order) { return __atomic_exchange_n(obj, static_cast<T>(val), static_cast<int>(order)); }
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline T atomic_fetch_add_explicit(T* obj, U val, M order) { return __atomic_fetch_add(obj, static_cast<T>(val), static_cast<int>(order)); }
template <typename T, typename U, typename M> requires (!std::is_class_v<T>)
inline T atomic_fetch_sub_explicit(T* obj, U val, M order) { return __atomic_fetch_sub(obj, static_cast<T>(val), static_cast<int>(order)); }
#endif
#ifndef API_AVAILABLE
#define API_AVAILABLE(...)
#define API_UNAVAILABLE(...)
#define API_DEPRECATED(...)
#define API_DEPRECATED_WITH_REPLACEMENT(...)
#endif
#ifndef __nullable
#define __nullable
#define __nonnull
#define __kindof
#define __strong
#define __weak
#define __unsafe_unretained
#define __autoreleasing
#define __block
#define nullable
#define nonnull
#define _Nullable
#define _Nonnull
#define _Null_unspecified
#endif
#ifndef CG_EXTERN
#ifdef __cplusplus
#define CG_EXTERN extern "C"
#else
#define CG_EXTERN extern
#endif
#endif
#ifndef CG_EXTERN_C_BEGIN
#define CG_EXTERN_C_BEGIN
#define CG_EXTERN_C_END
#endif
#ifndef AVAILABLE_MAC_OS_X_VERSION_10_0_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_0_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_1_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_2_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_3_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_4_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_5_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_6_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_7_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_8_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_9_AND_LATER
#define AVAILABLE_MAC_OS_X_VERSION_10_10_AND_LATER
#define DEPRECATED_IN_MAC_OS_X_VERSION_10_5_AND_LATER
#define DEPRECATED_IN_MAC_OS_X_VERSION_10_6_AND_LATER
#define DEPRECATED_IN_MAC_OS_X_VERSION_10_7_AND_LATER
#define DEPRECATED_IN_MAC_OS_X_VERSION_10_8_AND_LATER
#endif
#ifdef __cplusplus
extern "C" {
#endif
void __assert_rtn(const char*, const char*, int, const char*) __attribute__((noreturn));
int task_info(unsigned int, int, void*, unsigned int*);
#ifdef __cplusplus
}
#endif

#ifndef CLOCK_UPTIME_RAW
#define CLOCK_UPTIME_RAW 8
#endif
#ifndef NODEV
#define NODEV ((dev_t)-1)
#endif
#ifdef __cplusplus
extern "C" {
#endif
int getpeereid(int fildes, uid_t* euid, gid_t* egid);
int mkstemps(char* path, int slen);
int renameat(int fromfd, const char* from, int tofd, const char* to);
int renamex_np(const char* from, const char* to, unsigned int flags);
ssize_t getxattr(const char* path, const char* name, void* value, size_t size, uint32_t position, int options);
char* fgetln(void* stream, size_t* len);
void* reallocf(void* ptr, size_t size);
uint64_t clock_gettime_nsec_np(int clock_id);
void qsort(void* base, size_t nel, size_t width, int (*compar)(const void*, const void*));
#ifdef __cplusplus
}
#if defined(FTLC_MACHO_SHARD) && !defined(FTLC_MACHO_SHARD_IMPL)
extern "C" void** ftlc_qsort_b_tls();
template <typename F>
inline void qsort_b(void* base, size_t nel, size_t width, F&& cmp) {
    void** slot = ftlc_qsort_b_tls();
    void* prev = *slot;
    *slot = const_cast<void*>(static_cast<const void*>(&cmp));
    qsort(base, nel, width, [](const void* a, const void* b) -> int {
        return (*reinterpret_cast<const std::remove_reference_t<F>*>(*ftlc_qsort_b_tls()))(a, b);
    });
    *slot = prev;
}
#else
template <typename F>
inline void qsort_b(void* base, size_t nel, size_t width, F&& cmp) {
    static thread_local void* tls_fn = nullptr;
    auto prev = tls_fn;
    tls_fn = const_cast<void*>(static_cast<const void*>(&cmp));
    qsort(base, nel, width, [](const void* a, const void* b) -> int {
        return (*reinterpret_cast<const std::remove_reference_t<F>*>(tls_fn))(a, b);
    });
    tls_fn = prev;
}
#endif
#endif

#endif
