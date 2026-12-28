#pragma once
#include <cstdint>
#include "ftlc_objc.hpp"
using kern_return_t = int;
using mach_port_t = std::uint32_t;
using host_t = mach_port_t;
using host_flavor_t = int;
using host_info_t = int*;
using mach_msg_type_number_t = std::uint32_t;
using natural_t = std::uint32_t;
using integer_t = std::int32_t;
#define KERN_SUCCESS 0
#define CPU_STATE_MAX 4
#define CPU_STATE_USER 0
#define CPU_STATE_SYSTEM 1
#define CPU_STATE_IDLE 2
#define CPU_STATE_NICE 3
#define HOST_CPU_LOAD_INFO 3
#define HOST_CPU_LOAD_INFO_COUNT ((mach_msg_type_number_t)(sizeof(host_cpu_load_info_data_t)/sizeof(integer_t)))
struct host_cpu_load_info_data_t {
    natural_t cpu_ticks[CPU_STATE_MAX];
};
using host_cpu_load_info_t = host_cpu_load_info_data_t*;
inline host_t mach_host_self() {
    static auto f = reinterpret_cast<host_t(*)()>(::ftlc_objc::dlsym_default("mach_host_self"));
    return f ? f() : 0;
}
inline kern_return_t host_statistics(host_t host, host_flavor_t flavor, host_info_t info, mach_msg_type_number_t* cnt) {
    static auto f = reinterpret_cast<kern_return_t(*)(host_t, host_flavor_t, host_info_t, mach_msg_type_number_t*)>(::ftlc_objc::dlsym_default("host_statistics"));
    return f ? f(host, flavor, info, cnt) : -1;
}
inline kern_return_t host_processor_info(host_t host, int flavor, natural_t* out_count, int** out_info, mach_msg_type_number_t* out_info_cnt) {
    static auto f = reinterpret_cast<kern_return_t(*)(host_t, int, natural_t*, int**, mach_msg_type_number_t*)>(::ftlc_objc::dlsym_default("host_processor_info"));
    return f ? f(host, flavor, out_count, out_info, out_info_cnt) : -1;
}
#define PROCESSOR_CPU_LOAD_INFO 2
#define HOST_VM_INFO64 4
using vm_size_t = std::uintptr_t;
struct vm_statistics64_data_t {
    natural_t free_count;
    natural_t active_count;
    natural_t inactive_count;
    natural_t wire_count;
    std::uint64_t zero_fill_count;
    std::uint64_t reactivations;
    std::uint64_t pageins;
    std::uint64_t pageouts;
    std::uint64_t faults;
    std::uint64_t cow_faults;
    std::uint64_t lookups;
    std::uint64_t hits;
    std::uint64_t purges;
    natural_t purgeable_count;
    natural_t speculative_count;
    std::uint64_t decompressions;
    std::uint64_t compressions;
    std::uint64_t swapins;
    std::uint64_t swapouts;
    natural_t compressor_page_count;
    natural_t throttled_count;
    natural_t external_page_count;
    natural_t internal_page_count;
    std::uint64_t total_uncompressed_pages_in_compressor;
};
using vm_statistics64_t = vm_statistics64_data_t*;
using host_info64_t = int*;
#define HOST_VM_INFO64_COUNT ((mach_msg_type_number_t)(sizeof(vm_statistics64_data_t)/sizeof(integer_t)))
#define HOST_VM_INFO64_REV1_COUNT HOST_VM_INFO64_COUNT
inline kern_return_t host_statistics64(host_t host, host_flavor_t flavor, host_info_t info, mach_msg_type_number_t* cnt) {
    static auto f = reinterpret_cast<kern_return_t(*)(host_t, host_flavor_t, host_info_t, mach_msg_type_number_t*)>(::ftlc_objc::dlsym_default("host_statistics64"));
    return f ? f(host, flavor, info, cnt) : -1;
}
inline kern_return_t host_page_size(host_t host, vm_size_t* out_size) {
    static auto f = reinterpret_cast<kern_return_t(*)(host_t, vm_size_t*)>(::ftlc_objc::dlsym_default("host_page_size"));
    return f ? f(host, out_size) : -1;
}
inline kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name) {
    static auto f = reinterpret_cast<kern_return_t(*)(mach_port_t, mach_port_t)>(::ftlc_objc::dlsym_default("mach_port_deallocate"));
    return f ? f(task, name) : 0;
}
