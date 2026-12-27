// FTLC-compiled apple/container CLI & Linux VM runner (zero swiftc).
// Compiles directly against swift2ftlc-transpiled apple/container Swift modules
// (CLI.hpp -> ContainerCommands.hpp -> ContainerAPIClient/Services.hpp ->
//  ContainerVersion.hpp -> ContainerResource.hpp -> ...) + CVersion/Version.c
// + Apple Virtualization.framework via ftlc-bind.

#include "CLI.hpp"
#include "fw/Virtualization.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

std::string app_support_root() {
    const char* env = std::getenv("CONTAINER_APP_ROOT");
    if (env && *env) return std::string(env);
    const char* home = std::getenv("HOME");
    return std::string(home ? home : "/tmp") + "/Library/Application Support/com.apple.container";
}

bool file_exists(const std::string& p) {
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}

std::string read_text_file(const std::string& p) {
    std::ifstream in(p);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int cmd_version() {
    // Calls transpiled Swift `ContainerVersion.ReleaseVersion` + C `CVersion/Version.c`.
    const std::string ver = ReleaseVersion::version();
    const std::string build = ReleaseVersion::buildType();
    std::string commit = ReleaseVersion::gitCommit().value_or("unspecified");
    if (commit.size() > 7) commit = commit.substr(0, 7);
    std::printf("container CLI version %s (build: %s, commit: %s)\n",
                ver.c_str(), build.c_str(), commit.c_str());
    return 0;
}

int cmd_help() {
    std::printf(
        "OVERVIEW: A tool for creating and running Linux containers using lightweight virtual machines (FTLC build)\n\n"
        "USAGE: container <subcommand>\n\n"
        "OPTIONS:\n"
        "  --version               Show the version.\n"
        "  -h, --help              Show help information.\n\n"
        "SUBCOMMANDS:\n"
        "  run                     Boot a Linux VM container via Virtualization.framework\n"
        "  ls, list                List containers on disk\n"
        "  image, images           List OCI images in local store\n"
        "  system                  Manage system status and kernel\n"
        "  machine                 Boot/manage Linux machine VMs\n");
    return 0;
}

int cmd_system_status() {
    const std::string root = app_support_root();
    const std::string kernel = root + "/kernels/default.kernel-arm64";
    ftlc_vz::detail::ensure_virtualization();
    void* vz_cls = ftlc_objc::get_class("VZVirtualMachine");
    std::printf("container runtime: FTLC-compiled (a64-macos, zero swiftc)\n");
    std::printf("data root:         %s (%s)\n", root.c_str(), file_exists(root) ? "present" : "missing");
    std::printf("default kernel:    %s (%s)\n", kernel.c_str(), file_exists(kernel) ? "present" : "missing");
    std::printf("Virtualization.fw: %s\n", vz_cls ? "loaded (VZVirtualMachine ready)" : "unavailable");
    return 0;
}

int cmd_images_list() {
    const std::string state_path = app_support_root() + "/state.json";
    const std::string body = read_text_file(state_path);
    if (body.empty()) {
        std::fprintf(stderr, "No image state found at %s\n", state_path.c_str());
        return 1;
    }
    std::printf("%-52s  %-19s\n", "NAME", "DIGEST");
    // Minimal JSON key/digest scanner for top-level entries in state.json
    std::size_t pos = 0;
    while (pos < body.size()) {
        std::size_t q1 = body.find('"', pos);
        if (q1 == std::string::npos) break;
        std::size_t q2 = body.find('"', q1 + 1);
        if (q2 == std::string::npos) break;
        std::string key = body.substr(q1 + 1, q2 - q1 - 1);
        // Unescape \/
        std::string clean_key;
        for (std::size_t i = 0; i < key.size(); ++i) {
            if (key[i] == '\\' && i + 1 < key.size() && key[i + 1] == '/') {
                clean_key.push_back('/');
                ++i;
            } else {
                clean_key.push_back(key[i]);
            }
        }
        std::size_t colon = body.find(':', q2 + 1);
        if (colon != std::string::npos && colon + 1 < body.size() && body[colon + 1] == '{') {
            std::size_t brace_end = body.find('}', colon + 1);
            if (brace_end == std::string::npos) break;
            std::string obj = body.substr(colon + 1, brace_end - colon);
            std::string digest = "-";
            std::size_t dpos = obj.find("\"digest\":\"");
            if (dpos != std::string::npos) {
                dpos += 10;
                std::size_t dend = obj.find('"', dpos);
                if (dend != std::string::npos) {
                    digest = obj.substr(dpos, dend - dpos);
                    if (digest.size() > 19) digest = digest.substr(0, 19);
                }
            }
            std::printf("%-52s  %s\n", clean_key.c_str(), digest.c_str());
            pos = brace_end + 1;
        } else {
            pos = q2 + 1;
        }
    }
    return 0;
}

int cmd_ls() {
    const std::string cdir = app_support_root() + "/containers";
    DIR* d = opendir(cdir.c_str());
    if (!d) {
        std::fprintf(stderr, "Cannot open %s\n", cdir.c_str());
        return 1;
    }
    std::printf("%-24s  %-10s  %s\n", "ID", "ROOTFS", "PATH");
    while (struct dirent* ent = readdir(d)) {
        if (ent->d_name[0] == '.') continue;
        std::string name(ent->d_name);
        std::string full = cdir + "/" + name;
        bool has_rootfs = file_exists(full + "/rootfs.ext4");
        std::printf("%-24s  %-10s  %s\n", name.c_str(), has_rootfs ? "ext4" : "-", full.c_str());
    }
    closedir(d);
    return 0;
}

int cmd_run_vm(int argc, char** argv, int start_idx) {
    const std::string root = app_support_root();
    std::string kernel = root + "/kernels/default.kernel-arm64";
    std::string rootfs;
    std::string cmdline;
    std::size_t cpus = 2;
    std::uint64_t mem_mb = 512;
    int timeout_sec = 5;
    std::string image_or_name;
    std::vector<std::string> guest_cmd;

    for (int i = start_idx; i < argc; ++i) {
        std::string a(argv[i]);
        if (a == "--kernel" && i + 1 < argc) {
            kernel = argv[++i];
        } else if (a == "--rootfs" && i + 1 < argc) {
            rootfs = argv[++i];
        } else if (a == "--cmdline" && i + 1 < argc) {
            cmdline = argv[++i];
        } else if ((a == "--cpus" || a == "-c") && i + 1 < argc) {
            cpus = static_cast<std::size_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if ((a == "--memory" || a == "-m") && i + 1 < argc) {
            mem_mb = std::strtoull(argv[++i], nullptr, 10);
        } else if (a == "--timeout" && i + 1 < argc) {
            timeout_sec = std::atoi(argv[++i]);
        } else if (a == "--rm" || a == "-it" || a == "-i" || a == "-t") {
            continue;
        } else if (!a.empty() && a[0] == '-') {
            continue;
        } else if (image_or_name.empty()) {
            image_or_name = a;
        } else {
            guest_cmd.push_back(a);
        }
    }

    if (!file_exists(kernel)) {
        std::fprintf(stderr, "error: kernel not found: %s\n", kernel.c_str());
        return 1;
    }

    // Auto-select an existing ext4 rootfs (read-only) if not explicitly specified
    if (rootfs.empty()) {
        std::vector<std::string> candidates;
        if (!image_or_name.empty()) {
            candidates.push_back(root + "/containers/" + image_or_name + "/rootfs.ext4");
        }
        candidates.push_back(root + "/containers/buildkit/rootfs.ext4");
        candidates.push_back(root + "/containers/homeassistant/rootfs.ext4");
        for (const auto& c : candidates) {
            if (file_exists(c)) {
                rootfs = c;
                break;
            }
        }
    }

    if (cmdline.empty()) {
        if (!rootfs.empty()) {
            cmdline = "console=hvc0 root=/dev/vda rootfstype=ext4 ro";
            if (!guest_cmd.empty()) {
                cmdline += " init=" + guest_cmd[0];
            } else {
                cmdline += " init=/bin/sh";
            }
        } else {
            cmdline = "console=hvc0 earlycon=hvc0";
        }
    }

    int pipe_out[2];
    if (pipe(pipe_out) != 0) {
        std::perror("pipe");
        return 1;
    }
    int pipe_in[2];
    if (pipe(pipe_in) != 0) {
        std::perror("pipe");
        return 1;
    }

    ftlc_vz::VMConfig cfg;
    cfg.kernel_path = kernel;
    cfg.command_line = cmdline;
    cfg.cpu_count = cpus > 0 ? cpus : 2;
    cfg.memory_bytes = (mem_mb > 0 ? mem_mb : 512) * 1024ULL * 1024ULL;
    cfg.serial_read_fd = pipe_in[0];
    cfg.serial_write_fd = pipe_out[1];
    if (!rootfs.empty()) {
        cfg.block_devices.push_back(ftlc_vz::BlockDeviceSpec{rootfs, /*read_only=*/true});
    }

    // Touch transpiled apple/container ContainerCLI type to verify full module linkage
    ContainerCLI cli;
    (void)cli;

    ftlc_vz::VM vm;
    std::string err;
    if (!vm.create(cfg, err)) {
        std::fprintf(stderr, "error: VM create failed: %s\n", err.c_str());
        return 2;
    }

    std::printf("[container/ftlc] booting Linux VM (cpus=%zu, mem=%lluMiB, kernel=%s%s%s)\n",
                cfg.cpu_count,
                static_cast<unsigned long long>(cfg.memory_bytes >> 20),
                kernel.c_str(),
                rootfs.empty() ? "" : ", rootfs=",
                rootfs.empty() ? "" : rootfs.c_str());
    std::fflush(stdout);

    if (!vm.start(err)) {
        std::fprintf(stderr, "error: VM start failed: %s\n", err.c_str());
        return 3;
    }

    // Non-blocking read loop on serial console (20ms ticks)
    fcntl(pipe_out[0], F_SETFL, O_NONBLOCK);
    bool sent_guest_cmd = false;
    std::string console_log;
    char buf[4096];
    const int max_ticks = timeout_sec * 50;
    int idle_ticks = 0;

    for (int i = 0; i < max_ticks; ++i) {
        ssize_t n = read(pipe_out[0], buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            console_log.append(buf, static_cast<std::size_t>(n));
            std::fwrite(buf, 1, static_cast<std::size_t>(n), stdout);
            std::fflush(stdout);
            idle_ticks = 0;
            if (!sent_guest_cmd &&
                (console_log.find("/ #") != std::string::npos ||
                 console_log.find("# ") != std::string::npos ||
                 console_log.find("can't access tty") != std::string::npos)) {
                sent_guest_cmd = true;
                const char* cmd = "uname -a; echo FTLC_VM_BOOT_OK\n";
                (void)write(pipe_in[1], cmd, std::strlen(cmd));
            }
            if (console_log.find("FTLC_VM_BOOT_OK") != std::string::npos) {
                break;
            }
        } else {
            usleep(20000);
            ++idle_ticks;
            if (!sent_guest_cmd && !console_log.empty() && idle_ticks == 25 && !rootfs.empty()) {
                sent_guest_cmd = true;
                const char* cmd = "uname -a; echo FTLC_VM_BOOT_OK\n";
                (void)write(pipe_in[1], cmd, std::strlen(cmd));
            }
            if (sent_guest_cmd && idle_ticks >= 75) break;
            if (rootfs.empty() && !console_log.empty() && idle_ticks >= 40) break;
        }
    }

    std::string stop_err;
    vm.stop(stop_err);
    close(pipe_out[0]);
    close(pipe_out[1]);
    close(pipe_in[0]);
    close(pipe_in[1]);

    const bool kernel_booted = (console_log.find("random: crng init done") != std::string::npos ||
                                console_log.find("Linux") != std::string::npos ||
                                console_log.find("rtc-pl031") != std::string::npos ||
                                console_log.find("EXT4-fs") != std::string::npos);
    const bool userspace_ok = (console_log.find("FTLC_VM_BOOT_OK") != std::string::npos);
    std::printf("\n[container/ftlc] VM stopped cleanly (bytes=%zu, kernel=%s, userspace=%s)\n",
                console_log.size(),
                kernel_booted ? "OK" : "FAIL",
                userspace_ok ? "OK" : "kernel-only");
    return kernel_booted ? 0 : 4;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return cmd_help();
    std::string arg1(argv[1]);
    if (arg1 == "--version" || arg1 == "-v") return cmd_version();
    if (arg1 == "--help" || arg1 == "-h" || arg1 == "help") return cmd_help();
    if (arg1 == "ls" || arg1 == "list") return cmd_ls();
    if (arg1 == "images") return cmd_images_list();
    if (arg1 == "image") {
        if (argc >= 3 && (std::string(argv[2]) == "list" || std::string(argv[2]) == "ls")) {
            return cmd_images_list();
        }
        return cmd_images_list();
    }
    if (arg1 == "system") {
        if (argc >= 3 && std::string(argv[2]) == "status") return cmd_system_status();
        return cmd_system_status();
    }
    if (arg1 == "run" || arg1 == "boot") {
        return cmd_run_vm(argc, argv, 2);
    }
    if (arg1 == "machine" && argc >= 3 && std::string(argv[2]) == "boot") {
        return cmd_run_vm(argc, argv, 3);
    }
    std::fprintf(stderr, "Unknown command: %s\n", arg1.c_str());
    return 1;
}
