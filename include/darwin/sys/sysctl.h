#pragma once
#include <cstddef>
#include <cstdint>
#include <sys/time.h>
#include <sys/types.h>

#ifndef CTL_KERN
#define CTL_KERN 1
#endif
#ifndef CTL_VM
#define CTL_VM 2
#endif
#ifndef CTL_NET
#define CTL_NET 4
#endif
#ifndef CTL_HW
#define CTL_HW 6
#endif

#ifndef KERN_OSTYPE
#define KERN_OSTYPE 1
#define KERN_OSRELEASE 2
#define KERN_MAXPROC 6
#define KERN_ARGMAX 8
#define KERN_PROC 14
#define KERN_PROCARGS 38
#define KERN_PROCARGS2 49
#endif

#ifndef KERN_PROC_ALL
#define KERN_PROC_ALL 0
#define KERN_PROC_PID 1
#define KERN_PROC_PGRP 2
#define KERN_PROC_SESSION 3
#define KERN_PROC_TTY 4
#define KERN_PROC_UID 5
#define KERN_PROC_RUID 6
#define KERN_PROC_LCID 7
#endif

#ifndef HW_MACHINE
#define HW_MACHINE 1
#define HW_MODEL 2
#define HW_NCPU 3
#define HW_PHYSMEM 5
#define HW_USERMEM 6
#define HW_PAGESIZE 7
#define HW_MEMSIZE 24
#endif

#ifndef NET_RT_DUMP
#define NET_RT_DUMP 1
#define NET_RT_FLAGS 2
#define NET_RT_IFLIST 3
#define NET_RT_IFLIST2 6
#endif

#ifndef SIDL
#define SIDL 1
#define SRUN 2
#define SSLEEP 3
#define SSTOP 4
#define SZOMB 5
#endif

#ifndef P_ADVLOCK
#define P_ADVLOCK 0x00000001
#define P_CONTROLT 0x00000002
#define P_LP64 0x00000004
#define P_NOCLDSTOP 0x00000008
#define P_PPWAIT 0x00000010
#define P_EXEC 0x00004000
#endif

#ifndef MAXCOMLEN
#define MAXCOMLEN 16
#endif
#ifndef NGROUPS
#define NGROUPS 16
#endif

struct proc;
struct session;
struct pgrp;
struct sigacts;
struct vnode;
struct user;
struct ucred;
struct rusage;

struct vmspace {
    int32_t dummy;
    char* dummy2;
    int32_t dummy3[5];
    char* dummy4[3];
};

// Exact XNU arm64 ABI layout: sizeof(extern_proc) == 296
struct extern_proc {
    union {
        struct {
            struct proc* __p_forw;
            struct proc* __p_back;
        } p_st1;
        struct timeval __p_starttime;
    } p_un;
#define p_forw p_un.p_st1.__p_forw
#define p_back p_un.p_st1.__p_back
#define p_starttime p_un.__p_starttime
    struct vmspace* p_vmspace;
    struct sigacts* p_sigacts;
    int p_flag;
    char p_stat;
    pid_t p_pid;
    pid_t p_oppid;
    int p_dupfd;
    char* user_stack;
    void* exit_thread;
    int p_debugger;
    int sigwait;
    unsigned int p_estcpu;
    int p_cpticks;
    uint32_t p_pctcpu;
    void* p_wchan;
    char* p_wmesg;
    unsigned int p_swtime;
    unsigned int p_slptime;
    struct itimerval p_realtimer;
    struct timeval p_rtime;
    uint64_t p_uticks;
    uint64_t p_sticks;
    uint64_t p_iticks;
    int p_traceflag;
    struct vnode* p_tracep;
    int p_siglist;
    struct vnode* p_textvp;
    int p_holdcnt;
    uint32_t p_sigmask;
    uint32_t p_sigignore;
    uint32_t p_sigcatch;
    unsigned char p_priority;
    unsigned char p_usrpri;
    char p_nice;
    char p_comm[MAXCOMLEN + 1];
    struct pgrp* p_pgrp;
    struct user* p_addr;
    unsigned short p_xstat;
    unsigned short p_acflag;
    struct rusage* p_ru;
};

struct _pcred {
    char pc_lock[72];
    struct ucred* pc_ucred;
    uid_t p_ruid;
    uid_t p_svuid;
    gid_t p_rgid;
    gid_t p_svgid;
    int p_refcnt;
};

struct _ucred {
    int32_t cr_ref;
    uid_t cr_uid;
    short cr_ngroups;
    gid_t cr_groups[NGROUPS];
};

// Exact XNU arm64 ABI layout: sizeof(kinfo_proc) == 648
struct kinfo_proc {
    struct extern_proc kp_proc;
    struct eproc {
        struct proc* e_paddr;
        struct session* e_sess;
        struct _pcred e_pcred;
        struct _ucred e_ucred;
        struct vmspace e_vm;
        pid_t e_ppid;
        pid_t e_pgid;
        short e_jobc;
        dev_t e_tdev;
        pid_t e_tpgid;
        struct session* e_tsess;
        char e_wmesg[8];
        int32_t e_xsize;
        short e_xrssize;
        short e_xccount;
        short e_xswrss;
        int32_t e_flag;
        char e_login[12];
        int32_t e_spare[4];
    } kp_eproc;
};

extern "C" {
int sysctl(int*, unsigned int, void*, size_t*, void*, size_t);
int sysctlbyname(const char*, void*, size_t*, void*, size_t);
int sysctlnametomib(const char*, int*, size_t*);
}
