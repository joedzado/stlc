#include "fw/Virtualization.hpp"

#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <string>
#include <unistd.h>

int main(int argc, char** argv) {
    const char* home = std::getenv("HOME");
    std::string default_kernel = std::string(home ? home : "") +
        "/Library/Application Support/com.apple.container/kernels/vmlinux-6.18.15-186";
    const char* kernel = (argc > 1) ? argv[1] : default_kernel.c_str();
    const char* cmdline = (argc > 2) ? argv[2] : "console=hvc0 earlycon=hvc0";

    int pipe_out[2];
    if (pipe(pipe_out) != 0) {
        std::perror("pipe");
        return 1;
    }
    int devnull = open("/dev/null", O_RDONLY);

    ftlc_vz::VMConfig cfg;
    cfg.kernel_path = kernel;
    cfg.command_line = cmdline;
    cfg.cpu_count = 2;
    cfg.memory_bytes = 512ULL * 1024ULL * 1024ULL;
    cfg.serial_read_fd = devnull;
    cfg.serial_write_fd = pipe_out[1];

    ftlc_vz::VM vm;
    std::string err;
    if (!vm.create(cfg, err)) {
        std::fprintf(stderr, "VM create failed: %s\n", err.c_str());
        return 2;
    }
    std::printf("[ftlc-vz] VM created (kernel=%s)\n", kernel);
    std::fflush(stdout);

    if (!vm.start(err)) {
        std::fprintf(stderr, "VM start failed: %s\n", err.c_str());
        return 3;
    }
    std::printf("[ftlc-vz] VM started! state=%lld — reading serial console...\n",
                static_cast<long long>(vm.state()));
    std::fflush(stdout);

    // Read Linux kernel boot console output for up to 4 seconds
    std::string console_log;
    char buf[4096];
    int idle_rounds = 0;
    for (int i = 0; i < 40; ++i) {
        struct pollfd pfd { pipe_out[0], POLLIN, 0 };
        int r = poll(&pfd, 1, 100);
        if (r > 0 && (pfd.revents & POLLIN)) {
            ssize_t n = read(pipe_out[0], buf, sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = '\0';
                console_log.append(buf, static_cast<std::size_t>(n));
                std::fwrite(buf, 1, static_cast<std::size_t>(n), stdout);
                std::fflush(stdout);
                idle_rounds = 0;
                if (console_log.find("Kernel panic") != std::string::npos ||
                    console_log.find("VFS: Cannot open root") != std::string::npos ||
                    console_log.find("Run /") != std::string::npos) {
                    break;
                }
            }
        } else {
            if (!console_log.empty() && ++idle_rounds >= 5) break;
        }
    }

    std::string stop_err;
    vm.stop(stop_err);
    close(pipe_out[0]);
    close(pipe_out[1]);
    if (devnull >= 0) close(devnull);

    const bool booted_linux = (console_log.find("Linux version") != std::string::npos ||
                               console_log.find("Booting Linux") != std::string::npos);
    std::printf("\n[ftlc-vz] VM stopped cleanly (captured %zu bytes, linux_boot=%s)\n",
                console_log.size(), booted_linux ? "YES" : "NO");
    return booted_linux ? 0 : 4;
}
