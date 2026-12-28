#pragma once
#include <mach/mach.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef char name_t[128];
kern_return_t bootstrap_look_up(mach_port_t bp, const char* service_name, mach_port_t* sp);
kern_return_t bootstrap_check_in(mach_port_t bp, const char* service_name, mach_port_t* sp);
kern_return_t bootstrap_parent(mach_port_t bp, mach_port_t* parent_port);
kern_return_t bootstrap_register(mach_port_t bp, name_t service_name, mach_port_t sp);
#ifdef __cplusplus
inline mach_port_t bootstrap_port = 0;
#else
extern mach_port_t bootstrap_port;
#endif
#ifndef MACH_PORT_RIGHT_SEND
#define MACH_PORT_RIGHT_SEND 0
#endif
#ifndef MACH_PORT_NULL
#define MACH_PORT_NULL 0
#endif
typedef mach_port_t ipc_space_t;
typedef mach_port_t mach_port_name_t;
typedef unsigned int mach_port_right_t;
typedef int mach_port_delta_t;
#ifndef TASK_BOOTSTRAP_PORT
#define TASK_BOOTSTRAP_PORT 4
#endif
kern_return_t mach_port_mod_refs(ipc_space_t task, mach_port_name_t name, mach_port_right_t right, mach_port_delta_t delta);
kern_return_t task_set_bootstrap_port(mach_port_t task, mach_port_t bootstrap_port);
kern_return_t task_set_special_port(mach_port_t task, int which_port, mach_port_t special_port);
#ifdef __cplusplus
}
#endif
