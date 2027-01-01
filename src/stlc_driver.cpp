// stlc: general-purpose Swift + Obj-C/Obj-C++ + C Xcode project build driver targeting FTLC.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "bazel_graph.hpp"

namespace fs = std::filesystem;

namespace {

std::string read_all(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return {};
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

bool write_if_changed(const fs::path& p, const std::string& data) {
    if (fs::exists(p) && read_all(p) == data) return true;
    std::ofstream ofs(p, std::ios::binary);
    if (!ofs) return false;
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

std::string trim_quotes(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == ';')) s.pop_back();
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    return s;
}

std::string extract_id_prefix(const std::string& line) {
    auto eq = line.find('=');
    std::string id = trim_quotes(line.substr(0, eq));
    if (auto c = id.find("/*"); c != std::string::npos) id = trim_quotes(id.substr(0, c));
    return id;
}

int run_cmd(const std::vector<std::string>& args, std::string* captured = nullptr, int close_in_parent_fd = -1, bool low_prio = false) {
    static std::mutex fork_mu;
    int pipefd[2] = {-1, -1};
    pid_t pid = -1;
    {
        std::lock_guard<std::mutex> lk(fork_mu);
        if (captured) {
            if (pipe(pipefd) != 0) {
                if (close_in_parent_fd >= 0) close(close_in_parent_fd);
                return 1;
            }
            fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
            fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);
        }
        pid = fork();
        if (pid == 0) {
            if (captured) {
                dup2(pipefd[1], STDOUT_FILENO);
                dup2(pipefd[1], STDERR_FILENO);
                close(pipefd[0]);
                close(pipefd[1]);
            }
            setenv("FTLC_CACHE", "1", 0);
            if (low_prio) setpriority(PRIO_PROCESS, 0, 15);
            std::vector<char*> cargs;
            cargs.reserve(args.size() + 4);
            static char tp_bin[] = "taskpolicy";
            static char tp_flag[] = "-c";
            static char tp_cls[] = "utility";
            if (low_prio && !std::getenv("STLC_NO_QOS")) {
                cargs.push_back(tp_bin);
                cargs.push_back(tp_flag);
                cargs.push_back(tp_cls);
            }
            for (const auto& s : args) cargs.push_back(const_cast<char*>(s.data()));
            cargs.push_back(nullptr);
            execvp(cargs[0], cargs.data());
            _exit(127);
        }
        if (captured) {
            close(pipefd[1]);
        }
        if (close_in_parent_fd >= 0) {
            close(close_in_parent_fd);
        }
    }
    if (pid < 0) {
        if (captured) close(pipefd[0]);
        return 1;
    }
    const auto t0_cmd = std::chrono::steady_clock::now();
    static const auto t_proc_base = std::chrono::steady_clock::now();
    if (captured) {
        char buf[8192];
        ssize_t r;
        while ((r = read(pipefd[0], buf, sizeof(buf))) > 0) {
            captured->append(buf, static_cast<std::size_t>(r));
        }
        close(pipefd[0]);
    }
    int status = 0;
    struct rusage ru{};
    wait4(pid, &status, 0, &ru);
    if (std::getenv("STLC_CPU_TRACE")) {
        const auto t1_cmd = std::chrono::steady_clock::now();
        double s0 = std::chrono::duration<double>(t0_cmd - t_proc_base).count();
        double s1 = std::chrono::duration<double>(t1_cmd - t_proc_base).count();
        double u = ru.ru_utime.tv_sec + ru.ru_utime.tv_usec * 1e-6;
        double sy = ru.ru_stime.tv_sec + ru.ru_stime.tv_usec * 1e-6;
        std::string tag = fs::path(args[0]).filename().string();
        for (std::size_t ai = 1; ai < args.size(); ++ai) {
            if (args[ai] == "-o" && ai + 1 < args.size()) { tag += ":" + fs::path(args[ai + 1]).filename().string(); break; }
            if (args[ai] == "--batch-manifest") { tag += ":batch"; break; }
            if (args[ai] == "--swift-c-decls") { tag += ":c-decls"; break; }
            if (args[ai] == "--emit-shards") { tag += ":shards"; break; }
        }
        std::fprintf(stderr, "[trace] %5.2f->%5.2f (wall %4.2fs | user %5.2fs | sys %4.2fs | rss %4.0fMB) %s\n",
                     s0, s1, s1 - s0, u, sy, ru.ru_maxrss / (1024.0 * 1024.0), tag.c_str());
    }
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : 1;
}

std::string detect_macos_sdk() {
    for (const char* cand : {
             "/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk",
             "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"}) {
        if (fs::exists(cand)) return cand;
    }
    std::string out;
    if (run_cmd({"xcrun", "--sdk", "macosx", "--show-sdk-path"}, &out) == 0) {
        while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
        if (!out.empty() && fs::exists(out)) return out;
    }
    return "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk";
}

std::string detect_ios_sim_sdk() {
    std::string out;
    if (run_cmd({"xcrun", "--sdk", "iphonesimulator", "--show-sdk-path"}, &out) == 0) {
        while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
        if (!out.empty() && fs::exists(out)) return out;
    }
    return "/Applications/Xcode.app/Contents/Developer/Platforms/iPhoneSimulator.platform/Developer/SDKs/iPhoneSimulator.sdk";
}

std::string resolve_xcode_usr_tool(const char* name) {
    for (const char* dir : {
             "/Applications/Xcode.app/Contents/Developer/usr/bin/",
             "/Library/Developer/CommandLineTools/usr/bin/"}) {
        std::string cand = std::string(dir) + name;
        if (::access(cand.c_str(), X_OK) == 0) return cand;
    }
    return name;
}

struct PbxManifest {
    std::string product_name;
    std::string bridging_header;
    std::string prefix_header;
    std::string info_plist;
    std::vector<std::string> c_files;
    std::vector<std::string> objc_files;
    std::vector<std::string> swift_files;
    std::vector<std::string> metal_files;
    std::vector<std::string> xib_files;
    std::vector<std::string> xcassets_dirs;
    std::vector<std::string> inc_dirs;
    std::vector<std::string> objc_public_headers;
    std::vector<fs::path> embedded_frameworks;
};

bool extract_pbxproj(const fs::path& pbx_path, const fs::path& root,
                     const std::unordered_set<std::string>& wanted_targets,
                     PbxManifest& out) {
    const std::string pbx = read_all(pbx_path);
    if (pbx.empty()) return false;

    struct Node {
        std::string path;
        std::string source_tree;
        std::vector<std::string> children;
    };
    struct TargetInfo {
        std::string name;
        std::string product_type;
        std::string cfg_list_id;
        std::vector<std::string> phases;
    };
    struct BuildCfg {
        std::string bridging;
        std::string prefix;
        std::string plist;
    };

    std::unordered_map<std::string, Node> groups;
    std::unordered_map<std::string, std::string> parent_of;
    std::unordered_map<std::string, std::string> file_ref_path;
    std::unordered_map<std::string, std::string> file_ref_tree;
    std::unordered_map<std::string, std::string> build_file_to_ref;
    std::unordered_map<std::string, std::vector<std::string>> phase_files;
    std::unordered_map<std::string, std::string> phase_isa;
    std::unordered_map<std::string, std::vector<std::string>> cfg_list_configs;
    std::unordered_map<std::string, BuildCfg> build_cfgs;
    std::string project_cfg_list_id;
    std::string fallback_bridging, fallback_prefix, fallback_plist;
    std::vector<TargetInfo> targets;
    std::vector<std::string> local_swift_pkg_paths;

    auto norm_setting_path = [&](std::string v, bool must_exist) -> std::string {
        if (v.empty()) return {};
        auto replace_var = [&](const std::string& var) {
            std::size_t pos = 0;
            while ((pos = v.find(var, pos)) != std::string::npos) {
                v.replace(pos, var.size(), root.string());
                pos += root.string().size();
            }
        };
        replace_var("$(SRCROOT)");
        replace_var("${SRCROOT}");
        replace_var("$(PROJECT_DIR)");
        replace_var("${PROJECT_DIR}");
        if (v.contains("$(") || v.contains("${")) return {};
        fs::path fp = fs::path(v).is_absolute() ? fs::path(v) : (root / v);
        if (must_exist && !fs::exists(fp)) return {};
        return fp.lexically_normal().string();
    };

    std::istringstream iss(pbx);
    std::string line, cur_id, cur_isa;
    bool in_files_list = false, in_phases_list = false, in_children_list = false, in_cfgs_list = false;
    TargetInfo cur_target;
    Node cur_group;

    while (std::getline(iss, line)) {
        if (line.contains("SWIFT_OBJC_BRIDGING_HEADER = ")) {
            auto p = line.find("SWIFT_OBJC_BRIDGING_HEADER = ") + 29;
            std::string v = norm_setting_path(trim_quotes(line.substr(p)), true);
            if (!v.empty()) {
                if (fallback_bridging.empty()) fallback_bridging = v;
                if (cur_isa == "XCBuildConfiguration" && !cur_id.empty()) build_cfgs[cur_id].bridging = v;
            }
        }
        if (line.contains("GCC_PREFIX_HEADER = ")) {
            auto p = line.find("GCC_PREFIX_HEADER = ") + 20;
            std::string v = norm_setting_path(trim_quotes(line.substr(p)), true);
            if (!v.empty()) {
                if (fallback_prefix.empty()) fallback_prefix = v;
                if (cur_isa == "XCBuildConfiguration" && !cur_id.empty()) build_cfgs[cur_id].prefix = v;
            }
        }
        if (line.contains("INFOPLIST_FILE = ")) {
            auto p = line.find("INFOPLIST_FILE = ") + 17;
            std::string v = norm_setting_path(trim_quotes(line.substr(p)), true);
            if (!v.empty()) {
                if (fallback_plist.empty()) fallback_plist = v;
                if (cur_isa == "XCBuildConfiguration" && !cur_id.empty()) build_cfgs[cur_id].plist = v;
            }
        }
        if (line.contains("isa = PBXBuildFile;")) {
            std::string id = extract_id_prefix(line);
            if (auto fr = line.find("fileRef = "); fr != std::string::npos) {
                std::string ref = line.substr(fr + 10);
                if (auto sp = ref.find_first_of(" ;/"); sp != std::string::npos) ref = ref.substr(0, sp);
                build_file_to_ref[id] = ref;
            }
            continue;
        }
        if (line.contains("isa = PBXFileReference;")) {
            std::string id = extract_id_prefix(line);
            if (auto pp = line.find("path = "); pp != std::string::npos) {
                auto semi = line.find(';', pp);
                file_ref_path[id] = trim_quotes(line.substr(pp + 7, semi - (pp + 7)));
            }
            if (auto st = line.find("sourceTree = "); st != std::string::npos) {
                auto semi = line.find(';', st);
                file_ref_tree[id] = trim_quotes(line.substr(st + 13, semi - (st + 13)));
            }
            continue;
        }
        if (line.size() > 2 && line[0] == '\t' && line[1] == '\t' && line[2] != '\t' && line.contains("= {")) {
            cur_id = extract_id_prefix(line);
            cur_isa.clear();
            in_files_list = in_phases_list = in_children_list = in_cfgs_list = false;
            cur_target = {};
            cur_group = {};
            continue;
        }
        if (line.contains("isa = XCBuildConfiguration;")) {
            cur_isa = "XCBuildConfiguration";
            continue;
        }
        if (cur_isa == "XCBuildConfiguration") {
            if (line == "\t\t};") cur_isa.clear();
            continue;
        }
        if (line.contains("isa = XCConfigurationList;")) {
            cur_isa = "XCConfigurationList";
            continue;
        }
        if (cur_isa == "XCConfigurationList") {
            if (line.contains("buildConfigurations = (")) { in_cfgs_list = true; continue; }
            if (in_cfgs_list) {
                if (line.contains(");")) { in_cfgs_list = false; continue; }
                std::string cid = trim_quotes(line);
                if (auto c = cid.find("/*"); c != std::string::npos) cid = trim_quotes(cid.substr(0, c));
                if (!cid.empty() && cid.back() == ',') cid.pop_back();
                if (!cid.empty()) cfg_list_configs[cur_id].push_back(cid);
                continue;
            }
            if (line == "\t\t};") cur_isa.clear();
            continue;
        }
        if (line.contains("isa = PBXProject;")) {
            cur_isa = "PBXProject";
            continue;
        }
        if (cur_isa == "PBXProject") {
            if (line.contains("buildConfigurationList = ")) {
                std::string cid = trim_quotes(line.substr(line.find("buildConfigurationList = ") + 25));
                if (auto c = cid.find("/*"); c != std::string::npos) cid = trim_quotes(cid.substr(0, c));
                project_cfg_list_id = cid;
                continue;
            }
            if (line == "\t\t};") cur_isa.clear();
            continue;
        }
        if (line.contains("isa = PBXGroup;") || line.contains("isa = PBXVariantGroup;")) {
            cur_isa = "PBXGroup";
            continue;
        }
        if (cur_isa == "PBXGroup") {
            if (line.contains("children = (")) { in_children_list = true; continue; }
            if (in_children_list) {
                if (line.contains(");")) { in_children_list = false; continue; }
                std::string cid = trim_quotes(line);
                if (auto c = cid.find("/*"); c != std::string::npos) cid = trim_quotes(cid.substr(0, c));
                if (!cid.empty() && cid.back() == ',') cid.pop_back();
                if (!cid.empty()) {
                    cur_group.children.push_back(cid);
                    parent_of[cid] = cur_id;
                }
                continue;
            }
            if (line.contains("\t\t\tpath = ")) {
                cur_group.path = trim_quotes(line.substr(line.find("path = ") + 7));
                continue;
            }
            if (line.contains("\t\t\tsourceTree = ")) {
                cur_group.source_tree = trim_quotes(line.substr(line.find("sourceTree = ") + 13));
                continue;
            }
            if (line == "\t\t};") {
                groups[cur_id] = std::move(cur_group);
                cur_isa.clear();
            }
            continue;
        }
        if (line.contains("isa = PBXSourcesBuildPhase;") || line.contains("isa = PBXFrameworksBuildPhase;") ||
            line.contains("isa = PBXResourcesBuildPhase;")) {
            auto a = line.find("isa = ") + 6;
            auto b = line.find(';', a);
            cur_isa = line.substr(a, b - a);
            phase_isa[cur_id] = cur_isa;
            continue;
        }
        if (line.contains("isa = XCLocalSwiftPackageReference;")) {
            cur_isa = "XCLocalSwiftPackageReference";
            continue;
        }
        if (cur_isa == "XCLocalSwiftPackageReference") {
            if (line.contains("relativePath = ")) {
                std::string rp = trim_quotes(line.substr(line.find("relativePath = ") + 15));
                if (!rp.empty()) local_swift_pkg_paths.push_back(rp);
                continue;
            }
            if (line == "\t\t};") cur_isa.clear();
            continue;
        }
        if (line.contains("isa = PBXNativeTarget;")) {
            cur_isa = "PBXNativeTarget";
            continue;
        }
        if (cur_isa == "PBXNativeTarget") {
            if (line.contains("buildPhases = (")) { in_phases_list = true; continue; }
            if (in_phases_list) {
                if (line.contains(");")) { in_phases_list = false; continue; }
                std::string pid = trim_quotes(line);
                if (auto c = pid.find("/*"); c != std::string::npos) pid = trim_quotes(pid.substr(0, c));
                if (!pid.empty() && pid.back() == ',') pid.pop_back();
                if (!pid.empty()) cur_target.phases.push_back(pid);
                continue;
            }
            if (line.contains("\t\t\tname = ")) {
                cur_target.name = trim_quotes(line.substr(line.find("name = ") + 7));
                continue;
            }
            if (line.contains("\t\t\tproductType = ")) {
                cur_target.product_type = trim_quotes(line.substr(line.find("productType = ") + 14));
                continue;
            }
            if (line.contains("\t\t\tbuildConfigurationList = ")) {
                std::string cid = trim_quotes(line.substr(line.find("buildConfigurationList = ") + 25));
                if (auto c = cid.find("/*"); c != std::string::npos) cid = trim_quotes(cid.substr(0, c));
                cur_target.cfg_list_id = cid;
                continue;
            }
            if (line == "\t\t};") {
                if (!cur_target.name.empty()) targets.push_back(std::move(cur_target));
                cur_isa.clear();
            }
            continue;
        }
        if (!cur_isa.empty()) {
            if (line.contains("files = (")) { in_files_list = true; continue; }
            if (in_files_list) {
                if (line.contains(");")) { in_files_list = false; continue; }
                std::string fid = trim_quotes(line);
                if (auto c = fid.find("/*"); c != std::string::npos) fid = trim_quotes(fid.substr(0, c));
                if (!fid.empty() && fid.back() == ',') fid.pop_back();
                if (!fid.empty()) phase_files[cur_id].push_back(fid);
                continue;
            }
            if (line == "\t\t};") cur_isa.clear();
        }
    }

    auto resolve_ref = [&](const std::string& ref_id) -> std::string {
        std::vector<std::string> parts;
        auto it = file_ref_path.find(ref_id);
        if (it == file_ref_path.end()) return {};
        parts.push_back(it->second);
        std::string tree = file_ref_tree[ref_id];
        if (tree == "SOURCE_ROOT" || tree == "<absolute>") {
            fs::path p = (tree == "<absolute>") ? fs::path(it->second) : (root / it->second);
            return p.lexically_normal().string();
        }
        std::string cur = ref_id;
        for (int depth = 0; depth < 32; ++depth) {
            auto pit = parent_of.find(cur);
            if (pit == parent_of.end()) break;
            cur = pit->second;
            auto git = groups.find(cur);
            if (git == groups.end()) break;
            if (!git->second.path.empty()) parts.push_back(git->second.path);
            if (git->second.source_tree == "SOURCE_ROOT") break;
        }
        std::reverse(parts.begin(), parts.end());
        fs::path full = root;
        for (const auto& part : parts) full /= part;
        return full.lexically_normal().string();
    };

    // Auto-select targets if none specified: pick primary application target (preferring xcodeproj stem)
    const std::string proj_stem = pbx_path.parent_path().stem().string();
    std::unordered_set<std::string> active_targets = wanted_targets;
    if (active_targets.empty()) {
        for (const auto& t : targets) {
            if (t.product_type == "com.apple.product-type.application" && t.name == proj_stem) {
                active_targets.insert(t.name);
                if (out.product_name.empty()) out.product_name = t.name;
                break;
            }
        }
        if (active_targets.empty()) {
            for (const auto& t : targets) {
                if (t.product_type == "com.apple.product-type.application") {
                    active_targets.insert(t.name);
                    if (out.product_name.empty()) out.product_name = t.name;
                    break;
                }
            }
        }
        if (active_targets.empty() && !targets.empty()) {
            active_targets.insert(targets[0].name);
            out.product_name = targets[0].name;
        }
    } else if (out.product_name.empty()) {
        for (const auto& t : targets) {
            if (active_targets.contains(t.name) && t.product_type == "com.apple.product-type.application" && t.name == proj_stem) {
                out.product_name = t.name;
                break;
            }
        }
        if (out.product_name.empty()) {
            for (const auto& t : targets) {
                if (active_targets.contains(t.name) && t.product_type == "com.apple.product-type.application") {
                    out.product_name = t.name;
                    break;
                }
            }
        }
        if (out.product_name.empty()) out.product_name = *active_targets.begin();
    }

    // Resolve build settings scoped to active_targets (App target -> non-ThirdParty active targets -> PBXProject -> rest)
    {
        std::vector<std::string> ordered_cfg_lists;
        for (const auto& t : targets) {
            if (active_targets.contains(t.name) && t.product_type == "com.apple.product-type.application" && t.name == out.product_name) {
                if (!t.cfg_list_id.empty()) ordered_cfg_lists.push_back(t.cfg_list_id);
            }
        }
        for (const auto& t : targets) {
            if (active_targets.contains(t.name) && t.product_type == "com.apple.product-type.application" && t.name != out.product_name) {
                if (!t.cfg_list_id.empty()) ordered_cfg_lists.push_back(t.cfg_list_id);
            }
        }
        std::vector<std::string> third_party_cfg_lists;
        for (const auto& t : targets) {
            if (!active_targets.contains(t.name) || t.product_type == "com.apple.product-type.application" || t.cfg_list_id.empty()) continue;
            bool is_tp = false;
            for (const auto& cid : cfg_list_configs[t.cfg_list_id]) {
                const auto& bc = build_cfgs[cid];
                if (bc.prefix.contains("/ThirdParty/") || bc.bridging.contains("/ThirdParty/")) { is_tp = true; break; }
            }
            if (is_tp) third_party_cfg_lists.push_back(t.cfg_list_id);
            else ordered_cfg_lists.push_back(t.cfg_list_id);
        }
        if (!project_cfg_list_id.empty()) ordered_cfg_lists.push_back(project_cfg_list_id);
        for (auto& id : third_party_cfg_lists) ordered_cfg_lists.push_back(std::move(id));

        for (const auto& clid : ordered_cfg_lists) {
            auto it = cfg_list_configs.find(clid);
            if (it == cfg_list_configs.end()) continue;
            for (const auto& cid : it->second) {
                const auto& bc = build_cfgs[cid];
                if (out.bridging_header.empty() && !bc.bridging.empty()) out.bridging_header = bc.bridging;
                if (out.prefix_header.empty() && !bc.prefix.empty()) out.prefix_header = bc.prefix;
                if (out.info_plist.empty() && !bc.plist.empty()) out.info_plist = bc.plist;
            }
        }
        if (out.bridging_header.empty()) out.bridging_header = fallback_bridging;
        if (out.prefix_header.empty()) out.prefix_header = fallback_prefix;
        if (out.info_plist.empty()) out.info_plist = fallback_plist;
    }

    std::unordered_set<std::string> seen;
    for (const auto& t : targets) {
        if (!active_targets.contains(t.name)) continue;
        for (const auto& pid : t.phases) {
            const std::string& isa = phase_isa[pid];
            if (isa == "PBXSourcesBuildPhase") {
                for (const auto& bfid : phase_files[pid]) {
                    auto it_ref = build_file_to_ref.find(bfid);
                    if (it_ref == build_file_to_ref.end()) continue;
                    std::string full = resolve_ref(it_ref->second);
                    if (full.empty() || !seen.insert(full).second || !fs::exists(full)) continue;
                    std::string ext = fs::path(full).extension().string();
                    if (ext == ".c" || ext == ".cc" || ext == ".cpp") out.c_files.push_back(full);
                    else if (ext == ".m" || ext == ".mm") out.objc_files.push_back(full);
                    else if (ext == ".swift") out.swift_files.push_back(full);
                    else if (ext == ".metal") out.metal_files.push_back(full);
                }
            } else if (isa == "PBXResourcesBuildPhase") {
                for (const auto& bfid : phase_files[pid]) {
                    auto it_ref = build_file_to_ref.find(bfid);
                    if (it_ref == build_file_to_ref.end()) continue;
                    std::string full = resolve_ref(it_ref->second);
                    if (!full.empty() && seen.insert(full).second && fs::exists(full)) {
                        std::string ext = fs::path(full).extension().string();
                        if (ext == ".xib" || ext == ".storyboard") out.xib_files.push_back(full);
                        else if (ext == ".xcassets") out.xcassets_dirs.push_back(full);
                    } else if (auto git = groups.find(it_ref->second); git != groups.end()) {
                        // PBXVariantGroup (localized .xib/.storyboard)
                        for (const auto& cid : git->second.children) {
                            std::string cf = resolve_ref(cid);
                            if (cf.empty() || !seen.insert(cf).second || !fs::exists(cf)) continue;
                            std::string ext = fs::path(cf).extension().string();
                            if (ext == ".xib" || ext == ".storyboard") out.xib_files.push_back(cf);
                        }
                    }
                }
            }
        }
    }

    // Include Swift sources from any XCLocalSwiftPackageReference packages (Sources/ and Shared/ subdirs)
    for (const auto& rp : local_swift_pkg_paths) {
        fs::path pkg_root = root / rp;
        for (const char* sub : {"Sources", "Shared", "src"}) {
            fs::path sdir = pkg_root / sub;
            if (!fs::exists(sdir)) continue;
            for (auto it = fs::recursive_directory_iterator(sdir, fs::directory_options::skip_permission_denied);
                 it != fs::recursive_directory_iterator(); ++it) {
                if (it->is_directory()) {
                    const std::string dn = it->path().filename().string();
                    if (dn == "Tests" || dn == "Test" || dn == "Fixtures" || dn == "Examples" ||
                        dn == "Tools" || dn == ".build" || dn == ".git" || dn.ends_with("Tests")) {
                        it.disable_recursion_pending();
                    }
                    continue;
                }
                if (it->is_regular_file() && it->path().extension() == ".swift" &&
                    it->path().filename() != "Package.swift") {
                    std::string full = it->path().lexically_normal().string();
                    if (seen.insert(full).second) out.swift_files.push_back(std::move(full));
                }
            }
        }
    }

    std::unordered_set<std::string> pkg_abs_dirs;
    for (const auto& rp : local_swift_pkg_paths) {
        pkg_abs_dirs.insert((root / rp).lexically_normal().string());
    }
    std::unordered_set<std::string> inc_set;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied);
         it != fs::recursive_directory_iterator(); ++it) {
        if (it->is_directory()) {
            const std::string n = it->path().filename().string();
            if (n == ".git" || n == "ModernTests" || n == "tests" || n == "Tests" ||
                n == "PerformanceTests" || n == "submodules" || n == "docs" || n == "build" ||
                pkg_abs_dirs.contains(it->path().lexically_normal().string())) {
                it.disable_recursion_pending();
                continue;
            }
            if (it->path().extension() == ".framework") {
                out.embedded_frameworks.push_back(it->path());
                fs::path hdrs = it->path() / "Headers";
                if (fs::exists(hdrs)) inc_set.insert(hdrs.string());
                it.disable_recursion_pending();
            }
            continue;
        }
        if (it->is_regular_file() && it->path().extension() == ".h") {
            fs::path pdir = it->path().parent_path();
            inc_set.insert(pdir.string());
            if (pdir != root && pdir.has_parent_path()) {
                fs::path gp = pdir.parent_path();
                if (gp.string().starts_with(root.string())) inc_set.insert(gp.string());
            }
        }
    }
    out.inc_dirs.assign(inc_set.begin(), inc_set.end());
    std::sort(out.inc_dirs.begin(), out.inc_dirs.end());
    std::sort(out.c_files.begin(), out.c_files.end());
    std::sort(out.objc_files.begin(), out.objc_files.end());
    std::sort(out.swift_files.begin(), out.swift_files.end());
    std::sort(out.metal_files.begin(), out.metal_files.end());
    std::sort(out.xib_files.begin(), out.xib_files.end());
    std::sort(out.xcassets_dirs.begin(), out.xcassets_dirs.end());
    std::sort(out.embedded_frameworks.begin(), out.embedded_frameworks.end());
    return true;
}

void print_usage() {
    std::fprintf(stderr,
        "Usage: stlc build (--xcodeproj <App.xcodeproj> | --bazel <workspace> --bazel-target <//pkg:target>) [options]\n"
        "  --targets <A,B,C>        Comma-separated PBXNativeTarget names (default: primary app target)\n"
        "  --bazel <dir>            Bazel workspace root directory\n"
        "  --bazel-target <labels>  Comma-separated Bazel target labels (e.g. //Telegram:Telegram)\n"
        "  --sdk <name>             Target SDK: macosx (default) or iphonesimulator\n"
        "  --product <Name>         Override output .app / binary product name\n"
        "  --out <dir>              Build output directory (default: build/stlc_out)\n"
        "  --bridging-header <file> Override Swift-ObjC bridging header\n"
        "  --prefix-header <file>   Override Obj-C prefix header\n"
        "  --swift-header <name>    Generated Swift-to-ObjC header filename (default: <Product>-Swift.h)\n"
        "  --info-plist <file>      Override Info.plist path\n"
        "  --define <K=V>           Extra preprocessor macro (-D) passed to ftlc\n"
        "  --extra-header <file>    Extra header (-include) passed to Swift ftlc compile\n"
        "  --opt <-O0|-Os|-O3>      Optimization flag for ftlc (default: -O0)\n"
        "  --shards <N>             Swift compilation shards (default: 20, 0 = per-file)\n"
        "  --skip-resources         Skip ibtool/actool/framework staging\n"
        "  --no-link                Compile object files only\n");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::strcmp(argv[1], "build") != 0) {
        print_usage();
        return 2;
    }

    fs::path xcodeproj;
    fs::path bazel_root;
    std::vector<std::string> bazel_targets;
    std::string sdk_name = "macosx";
    fs::path out_dir = "build/stlc_out";
    std::unordered_set<std::string> wanted_targets;
    std::string product_override;
    std::string bridging_override;
    std::string prefix_override;
    std::string swift_hdr_override;
    std::string info_plist_override;
    std::string opt_flag = "-O0";
    std::vector<std::string> defines;
    std::vector<std::string> extra_headers;
    int num_shards = 20;
    bool skip_resources = false;
    bool no_link = false;

    for (int i = 2; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "--xcodeproj" && i + 1 < argc) xcodeproj = argv[++i];
        else if (a == "--bazel" && i + 1 < argc) bazel_root = argv[++i];
        else if (a == "--bazel-target" && i + 1 < argc) {
            std::istringstream ss(argv[++i]);
            std::string tok;
            while (std::getline(ss, tok, ',')) if (!tok.empty()) bazel_targets.push_back(tok);
        } else if (a == "--sdk" && i + 1 < argc) sdk_name = argv[++i];
        else if (a == "--out" && i + 1 < argc) out_dir = argv[++i];
        else if (a == "--product" && i + 1 < argc) product_override = argv[++i];
        else if (a == "--bridging-header" && i + 1 < argc) bridging_override = argv[++i];
        else if (a == "--prefix-header" && i + 1 < argc) prefix_override = argv[++i];
        else if (a == "--swift-header" && i + 1 < argc) swift_hdr_override = argv[++i];
        else if (a == "--info-plist" && i + 1 < argc) info_plist_override = argv[++i];
        else if (a == "--opt" && i + 1 < argc) opt_flag = argv[++i];
        else if (a == "--shards" && i + 1 < argc) num_shards = std::atoi(argv[++i]);
        else if (a == "--define" && i + 1 < argc) defines.emplace_back(argv[++i]);
        else if (a == "--extra-header" && i + 1 < argc) extra_headers.emplace_back(argv[++i]);
        else if (a == "--skip-resources") skip_resources = true;
        else if (a == "--no-link") no_link = true;
        else if ((a == "--target" || a == "--targets") && i + 1 < argc) {
            std::istringstream ss(argv[++i]);
            std::string tok;
            while (std::getline(ss, tok, ',')) {
                if (!tok.empty()) wanted_targets.insert(tok);
            }
        } else {
            std::fprintf(stderr, "stlc: unknown argument '%s'\n", argv[i]);
            return 2;
        }
    }

    if (xcodeproj.empty() && bazel_root.empty()) {
        std::fprintf(stderr, "stlc: --xcodeproj or --bazel is required\n");
        print_usage();
        return 2;
    }
    const bool is_ios_sim = (sdk_name == "iphonesimulator");
    if (is_ios_sim) {
        defines.emplace_back("TARGET_OS_IPHONE=1");
        defines.emplace_back("TARGET_OS_IOS=1");
        defines.emplace_back("TARGET_OS_SIMULATOR=1");
        defines.emplace_back("TARGET_OS_OSX=0");
    }
    fs::path pbx_path;
    fs::path repo_root;
    if (!bazel_root.empty()) {
        bazel_root = fs::weakly_canonical(bazel_root);
        repo_root = bazel_root;
        if (bazel_targets.empty()) {
            std::fprintf(stderr, "stlc: --bazel-target is required with --bazel\n");
            return 2;
        }
    } else {
        xcodeproj = fs::weakly_canonical(xcodeproj);
        pbx_path = fs::is_directory(xcodeproj) ? (xcodeproj / "project.pbxproj") : xcodeproj;
        repo_root = fs::is_directory(xcodeproj) ? xcodeproj.parent_path() : xcodeproj.parent_path().parent_path();
    }
    const fs::path stlc_bin_dir = fs::weakly_canonical(argv[0]).parent_path();
    const fs::path stlc_root = stlc_bin_dir.parent_path();
    const fs::path inc_root = stlc_root / "include";
    const fs::path src_root = stlc_root / "src";

    const auto t_start = std::chrono::steady_clock::now();
    auto elapsed_s = [](auto t0) {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };

    fs::create_directories(out_dir);
    PbxManifest mf;
    if (!bazel_root.empty()) {
        if (!stlc_bazel::extract_bazel_graph(bazel_root, bazel_targets, mf, defines, read_all, out_dir / "bazel_gen")) {
            std::fprintf(stderr, "stlc: failed to extract Bazel targets from %s\n", bazel_root.c_str());
            return 1;
        }
    } else if (!extract_pbxproj(pbx_path, repo_root, wanted_targets, mf)) {
        std::fprintf(stderr, "stlc: failed to read %s\n", pbx_path.c_str());
        return 1;
    }
    if (!product_override.empty()) mf.product_name = product_override;
    if (!bridging_override.empty()) mf.bridging_header = bridging_override;
    if (!prefix_override.empty()) mf.prefix_header = prefix_override;
    if (!info_plist_override.empty()) mf.info_plist = info_plist_override;
    const std::string swift_hdr_name = swift_hdr_override.empty() ? (mf.product_name + "-Swift.h") : swift_hdr_override;

    std::printf("[stlc] Project: %s (%zu C, %zu Obj-C, %zu Swift, %zu Metal, %zu XIB)\n",
                mf.product_name.c_str(), mf.c_files.size(), mf.objc_files.size(),
                mf.swift_files.size(), mf.metal_files.size(), mf.xib_files.size());

    // Write manifests
    const fs::path sdk_dir = out_dir / "sdk";
    const fs::path gen_objc_dir = out_dir / "gen_objc";
    const fs::path gen_swift_dir = out_dir / "gen_swift";
    const fs::path obj_objc_dir = out_dir / "obj_objc";
    const fs::path obj_swift_dir = out_dir / "obj_swift";
    fs::create_directories(sdk_dir);
    fs::create_directories(gen_objc_dir);
    fs::create_directories(gen_swift_dir);
    fs::create_directories(obj_objc_dir);
    fs::create_directories(obj_swift_dir);

    auto write_lines = [](const fs::path& p, const std::vector<std::string>& lines) {
        std::string s;
        for (const auto& l : lines) { s += l; s += '\n'; }
        write_if_changed(p, s);
    };
    const fs::path inc_dirs_file = out_dir / "manifest_inc_dirs.txt";
    const fs::path objc_manifest_file = out_dir / "manifest_objc.txt";
    const fs::path swift_manifest_file = out_dir / "manifest_swift.txt";
    write_lines(inc_dirs_file, mf.inc_dirs);
    write_lines(objc_manifest_file, mf.objc_files);
    write_lines(out_dir / "manifest_c.txt", mf.c_files);
    write_lines(swift_manifest_file, mf.swift_files);

    const fs::path app_dir = out_dir / (mf.product_name + ".app");
    const fs::path macos_dir = is_ios_sim ? app_dir : (app_dir / "Contents/MacOS");
    const fs::path res_dir = is_ios_sim ? app_dir : (app_dir / "Contents/Resources");
    const fs::path fw_dir = is_ios_sim ? (app_dir / "Frameworks") : (app_dir / "Contents/Frameworks");
    if (!no_link) {
        fs::create_directories(macos_dir);
        fs::create_directories(res_dir);
    }

    // Overlap resource compilation (ibtool/actool), Info.plist, and APFS clonefile() framework staging/signing
    // concurrently across worker threads while SDK/transpile/compile+link run.
    std::vector<std::thread> res_pool;
    std::atomic<bool> all_fws_signed{true};
    if (!no_link && !skip_resources) {
        if (!mf.info_plist.empty() && fs::exists(mf.info_plist)) {
            std::string pl = read_all(mf.info_plist);
            auto replace_all = [&](const std::string& from, const std::string& to) {
                std::size_t p = 0;
                while ((p = pl.find(from, p)) != std::string::npos) {
                    pl.replace(p, from.size(), to);
                    p += to.size();
                }
            };
            replace_all("$(EXECUTABLE_NAME)", mf.product_name);
            replace_all("$(PRODUCT_NAME)", mf.product_name);
            replace_all("$(PRODUCT_BUNDLE_IDENTIFIER)", "com.stlc." + mf.product_name);
            fs::create_directories(app_dir / "Contents");
            write_if_changed(app_dir / "Contents/Info.plist", pl);
        }
        if (!mf.embedded_frameworks.empty()) {
            fs::create_directories(fw_dir);
        }
        struct ResTask {
            int kind; // 0 = xib, 1 = actool, 2 = framework stage+sign
            std::size_t idx;
        };
        std::vector<ResTask> rtasks;
        if (!mf.xcassets_dirs.empty()) rtasks.push_back({1, 0});
        for (std::size_t i = 0; i < mf.xib_files.size(); ++i) rtasks.push_back({0, i});
        for (std::size_t i = 0; i < mf.embedded_frameworks.size(); ++i) rtasks.push_back({2, i});

        if (!rtasks.empty()) {
            const std::string ibtool_bin = resolve_xcode_usr_tool("ibtool");
            const std::string actool_bin = resolve_xcode_usr_tool("actool");
            unsigned rnt = 3;
            if (rnt > rtasks.size()) rnt = static_cast<unsigned>(rtasks.size());
            auto next_rt = std::make_shared<std::atomic<std::size_t>>(0);
            auto rtasks_sp = std::make_shared<std::vector<ResTask>>(std::move(rtasks));
            for (unsigned t = 0; t < rnt; ++t) {
                res_pool.emplace_back([&, next_rt, rtasks_sp, ibtool_bin, actool_bin]() {
                    while (true) {
                        std::size_t ti = next_rt->fetch_add(1, std::memory_order_relaxed);
                        if (ti >= rtasks_sp->size()) break;
                        const auto& rt = (*rtasks_sp)[ti];
                        if (rt.kind == 0) {
                            const std::string& xib = mf.xib_files[rt.idx];
                            fs::path p(xib);
                            std::string ext = p.extension().string();
                            fs::path out_nib = res_dir / (p.stem().string() + (ext == ".storyboard" ? ".storyboardc" : ".nib"));
                            std::string log;
                            run_cmd({ibtool_bin, "--compile", out_nib.string(), xib}, &log, -1, true);
                        } else if (rt.kind == 1) {
                            std::string log;
                            std::vector<std::string> ac = {actool_bin, "--compile", res_dir.string(), "--platform", "macosx", "--minimum-deployment-target", "13.0"};
                            for (const auto& a : mf.xcassets_dirs) ac.push_back(a);
                            run_cmd(ac, &log, -1, true);
                        } else if (rt.kind == 2) {
                            const fs::path& fw = mf.embedded_frameworks[rt.idx];
                            const fs::path dst = fw_dir / fw.filename();
                            std::error_code ec;
                            if (fs::exists(dst, ec)) fs::remove_all(dst, ec);
                            std::string cplog;
                            if (run_cmd({"/bin/cp", "-cR", fw.string(), dst.string()}, &cplog, -1, true) != 0) {
                                fs::copy(fw, dst,
                                         fs::copy_options::recursive | fs::copy_options::overwrite_existing | fs::copy_options::copy_symlinks, ec);
                            }
                            const bool has_sig = fs::exists(dst / "Versions/Current/_CodeSignature/CodeResources", ec) ||
                                                 fs::exists(dst / "_CodeSignature/CodeResources", ec);
                            if (!has_sig) {
                                std::string slog;
                                if (run_cmd({"codesign", "--force", "--deep", "--sign", "-", dst.string()}, &slog) != 0) {
                                    all_fws_signed.store(false, std::memory_order_relaxed);
                                }
                            }
                        }
                    }
                });
            }
        }
    }
    auto join_res_pool = [&]() {
        for (auto& th : res_pool) {
            if (th.joinable()) th.join();
        }
        res_pool.clear();
    };

    // Phase 1: SDK tables (cached)
    const auto t_sdk = std::chrono::steady_clock::now();
    if (!fs::exists(sdk_dir / "sdk_classes.txt") || !fs::exists(sdk_dir / "AppleSDK_c_types.hpp")) {
        const std::string target_sdk = is_ios_sim ? detect_ios_sim_sdk() : detect_macos_sdk();
        std::string out_log;
        if (run_cmd({(stlc_bin_dir / "gen_sdk_fw").string(), target_sdk, repo_root.string(), sdk_dir.string()}, &out_log) != 0) {
            std::fprintf(stderr, "stlc: gen_sdk_fw failed:\n%s\n", out_log.c_str());
            return 1;
        }
    }
    const double dt_sdk = elapsed_s(t_sdk);

    // Phase 2 & 3: Swift transpilation + overlapped Obj-C batch transpilation (+ overlapped Obj-C --macho-obj shards)
    const auto t_trans = std::chrono::steady_clock::now();
    const fs::path bridging_c_decls = sdk_dir / "bridging_c_decls.hpp";
    bool objc_shards_overlapped = false;
    bool swift_shards_overlapped = false;
    std::vector<std::string> overlapped_shard_objs;
    std::vector<std::string> overlapped_shard_logs;
    std::vector<std::string> overlapped_objc_main;
    std::vector<fs::path> overlapped_swift_objs;
    std::vector<std::string> overlapped_swift_logs;
    std::atomic<int> overlapped_swift_fail{0};
    std::unordered_set<std::string> overlapped_c_sources;
    std::atomic<int> overlapped_shard_fail{0};
    std::vector<std::thread> overlapped_sh_pool;
    std::vector<std::thread> overlapped_sw_pool;
    auto t_osh_start = std::chrono::steady_clock::now();
    auto t_swsh_start = std::chrono::steady_clock::now();
    auto join_overlapped_objc_shards = [&]() {
        for (auto& th : overlapped_sh_pool) {
            if (th.joinable()) th.join();
        }
        overlapped_sh_pool.clear();
    };
    auto join_overlapped_swift_shards = [&]() {
        for (auto& th : overlapped_sw_pool) {
            if (th.joinable()) th.join();
        }
        overlapped_sw_pool.clear();
    };
    if (!mf.swift_files.empty()) {
        // Pre-write secondary *-Swift.h forwarders in parallel while bridging header transpiles
        std::thread fwd_th([&]() {
            if (mf.objc_files.empty()) return;
            std::unordered_set<std::string> seen_sw_hdrs = {swift_hdr_name};
            for (const auto& of : mf.objc_files) {
                std::string txt = read_all(of);
                std::size_t p = 0;
                while ((p = txt.find("-Swift.h\"", p)) != std::string::npos) {
                    std::size_t q = txt.rfind('"', p);
                    if (q != std::string::npos && p - q < 128) {
                        std::string hn = txt.substr(q + 1, (p + 8) - (q + 1));
                        if (!hn.contains('/') && seen_sw_hdrs.insert(hn).second) {
                            fs::path hp = sdk_dir / hn;
                            if (!fs::exists(hp)) {
                                write_if_changed(hp, "#pragma once\n#import \"" + swift_hdr_name + "\"\n");
                            }
                        }
                    }
                    p += 9;
                }
            }
        });
        if (mf.bridging_header.empty() && !mf.objc_public_headers.empty()) {
            std::string bh = "#pragma once\n";
            for (const auto& h : mf.objc_public_headers) {
                if (h.ends_with("/sqlite3ext.h") || h == "sqlite3ext.h") continue;
                bh += "#import \"" + h + "\"\n";
            }
            const fs::path synth_bh = sdk_dir / "bazel_bridging.h";
            write_if_changed(synth_bh, bh);
            mf.bridging_header = synth_bh.string();
        }
        if (!mf.bridging_header.empty() && fs::exists(mf.bridging_header)) {
            const auto t_br = std::chrono::steady_clock::now();
            std::string log;
            if (run_cmd({(stlc_bin_dir / "objc2ftlc").string(), "--swift-c-decls",
                         "--sdk-dir", sdk_dir.string(),
                         "--inc-dirs-file", inc_dirs_file.string(),
                         "-o", bridging_c_decls.string(),
                         mf.bridging_header}, &log) != 0) {
                if (fwd_th.joinable()) fwd_th.join();
                std::fprintf(stderr, "stlc: bridging header transpilation failed:\n%s\n", log.c_str());
                return 1;
            }
            if (std::getenv("STLC_TIME")) {
                std::fprintf(stderr, "  [stlc] bridging_c_decls: %.2fs\n", elapsed_s(t_br));
            }
        }

        int ready_pipe[2] = {-1, -1};
        const bool overlap_objc = !mf.objc_files.empty() && (::pipe(ready_pipe) == 0);
        if (overlap_objc) {
            fcntl(ready_pipe[0], F_SETFD, FD_CLOEXEC);
        }

        const int esh_swift = std::max(1, std::min(8, std::atoi(std::getenv("STLC_SW_SHARDS") ? std::getenv("STLC_SW_SHARDS") : "4")));
        const bool direct_swift_shards = !no_link && mf.swift_files.size() >= 64 && !std::getenv("STLC_NO_SHARD_SWIFT");
        const bool use_fork_shards = direct_swift_shards && !std::getenv("STLC_NO_FORK_SHARDS");
        std::vector<std::string> sw_args = {
            (stlc_bin_dir / "swift2ftlc").string(),
            "--sdk-dir", sdk_dir.string(),
            "--objc-inc-dirs", inc_dirs_file.string(),
            "--emit-objc-header", (sdk_dir / swift_hdr_name).string(),
            "--emit-units", gen_swift_dir.string(),
            "--manifest", swift_manifest_file.string()
        };
        if (direct_swift_shards) {
            sw_args.push_back("--emit-shards");
            sw_args.push_back(std::to_string(esh_swift));
            if (use_fork_shards) sw_args.push_back("--emit-fork-bundle");
            for (const auto& h : extra_headers) {
                sw_args.push_back("--extra-header");
                sw_args.push_back(fs::weakly_canonical(h).string());
            }
        }
        if (overlap_objc) {
            sw_args.push_back("--objc-header-ready-fd");
            sw_args.push_back(std::to_string(ready_pipe[1]));
        }
        if (mf.bridging_header.empty() && !mf.objc_public_headers.empty()) {
            std::string bh = "#pragma once\n";
            for (const auto& h : mf.objc_public_headers) {
                if (h.ends_with("/sqlite3ext.h") || h == "sqlite3ext.h") continue;
                bh += "#import \"" + h + "\"\n";
            }
            const fs::path synth_bh = sdk_dir / "bazel_bridging.h";
            write_if_changed(synth_bh, bh);
            mf.bridging_header = synth_bh.string();
        }
        if (!mf.bridging_header.empty() && fs::exists(mf.bridging_header)) {
            sw_args.push_back("--bridging-header");
            sw_args.push_back(mf.bridging_header);
            sw_args.push_back("--objc-reexport-header");
            sw_args.push_back(mf.bridging_header);
        }
        if (!fs::exists(bridging_c_decls)) {
            write_if_changed(bridging_c_decls, "#pragma once\n");
        }
        if (is_ios_sim) {
            sw_args.push_back("--ios");
        }
        if (!bazel_root.empty()) {
            sw_args.push_back("--allow-external-types");
        }
        sw_args.push_back("--swift-c-decls");
        sw_args.push_back(bridging_c_decls.filename().string());

        if (overlap_objc) {
            std::string sw_log;
            int sw_rc = 1;
            std::thread sw_th([&]() {
                sw_rc = run_cmd(sw_args, &sw_log, ready_pipe[1]);
                if (std::getenv("STLC_SW_TIME") && !sw_log.empty()) {
                    std::fprintf(stderr, "%s", sw_log.c_str());
                }
                if (sw_rc == 0 && !no_link && !std::getenv("STLC_NO_SHARD_SWIFT")) {
                    const std::string sw_j = std::getenv("STLC_SW_J") ? std::getenv("STLC_SW_J") : "1";
                    if (use_fork_shards && fs::exists(gen_swift_dir / "swift_fork_bundle.cpp")) {
                        t_swsh_start = std::chrono::steady_clock::now();
                        overlapped_swift_objs.resize(static_cast<std::size_t>(esh_swift));
                        overlapped_swift_logs.resize(1);
                        std::string out_list;
                        for (int s = 0; s < esh_swift; ++s) {
                            char namebuf[64];
                            std::snprintf(namebuf, sizeof(namebuf), "swift_shard_%02d.o", s);
                            fs::path obj = obj_swift_dir / namebuf;
                            overlapped_swift_objs[static_cast<std::size_t>(s)] = obj;
                            if (s) out_list.push_back(',');
                            out_list += obj.string();
                        }
                        fs::path bundle_src = gen_swift_dir / "swift_fork_bundle.cpp";
                        overlapped_sw_pool.emplace_back([&, bundle_src, out_list, sw_j]() {
                            std::vector<std::string> cmd = {
                                "ftlc", "-std=c++23", opt_flag, "-w", "-j", sw_j, "--fork-shards", out_list, "-DFTLC_MACHO_SHARD",
                                "-include", (inc_root / "darwin_compat.h").string(),
                                "-I" + (inc_root / "darwin").string(),
                                "-I" + inc_root.string(),
                                "-I" + sdk_dir.string(),
                                "-I" + gen_swift_dir.string()
                            };
                            if (std::getenv("STLC_FTLC_TIME")) cmd.insert(cmd.begin() + 1, "--time");
                            if (std::getenv("STLC_PRINT_CMD")) {
                                std::fprintf(stderr, "[cmd]");
                                for (const auto& a : cmd) std::fprintf(stderr, " %s", a.c_str());
                                std::fprintf(stderr, "\n");
                            }
                            for (const auto& d : defines) cmd.push_back("-D" + d);
                            for (const auto& d : mf.inc_dirs) {
                                cmd.push_back("-I");
                                cmd.push_back(d);
                            }
                            cmd.push_back(bundle_src.string());
                            const auto tk = std::chrono::steady_clock::now();
                            if (run_cmd(cmd, &overlapped_swift_logs[0]) != 0) overlapped_swift_fail.store(1);
                            if (std::getenv("STLC_TIME")) {
                                std::fprintf(stderr, "  [stlc] swift_fork_shards(%d): %.2fs\n%s", esh_swift, elapsed_s(tk), overlapped_swift_logs[0].c_str());
                            }
                        });
                        swift_shards_overlapped = true;
                    } else if (direct_swift_shards && fs::exists(gen_swift_dir / "swift_shard_00.cpp")) {
                        t_swsh_start = std::chrono::steady_clock::now();
                        overlapped_swift_objs.resize(static_cast<std::size_t>(esh_swift));
                        overlapped_swift_logs.resize(static_cast<std::size_t>(esh_swift));
                        overlapped_sw_pool.reserve(static_cast<std::size_t>(esh_swift));
                        for (int s = 0; s < esh_swift; ++s) {
                            char namebuf[64];
                            std::snprintf(namebuf, sizeof(namebuf), "swift_shard_%02d", s);
                            fs::path src = gen_swift_dir / (std::string(namebuf) + ".cpp");
                            fs::path obj = obj_swift_dir / (std::string(namebuf) + ".o");
                            overlapped_swift_objs[static_cast<std::size_t>(s)] = obj;
                            overlapped_sw_pool.emplace_back([&, s, src, obj, sw_j]() {
                                std::vector<std::string> cmd = {
                                    "ftlc", "-std=c++23", opt_flag, "-w", "-j", sw_j, "--macho-obj", "-DFTLC_MACHO_SHARD",
                                    "-include", (inc_root / "darwin_compat.h").string(),
                                    "-I" + (inc_root / "darwin").string(),
                                    "-I" + inc_root.string(),
                                    "-I" + sdk_dir.string(),
                                    "-I" + gen_swift_dir.string()
                                };
                                for (const auto& d : defines) cmd.push_back("-D" + d);
                                for (const auto& d : mf.inc_dirs) {
                                    cmd.push_back("-I");
                                    cmd.push_back(d);
                                }
                                cmd.push_back(src.string());
                                cmd.push_back("-o");
                                cmd.push_back(obj.string());
                                const auto tk = std::chrono::steady_clock::now();
                                if (run_cmd(cmd, &overlapped_swift_logs[static_cast<std::size_t>(s)]) != 0) overlapped_swift_fail.store(1);
                                if (std::getenv("STLC_TIME")) {
                                    std::fprintf(stderr, "  [stlc] swift_shard_%02d: %.2fs\n", s, elapsed_s(tk));
                                }
                            });
                        }
                        swift_shards_overlapped = true;
                    } else {
                    std::vector<fs::path> ufiles;
                    for (const auto& ent : fs::directory_iterator(gen_swift_dir)) {
                        if (ent.is_regular_file() && ent.path().extension() == ".cpp") ufiles.push_back(ent.path());
                    }
                    std::sort(ufiles.begin(), ufiles.end());
                    if (ufiles.size() >= 64) {
                        t_swsh_start = std::chrono::steady_clock::now();
                        std::string extra_inc_pfx;
                        for (const auto& h : extra_headers) {
                            extra_inc_pfx += "#include \"" + fs::weakly_canonical(h).string() + "\"\n";
                        }
                        const int esh = std::max(1, std::min(8, std::atoi(std::getenv("STLC_SW_SHARDS") ? std::getenv("STLC_SW_SHARDS") : "3")));
                        const fs::path shard_dir = obj_swift_dir / "_shards";
                        fs::create_directories(shard_dir);
                        std::vector<std::pair<std::uintmax_t, std::size_t>> sized;
                        for (std::size_t i = 0; i < ufiles.size(); ++i) {
                            std::error_code ec;
                            std::uintmax_t sz = fs::file_size(ufiles[i], ec);
                            if (ufiles[i].filename() == "zzzz_swift_objc_exports.cpp") sz /= 2;
                            sized.emplace_back(sz, i);
                        }
                        std::sort(sized.rbegin(), sized.rend());
                        std::vector<std::uintmax_t> load(static_cast<std::size_t>(esh), 0);
                        std::vector<std::vector<std::size_t>> bins(static_cast<std::size_t>(esh));
                        for (const auto& [sz, idx] : sized) {
                            std::size_t best = 0;
                            for (std::size_t b = 1; b < load.size(); ++b) if (load[b] < load[best]) best = b;
                            bins[best].push_back(idx);
                            load[best] += sz + 64;
                        }
                        overlapped_swift_objs.resize(static_cast<std::size_t>(esh));
                        overlapped_swift_logs.resize(static_cast<std::size_t>(esh));
                        overlapped_sw_pool.reserve(static_cast<std::size_t>(esh));
                        for (int s = 0; s < esh; ++s) {
                            auto& bin = bins[static_cast<std::size_t>(s)];
                            std::sort(bin.begin(), bin.end());
                            std::string body = extra_inc_pfx + "#include \"swift_decls.hpp\"\n";
                            body.reserve(load[static_cast<std::size_t>(s)] + 256);
                            for (std::size_t idx : bin) {
                                std::string fname = ufiles[idx].filename().string();
                                std::string content = read_all(ufiles[idx]);
                                std::size_t start = 0;
                                if (content.starts_with("#include \"swift_decls.hpp\"")) {
                                    auto nl = content.find('\n');
                                    start = (nl == std::string::npos) ? content.size() : nl + 1;
                                }
                                if (start < content.size()) {
                                    body += "#line 2 \"" + fname + "\"\n";
                                    body.append(content, start, content.size() - start);
                                    if (body.back() != '\n') body.push_back('\n');
                                }
                            }
                            char namebuf[64];
                            std::snprintf(namebuf, sizeof(namebuf), "swift_shard_%02d", s);
                            fs::path src = shard_dir / (std::string(namebuf) + ".cpp");
                            fs::path obj = obj_swift_dir / (std::string(namebuf) + ".o");
                            write_if_changed(src, body);
                            overlapped_swift_objs[static_cast<std::size_t>(s)] = obj;
                            overlapped_sw_pool.emplace_back([&, s, src, obj]() {
                                std::vector<std::string> cmd = {
                                    "ftlc", "-std=c++23", opt_flag, "-w", "-j", "2", "--macho-obj", "-DFTLC_MACHO_SHARD",
                                    "-include", (inc_root / "darwin_compat.h").string(),
                                    "-I" + (inc_root / "darwin").string(),
                                    "-I" + inc_root.string(),
                                    "-I" + sdk_dir.string(),
                                    "-I" + gen_swift_dir.string()
                                };
                                for (const auto& d : defines) cmd.push_back("-D" + d);
                                for (const auto& d : mf.inc_dirs) {
                                    cmd.push_back("-I");
                                    cmd.push_back(d);
                                }
                                cmd.push_back(src.string());
                                cmd.push_back("-o");
                                cmd.push_back(obj.string());
                                const auto tk = std::chrono::steady_clock::now();
                                if (run_cmd(cmd, &overlapped_swift_logs[static_cast<std::size_t>(s)]) != 0) overlapped_swift_fail.store(1);
                                if (std::getenv("STLC_TIME")) {
                                    std::fprintf(stderr, "  [stlc] swift_shard_%02d: %.2fs\n", s, elapsed_s(tk));
                                }
                            });
                        }
                        swift_shards_overlapped = true;
                    }
                    }
                }
            });
            char ready_byte = 0;
            const ssize_t got = ::read(ready_pipe[0], &ready_byte, 1);
            ::close(ready_pipe[0]);
            if (fwd_th.joinable()) fwd_th.join();

            int oc_rc = 0;
            std::string oc_log;
            if (got == 1) {
                std::vector<std::string> oc_args = {
                    (stlc_bin_dir / "objc2ftlc").string(),
                    "--sdk-dir", sdk_dir.string(),
                    "--inc-dirs-file", inc_dirs_file.string(),
                    "-I", sdk_dir.string(),
                    "--batch-manifest", objc_manifest_file.string(),
                    "--out-dir", gen_objc_dir.string()
                };
                if (!mf.prefix_header.empty() && fs::exists(mf.prefix_header)) {
                    oc_args.push_back("--prefix-header");
                    oc_args.push_back(mf.prefix_header);
                }
                const auto t_oc = std::chrono::steady_clock::now();
                oc_rc = run_cmd(oc_args, &oc_log, -1, false);
                if (std::getenv("STLC_TIME")) {
                    std::fprintf(stderr, "  [stlc] objc2ftlc: %.2fs\n", elapsed_s(t_oc));
                }
                if (oc_rc == 0 && !no_link && !std::getenv("STLC_NO_SHARD_OBJC")) {
                    const auto t_prep = std::chrono::steady_clock::now();
                    // Launch parallel Obj-C --macho-obj shards immediately while swift2ftlc finishes
                    std::vector<fs::path> gen_objc_files;
                    for (const auto& ent : fs::directory_iterator(gen_objc_dir)) {
                        if (ent.is_regular_file() && ent.path().extension() == ".cpp") {
                            gen_objc_files.push_back(ent.path());
                        }
                    }
                    std::sort(gen_objc_files.begin(), gen_objc_files.end());
                    if (gen_objc_files.size() >= 64) {
                        t_osh_start = std::chrono::steady_clock::now();
                        std::vector<fs::path> non_cat_p, cat_p;
                        for (const auto& p : gen_objc_files) {
                            if (p.filename().string().contains('+')) cat_p.push_back(p);
                            else non_cat_p.push_back(p);
                        }
                        std::vector<std::vector<std::string>> super_deps(non_cat_p.size());
                        std::vector<std::vector<std::string>> owned_cls(non_cat_p.size());
                        const std::string needle = "::ftlc_objc::allocate_class(\"";
                        unsigned snt = std::thread::hardware_concurrency();
                        if (snt == 0) snt = 8;
                        std::atomic<std::size_t> anext{0};
                        const unsigned ant = std::min<unsigned>(snt, static_cast<unsigned>(non_cat_p.size()));
                        std::vector<std::thread> apool;
                        apool.reserve(ant);
                        for (unsigned t = 0; t < ant; ++t) {
                            apool.emplace_back([&]() {
                                while (true) {
                                    std::size_t i = anext.fetch_add(1, std::memory_order_relaxed);
                                    if (i >= non_cat_p.size()) break;
                                    std::string txt = read_all(non_cat_p[i]);
                                    std::size_t pos = 0;
                                    while ((pos = txt.find(needle, pos)) != std::string::npos) {
                                        pos += needle.size();
                                        std::size_t q1 = txt.find('"', pos);
                                        if (q1 == std::string::npos) break;
                                        std::string cls = txt.substr(pos, q1 - pos);
                                        owned_cls[i].push_back(cls);
                                        std::size_t q2 = txt.find('"', q1 + 1);
                                        if (q2 != std::string::npos) {
                                            std::size_t q3 = txt.find('"', q2 + 1);
                                            if (q3 != std::string::npos) {
                                                std::string sup = txt.substr(q2 + 1, q3 - q2 - 1);
                                                if (!sup.empty() && sup != cls) super_deps[i].push_back(std::move(sup));
                                            }
                                        }
                                        pos = q1 + 1;
                                    }
                                }
                            });
                        }
                        for (auto& th : apool) th.join();
                        std::unordered_map<std::string, std::size_t> cls_owner;
                        for (std::size_t i = 0; i < non_cat_p.size(); ++i)
                            for (const auto& cls : owned_cls[i]) cls_owner[cls] = i;
                        std::vector<std::string> ordered_oc;
                        auto push_p = [&](const fs::path& p) {
                            const std::string fn = p.filename().string();
                            const bool is_main = fn == "main.cpp" || fn.ends_with("_main.cpp");
                            if (is_main) overlapped_objc_main.push_back(p.string());
                            else ordered_oc.push_back(p.string());
                        };
                        std::vector<uint8_t> vis(non_cat_p.size(), 0);
                        auto visit = [&](auto& self, std::size_t i) -> void {
                            if (vis[i]) return;
                            vis[i] = 1;
                            for (const auto& sup : super_deps[i]) {
                                auto it = cls_owner.find(sup);
                                if (it != cls_owner.end() && it->second != i) self(self, it->second);
                            }
                            vis[i] = 2;
                            push_p(non_cat_p[i]);
                        };
                        for (std::size_t i = 0; i < non_cat_p.size(); ++i) visit(visit, i);
                        for (const auto& p : cat_p) push_p(p);
                        // Also transpile any non-extern-"C" .c files into _c_tmp in parallel and include them in the shards
                        fs::path c_tmp_dir = obj_objc_dir / "_c_tmp";
                        std::vector<std::size_t> c_ov_idx;
                        for (std::size_t ci = 0; ci < mf.c_files.size(); ++ci) {
                            fs::path cf(mf.c_files[ci]);
                            if (cf.extension() != ".c") continue;
                            fs::path hdr = cf;
                            hdr.replace_extension(".h");
                            bool native_c = true;
                            if (fs::exists(hdr)) {
                                std::string htxt = read_all(hdr);
                                if (!htxt.contains("extern \"C\"") && !htxt.contains("__BEGIN_DECLS")) native_c = false;
                            }
                            if (!native_c) c_ov_idx.push_back(ci);
                        }
                        if (!c_ov_idx.empty()) {
                            fs::create_directories(c_tmp_dir);
                            std::vector<std::string> c_ov_out(c_ov_idx.size());
                            std::vector<std::thread> c_pool;
                            c_pool.reserve(c_ov_idx.size());
                            for (std::size_t k = 0; k < c_ov_idx.size(); ++k) {
                                c_pool.emplace_back([&, k]() {
                                    const std::size_t ci = c_ov_idx[k];
                                    fs::path tmp_cpp = c_tmp_dir / ("c_cpp_ov_" + std::to_string(ci) + ".cpp");
                                    std::string tlog;
                                    if (run_cmd({(stlc_bin_dir / "objc2ftlc").string(), "--sdk-dir", sdk_dir.string(),
                                                 "--inc-dirs-file", inc_dirs_file.string(), "-I", sdk_dir.string(),
                                                 "-o", tmp_cpp.string(), mf.c_files[ci]}, &tlog) == 0) {
                                        c_ov_out[k] = tmp_cpp.string();
                                    }
                                });
                            }
                            for (auto& th : c_pool) th.join();
                            for (std::size_t k = 0; k < c_ov_idx.size(); ++k) {
                                if (!c_ov_out[k].empty()) {
                                    ordered_oc.push_back(std::move(c_ov_out[k]));
                                    overlapped_c_sources.insert(mf.c_files[c_ov_idx[k]]);
                                }
                            }
                        }

                        if (std::getenv("STLC_TIME")) {
                            std::fprintf(stderr, "  [stlc] objc_prep(apool+c_pool): %.2fs\n", elapsed_s(t_prep));
                        }
                        const std::size_t oc_sh_cap = static_cast<std::size_t>(std::max(1, std::min(8, std::atoi(std::getenv("STLC_OC_SHARDS") ? std::getenv("STLC_OC_SHARDS") : "4"))));
                        const std::size_t n_sh = std::min<std::size_t>(oc_sh_cap, std::max<std::size_t>(2, snt));
                        const std::size_t oc_max_conc = static_cast<std::size_t>(std::max(1, std::min<int>(static_cast<int>(n_sh), std::atoi(std::getenv("STLC_OC_MAX_CONC") ? std::getenv("STLC_OC_MAX_CONC") : "4"))));
                        overlapped_shard_objs.resize(n_sh);
                        overlapped_shard_logs.resize(n_sh);
                        // Partition Obj-C .cpp files into contiguous byte-balanced slices (preserves exact include order)
                        auto oc_bins_sp = std::make_shared<std::vector<std::vector<std::string>>>(n_sh);
                        {
                            std::vector<std::uintmax_t> fsz(ordered_oc.size(), 0);
                            std::uintmax_t total_sz = 0;
                            for (std::size_t i = 0; i < ordered_oc.size(); ++i) {
                                std::error_code ec;
                                fsz[i] = fs::file_size(ordered_oc[i], ec) + 4096;
                                total_sz += fsz[i];
                            }
                            std::size_t cur_k = 0;
                            std::uintmax_t cur_sum = 0;
                            for (std::size_t i = 0; i < ordered_oc.size(); ++i) {
                                if (cur_k + 1 < n_sh && cur_sum >= ((cur_k + 1) * total_sz) / n_sh && !(*oc_bins_sp)[cur_k].empty()) {
                                    ++cur_k;
                                }
                                (*oc_bins_sp)[cur_k].push_back(ordered_oc[i]);
                                cur_sum += fsz[i];
                            }
                            for (std::size_t k = 0; k < n_sh; ++k) {
                                if (!(*oc_bins_sp)[k].empty())
                                    overlapped_shard_objs[k] = (obj_objc_dir / ("objc_shard_" + std::to_string(k) + ".o")).string();
                            }
                        }
                        auto next_sh = std::make_shared<std::atomic<std::size_t>>(0);
                        overlapped_sh_pool.reserve(oc_max_conc);
                        for (std::size_t w = 0; w < oc_max_conc; ++w) {
                            overlapped_sh_pool.emplace_back([&, oc_bins_sp, next_sh, n_sh]() {
                                const std::string oc_j = std::getenv("STLC_OC_J") ? std::getenv("STLC_OC_J") : "1";
                                while (true) {
                                    const std::size_t k = next_sh->fetch_add(1, std::memory_order_relaxed);
                                    if (k >= n_sh) break;
                                    const auto& bin = (*oc_bins_sp)[k];
                                    if (bin.empty()) continue;
                                    std::vector<std::string> cmd;
                                    if (!std::getenv("STLC_NO_OC_BG")) {
                                        cmd.push_back("/usr/bin/nice");
                                        cmd.push_back("-n");
                                        cmd.push_back("10");
                                    }
                                    cmd.insert(cmd.end(), {
                                        "ftlc", "-std=c++23", opt_flag, "-w", "-j", oc_j, "--macho-obj", "-DFTLC_MACHO_SHARD",
                                        "-include", (inc_root / "darwin_compat.h").string(),
                                        "-I" + (inc_root / "darwin").string(),
                                        "-I" + inc_root.string(),
                                        "-I" + sdk_dir.string(),
                                        "-I" + gen_swift_dir.string()
                                    });
                                    for (const auto& d : defines) cmd.push_back("-D" + d);
                                    for (const auto& d : mf.inc_dirs) {
                                        cmd.push_back("-I");
                                        cmd.push_back(d);
                                    }
                                    for (const auto& f : bin) cmd.push_back(f);
                                    cmd.push_back("-o");
                                    cmd.push_back(overlapped_shard_objs[k]);
                                    const auto tk = std::chrono::steady_clock::now();
                                    if (run_cmd(cmd, &overlapped_shard_logs[k]) != 0) overlapped_shard_fail.store(1);
                                    if (std::getenv("STLC_TIME")) {
                                        std::fprintf(stderr, "  [stlc] objc_shard_%zu (%zu files): %.2fs\n", k, bin.size(), elapsed_s(tk));
                                    }
                                }
                            });
                        }
                        objc_shards_overlapped = true;
                    }
                }
            }
            sw_th.join();
            if (sw_rc != 0) {
                join_overlapped_objc_shards();
                join_res_pool();
                std::fprintf(stderr, "stlc: swift2ftlc failed:\n%s\n", sw_log.c_str());
                return 1;
            }
            if (got != 1 || oc_rc != 0) {
                join_overlapped_swift_shards();
                join_overlapped_objc_shards();
                join_res_pool();
                std::fprintf(stderr, "stlc: objc2ftlc failed:\n%s\n", oc_log.c_str());
                return 1;
            }
        } else {
            if (fwd_th.joinable()) fwd_th.join();
            std::string log;
            if (run_cmd(sw_args, &log) != 0) {
                std::fprintf(stderr, "stlc: swift2ftlc failed:\n%s\n", log.c_str());
                return 1;
            }
        }
    } else if (!mf.objc_files.empty()) {
        std::vector<std::string> oc_args = {
            (stlc_bin_dir / "objc2ftlc").string(),
            "--sdk-dir", sdk_dir.string(),
            "--inc-dirs-file", inc_dirs_file.string(),
            "-I", sdk_dir.string(),
            "--batch-manifest", objc_manifest_file.string(),
            "--out-dir", gen_objc_dir.string()
        };
        if (!mf.prefix_header.empty() && fs::exists(mf.prefix_header)) {
            oc_args.push_back("--prefix-header");
            oc_args.push_back(mf.prefix_header);
        }
        std::string log;
        if (run_cmd(oc_args, &log) != 0) {
            std::fprintf(stderr, "stlc: objc2ftlc failed:\n%s\n", log.c_str());
            return 1;
        }
    }
    const double dt_trans = elapsed_s(t_trans);
    std::printf("[stlc] SDK %.2fs | Transpile %.2fs\n", dt_sdk, dt_trans);
    std::fflush(stdout);

    // Phase 4: Prepare / compile Obj-C/C + macos_dylib_shims.cpp
    const auto t_objc = std::chrono::steady_clock::now();
    std::vector<std::string> objc_base = {
        "ftlc", "-std=c++23", opt_flag, "-w",
        "-include", (inc_root / "darwin_compat.h").string(),
        "-I" + (inc_root / "darwin").string(),
        "-I" + inc_root.string(),
        "-I" + sdk_dir.string()
    };
    for (const auto& d : defines) objc_base.push_back("-D" + d);
    for (const auto& d : mf.inc_dirs) {
        objc_base.push_back("-I");
        objc_base.push_back(d);
    }

    std::vector<std::string> c_base = {
        "ftlc", opt_flag, "-w",
        "-I" + (inc_root / "darwin").string(),
        "-I" + inc_root.string(),
        "-I" + sdk_dir.string()
    };
    for (const auto& d : defines) c_base.push_back("-D" + d);
    for (const auto& d : mf.inc_dirs) {
        c_base.push_back("-I");
        c_base.push_back(d);
    }

    struct CompileJob {
        fs::path src;
        fs::path obj;
        bool is_native_c = false;
        bool via_objc2ftlc = false;
    };
    std::vector<CompileJob> objc_jobs;
    for (const auto& ent : fs::directory_iterator(gen_objc_dir)) {
        if (ent.is_regular_file() && ent.path().extension() == ".cpp") {
            objc_jobs.push_back(CompileJob{ent.path(), obj_objc_dir / (ent.path().stem().string() + ".o"), false});
        }
    }
    std::sort(objc_jobs.begin(), objc_jobs.end(), [](const auto& a, const auto& b) { return a.src < b.src; });
    for (std::size_t ci = 0; ci < mf.c_files.size(); ++ci) {
        if (overlapped_c_sources.contains(mf.c_files[ci])) continue;
        fs::path cf(mf.c_files[ci]);
        bool native_c = false;
        std::string csrc_txt;
        if (cf.extension() == ".c") {
            csrc_txt = read_all(cf);
            fs::path hdr = cf;
            hdr.replace_extension(".h");
            if (fs::exists(hdr)) {
                std::string htxt = read_all(hdr);
                if (htxt.contains("extern \"C\"") || htxt.contains("__BEGIN_DECLS")) native_c = true;
            } else {
                native_c = true;
            }
            // Pre-normalize `#import` -> `#include` in native C files so direct whole-program ftlc accepts them
            if (native_c && csrc_txt.contains("#import")) {
                std::size_t p = 0;
                while ((p = csrc_txt.find("#import", p)) != std::string::npos) {
                    csrc_txt.replace(p, 7, "#include");
                    p += 8;
                }
                fs::path c_tmp_dir = obj_objc_dir / "_c_tmp";
                fs::create_directories(c_tmp_dir);
                fs::path tmp_c = c_tmp_dir / ("c_norm_" + std::to_string(ci) + "_" + cf.stem().string() + ".c");
                write_if_changed(tmp_c, csrc_txt);
                cf = tmp_c;
            }
        }
        objc_jobs.push_back(CompileJob{cf, obj_objc_dir / ("c_" + std::to_string(ci) + "_" + cf.stem().string() + ".o"), native_c, !native_c && cf.extension() == ".c"});
    }
    // Also include macos_dylib_shims.cpp
    const fs::path shims_o = obj_objc_dir / "zzzz_macos_dylib_shims.o";
    objc_jobs.push_back(CompileJob{src_root / "macos_dylib_shims.cpp", shims_o, false});

    unsigned nt = std::thread::hardware_concurrency();
    if (nt == 0) nt = 8;
    std::atomic<std::size_t> next_job{0};
    std::atomic<int> fail_objc{0};
    std::mutex err_mu;
    std::vector<std::string> objc_errs;

    if (!no_link) {
        // Direct whole-program mode: FTLC `.o` files serialize raw C++ source and re-parse at link time.
        // Only transpile any non-extern-"C" `.c` files via objc2ftlc; skip all redundant `ftlc -c` passes!
        for (std::size_t idx = 0; idx < objc_jobs.size(); ++idx) {
            if (!objc_jobs[idx].via_objc2ftlc) continue;
            fs::path c_tmp_dir = obj_objc_dir / "_c_tmp";
            fs::create_directories(c_tmp_dir);
            fs::path tmp_cpp = c_tmp_dir / ("c_cpp_" + std::to_string(idx) + ".cpp");
            std::string tlog;
            if (run_cmd({(stlc_bin_dir / "objc2ftlc").string(), "--sdk-dir", sdk_dir.string(),
                         "--inc-dirs-file", inc_dirs_file.string(), "-I", sdk_dir.string(),
                         "-o", tmp_cpp.string(), objc_jobs[idx].src.string()}, &tlog) == 0) {
                objc_jobs[idx].src = tmp_cpp;
                objc_jobs[idx].via_objc2ftlc = false;
                objc_jobs[idx].is_native_c = false;
            } else {
                std::fprintf(stderr, "%s:\n%s\n", objc_jobs[idx].src.filename().c_str(), tlog.c_str());
                return 1;
            }
        }
    } else {
        auto objc_worker = [&]() {
            while (true) {
                std::size_t idx = next_job.fetch_add(1, std::memory_order_relaxed);
                if (idx >= objc_jobs.size()) break;
                if (objc_jobs[idx].via_objc2ftlc) {
                    fs::path c_tmp_dir = obj_objc_dir / "_c_tmp";
                    fs::create_directories(c_tmp_dir);
                    fs::path tmp_cpp = c_tmp_dir / ("c_cpp_" + std::to_string(idx) + ".cpp");
                    std::string tlog;
                    bool ok = false;
                    if (run_cmd({(stlc_bin_dir / "objc2ftlc").string(), "--sdk-dir", sdk_dir.string(),
                                 "--inc-dirs-file", inc_dirs_file.string(), "-I", sdk_dir.string(),
                                 "-o", tmp_cpp.string(), objc_jobs[idx].src.string()}, &tlog) == 0) {
                        auto fargs = objc_base;
                        fargs.push_back("-c");
                        fargs.push_back(tmp_cpp.string());
                        fargs.push_back("-o");
                        fargs.push_back(objc_jobs[idx].obj.string());
                        std::string flog;
                        if (run_cmd(fargs, &flog) == 0) ok = true;
                        else tlog = flog;
                    }
                    if (!ok) {
                        ++fail_objc;
                        std::lock_guard<std::mutex> lk(err_mu);
                        if (objc_errs.size() < 10) {
                            objc_errs.push_back(objc_jobs[idx].src.filename().string() + ":\n" + tlog.substr(0, 600));
                        }
                    }
                    continue;
                }
                auto args = objc_jobs[idx].is_native_c ? c_base : objc_base;
                args.push_back("-c");
                args.push_back(objc_jobs[idx].src.string());
                args.push_back("-o");
                args.push_back(objc_jobs[idx].obj.string());
                std::string log;
                if (run_cmd(args, &log) != 0) {
                    bool ok = false;
                    if (objc_jobs[idx].is_native_c) {
                        fs::path c_tmp_dir = obj_objc_dir / "_c_tmp";
                        fs::create_directories(c_tmp_dir);
                        fs::path tmp_cpp = c_tmp_dir / ("c_fallback_" + std::to_string(idx) + ".cpp");
                        std::string tlog;
                        if (run_cmd({(stlc_bin_dir / "objc2ftlc").string(), "--sdk-dir", sdk_dir.string(),
                                     "--inc-dirs-file", inc_dirs_file.string(), "-I", sdk_dir.string(),
                                     "-o", tmp_cpp.string(), objc_jobs[idx].src.string()}, &tlog) == 0) {
                            auto fargs = objc_base;
                            fargs.push_back("-c");
                            fargs.push_back(tmp_cpp.string());
                            fargs.push_back("-o");
                            fargs.push_back(objc_jobs[idx].obj.string());
                            std::string flog;
                            if (run_cmd(fargs, &flog) == 0) ok = true;
                            else log = flog;
                        }
                    }
                    if (!ok) {
                        ++fail_objc;
                        std::lock_guard<std::mutex> lk(err_mu);
                        if (objc_errs.size() < 10) {
                            objc_errs.push_back(objc_jobs[idx].src.filename().string() + ":\n" + log.substr(0, 600));
                        }
                    }
                }
            }
        };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < nt; ++t) pool.emplace_back(objc_worker);
        for (auto& th : pool) th.join();
        const double dt_objc = elapsed_s(t_objc);
        std::printf("[stlc] Obj-C/C compile: %zu/%zu OK in %.2fs\n",
                    objc_jobs.size() - static_cast<std::size_t>(fail_objc.load()), objc_jobs.size(), dt_objc);
        if (fail_objc.load() > 0) {
            for (const auto& e : objc_errs) std::fprintf(stderr, "%s\n", e.c_str());
            return 1;
        }
    }

    // Phase 5: Prepare Swift shards (and compile `-c` only when `--no-link` is requested)
    const auto t_swift = std::chrono::steady_clock::now();
    std::vector<fs::path> swift_objs;
    std::vector<fs::path> swift_srcs;
    if (!mf.swift_files.empty() && swift_shards_overlapped) {
        join_overlapped_swift_shards();
        if (overlapped_swift_fail.load()) {
            join_overlapped_objc_shards();
            join_res_pool();
            for (std::size_t k = 0; k < overlapped_swift_logs.size(); ++k) {
                if (!overlapped_swift_logs[k].empty()) std::fprintf(stderr, "stlc: swift shard %zu failed:\n%s\n", k, overlapped_swift_logs[k].c_str());
            }
            return 1;
        }
        std::printf("[stlc] Swift Shards (%zu x overlapped): %.2fs\n", overlapped_swift_objs.size(), elapsed_s(t_swsh_start));
        swift_srcs = overlapped_swift_objs;
    } else if (!mf.swift_files.empty()) {
        std::vector<fs::path> unit_files;
        for (const auto& ent : fs::directory_iterator(gen_swift_dir)) {
            if (ent.is_regular_file() && ent.path().extension() == ".cpp") {
                unit_files.push_back(ent.path());
            }
        }
        std::sort(unit_files.begin(), unit_files.end());

        std::string extra_inc_prefix;
        for (const auto& h : extra_headers) {
            extra_inc_prefix += "#include \"" + fs::weakly_canonical(h).string() + "\"\n";
        }

        std::vector<std::pair<fs::path, fs::path>> sw_jobs;
        const bool shard_swift = !no_link && unit_files.size() >= 64 && !std::getenv("STLC_NO_SHARD_SWIFT");
        const int eff_shards = no_link ? num_shards : (shard_swift ? std::min<int>(4, std::max<int>(2, static_cast<int>(nt))) : 1);
        if (eff_shards > 0 && static_cast<std::size_t>(eff_shards) < unit_files.size()) {
            const fs::path shard_dir = obj_swift_dir / "_shards";
            fs::create_directories(shard_dir);
            std::vector<std::pair<std::uintmax_t, std::size_t>> sized;
            for (std::size_t i = 0; i < unit_files.size(); ++i) {
                std::error_code ec;
                std::uintmax_t sz = fs::file_size(unit_files[i], ec);
                if (unit_files[i].filename() == "zzzz_swift_objc_exports.cpp") sz /= 2;
                sized.emplace_back(sz, i);
            }
            std::sort(sized.rbegin(), sized.rend());
            std::vector<std::uintmax_t> load(static_cast<std::size_t>(eff_shards), 0);
            std::vector<std::vector<std::size_t>> bins(static_cast<std::size_t>(eff_shards));
            for (const auto& [sz, idx] : sized) {
                std::size_t best = 0;
                for (std::size_t b = 1; b < load.size(); ++b) {
                    if (load[b] < load[best]) best = b;
                }
                bins[best].push_back(idx);
                load[best] += sz + 64;
            }
            sw_jobs.resize(static_cast<std::size_t>(eff_shards));
            swift_srcs.resize(static_cast<std::size_t>(eff_shards));
            swift_objs.resize(static_cast<std::size_t>(eff_shards));
            auto build_one_shard = [&](int s) {
                auto& bin = bins[static_cast<std::size_t>(s)];
                std::sort(bin.begin(), bin.end());
                std::string body = extra_inc_prefix + "#include \"swift_decls.hpp\"\n";
                body.reserve(load[static_cast<std::size_t>(s)] + 256);
                for (std::size_t idx : bin) {
                    std::string fname = unit_files[idx].filename().string();
                    std::string content = read_all(unit_files[idx]);
                    std::size_t start = 0;
                    if (content.starts_with("#include \"swift_decls.hpp\"")) {
                        auto nl = content.find('\n');
                        start = (nl == std::string::npos) ? content.size() : nl + 1;
                    }
                    if (start < content.size()) {
                        body += "#line 2 \"" + fname + "\"\n";
                        body.append(content, start, content.size() - start);
                        if (body.back() != '\n') body.push_back('\n');
                    }
                }
                char namebuf[64];
                std::snprintf(namebuf, sizeof(namebuf), "swift_shard_%02d", s);
                fs::path src = shard_dir / (std::string(namebuf) + ".cpp");
                fs::path obj = obj_swift_dir / (std::string(namebuf) + ".o");
                write_if_changed(src, body);
                const auto su = static_cast<std::size_t>(s);
                sw_jobs[su] = {src, obj};
                swift_srcs[su] = src;
                swift_objs[su] = obj;
            };
            if (eff_shards < 8 || unit_files.size() < 64) {
                for (int s = 0; s < eff_shards; ++s) build_one_shard(s);
            } else {
                std::atomic<int> snext{0};
                const unsigned snt = std::min<unsigned>(nt, static_cast<unsigned>(eff_shards));
                std::vector<std::thread> spool;
                spool.reserve(snt);
                for (unsigned t = 0; t < snt; ++t) {
                    spool.emplace_back([&]() {
                        while (true) {
                            int s = snext.fetch_add(1, std::memory_order_relaxed);
                            if (s >= eff_shards) break;
                            build_one_shard(s);
                        }
                    });
                }
                for (auto& th : spool) th.join();
            }
        } else {
            for (const auto& f : unit_files) {
                fs::path obj = obj_swift_dir / (f.stem().string() + ".o");
                sw_jobs.emplace_back(f, obj);
                swift_srcs.push_back(f);
                swift_objs.push_back(obj);
            }
        }

        if (no_link) {
            std::vector<std::string> sw_base = {
                "ftlc", "-std=c++23", opt_flag, "-w",
                "-DSWIFTRT_PURE_STDLIB=1", "-DFTLC_SWIFT_OBJC_CLASSES=1",
                "-include", (inc_root / "darwin_compat.h").string(),
                "-I" + (inc_root / "darwin").string(),
                "-I" + inc_root.string(),
                "-I" + sdk_dir.string(),
                "-I" + gen_swift_dir.string()
            };
            for (const auto& d : defines) sw_base.push_back("-D" + d);
            for (const auto& h : extra_headers) {
                sw_base.push_back("-include");
                sw_base.push_back(h);
            }
            for (const auto& d : mf.inc_dirs) {
                sw_base.push_back("-I");
                sw_base.push_back(d);
            }

            std::atomic<std::size_t> next_sw{0};
            std::atomic<int> fail_sw{0};
            std::vector<std::string> sw_errs;
            auto sw_worker = [&]() {
                while (true) {
                    std::size_t idx = next_sw.fetch_add(1, std::memory_order_relaxed);
                    if (idx >= sw_jobs.size()) break;
                    auto args = sw_base;
                    args.push_back("-c");
                    args.push_back(sw_jobs[idx].first.string());
                    args.push_back("-o");
                    args.push_back(sw_jobs[idx].second.string());
                    std::string log;
                    if (run_cmd(args, &log) != 0) {
                        ++fail_sw;
                        std::lock_guard<std::mutex> lk(err_mu);
                        if (sw_errs.size() < 10) {
                            sw_errs.push_back(sw_jobs[idx].first.filename().string() + ":\n" + log.substr(0, 800));
                        }
                    }
                }
            };
            std::vector<std::thread> pool;
            for (unsigned t = 0; t < nt; ++t) pool.emplace_back(sw_worker);
            for (auto& th : pool) th.join();
            const double dt_swift = elapsed_s(t_swift);
            std::printf("[stlc] Swift compile: %zu/%zu shards OK in %.2fs\n",
                        sw_jobs.size() - static_cast<std::size_t>(fail_sw.load()), sw_jobs.size(), dt_swift);
            if (fail_sw.load() > 0) {
                for (const auto& e : sw_errs) std::fprintf(stderr, "%s\n", e.c_str());
                return 1;
            }
            std::printf("[stlc] Done (--no-link) in %.2fs\n", elapsed_s(t_start));
            return 0;
        } else if (shard_swift) {
            const auto t_swsh = std::chrono::steady_clock::now();
            std::vector<std::string> sw_logs(sw_jobs.size());
            std::atomic<int> sw_fail{0};
            std::vector<std::thread> sw_pool;
            sw_pool.reserve(sw_jobs.size());
            for (std::size_t k = 0; k < sw_jobs.size(); ++k) {
                sw_pool.emplace_back([&, k]() {
                    std::vector<std::string> cmd = {
                        "ftlc", "-std=c++23", opt_flag, "-w", "-j", "1", "--macho-obj", "-DFTLC_MACHO_SHARD",
                        "-include", (inc_root / "darwin_compat.h").string(),
                        "-I" + (inc_root / "darwin").string(),
                        "-I" + inc_root.string(),
                        "-I" + sdk_dir.string(),
                        "-I" + gen_swift_dir.string()
                    };
                    for (const auto& d : defines) cmd.push_back("-D" + d);
                    for (const auto& d : mf.inc_dirs) {
                        cmd.push_back("-I");
                        cmd.push_back(d);
                    }
                    cmd.push_back(sw_jobs[k].first.string());
                    cmd.push_back("-o");
                    cmd.push_back(sw_jobs[k].second.string());
                    const auto tk = std::chrono::steady_clock::now();
                    if (run_cmd(cmd, &sw_logs[k]) != 0) sw_fail.store(1);
                    if (std::getenv("STLC_TIME")) {
                        std::fprintf(stderr, "  [stlc] swift_shard_%02zu: %.2fs\n", k, elapsed_s(tk));
                    }
                });
            }
            for (auto& th : sw_pool) th.join();
            if (sw_fail.load()) {
                join_overlapped_objc_shards();
                join_res_pool();
                for (std::size_t k = 0; k < sw_logs.size(); ++k) {
                    if (!sw_logs[k].empty()) std::fprintf(stderr, "stlc: swift shard %zu failed:\n%s\n", k, sw_logs[k].c_str());
                }
                return 1;
            }
            std::printf("[stlc] Swift Shards (%zu x parallel): %.2fs\n", sw_jobs.size(), elapsed_s(t_swsh));
            swift_srcs = swift_objs;
        }
    } else if (no_link) {
        std::printf("[stlc] Done (--no-link) in %.2fs\n", elapsed_s(t_start));
        return 0;
    }

    // Phase 6: Direct whole-program compile + link -> .app bundle
    const auto t_link = std::chrono::steady_clock::now();
    const fs::path bin_path = macos_dir / mf.product_name;
    {
        std::error_code ec;
        fs::remove(bin_path, ec);
    }

    // Link order guarantees static constructors run in dependency order:
    // 1. macos_dylib_shims.cpp (dlopen system + embedded frameworks)
    // 2. Non-category Obj-C/C sources, topologically sorted so every superclass registers before its subclasses
    // 3. Category Obj-C sources (*+*.cpp, attach categories to registered classes)
    // 4. Swift shard .cpp sources (register Swift @objc classes & methods)
    std::vector<std::string> link_args = {
        "ftlc", "-std=c++23", opt_flag, "-w",
        "-include", (inc_root / "darwin_compat.h").string(),
        "-I" + (inc_root / "darwin").string(),
        "-I" + inc_root.string(),
        "-I" + sdk_dir.string(),
        "-I" + gen_swift_dir.string()
    };
    if (is_ios_sim) link_args.push_back("--ios-sim");
    if (std::getenv("STLC_TIME")) link_args.push_back("--time");
    for (const auto& d : defines) link_args.push_back("-D" + d);
    for (const auto& d : mf.inc_dirs) {
        link_args.push_back("-I");
        link_args.push_back(d);
    }
    link_args.push_back((src_root / "macos_dylib_shims.cpp").string());
    if (objc_shards_overlapped) {
        join_overlapped_objc_shards();
        if (overlapped_shard_fail.load()) {
            join_res_pool();
            for (std::size_t k = 0; k < overlapped_shard_logs.size(); ++k) {
                if (!overlapped_shard_logs[k].empty()) std::fprintf(stderr, "stlc: objc shard %zu failed:\n%s\n", k, overlapped_shard_logs[k].c_str());
            }
            return 1;
        }
        std::printf("[stlc] Obj-C Shards (%zu x overlapped): %.2fs\n", overlapped_shard_objs.size(), elapsed_s(t_osh_start));
        link_args.insert(link_args.begin() + 4, "-DFTLC_MACHO_SHARD");
        for (const auto& so : overlapped_shard_objs) if (!so.empty()) link_args.push_back(so);
        for (const auto& om : overlapped_objc_main) link_args.push_back(om);
        for (const auto& j : objc_jobs) {
            if (j.obj == shims_o) continue;
            if (j.src.parent_path() == gen_objc_dir) continue;
            link_args.push_back(j.src.string());
        }
    } else {
    std::vector<const CompileJob*> non_cat;
    for (const auto& j : objc_jobs) {
        if (j.obj != shims_o && !j.obj.filename().string().contains('+')) {
            non_cat.push_back(&j);
        }
    }
    {
        std::unordered_map<std::string, std::size_t> cls_owner;
        std::vector<std::vector<std::string>> super_deps(non_cat.size());
        std::vector<std::vector<std::string>> owned_cls(non_cat.size());
        const std::string needle = "::ftlc_objc::allocate_class(\"";
        auto scan_alloc = [&](std::size_t i) {
            if (non_cat[i]->src.extension() != ".cpp") return;
            std::string txt = read_all(non_cat[i]->src);
            std::size_t pos = 0;
            while ((pos = txt.find(needle, pos)) != std::string::npos) {
                pos += needle.size();
                std::size_t q1 = txt.find('"', pos);
                if (q1 == std::string::npos) break;
                std::string cls = txt.substr(pos, q1 - pos);
                owned_cls[i].push_back(cls);
                std::size_t q2 = txt.find('"', q1 + 1);
                if (q2 != std::string::npos) {
                    std::size_t q3 = txt.find('"', q2 + 1);
                    if (q3 != std::string::npos) {
                        std::string sup = txt.substr(q2 + 1, q3 - q2 - 1);
                        if (!sup.empty() && sup != cls) super_deps[i].push_back(std::move(sup));
                    }
                }
                pos = q1 + 1;
            }
        };
        if (non_cat.size() < 64) {
            for (std::size_t i = 0; i < non_cat.size(); ++i) scan_alloc(i);
        } else {
            std::atomic<std::size_t> anext{0};
            const unsigned ant = std::min<unsigned>(nt, static_cast<unsigned>(non_cat.size()));
            std::vector<std::thread> apool;
            apool.reserve(ant);
            for (unsigned t = 0; t < ant; ++t) {
                apool.emplace_back([&]() {
                    while (true) {
                        std::size_t i = anext.fetch_add(1, std::memory_order_relaxed);
                        if (i >= non_cat.size()) break;
                        scan_alloc(i);
                    }
                });
            }
            for (auto& th : apool) th.join();
        }
        for (std::size_t i = 0; i < non_cat.size(); ++i) {
            for (const auto& cls : owned_cls[i]) cls_owner[cls] = i;
        }
        std::vector<std::string> ordered_objc_cpp;
        std::vector<std::string> ordered_c;
        auto push_src = [&](const fs::path& p) {
            const std::string fn = p.filename().string();
            const bool is_main = fn == "main.cpp" || fn.ends_with("_main.cpp");
            if (p.extension() == ".cpp" && !is_main) ordered_objc_cpp.push_back(p.string());
            else ordered_c.push_back(p.string());
        };
        std::vector<uint8_t> vis(non_cat.size(), 0);
        auto visit = [&](auto& self, std::size_t i) -> void {
            if (vis[i]) return;
            vis[i] = 1;
            for (const auto& sup : super_deps[i]) {
                auto it = cls_owner.find(sup);
                if (it != cls_owner.end() && it->second != i) self(self, it->second);
            }
            vis[i] = 2;
            push_src(non_cat[i]->src);
        };
        for (std::size_t i = 0; i < non_cat.size(); ++i) visit(visit, i);
        for (const auto& j : objc_jobs) {
            if (j.obj != shims_o && j.obj.filename().string().contains('+')) {
                push_src(j.src);
            }
        }

        const bool shard_objc = ordered_objc_cpp.size() >= 64 && !std::getenv("STLC_NO_SHARD_OBJC");
        if (shard_objc) {
            const auto t_osh = std::chrono::steady_clock::now();
            const std::size_t n_sh = std::min<std::size_t>(6, std::max<std::size_t>(2, nt));
            std::vector<std::string> shard_objs(n_sh);
            std::vector<std::string> shard_logs(n_sh);
            std::atomic<int> shard_fail{0};
            std::vector<std::thread> sh_pool;
            sh_pool.reserve(n_sh);
            for (std::size_t k = 0; k < n_sh; ++k) {
                const std::size_t b = (k * ordered_objc_cpp.size()) / n_sh;
                const std::size_t e = ((k + 1) * ordered_objc_cpp.size()) / n_sh;
                if (b >= e) continue;
                shard_objs[k] = (obj_objc_dir / ("objc_shard_" + std::to_string(k) + ".o")).string();
                sh_pool.emplace_back([&, k, b, e]() {
                    std::vector<std::string> cmd = {
                        "ftlc", "-std=c++23", opt_flag, "-w", "-j", "2", "--macho-obj", "-DFTLC_MACHO_SHARD",
                        "-include", (inc_root / "darwin_compat.h").string(),
                        "-I" + (inc_root / "darwin").string(),
                        "-I" + inc_root.string(),
                        "-I" + sdk_dir.string(),
                        "-I" + gen_swift_dir.string()
                    };
                    for (const auto& d : defines) cmd.push_back("-D" + d);
                    for (const auto& d : mf.inc_dirs) {
                        cmd.push_back("-I");
                        cmd.push_back(d);
                    }
                    for (std::size_t i = b; i < e; ++i) cmd.push_back(ordered_objc_cpp[i]);
                    cmd.push_back("-o");
                    cmd.push_back(shard_objs[k]);
                    if (run_cmd(cmd, &shard_logs[k]) != 0) shard_fail.store(1);
                });
            }
            for (auto& th : sh_pool) th.join();
            if (shard_fail.load()) {
                join_res_pool();
                for (std::size_t k = 0; k < n_sh; ++k) {
                    if (!shard_logs[k].empty()) std::fprintf(stderr, "stlc: objc shard %zu failed:\n%s\n", k, shard_logs[k].c_str());
                }
                return 1;
            }
            std::printf("[stlc] Obj-C Shards (%zu x parallel): %.2fs\n", n_sh, elapsed_s(t_osh));
            link_args.insert(link_args.begin() + 4, "-DFTLC_MACHO_SHARD");
            for (const auto& so : shard_objs) if (!so.empty()) link_args.push_back(so);
            for (const auto& cf : ordered_c) link_args.push_back(cf);
        } else {
            for (const auto& of : ordered_objc_cpp) link_args.push_back(of);
            for (const auto& cf : ordered_c) link_args.push_back(cf);
        }
    }
    }
    for (const auto& s : swift_srcs) link_args.push_back(s.string());
    link_args.push_back("-o");
    link_args.push_back(bin_path.string());

    std::string link_log;
    if (run_cmd(link_args, &link_log) != 0) {
        join_res_pool();
        std::fprintf(stderr, "stlc: link failed:\n%s\n", link_log.c_str());
        return 1;
    }
    const double dt_link = elapsed_s(t_link);
    if (std::getenv("STLC_TIME") && !link_log.empty()) std::fprintf(stderr, "%s\n", link_log.c_str());
    std::printf("[stlc] Link: %.2fs -> %s\n", dt_link, bin_path.c_str());

    // Phase 7: ftlc-bind + join overlapped resource workers + codesign
    const auto t_bind = std::chrono::steady_clock::now();
    std::string bind_log;
    if (run_cmd({(stlc_bin_dir / "ftlc-bind").string(), bin_path.string(), "--no-sign"}, &bind_log) != 0) {
        join_res_pool();
        std::fprintf(stderr, "stlc: ftlc-bind failed:\n%s\n", bind_log.c_str());
        return 1;
    }
    join_res_pool();

    std::string sign_log;
    if (all_fws_signed.load()) {
        run_cmd({"codesign", "--force", "--sign", "-", bin_path.string()}, &sign_log);
    }
    std::vector<std::string> sign_cmd = all_fws_signed.load()
        ? std::vector<std::string>{"codesign", "--force", "--sign", "-", app_dir.string()}
        : std::vector<std::string>{"codesign", "--force", "--deep", "--sign", "-", app_dir.string()};
    if (run_cmd(sign_cmd, &sign_log) != 0) {
        if (!all_fws_signed.load() || run_cmd({"codesign", "--force", "--deep", "--sign", "-", app_dir.string()}, &sign_log) != 0) {
            std::fprintf(stderr, "stlc: codesign failed:\n%s\n", sign_log.c_str());
            return 1;
        }
    }
    const double dt_bind = elapsed_s(t_bind);
    std::printf("[stlc] Bind+Package+Sign: %.2fs | Total: %.2fs -> %s\n",
                dt_bind, elapsed_s(t_start), app_dir.c_str());
    return 0;
}
