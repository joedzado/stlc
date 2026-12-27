#pragma once

#include "../ftlc_objc.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Virtualization.framework + libdispatch bridge for FTLC on arm64 macOS.
// Boots real Linux arm64 VMs via Apple's Virtualization.framework using
// dyld-bound libobjc/libSystem slots (patched by ftlc-bind, zero swiftc).

namespace ftlc_vz {

using dispatch_queue_t = void*;
using dispatch_semaphore_t = void*;
using dispatch_time_t = std::uint64_t;
inline constexpr dispatch_time_t kDispatchTimeForever = ~0ULL;

namespace detail {

inline FTLC_IMPORT_SLOT(slot_dispatch_queue_create, "/usr/lib/libSystem.B.dylib", "_dispatch_queue_create");
inline FTLC_IMPORT_SLOT(slot_dispatch_sync_f, "/usr/lib/libSystem.B.dylib", "_dispatch_sync_f");
inline FTLC_IMPORT_SLOT(slot_dispatch_async_f, "/usr/lib/libSystem.B.dylib", "_dispatch_async_f");
inline FTLC_IMPORT_SLOT(slot_dispatch_semaphore_create, "/usr/lib/libSystem.B.dylib", "_dispatch_semaphore_create");
inline FTLC_IMPORT_SLOT(slot_dispatch_semaphore_signal, "/usr/lib/libSystem.B.dylib", "_dispatch_semaphore_signal");
inline FTLC_IMPORT_SLOT(slot_dispatch_semaphore_wait, "/usr/lib/libSystem.B.dylib", "_dispatch_semaphore_wait");
inline FTLC_IMPORT_SLOT(slot_dispatch_time, "/usr/lib/libSystem.B.dylib", "_dispatch_time");
inline FTLC_IMPORT_SLOT(slot_global_block_isa, "/usr/lib/libSystem.B.dylib", "__NSConcreteGlobalBlock");

inline void ensure_virtualization() {
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        ftlc_objc::dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", 1);
        ftlc_objc::dlopen("/System/Library/Frameworks/Virtualization.framework/Virtualization", 1);
    }
}

inline dispatch_queue_t queue_create(const char* label) {
    auto fn = reinterpret_cast<dispatch_queue_t (*)(const char*, void*)>(
        static_cast<std::uintptr_t>(slot_dispatch_queue_create.target));
    return fn(label, nullptr);
}

inline void sync_f(dispatch_queue_t q, void* ctx, void (*work)(void*)) {
    auto fn = reinterpret_cast<void (*)(dispatch_queue_t, void*, void (*)(void*))>(
        static_cast<std::uintptr_t>(slot_dispatch_sync_f.target));
    fn(q, ctx, work);
}

inline void async_f(dispatch_queue_t q, void* ctx, void (*work)(void*)) {
    auto fn = reinterpret_cast<void (*)(dispatch_queue_t, void*, void (*)(void*))>(
        static_cast<std::uintptr_t>(slot_dispatch_async_f.target));
    fn(q, ctx, work);
}

inline dispatch_semaphore_t sem_create(long val) {
    auto fn = reinterpret_cast<dispatch_semaphore_t (*)(long)>(
        static_cast<std::uintptr_t>(slot_dispatch_semaphore_create.target));
    return fn(val);
}

inline long sem_signal(dispatch_semaphore_t s) {
    auto fn = reinterpret_cast<long (*)(dispatch_semaphore_t)>(
        static_cast<std::uintptr_t>(slot_dispatch_semaphore_signal.target));
    return fn(s);
}

inline long sem_wait(dispatch_semaphore_t s, dispatch_time_t timeout) {
    auto fn = reinterpret_cast<long (*)(dispatch_semaphore_t, dispatch_time_t)>(
        static_cast<std::uintptr_t>(slot_dispatch_semaphore_wait.target));
    return fn(s, timeout);
}

inline dispatch_time_t make_timeout_ns(std::int64_t delta_ns) {
    auto fn = reinterpret_cast<dispatch_time_t (*)(dispatch_time_t, std::int64_t)>(
        static_cast<std::uintptr_t>(slot_dispatch_time.target));
    return fn(0ULL, delta_ns);
}

inline std::string ns_error_desc(ftlc_objc::id err) {
    if (!err) return "";
    auto desc = ftlc_objc::msg_send<ftlc_objc::id>(err, ftlc_objc::sel("localizedDescription"));
    if (!desc) return "unknown NSError";
    auto cstr = ftlc_objc::msg_send<const char*>(desc, ftlc_objc::sel("UTF8String"));
    return cstr ? std::string(cstr) : std::string("unknown NSError");
}

inline ftlc_objc::id ns_url_file(const std::string& path) {
    auto cls = ftlc_objc::get_class("NSURL");
    return ftlc_objc::msg_send<ftlc_objc::id>(
        cls, ftlc_objc::sel("fileURLWithPath:"), ftlc_objc::ns_string(path.c_str()));
}

inline ftlc_objc::id ns_file_handle(int fd) {
    auto cls = ftlc_objc::get_class("NSFileHandle");
    auto obj = ftlc_objc::msg_send<ftlc_objc::id>(cls, ftlc_objc::sel("alloc"));
    return ftlc_objc::msg_send<ftlc_objc::id>(
        obj, ftlc_objc::sel("initWithFileDescriptor:closeOnDealloc:"), fd, static_cast<signed char>(0));
}

inline ftlc_objc::id ns_array_of(const std::vector<ftlc_objc::id>& items) {
    auto cls = ftlc_objc::get_class("NSArray");
    if (items.empty()) {
        return ftlc_objc::msg_send<ftlc_objc::id>(cls, ftlc_objc::sel("array"));
    }
    return ftlc_objc::msg_send<ftlc_objc::id>(
        cls, ftlc_objc::sel("arrayWithObjects:count:"), items.data(),
        static_cast<unsigned long>(items.size()));
}

// Standard Apple Objective-C Block ABI (global block: Block_copy/release are no-ops).
struct CompletionBlockDesc {
    unsigned long reserved;
    unsigned long size;
};

struct CompletionBlock {
    void* isa;
    int flags;
    int reserved;
    void (*invoke)(void*, void*);
    CompletionBlockDesc* descriptor;
    dispatch_semaphore_t sem;
    std::string* err_out;
    bool* ok_out;
};

inline CompletionBlockDesc kCompletionBlockDesc = {0UL, sizeof(CompletionBlock)};

extern "C" [[gnu::used, gnu::noinline]] void ftlc_vz_completion_block_invoke(void* raw_block, void* ns_err) {
    auto* blk = reinterpret_cast<CompletionBlock*>(raw_block);
    if (ns_err) {
        if (blk->err_out) *blk->err_out = ns_error_desc(ns_err);
        if (blk->ok_out) *blk->ok_out = false;
    } else {
        if (blk->ok_out) *blk->ok_out = true;
    }
    sem_signal(blk->sem);
}

struct QueueCallCtx {
    ftlc_objc::id vm;
    ftlc_objc::SEL sel;
    void* arg;
    std::int64_t int_ret;
};

extern "C" [[gnu::used, gnu::noinline]] void ftlc_vz_queue_call_1arg(void* raw) {
    auto* c = reinterpret_cast<QueueCallCtx*>(raw);
    ftlc_objc::msg_send<void>(c->vm, c->sel, c->arg);
}

extern "C" [[gnu::used, gnu::noinline]] void ftlc_vz_queue_call_int_ret(void* raw) {
    auto* c = reinterpret_cast<QueueCallCtx*>(raw);
    c->int_ret = ftlc_objc::msg_send<std::int64_t>(c->vm, c->sel);
}

FTLC_NATIVE_PTR_2(native_completion_block_invoke, ftlc_vz_completion_block_invoke)
FTLC_NATIVE_PTR_1(native_queue_call_1arg, ftlc_vz_queue_call_1arg)
FTLC_NATIVE_PTR_1(native_queue_call_int_ret, ftlc_vz_queue_call_int_ret)

}  // namespace detail

struct BlockDeviceSpec {
    std::string path;
    bool read_only = true;
};

struct VMConfig {
    std::string kernel_path;
    std::string command_line = "console=hvc0";
    std::string initrd_path;
    std::vector<BlockDeviceSpec> block_devices;
    std::size_t cpu_count = 2;
    std::uint64_t memory_bytes = 512ULL * 1024ULL * 1024ULL;
    int serial_read_fd = -1;   // host -> guest stdin (e.g. /dev/null or pipe read end)
    int serial_write_fd = -1;  // guest -> host stdout (e.g. pipe write end or log file fd)
    bool enable_entropy = true;
    bool enable_vsock = true;
};

class VM {
public:
    VM() = default;
    ~VM() {
        if (vm_) {
            ftlc_objc::_objc_release(vm_);
            vm_ = nullptr;
        }
    }
    VM(const VM&) = delete;
    VM& operator=(const VM&) = delete;

    bool create(const VMConfig& cfg, std::string& err_out) {
        detail::ensure_virtualization();
        ftlc_objc::AutoreleasePool pool;

        auto cls_cfg = ftlc_objc::get_class("VZVirtualMachineConfiguration");
        auto cls_boot = ftlc_objc::get_class("VZLinuxBootLoader");
        auto cls_vm = ftlc_objc::get_class("VZVirtualMachine");
        if (!cls_cfg || !cls_boot || !cls_vm) {
            err_out = "Virtualization.framework classes unavailable";
            return false;
        }

        // VZVirtualMachineConfiguration
        auto vz_cfg = ftlc_objc::msg_send<ftlc_objc::id>(
            ftlc_objc::msg_send<ftlc_objc::id>(cls_cfg, ftlc_objc::sel("alloc")),
            ftlc_objc::sel("init"));

        // CPU & Memory
        ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setCPUCount:"),
                                  static_cast<unsigned long>(cfg.cpu_count));
        ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setMemorySize:"),
                                  static_cast<unsigned long long>(cfg.memory_bytes));

        // VZLinuxBootLoader
        auto kernel_url = detail::ns_url_file(cfg.kernel_path);
        auto boot = ftlc_objc::msg_send<ftlc_objc::id>(
            ftlc_objc::msg_send<ftlc_objc::id>(cls_boot, ftlc_objc::sel("alloc")),
            ftlc_objc::sel("initWithKernelURL:"), kernel_url);
        if (!boot) {
            err_out = "VZLinuxBootLoader initWithKernelURL failed for " + cfg.kernel_path;
            return false;
        }
        if (!cfg.command_line.empty()) {
            ftlc_objc::msg_send<void>(boot, ftlc_objc::sel("setCommandLine:"),
                                      ftlc_objc::ns_string(cfg.command_line.c_str()));
        }
        if (!cfg.initrd_path.empty()) {
            ftlc_objc::msg_send<void>(boot, ftlc_objc::sel("setInitialRamdiskURL:"),
                                      detail::ns_url_file(cfg.initrd_path));
        }
        ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setBootLoader:"), boot);

        // Entropy device
        if (cfg.enable_entropy) {
            auto cls_ent = ftlc_objc::get_class("VZVirtioEntropyDeviceConfiguration");
            auto ent = ftlc_objc::msg_send<ftlc_objc::id>(
                ftlc_objc::msg_send<ftlc_objc::id>(cls_ent, ftlc_objc::sel("alloc")),
                ftlc_objc::sel("init"));
            ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setEntropyDevices:"),
                                      detail::ns_array_of({ent}));
        }

        // Vsock device
        if (cfg.enable_vsock) {
            auto cls_sock = ftlc_objc::get_class("VZVirtioSocketDeviceConfiguration");
            auto sock = ftlc_objc::msg_send<ftlc_objc::id>(
                ftlc_objc::msg_send<ftlc_objc::id>(cls_sock, ftlc_objc::sel("alloc")),
                ftlc_objc::sel("init"));
            ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setSocketDevices:"),
                                      detail::ns_array_of({sock}));
        }

        // Serial console port
        if (cfg.serial_read_fd >= 0 || cfg.serial_write_fd >= 0) {
            auto rh = (cfg.serial_read_fd >= 0) ? detail::ns_file_handle(cfg.serial_read_fd) : nullptr;
            auto wh = (cfg.serial_write_fd >= 0) ? detail::ns_file_handle(cfg.serial_write_fd) : nullptr;
            auto cls_att = ftlc_objc::get_class("VZFileHandleSerialPortAttachment");
            auto att = ftlc_objc::msg_send<ftlc_objc::id>(
                ftlc_objc::msg_send<ftlc_objc::id>(cls_att, ftlc_objc::sel("alloc")),
                ftlc_objc::sel("initWithFileHandleForReading:fileHandleForWriting:"), rh, wh);
            auto cls_ser = ftlc_objc::get_class("VZVirtioConsoleDeviceSerialPortConfiguration");
            auto ser = ftlc_objc::msg_send<ftlc_objc::id>(
                ftlc_objc::msg_send<ftlc_objc::id>(cls_ser, ftlc_objc::sel("alloc")),
                ftlc_objc::sel("init"));
            ftlc_objc::msg_send<void>(ser, ftlc_objc::sel("setAttachment:"), att);
            ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setSerialPorts:"),
                                      detail::ns_array_of({ser}));
        }

        // Block storage devices
        if (!cfg.block_devices.empty()) {
            std::vector<ftlc_objc::id> devs;
            auto cls_disk = ftlc_objc::get_class("VZDiskImageStorageDeviceAttachment");
            auto cls_blk = ftlc_objc::get_class("VZVirtioBlockDeviceConfiguration");
            for (const auto& bd : cfg.block_devices) {
                ftlc_objc::id ns_err = nullptr;
                auto att = ftlc_objc::msg_send<ftlc_objc::id>(
                    ftlc_objc::msg_send<ftlc_objc::id>(cls_disk, ftlc_objc::sel("alloc")),
                    ftlc_objc::sel("initWithURL:readOnly:error:"),
                    detail::ns_url_file(bd.path),
                    static_cast<signed char>(bd.read_only ? 1 : 0),
                    &ns_err);
                if (!att) {
                    err_out = "VZDiskImageStorageDeviceAttachment failed for " + bd.path + ": " +
                              detail::ns_error_desc(ns_err);
                    return false;
                }
                auto dev = ftlc_objc::msg_send<ftlc_objc::id>(
                    ftlc_objc::msg_send<ftlc_objc::id>(cls_blk, ftlc_objc::sel("alloc")),
                    ftlc_objc::sel("initWithAttachment:"), att);
                devs.push_back(dev);
            }
            ftlc_objc::msg_send<void>(vz_cfg, ftlc_objc::sel("setStorageDevices:"),
                                      detail::ns_array_of(devs));
        }

        // Validate configuration
        ftlc_objc::id val_err = nullptr;
        signed char valid = ftlc_objc::msg_send<signed char>(
            vz_cfg, ftlc_objc::sel("validateWithError:"), &val_err);
        if (!valid) {
            err_out = "VZVirtualMachineConfiguration invalid: " + detail::ns_error_desc(val_err);
            return false;
        }

        queue_ = detail::queue_create("com.apple.container.ftlc.vm");
        vm_ = ftlc_objc::msg_send<ftlc_objc::id>(
            ftlc_objc::msg_send<ftlc_objc::id>(cls_vm, ftlc_objc::sel("alloc")),
            ftlc_objc::sel("initWithConfiguration:queue:"), vz_cfg, queue_);
        if (!vm_) {
            err_out = "VZVirtualMachine initWithConfiguration:queue: returned nil";
            return false;
        }
        return true;
    }

    bool start(std::string& err_out, std::int64_t timeout_sec = 15) {
        if (!vm_ || !queue_) {
            err_out = "VM not created";
            return false;
        }
        auto sem = detail::sem_create(0);
        bool ok = false;
        detail::CompletionBlock blk{};
        void* global_isa = ftlc_objc::dlsym(reinterpret_cast<void*>(-2), "_NSConcreteGlobalBlock");
        blk.isa = global_isa ? global_isa
                             : reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_global_block_isa.target));
        blk.flags = (1 << 28);  // BLOCK_IS_GLOBAL
        blk.reserved = 0;
        blk.invoke = reinterpret_cast<void (*)(void*, void*)>(detail::native_completion_block_invoke());
        blk.descriptor = &detail::kCompletionBlockDesc;
        blk.sem = sem;
        blk.err_out = &err_out;
        blk.ok_out = &ok;

        detail::QueueCallCtx ctx{vm_, ftlc_objc::sel("startWithCompletionHandler:"), &blk, 0};
        detail::sync_f(queue_, &ctx, reinterpret_cast<void (*)(void*)>(detail::native_queue_call_1arg()));

        long waited = detail::sem_wait(sem, detail::make_timeout_ns(timeout_sec * 1000000000LL));
        if (waited != 0) {
            err_out = "VM start timed out";
            return false;
        }
        return ok;
    }

    bool stop(std::string& err_out, std::int64_t timeout_sec = 10) {
        if (!vm_ || !queue_) return true;
        auto sem = detail::sem_create(0);
        bool ok = false;
        detail::CompletionBlock blk{};
        void* global_isa = ftlc_objc::dlsym(reinterpret_cast<void*>(-2), "_NSConcreteGlobalBlock");
        blk.isa = global_isa ? global_isa
                             : reinterpret_cast<void*>(static_cast<std::uintptr_t>(detail::slot_global_block_isa.target));
        blk.flags = (1 << 28);  // BLOCK_IS_GLOBAL
        blk.reserved = 0;
        blk.invoke = reinterpret_cast<void (*)(void*, void*)>(detail::native_completion_block_invoke());
        blk.descriptor = &detail::kCompletionBlockDesc;
        blk.sem = sem;
        blk.err_out = &err_out;
        blk.ok_out = &ok;

        detail::QueueCallCtx ctx{vm_, ftlc_objc::sel("stopWithCompletionHandler:"), &blk, 0};
        detail::sync_f(queue_, &ctx, reinterpret_cast<void (*)(void*)>(detail::native_queue_call_1arg()));

        long waited = detail::sem_wait(sem, detail::make_timeout_ns(timeout_sec * 1000000000LL));
        if (waited != 0) {
            err_out = "VM stop timed out";
            return false;
        }
        return ok;
    }

    std::int64_t state() const {
        if (!vm_ || !queue_) return 0;
        detail::QueueCallCtx ctx{vm_, ftlc_objc::sel("state"), nullptr, 0};
        detail::sync_f(queue_, &ctx, reinterpret_cast<void (*)(void*)>(detail::native_queue_call_int_ret()));
        return ctx.int_ret;
    }

private:
    ftlc_objc::id vm_ = nullptr;
    dispatch_queue_t queue_ = nullptr;
};

}  // namespace ftlc_vz
