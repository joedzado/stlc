// swift2ftlc: general-purpose Swift lexer + recursive-descent AST parser
// + generic C++23 lowerer (compiled with FTLC, zero swiftc).

#include "codegen.hpp"
#include "objc_bridge.hpp"
#include "parser.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <filesystem>
#include <map>
#include <string>
#include <sys/stat.h>
#include <chrono>
#include <thread>
#include <tuple>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

bool read_file(const char* path, std::string& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    struct stat st {};
    if (fstat(fileno(f), &st) == 0 && st.st_size >= 0) {
        out.resize(static_cast<std::size_t>(st.st_size));
        if (st.st_size > 0) {
            const std::size_t n = std::fread(out.data(), 1, static_cast<std::size_t>(st.st_size), f);
            out.resize(n);
        }
        std::fclose(f);
        return true;
    }
    char buf[8192];
    out.clear();
    while (const std::size_t n = std::fread(buf, 1, sizeof(buf), f)) {
        out.append(buf, n);
    }
    std::fclose(f);
    return true;
}

bool write_file(const char* path, const std::string& data) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const std::size_t put = std::fwrite(data.data(), 1, data.size(), f);
    std::fclose(f);
    return put == data.size();
}

std::string module_from_path(const std::string& path) {
    // Extract module name after Sources/ or Tests/ if present
    for (const char* marker : {"/Sources/", "/Tests/"}) {
        const std::size_t p = path.find(marker);
        if (p != std::string::npos) {
            const std::size_t start = p + std::strlen(marker);
            const std::size_t slash = path.find('/', start);
            const std::string prefix = (std::strcmp(marker, "/Tests/") == 0) ? "Tests/" : "";
            if (slash != std::string::npos) return prefix + path.substr(start, slash - start);
            return prefix + path.substr(start);
        }
    }
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? "." : path.substr(0, slash);
}

void collect_swift_files(const std::string& dir, std::vector<std::string>& out) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (struct dirent* ent = readdir(d)) {
        if (ent->d_name[0] == '.') continue;
        std::string full = dir + "/" + ent->d_name;
        unsigned char dt = ent->d_type;
        if (dt == DT_UNKNOWN) {
            struct stat st {};
            if (stat(full.c_str(), &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) dt = DT_DIR;
            else if (S_ISREG(st.st_mode)) dt = DT_REG;
        }
        if (dt == DT_DIR) {
            collect_swift_files(full, out);
        } else if (dt == DT_REG) {
            const std::size_t len = full.size();
            if (len > 6 && full.compare(len - 6, 6, ".swift") == 0) {
                out.push_back(std::move(full));
            }
        }
    }
    closedir(d);
}

bool write_file_if_changed(const char* path, const std::string& data) {
    std::string existing;
    if (read_file(path, existing) && existing == data) return true;
    static std::atomic<std::uint64_t> seq{0};
    std::string tmp = std::string(path) + ".tmp." + std::to_string(static_cast<unsigned long long>(::getpid())) + "_" + std::to_string(++seq);
    if (!write_file(tmp.c_str(), data)) return false;
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return write_file(path, data);
    }
    return true;
}

void print_usage() {
    std::fprintf(stderr,
                 "usage:\n"
                 "  swift2ftlc --parse-only <files.swift>...\n"
                 "  swift2ftlc -o <out.hpp> [--debug] [--bridging-header <H.h>]... [--emit-objc-header <Mod-Swift.h>] <files.swift>...\n"
                 "  swift2ftlc --batch-dir <SourcesDir> --out-dir <ModsDir> [--debug]\n");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        print_usage();
        return 2;
    }

    const auto _sw_t0 = std::chrono::steady_clock::now();
    auto _sw_s = [&]() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - _sw_t0).count(); };
    bool parse_only = false;
    bool debug_build = false;
    bool target_ios = false;
    bool allow_external_types = false;
    const char* out_path = nullptr;
    const char* batch_dir = nullptr;
    const char* out_dir = nullptr;
    const char* emit_units_dir = nullptr;
    int emit_shards = 0;
    bool emit_fork_bundle = false;
    std::vector<std::string> shard_extra_headers;
    const char* sdk_dir = nullptr;
    const char* swift_c_decls = nullptr;
    const char* emit_objc_header = nullptr;
    const char* objc_inc_dirs_file = nullptr;
    int objc_header_ready_fd = -1;
    std::vector<std::string> objc_reexport_headers;
    std::vector<const char*> bridging_headers;
    std::vector<std::string> manifest_owned;
    std::vector<const char*> inputs;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--parse-only") == 0) {
            parse_only = true;
        } else if (std::strcmp(argv[i], "--debug") == 0) {
            debug_build = true;
        } else if (std::strcmp(argv[i], "--ios") == 0) {
            target_ios = true;
        } else if (std::strcmp(argv[i], "--allow-external-types") == 0) {
            allow_external_types = true;
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (std::strcmp(argv[i], "--batch-dir") == 0 && i + 1 < argc) {
            batch_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--out-dir") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--emit-units") == 0 && i + 1 < argc) {
            emit_units_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--emit-shards") == 0 && i + 1 < argc) {
            emit_shards = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--emit-fork-bundle") == 0) {
            emit_fork_bundle = true;
        } else if (std::strcmp(argv[i], "--extra-header") == 0 && i + 1 < argc) {
            shard_extra_headers.emplace_back(argv[++i]);
        } else if (std::strcmp(argv[i], "--sdk-dir") == 0 && i + 1 < argc) {
            sdk_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--swift-c-decls") == 0 && i + 1 < argc) {
            swift_c_decls = argv[++i];
        } else if (std::strcmp(argv[i], "--bridging-header") == 0 && i + 1 < argc) {
            bridging_headers.push_back(argv[++i]);
        } else if (std::strcmp(argv[i], "--emit-objc-header") == 0 && i + 1 < argc) {
            emit_objc_header = argv[++i];
        } else if (std::strcmp(argv[i], "--objc-header-ready-fd") == 0 && i + 1 < argc) {
            objc_header_ready_fd = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--objc-inc-dirs") == 0 && i + 1 < argc) {
            objc_inc_dirs_file = argv[++i];
        } else if (std::strcmp(argv[i], "--objc-reexport-header") == 0 && i + 1 < argc) {
            objc_reexport_headers.emplace_back(argv[++i]);
        } else if (std::strcmp(argv[i], "--manifest") == 0 && i + 1 < argc) {
            std::string mf;
            if (read_file(argv[++i], mf)) {
                std::size_t p = 0;
                while (p < mf.size()) {
                    std::size_t nl = mf.find('\n', p);
                    std::string line = (nl == std::string::npos) ? mf.substr(p) : mf.substr(p, nl - p);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (!line.empty()) manifest_owned.push_back(std::move(line));
                    if (nl == std::string::npos) break;
                    p = nl + 1;
                }
            }
        } else {
            inputs.push_back(argv[i]);
        }
    }
    for (const auto& s : manifest_owned) inputs.push_back(s.c_str());

    if (batch_dir && out_dir) {
        struct ModJob {
            std::string name;
            std::vector<std::string> files;
        };
        std::vector<ModJob> jobs;
        DIR* root = opendir(batch_dir);
        if (!root) {
            std::fprintf(stderr, "swift2ftlc: cannot open %s\n", batch_dir);
            return 1;
        }
        while (struct dirent* ent = readdir(root)) {
            if (ent->d_name[0] == '.') continue;
            std::string name(ent->d_name);
            if (name == "CVersion" || name == "CAuditToken") continue;
            std::string subdir = std::string(batch_dir) + "/" + name;
            struct stat st {};
            if (stat(subdir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            ModJob job{name, {}};
            collect_swift_files(subdir, job.files);
            if (!job.files.empty()) {
                std::sort(job.files.begin(), job.files.end());
                jobs.push_back(std::move(job));
            }
        }
        closedir(root);
        // Process largest modules first to minimize tail latency
        std::sort(jobs.begin(), jobs.end(),
                  [](const ModJob& a, const ModJob& b) { return a.files.size() > b.files.size(); });

        // Phase 1: flatten all files across all modules and parse in parallel across all cores
        struct FileTask {
            std::size_t mod_idx;
            std::size_t file_idx;
            const std::string* path;
        };
        std::vector<FileTask> file_tasks;
        std::vector<std::vector<swift2ftlc::SourceFile>> parsed_per_mod(jobs.size());
        for (std::size_t m = 0; m < jobs.size(); ++m) {
            parsed_per_mod[m].resize(jobs[m].files.size());
            for (std::size_t f = 0; f < jobs[m].files.size(); ++f) {
                file_tasks.push_back(FileTask{m, f, &jobs[m].files[f]});
            }
        }

        // Single thread pool: parse files across all cores; the thread finishing a
        // module's last file immediately lowers & writes that module (zero barrier,
        // zero second pool spawn).
        std::vector<std::atomic<std::size_t>> rem_in_mod(jobs.size());
        for (std::size_t m = 0; m < jobs.size(); ++m) {
            rem_in_mod[m].store(jobs[m].files.size(), std::memory_order_relaxed);
        }

        std::atomic<std::size_t> next_file{0};
        std::atomic<int> failed{0};
        unsigned nthreads = std::thread::hardware_concurrency();
        if (nthreads == 0) nthreads = 4;
        if (nthreads > file_tasks.size()) nthreads = static_cast<unsigned>(file_tasks.size());

        auto pipeline_worker = [&]() {
            swift2ftlc::CodegenOptions opts;
            opts.debug_build = debug_build;
    opts.target_ios = target_ios;
    opts.allow_external_types = allow_external_types;
            opts.target_ios = target_ios;
    opts.allow_external_types = allow_external_types;
            opts.allow_external_types = allow_external_types;
            std::string src;
            while (true) {
                const std::size_t idx = next_file.fetch_add(1, std::memory_order_relaxed);
                if (idx >= file_tasks.size()) break;
                const auto& t = file_tasks[idx];
                bool ok = true;
                if (!read_file(t.path->c_str(), src)) {
                    std::fprintf(stderr, "swift2ftlc: cannot read %s\n", t.path->c_str());
                    failed.store(1, std::memory_order_relaxed);
                    ok = false;
                } else {
                    auto res = swift2ftlc::parse_swift(t.path->c_str(), src);
                    if (!res.ok()) {
                        for (const auto& e : res.errors) {
                            std::fprintf(stderr, "%s:%u:%u: parse error [%s]: %s\n",
                                         t.path->c_str(), e.line, e.col, e.category.c_str(), e.message.c_str());
                        }
                        failed.store(1, std::memory_order_relaxed);
                        ok = false;
                    } else {
                        parsed_per_mod[t.mod_idx][t.file_idx] = std::move(res.file);
                    }
                }
                if (rem_in_mod[t.mod_idx].fetch_sub(1, std::memory_order_acq_rel) == 1 &&
                    ok && failed.load(std::memory_order_relaxed) == 0) {
                    const std::string cpp = swift2ftlc::lower_to_cpp23(parsed_per_mod[t.mod_idx], opts);
                    const std::string out_hpp = std::string(out_dir) + "/" + jobs[t.mod_idx].name + ".hpp";
                    if (!write_file_if_changed(out_hpp.c_str(), cpp)) {
                        std::fprintf(stderr, "swift2ftlc: cannot write %s\n", out_hpp.c_str());
                        failed.store(1, std::memory_order_relaxed);
                    }
                }
            }
        };

        {
            std::vector<std::thread> pool;
            pool.reserve(nthreads);
            for (unsigned t = 0; t < nthreads; ++t) pool.emplace_back(pipeline_worker);
            for (auto& th : pool) th.join();
        }
        return failed.load();
    }

    if (inputs.empty() || (!parse_only && !out_path && !emit_units_dir)) {
        print_usage();
        return 2;
    }

    if (parse_only) {
        struct ParseOutcome {
            bool readable = false;
            bool ok = false;
            std::string mod;
            std::string err_cat;
            std::string err_sample;
        };
        std::vector<ParseOutcome> outcomes(inputs.size());
        std::atomic<std::size_t> next_idx{0};
        unsigned nthreads = std::thread::hardware_concurrency();
        if (nthreads == 0) nthreads = 4;
        if (nthreads > inputs.size()) nthreads = static_cast<unsigned>(inputs.size());

        auto parse_worker = [&]() {
            std::string src;
            while (true) {
                const std::size_t idx = next_idx.fetch_add(1);
                if (idx >= inputs.size()) break;
                const char* path = inputs[idx];
                auto& o = outcomes[idx];
                if (!read_file(path, src)) continue;
                o.readable = true;
                o.mod = module_from_path(path);
                auto res = swift2ftlc::parse_swift(path, src);
                if (res.ok()) {
                    o.ok = true;
                } else {
                    const auto& e = res.errors[0];
                    o.err_cat = e.category;
                    o.err_sample = std::string(path) + ":" + std::to_string(e.line) +
                                   ": [" + e.category + "] " + e.message;
                }
            }
        };

        if (nthreads <= 1) {
            parse_worker();
        } else {
            std::vector<std::thread> pool;
            pool.reserve(nthreads);
            for (unsigned t = 0; t < nthreads; ++t) pool.emplace_back(parse_worker);
            for (auto& th : pool) th.join();
        }

        std::size_t ok_count = 0;
        std::map<std::string, std::pair<std::size_t, std::size_t>> mod_stats;
        std::map<std::string, std::size_t> err_cats;
        std::vector<std::string> sample_errors;

        for (std::size_t i = 0; i < inputs.size(); ++i) {
            const auto& o = outcomes[i];
            if (!o.readable) {
                std::fprintf(stderr, "swift2ftlc: cannot read %s\n", inputs[i]);
                continue;
            }
            auto& st = mod_stats[o.mod];
            ++st.second;
            if (o.ok) {
                ++ok_count;
                ++st.first;
            } else {
                ++err_cats[o.err_cat];
                if (sample_errors.size() < 25) sample_errors.push_back(o.err_sample);
            }
        }

        std::printf("parsed %zu/%zu (%.1f%%)\n", ok_count, inputs.size(),
                    inputs.empty() ? 0.0 : (100.0 * static_cast<double>(ok_count) / static_cast<double>(inputs.size())));

        if (mod_stats.size() > 1) {
            std::printf("\nPer-module:\n");
            for (const auto& [mod, st] : mod_stats) {
                std::printf("  %-32s %3zu/%-3zu (%.1f%%)\n", mod.c_str(), st.first, st.second,
                            100.0 * static_cast<double>(st.first) / static_cast<double>(st.second));
            }
        }

        if (!err_cats.empty()) {
            std::vector<std::pair<std::size_t, std::string>> sorted_cats;
            for (const auto& [k, v] : err_cats) sorted_cats.emplace_back(v, k);
            std::sort(sorted_cats.rbegin(), sorted_cats.rend());
            std::printf("\nTop error categories:\n");
            for (const auto& [cnt, cat] : sorted_cats) {
                std::printf("  %4zu  %s\n", cnt, cat.c_str());
            }
            std::printf("\nSample errors:\n");
            for (const auto& s : sample_errors) {
                std::printf("  %s\n", s.c_str());
            }
        }
        return (ok_count == inputs.size()) ? 0 : 1;
    }

    unsigned hw_threads = std::thread::hardware_concurrency();
    if (hw_threads == 0) hw_threads = 8;

    std::vector<swift2ftlc::SourceFile> parsed_files(inputs.size());
    if (inputs.size() < 8) {
        for (std::size_t idx = 0; idx < inputs.size(); ++idx) {
            const char* path = inputs[idx];
            std::string src;
            if (!read_file(path, src)) {
                std::fprintf(stderr, "swift2ftlc: cannot read %s\n", path);
                return 1;
            }
            auto res = swift2ftlc::parse_swift(path, src);
            if (!res.ok()) {
                for (const auto& e : res.errors) {
                    std::fprintf(stderr, "%s:%u:%u: parse error [%s]: %s\n",
                                 path, e.line, e.col, e.category.c_str(), e.message.c_str());
                }
                return 1;
            }
            parsed_files[idx] = std::move(res.file);
        }
    } else {
        std::vector<swift2ftlc::ParseResult> pres(inputs.size());
        std::vector<uint8_t> read_ok(inputs.size(), 0);
        std::atomic<std::size_t> pnext{0};
        std::atomic<bool> any_fail{false};
        const unsigned pnt = std::min<unsigned>(hw_threads, static_cast<unsigned>(inputs.size()));
        std::vector<std::thread> ppool;
        ppool.reserve(pnt);
        for (unsigned t = 0; t < pnt; ++t) {
            ppool.emplace_back([&]() {
                while (!any_fail.load(std::memory_order_relaxed)) {
                    const std::size_t idx = pnext.fetch_add(1, std::memory_order_relaxed);
                    if (idx >= inputs.size()) break;
                    std::string src;
                    if (!read_file(inputs[idx], src)) {
                        any_fail.store(true, std::memory_order_relaxed);
                        break;
                    }
                    read_ok[idx] = 1;
                    pres[idx] = swift2ftlc::parse_swift(inputs[idx], src);
                    if (!pres[idx].ok()) {
                        any_fail.store(true, std::memory_order_relaxed);
                        break;
                    }
                }
            });
        }
        for (auto& th : ppool) th.join();
        for (std::size_t idx = 0; idx < inputs.size(); ++idx) {
            if (!read_ok[idx]) {
                std::fprintf(stderr, "swift2ftlc: cannot read %s\n", inputs[idx]);
                return 1;
            }
            if (!pres[idx].ok()) {
                for (const auto& e : pres[idx].errors) {
                    std::fprintf(stderr, "%s:%u:%u: parse error [%s]: %s\n",
                                 inputs[idx], e.line, e.col, e.category.c_str(), e.message.c_str());
                }
                return 1;
            }
            parsed_files[idx] = std::move(pres[idx].file);
        }
    }

    swift2ftlc::CodegenOptions opts;
    opts.debug_build = debug_build;
    opts.target_ios = target_ios;
    opts.allow_external_types = allow_external_types;
    if (swift_c_decls) opts.swift_c_decls_include = swift_c_decls;
    if (!bridging_headers.empty() && !emit_units_dir) {
        std::vector<swift2ftlc::ObjCInterface> ifaces;
        for (const char* bh : bridging_headers) {
            std::string hsrc;
            if (!read_file(bh, hsrc)) {
                std::fprintf(stderr, "swift2ftlc: cannot read bridging header %s\n", bh);
                return 1;
            }
            auto parsed = swift2ftlc::parse_objc_bridging_header(hsrc);
            for (auto& iface : parsed) ifaces.push_back(std::move(iface));
        }
        opts.objc_bridging_proxies = swift2ftlc::emit_objc_bridging_proxies(ifaces);
    }
    std::unordered_map<std::string, std::string> objc_value_types;
    std::unordered_map<std::string, std::string> inc_header_paths;
    std::vector<std::string> all_header_paths;
    std::vector<std::string> all_header_bns;
    std::vector<uint8_t> is_primary_inc_hdr;
    std::unordered_map<std::string, std::string> hdr_content_cache;
    if (objc_inc_dirs_file) {
        std::string df;
        if (read_file(objc_inc_dirs_file, df)) {
            std::size_t p = 0;
            while (p < df.size()) {
                std::size_t nl = df.find('\n', p);
                std::string dir = (nl == std::string::npos) ? df.substr(p) : df.substr(p, nl - p);
                if (!dir.empty() && dir.back() == '\r') dir.pop_back();
                p = (nl == std::string::npos) ? df.size() : (nl + 1);
                if (dir.empty()) continue;
                std::error_code ec;
                for (const auto& ent : std::filesystem::directory_iterator(dir, ec)) {
                    if (!ent.is_regular_file() || ent.path().extension() != ".h") continue;
                    std::string bn = ent.path().filename().string();
                    std::string full = ent.path().string();
                    const bool prim = inc_header_paths.try_emplace(bn, full).second;
                    all_header_paths.push_back(std::move(full));
                    all_header_bns.push_back(std::move(bn));
                    is_primary_inc_hdr.push_back(prim ? 1 : 0);
                }
            }
        }
    }
    std::unordered_set<std::string> all_objc_classes;
    if (!all_header_paths.empty()) {
        struct HdrPreSlot {
            std::string src;
            bool ok = false;
            std::vector<std::pair<std::string, std::string>> val_types;
            std::vector<std::string> classes;
        };
        std::vector<HdrPreSlot> hslots(all_header_paths.size());
        auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
        std::atomic<std::size_t> hnext{0};
        const unsigned hnt = (all_header_paths.size() < 32) ? 1u : std::min<unsigned>(hw_threads, static_cast<unsigned>(all_header_paths.size()));
        auto hworker = [&]() {
            while (true) {
                const std::size_t hi = hnext.fetch_add(1, std::memory_order_relaxed);
                if (hi >= all_header_paths.size()) break;
                auto& sl = hslots[hi];
                if (!read_file(all_header_paths[hi].c_str(), sl.src)) continue;
                sl.ok = true;
                const std::string& bn = all_header_bns[hi];
                const std::string& hsrc = sl.src;
                if (is_primary_inc_hdr[hi]) {
                    std::size_t q = 0;
                    while ((q = hsrc.find("@interface", q)) != std::string::npos) {
                        q += 10;
                        while (q < hsrc.size() && std::isspace(static_cast<unsigned char>(hsrc[q]))) ++q;
                        std::size_t ns = q;
                        while (q < hsrc.size() && is_idc(static_cast<unsigned char>(hsrc[q]))) ++q;
                        if (q > ns) sl.classes.push_back(hsrc.substr(ns, q - ns));
                    }
                }
                if (bn.ends_with("-Swift.h") || bn.ends_with(".pbobjc.h")) continue;
                for (const char* kw : {"NS_ENUM(", "NS_OPTIONS(", "NS_CLOSED_ENUM("}) {
                    std::size_t klen = std::strlen(kw);
                    std::size_t q = 0;
                    while ((q = hsrc.find(kw, q)) != std::string::npos) {
                        q += klen;
                        std::size_t comma = hsrc.find(',', q);
                        std::size_t rp = hsrc.find(')', q);
                        if (comma != std::string::npos && rp != std::string::npos && comma < rp) {
                            std::size_t ns = comma + 1;
                            while (ns < rp && std::isspace(static_cast<unsigned char>(hsrc[ns]))) ++ns;
                            std::size_t ne = ns;
                            while (ne < rp && is_idc(static_cast<unsigned char>(hsrc[ne]))) ++ne;
                            if (ne > ns) sl.val_types.emplace_back(hsrc.substr(ns, ne - ns), bn);
                        }
                    }
                }
                std::size_t q = 0;
                while ((q = hsrc.find("typedef struct", q)) != std::string::npos) {
                    q += 14;
                    std::size_t lb = hsrc.find('{', q);
                    std::size_t semi0 = hsrc.find(';', q);
                    if (lb == std::string::npos || (semi0 != std::string::npos && semi0 < lb)) continue;
                    int d = 1;
                    std::size_t c = lb + 1;
                    while (c < hsrc.size() && d > 0) {
                        if (hsrc[c] == '{') ++d;
                        else if (hsrc[c] == '}') --d;
                        ++c;
                    }
                    if (d != 0) break;
                    while (c < hsrc.size() && std::isspace(static_cast<unsigned char>(hsrc[c]))) ++c;
                    std::size_t ns = c;
                    while (c < hsrc.size() && is_idc(static_cast<unsigned char>(hsrc[c]))) ++c;
                    if (c > ns) sl.val_types.emplace_back(hsrc.substr(ns, c - ns), bn);
                }
            }
        };
        if (hnt == 1) {
            hworker();
        } else {
            std::vector<std::thread> hpool;
            hpool.reserve(hnt);
            for (unsigned t = 0; t < hnt; ++t) hpool.emplace_back(hworker);
            for (auto& th : hpool) th.join();
        }
        hdr_content_cache.reserve(all_header_paths.size() + 64);
        for (std::size_t hi = 0; hi < all_header_paths.size(); ++hi) {
            auto& sl = hslots[hi];
            if (!sl.ok) continue;
            for (auto& [vt, bn] : sl.val_types) objc_value_types.try_emplace(std::move(vt), std::move(bn));
            for (auto& cn : sl.classes) all_objc_classes.insert(std::move(cn));
            hdr_content_cache.try_emplace(all_header_paths[hi], std::move(sl.src));
        }
    }
    auto get_cached_hdr = [&](const std::string& hpath) -> const std::string* {
        if (auto it = hdr_content_cache.find(hpath); it != hdr_content_cache.end()) return &it->second;
        std::string tmp;
        if (!read_file(hpath.c_str(), tmp)) return nullptr;
        return &hdr_content_cache.emplace(hpath, std::move(tmp)).first->second;
    };
    std::string extra_reexport_decls;
    if (!objc_reexport_headers.empty()) {
        std::unordered_set<std::string> rx_classes;
        std::unordered_set<std::string> rx_extern_lines;
        std::unordered_map<std::string, std::string> rx_enum_blocks;
        std::unordered_set<std::string> visited_reexport;
        auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
        auto scan_reexport_hdr = [&](auto&& self, const std::string& hpath) -> void {
            if (!visited_reexport.insert(hpath).second) return;
            const std::string* hsrc_p = get_cached_hdr(hpath);
            if (!hsrc_p) return;
            const std::string& hsrc = *hsrc_p;
            // Collect `@interface Cls` class names
            std::size_t q = 0;
            while ((q = hsrc.find("@interface", q)) != std::string::npos) {
                q += 10;
                while (q < hsrc.size() && std::isspace(static_cast<unsigned char>(hsrc[q]))) ++q;
                std::size_t ns = q;
                while (q < hsrc.size() && is_idc(static_cast<unsigned char>(hsrc[q]))) ++q;
                if (q > ns) rx_classes.insert(hsrc.substr(ns, q - ns));
            }
            // Collect guarded `typedef NS_ENUM(...) { ... };` / `typedef NS_OPTIONS(...) { ... };`
            for (const char* kw : {"typedef NS_ENUM", "typedef NS_OPTIONS", "typedef NS_CLOSED_ENUM"}) {
                std::size_t ek = 0;
                const std::size_t kwlen = std::strlen(kw);
                while ((ek = hsrc.find(kw, ek)) != std::string::npos) {
                    std::size_t lp = hsrc.find('(', ek + kwlen);
                    std::size_t rp = (lp != std::string::npos) ? hsrc.find(')', lp + 1) : std::string::npos;
                    std::size_t lb = (rp != std::string::npos) ? hsrc.find('{', rp + 1) : std::string::npos;
                    if (lp == std::string::npos || rp == std::string::npos || lb == std::string::npos) break;
                    std::size_t comma = hsrc.find(',', lp + 1);
                    if (comma == std::string::npos || comma > rp) { ek = rp + 1; continue; }
                    std::size_t ns = comma + 1;
                    while (ns < rp && std::isspace(static_cast<unsigned char>(hsrc[ns]))) ++ns;
                    std::size_t ne = ns;
                    while (ne < rp && is_idc(static_cast<unsigned char>(hsrc[ne]))) ++ne;
                    std::string ename = (ne > ns) ? hsrc.substr(ns, ne - ns) : "";
                    int d = 1;
                    std::size_t c = lb + 1;
                    while (c < hsrc.size() && d > 0) {
                        if (hsrc[c] == '{') ++d;
                        else if (hsrc[c] == '}') --d;
                        ++c;
                    }
                    std::size_t semi = (d == 0) ? hsrc.find(';', c) : std::string::npos;
                    if (semi != std::string::npos && !ename.empty()) {
                        std::string blk = hsrc.substr(ek, semi - ek + 1);
                        if (!blk.contains('#') && !blk.contains("API_") && !blk.contains("NS_AVAILABLE")) {
                            rx_enum_blocks.try_emplace(ename, std::move(blk));
                        }
                        ek = semi + 1;
                    } else {
                        ek = rp + 1;
                    }
                }
            }
            // Collect `extern` lines and recurse transitively into local `#import "..."` / `#include "..."`
            std::size_t lp = 0;
            while (lp < hsrc.size()) {
                std::size_t nl = hsrc.find('\n', lp);
                std::string ln = (nl == std::string::npos) ? hsrc.substr(lp) : hsrc.substr(lp, nl - lp);
                lp = (nl == std::string::npos) ? hsrc.size() : (nl + 1);
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                std::size_t s0 = 0;
                while (s0 < ln.size() && std::isspace(static_cast<unsigned char>(ln[s0]))) ++s0;
                std::string_view lv(ln.data() + s0, ln.size() - s0);
                if ((lv.starts_with("#import") || lv.starts_with("#include")) && lv.contains('"')) {
                    auto q1 = lv.find('"');
                    auto q2 = lv.find('"', q1 + 1);
                    if (q1 != std::string_view::npos && q2 != std::string_view::npos) {
                        std::string hn(lv.substr(q1 + 1, q2 - q1 - 1));
                        if (auto sl = hn.rfind('/'); sl != std::string::npos) hn = hn.substr(sl + 1);
                        if (auto it = inc_header_paths.find(hn); it != inc_header_paths.end()) {
                            self(self, it->second);
                        }
                    }
                } else if ((lv.starts_with("extern ") || lv.starts_with("FOUNDATION_EXTERN ") || lv.starts_with("FOUNDATION_EXPORT ")) &&
                    lv.ends_with(";") && !lv.contains('(') && !lv.contains('"') &&
                    (lv.contains("NSString") || lv.contains("NSNotificationName") || lv.contains("unichar ") ||
                     lv.contains("NSInteger ") || lv.contains("NSUInteger ") || lv.contains("CGFloat ") || lv.contains("BOOL "))) {
                    rx_extern_lines.emplace(lv);
                }
            }
        };
        for (const auto& rh : objc_reexport_headers) {
            std::string rpath = rh;
            if (!std::filesystem::exists(rpath)) {
                if (auto it = inc_header_paths.find(rh); it != inc_header_paths.end()) {
                    rpath = it->second;
                }
            }
            scan_reexport_hdr(scan_reexport_hdr, rpath);
        }
        std::vector<std::string> sorted_cls(rx_classes.begin(), rx_classes.end());
        std::sort(sorted_cls.begin(), sorted_cls.end());
        for (const auto& cn : sorted_cls) {
            extra_reexport_decls += "@class " + cn + ";\n";
        }
        std::vector<std::string> sorted_en;
        sorted_en.reserve(rx_enum_blocks.size());
        for (const auto& [en, _] : rx_enum_blocks) sorted_en.push_back(en);
        std::sort(sorted_en.begin(), sorted_en.end());
        for (const auto& en : sorted_en) {
            extra_reexport_decls += rx_enum_blocks[en] + "\n";
        }
        std::vector<std::string> sorted_ex(rx_extern_lines.begin(), rx_extern_lines.end());
        std::sort(sorted_ex.begin(), sorted_ex.end());
        for (const auto& ex : sorted_ex) {
            extra_reexport_decls += ex + "\n";
        }
    }
    if (std::getenv("STLC_SW_TIME")) std::fprintf(stderr, "[sw_t] parsed+bridging: %.3fs\n", _sw_s());
    const bool is_units_mode = (emit_units_dir != nullptr);
    const std::string swift_ns_pfx = (is_units_mode && !opts.swift_c_decls_include.empty())
                                         ? std::string("::ftlc_swift::")
                                         : std::string{};
    const auto objc_exports = swift2ftlc::emit_swift_objc_exports(
        parsed_files,
        objc_value_types.empty() ? nullptr : &objc_value_types,
        extra_reexport_decls.empty() ? nullptr : &extra_reexport_decls,
        all_objc_classes.empty() ? nullptr : &all_objc_classes,
        is_units_mode,
        swift_ns_pfx.empty() ? nullptr : &swift_ns_pfx);
    if (objc_exports.has_exports) {
        opts.objc_swift_exports = objc_exports.cpp_registration;
    }
    if (emit_objc_header) {
        std::string hdr = objc_exports.has_exports
                              ? objc_exports.objc_header
                              : std::string("#pragma once\n#import <Foundation/Foundation.h>\n");
        if (!bridging_headers.empty() && bridging_headers[0] && bridging_headers[0][0]) {
            const std::string bh_inc = "#import \"" + std::filesystem::path(bridging_headers[0]).filename().string() + "\"\n";
            if (!hdr.contains(bh_inc)) {
                const std::string anchor = "#import <Foundation/Foundation.h>\n";
                if (auto pos = hdr.find(anchor); pos != std::string::npos) {
                    hdr.insert(pos + anchor.size(), bh_inc);
                } else {
                    hdr = bh_inc + hdr;
                }
            }
        }
        if (!write_file_if_changed(emit_objc_header, hdr)) {
            std::fprintf(stderr, "swift2ftlc: cannot write %s\n", emit_objc_header);
            if (objc_header_ready_fd >= 0) ::close(objc_header_ready_fd);
            return 1;
        }
        if (objc_header_ready_fd >= 0) {
            const char ok_b = '1';
            (void)::write(objc_header_ready_fd, &ok_b, 1);
            ::close(objc_header_ready_fd);
            objc_header_ready_fd = -1;
        }
    }
    if (emit_units_dir) {
        // Populate Swift-side Obj-C proxy classes from Apple SDK + project Obj-C headers
        std::unordered_map<std::string, swift2ftlc::ObjCInterface> proxy_map;
        std::unordered_map<std::string, std::string> sdk_sup;
        if (sdk_dir) {
            auto each_sdk_line = [](std::string_view txt, auto&& fn) {
                const char* p = txt.data();
                const char* end = p + txt.size();
                while (p < end) {
                    const char* nl = static_cast<const char*>(std::memchr(p, '\n', static_cast<std::size_t>(end - p)));
                    const char* le = nl ? nl : end;
                    if (le > p && le[-1] == '\r') --le;
                    if (le > p) fn(std::string_view(p, static_cast<std::size_t>(le - p)));
                    if (!nl) break;
                    p = nl + 1;
                }
            };
            std::string sup_txt, cls_txt;
            sdk_sup.reserve(4096);
            proxy_map.reserve(8192);
            if (read_file((std::string(sdk_dir) + "/sdk_super.txt").c_str(), sup_txt)) {
                each_sdk_line(sup_txt, [&](std::string_view ln) {
                    auto tab = ln.find('\t');
                    if (tab != std::string_view::npos) {
                        std::string_view sub = ln.substr(0, tab);
                        std::string_view sup = ln.substr(tab + 1);
                        if (!target_ios) {
                            if (sup == "UIView") sup = "NSView";
                            else if (sup == "UIControl") sup = "NSControl";
                            else if (sup == "UIResponder") sup = "NSResponder";
                            else if (sup == "UIViewController") sup = "NSViewController";
                            else if (sup == "UIWindow") sup = "NSWindow";
                            else if (sup == "UIColor") sup = "NSColor";
                            else if (sup == "UIFont") sup = "NSFont";
                        }
                        else if (sup == "UIImage") sup = "NSImage";
                        sdk_sup.emplace(sub, sup);
                    }
                });
            }
            for (const char* sdk_list : {"/sdk_classes.txt", "/sdk_protocols.txt"}) {
                const bool is_proto = (std::string_view(sdk_list) == "/sdk_protocols.txt");
                if (read_file((std::string(sdk_dir) + sdk_list).c_str(), cls_txt)) {
                    each_sdk_line(cls_txt, [&](std::string_view cn_sv) {
                        std::string cn(cn_sv);
                        if (!objc_value_types.contains(cn)) {
                            swift2ftlc::ObjCInterface iface;
                            iface.name = cn;
                            iface.is_protocol = is_proto;
                            auto sit = sdk_sup.find(cn);
                            iface.super_name = (sit != sdk_sup.end()) ? sit->second : (cn == "NSObject" ? "" : "NSObject");
                            proxy_map.try_emplace(std::move(cn), std::move(iface));
                        }
                    });
                }
            }
            // Collect Apple SDK classes actually referenced in the Swift AST (+ their superclass chain)
            std::unordered_set<std::string> used_sdk_cls = {
                "NSObject", "NSResponder", "NSView", "NSControl", "NSWindow", "NSWindowController",
                "NSViewController", "NSApplication", "NSColor", "NSFont", "NSImage", "NSString",
                "NSMutableString", "NSAttributedString", "NSMutableAttributedString", "NSButton",
                "NSTextField", "NSTextView", "NSText", "NSTextStorage", "NSLayoutManager",
                "NSTextContainer", "NSScrollView", "NSClipView", "NSTableView", "NSTableCellView",
                "NSOutlineView", "NSMenu", "NSMenuItem", "NSPopUpButton", "NSVisualEffectView",
                "NSStackView", "NSBox", "NSSplitView", "NSPanel", "NSPopover", "NSAlert",
                "NSPasteboard", "NSEvent", "NSCoder", "NSNotification", "NSNotificationCenter",
                "NSWorkspace", "NSScreen", "NSAppearance", "NSBezierPath", "NSGraphicsContext",
                "NSBitmapImageRep", "NSImageRep", "NSParagraphStyle", "NSMutableParagraphStyle",
                "NSData", "NSMutableData", "NSArray", "NSMutableArray", "NSDictionary",
                "NSMutableDictionary", "NSSet", "NSMutableSet", "NSNumber", "NSValue", "NSNull",
                "NSError", "NSRegularExpression", "NSTextCheckingResult", "NSBundle", "NSUserDefaults",
                "NSFileManager", "NSProcessInfo", "NSRunLoop", "NSTimer", "NSThread", "NSLock",
                "NSRecursiveLock", "NSIndexSet", "NSIndexPath", "NSCharacterSet", "NSDate",
                "NSDateFormatter", "NSNumberFormatter", "NSURL", "NSURLRequest", "NSMutableURLRequest",
                "NSURLResponse", "NSHTTPURLResponse", "NSURLSession", "NSURLSessionTask",
                "NSURLSessionDataTask", "NSOperation", "NSOperationQueue", "NSUndoManager",
                "CALayer", "CAShapeLayer", "CATextLayer", "CAGradientLayer", "WKWebView",
                "WKWebViewConfiguration", "WKUserContentController", "WKScriptMessage",
                "MTLDevice", "MTLCommandQueue", "MTLCommandBuffer", "MTLRenderCommandEncoder",
                "MTLBuffer", "MTLTexture", "MTLPixelFormat", "MTKView", "NSObjectProtocol",
                "GPBMessage"
            };
            {
                auto visit_tr = [&](const swift2ftlc::TypeRef* tr, auto& self) -> void {
                    if (!tr) return;
                    if (!tr->name.empty()) {
                        std::string base = tr->name;
                        if (auto dot = base.find('.'); dot != std::string::npos) {
                            used_sdk_cls.insert(base.substr(0, dot));
                            base = base.substr(dot + 1);
                        }
                        used_sdk_cls.insert(base);
                    }
                    self(tr->inner.get(), self);
                    self(tr->value_type.get(), self);
                    for (const auto& a : tr->args) self(a.get(), self);
                };
                auto visit_ex = [&](const swift2ftlc::Expr* ex, auto& self_ex, auto& self_st) -> void {
                    if (!ex) return;
                    if (ex->kind == swift2ftlc::Expr::Kind::Ident && !ex->text.empty() &&
                        std::isalpha(static_cast<unsigned char>(ex->text[0]))) {
                        used_sdk_cls.insert(ex->text);
                        if (std::isupper(static_cast<unsigned char>(ex->text[0])) && !ex->text.starts_with("NS")) {
                            used_sdk_cls.insert("NS" + ex->text);
                        }
                    }
                    visit_tr(ex->type_ref.get(), visit_tr);
                    self_ex(ex->lhs.get(), self_ex, self_st);
                    self_ex(ex->rhs.get(), self_ex, self_st);
                    self_ex(ex->third.get(), self_ex, self_st);
                    for (const auto& a : ex->args) self_ex(a.value.get(), self_ex, self_st);
                    for (const auto& el : ex->elements) self_ex(el.get(), self_ex, self_st);
                    for (const auto& kv : ex->dict_entries) {
                        self_ex(kv.first.get(), self_ex, self_st);
                        self_ex(kv.second.get(), self_ex, self_st);
                    }
                    for (const auto& cs : ex->closure_stmts) self_st(cs.get(), self_st);
                };
                auto visit_decl = [&](const swift2ftlc::Decl* d, auto& self_d, auto& self_st) -> void {
                    if (!d) return;
                    if (!d->name.empty()) {
                        used_sdk_cls.insert(d->name);
                        if (!d->name.starts_with("NS")) used_sdk_cls.insert("NS" + d->name);
                    }
                    for (const auto& inh : d->inheritance) visit_tr(inh.get(), visit_tr);
                    visit_tr(d->ret_type.get(), visit_tr);
                    for (const auto& p : d->params) {
                        visit_tr(p.type.get(), visit_tr);
                        visit_ex(p.default_val.get(), visit_ex, self_st);
                    }
                    for (const auto& b : d->bindings) {
                        visit_tr(b.type.get(), visit_tr);
                        visit_ex(b.init.get(), visit_ex, self_st);
                        for (const auto& gs : b.getter_body) self_st(gs.get(), self_st);
                        for (const auto& ss : b.setter_body) self_st(ss.get(), self_st);
                    }
                    for (const auto& m : d->members) self_d(m.get(), self_d, self_st);
                    for (const auto& st : d->body) self_st(st.get(), self_st);
                    for (const auto& br : d->if_config_branches) {
                        for (const auto& sub : br.decls) self_d(sub.get(), self_d, self_st);
                    }
                };
                auto visit_st = [&](const swift2ftlc::Stmt* st, auto& self_st) -> void {
                    if (!st) return;
                    visit_ex(st->expr.get(), visit_ex, self_st);
                    for (const auto& c : st->conditions) visit_ex(c.expr.get(), visit_ex, self_st);
                    for (const auto& s : st->stmts) self_st(s.get(), self_st);
                    for (const auto& s : st->else_stmts) self_st(s.get(), self_st);
                    self_st(st->sub_stmt.get(), self_st);
                    if (st->decl) visit_decl(st->decl.get(), visit_decl, self_st);
                };
                for (const auto& sf : parsed_files) {
                    for (const auto& d : sf.decls) visit_decl(d.get(), visit_decl, visit_st);
                    for (const auto& st : sf.top_level_stmts) visit_st(st.get(), visit_st);
                }
                // Always include core Apple SDK protocols merged into standard Cocoa classes
                used_sdk_cls.insert("NSStandardKeyBindingResponding");
                used_sdk_cls.insert("NSUserInterfaceItemIdentification");
                used_sdk_cls.insert("NSValidatedUserInterfaceItem");
                used_sdk_cls.insert("CAMediaTiming");
                used_sdk_cls.insert("NSSplitViewDelegate");
                if (used_sdk_cls.contains("UNUserNotificationCenter")) used_sdk_cls.insert("UNNotificationSettings");
                if (used_sdk_cls.contains("CAMetalLayer") || used_sdk_cls.contains("MTKView")) used_sdk_cls.insert("CAMetalDrawable");
                // Transitive superclass closure
                std::vector<std::string> wl(used_sdk_cls.begin(), used_sdk_cls.end());
                for (std::size_t wi = 0; wi < wl.size(); ++wi) {
                    if (auto it = sdk_sup.find(wl[wi]); it != sdk_sup.end() && used_sdk_cls.insert(it->second).second) {
                        wl.push_back(it->second);
                    }
                }
            }
            // Load sdk_members.txt for all referenced Apple SDK classes/protocols
            std::string mem_txt;
            if (read_file((std::string(sdk_dir) + "/sdk_members.txt").c_str(), mem_txt)) {
                // 1-hop return-type expansion: if a used SDK class returns another SDK class
                // (e.g. WKWebView.backForwardList -> WKBackForwardList), load that class's members too.
                {
                    std::unordered_set<std::string> extra_sdk;
                    std::string_view last_cls;
                    bool last_used = false;
                    each_sdk_line(mem_txt, [&](std::string_view ln) {
                        auto t1 = ln.find('\t');
                        if (t1 == std::string_view::npos) return;
                        auto t2 = ln.find('\t', t1 + 1);
                        if (t2 == std::string_view::npos) return;
                        std::string_view cls_sv = ln.substr(t1 + 1, t2 - t1 - 1);
                        if (cls_sv != last_cls) {
                            last_cls = cls_sv;
                            last_used = used_sdk_cls.contains(std::string(cls_sv));
                        }
                        if (!last_used) return;
                        auto t3 = ln.find('\t', t2 + 1);
                        auto t4 = (t3 != std::string_view::npos) ? ln.find('\t', t3 + 1) : std::string_view::npos;
                        auto t5 = (t4 != std::string_view::npos) ? ln.find('\t', t4 + 1) : std::string_view::npos;
                        if (t4 != std::string_view::npos) {
                            std::string_view rtsv = (t5 == std::string_view::npos) ? ln.substr(t4 + 1) : ln.substr(t4 + 1, t5 - t4 - 1);
                            while (!rtsv.empty() && (rtsv.back() == '*' || rtsv.back() == ' ')) rtsv.remove_suffix(1);
                            if (!rtsv.empty()) {
                                std::string rt(rtsv);
                                if (proxy_map.contains(rt) && !used_sdk_cls.contains(rt)) {
                                    extra_sdk.insert(std::move(rt));
                                }
                            }
                        }
                    });
                    std::vector<std::string> wl2(extra_sdk.begin(), extra_sdk.end());
                    for (std::size_t wi = 0; wi < wl2.size(); ++wi) {
                        used_sdk_cls.insert(wl2[wi]);
                        if (auto it = sdk_sup.find(wl2[wi]); it != sdk_sup.end() && used_sdk_cls.insert(it->second).second) {
                            wl2.push_back(it->second);
                        }
                    }
                }
                auto swift_sel_name = [](std::string_view sel) -> std::string {
                    auto col = sel.find(':');
                    if (col == std::string_view::npos) return std::string(sel);
                    std::string_view first = sel.substr(0, col);
                    static constexpr std::string_view kPreps[] = {
                        "With", "For", "From", "Into", "Using", "After", "Before", "Between",
                        "At", "By", "In", "Of", "On", "To", "As"
                    };
                    std::size_t best = std::string_view::npos;
                    for (std::string_view prep : kPreps) {
                        std::size_t fp = first.find(prep);
                        if (fp != std::string_view::npos && fp > 0 &&
                            (fp + prep.size() == first.size() ||
                             std::isupper(static_cast<unsigned char>(first[fp + prep.size()])))) {
                            if (best == std::string_view::npos || fp < best) best = fp;
                        }
                    }
                    return std::string((best != std::string_view::npos) ? first.substr(0, best) : first);
                };
                std::string_view last_cls;
                swift2ftlc::ObjCInterface* last_iface = nullptr;
                each_sdk_line(mem_txt, [&](std::string_view ln) {
                    if (ln.size() <= 4 || (ln[0] != 'P' && ln[0] != 'M') || ln[1] != '\t') return;
                    auto t2 = ln.find('\t', 2);
                    if (t2 == std::string_view::npos) return;
                    std::string_view cls_sv = ln.substr(2, t2 - 2);
                    if (cls_sv != last_cls) {
                        last_cls = cls_sv;
                        std::string cls_s(cls_sv);
                        if (used_sdk_cls.contains(cls_s)) {
                            auto it = proxy_map.find(cls_s);
                            last_iface = (it != proxy_map.end()) ? &it->second : nullptr;
                        } else {
                            last_iface = nullptr;
                        }
                    }
                    if (!last_iface) return;
                    std::string_view cols[7];
                    std::size_t ncols = 0;
                    std::size_t s = 0;
                    while (s <= ln.size() && ncols < 7) {
                        auto t = ln.find('\t', s);
                        if (t == std::string_view::npos) { cols[ncols++] = ln.substr(s); break; }
                        cols[ncols++] = ln.substr(s, t - s);
                        s = t + 1;
                    }
                    if (ln[0] == 'P' && ncols >= 7) {
                        swift2ftlc::ObjCProperty pr;
                        pr.name = std::string(cols[2]);
                        pr.getter_sel = std::string(cols[3]);
                        pr.raw_type = std::string(cols[4]);
                        if (pr.raw_type == "long") {
                            static const std::unordered_set<std::string> kEdgeInsetProps = {
                                "safeAreaInsets", "contentInset", "adjustedContentInset", "layoutMargins",
                                "scrollIndicatorInsets", "verticalScrollIndicatorInsets", "horizontalScrollIndicatorInsets",
                                "textContainerInset", "alignmentRectInsets", "capInsets", "imageEdgeInsets",
                                "titleEdgeInsets", "contentEdgeInsets", "hitTestSlop", "UIEdgeInsetsValue"
                            };
                            if (kEdgeInsetProps.contains(pr.name)) pr.raw_type = "UIEdgeInsets";
                        }
                        pr.is_readonly = (cols[5] == "1");
                        pr.is_class = (cols[6] == "1");
                        last_iface->properties.push_back(std::move(pr));
                    } else if (ln[0] == 'M' && ncols >= 6) {
                        if (last_iface->name == "NSObject" && cols[2] == "1" && cols[3] == "version") return;
                        swift2ftlc::ObjCMethod m;
                        m.is_class = (cols[2] == "1");
                        m.selector = std::string(cols[3]);
                        m.ret_type = std::string(cols[4]);
                        m.swift_name = swift_sel_name(cols[3]);
                        int nargs = 0;
                        for (char ch : cols[5]) {
                            if (ch >= '0' && ch <= '9') nargs = nargs * 10 + (ch - '0');
                        }
                        m.params.reserve(static_cast<std::size_t>(nargs));
                        static const std::string kArgNames[8] = {"_a0", "_a1", "_a2", "_a3", "_a4", "_a5", "_a6", "_a7"};
                        for (int k = 0; k < nargs; ++k) {
                            m.params.push_back(swift2ftlc::ObjCParam{"", "id", k < 8 ? kArgNames[k] : ("_a" + std::to_string(k))});
                        }
                        last_iface->methods.push_back(std::move(m));
                    }
                });
                // Merge standard Apple AppKit protocols into their conforming Cocoa base classes
                auto merge_proto_into = [&](const char* proto_name, const std::vector<const char*>& targets) {
                    auto pit = proxy_map.find(proto_name);
                    if (pit == proxy_map.end()) return;
                    for (const char* tn : targets) {
                        auto tit = proxy_map.find(tn);
                        if (tit == proxy_map.end()) continue;
                        for (const auto& pr : pit->second.properties) tit->second.properties.push_back(pr);
                        for (const auto& m : pit->second.methods) tit->second.methods.push_back(m);
                    }
                };
                merge_proto_into("NSStandardKeyBindingResponding", {"NSResponder"});
                merge_proto_into("NSUserInterfaceItemIdentification", {"NSView", "NSMenuItem", "NSWindow", "NSWindowController", "NSViewController"});
                merge_proto_into("NSValidatedUserInterfaceItem", {"NSMenuItem", "NSToolbarItem"});
                merge_proto_into("CAMediaTiming", {"CAAnimation", "CALayer"});
                merge_proto_into("NSSplitViewDelegate", {"NSSplitViewController"});
            }
        }
        // Also add all Obj-C classes/protocols discovered across ALL project headers (parsed in parallel from hdr_content_cache)
        {
            struct HdrBridgeSlot {
                std::vector<std::tuple<std::string, std::string, bool>> td_cands;
                std::vector<swift2ftlc::ObjCInterface> ifaces;
                std::vector<std::string> proto_names;
            };
            std::vector<HdrBridgeSlot> bslots(all_header_paths.size());
            if (!all_header_paths.empty()) {
                std::atomic<std::size_t> bnext{0};
                const unsigned bnt = (all_header_paths.size() < 32) ? 1u : std::min<unsigned>(hw_threads, static_cast<unsigned>(all_header_paths.size()));
                auto bworker = [&]() {
                    auto is_idc_t = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
                    while (true) {
                        const std::size_t hi = bnext.fetch_add(1, std::memory_order_relaxed);
                        if (hi >= all_header_paths.size()) break;
                        const std::string& hpath = all_header_paths[hi];
                        if (hpath.ends_with("-Swift.h")) continue;
                        auto cit = hdr_content_cache.find(hpath);
                        if (cit == hdr_content_cache.end()) continue;
                        const std::string& hsrc = cit->second;
                        auto& sl = bslots[hi];
                        if (hsrc.contains("typedef ")) {
                            std::size_t lp = 0;
                            while (lp < hsrc.size()) {
                                std::size_t nl = hsrc.find('\n', lp);
                                std::string_view tl(hsrc.data() + lp, (nl == std::string::npos ? hsrc.size() : nl) - lp);
                                lp = (nl == std::string::npos) ? hsrc.size() : (nl + 1);
                                std::size_t ts = 0;
                                while (ts < tl.size() && (tl[ts] == ' ' || tl[ts] == '\t')) ++ts;
                                if (tl.size() < ts + 8 || tl.substr(ts, 8) != "typedef " || tl.contains('(') || tl.contains('{')) continue;
                                auto semi = tl.rfind(';');
                                if (semi == std::string_view::npos || semi <= ts + 8) continue;
                                std::size_t ae = semi;
                                while (ae > ts + 8 && tl[ae - 1] == ' ') --ae;
                                std::size_t as = ae;
                                while (as > ts + 8 && is_idc_t(static_cast<unsigned char>(tl[as - 1]))) --as;
                                std::size_t bs = ts + 8;
                                while (bs < as && tl[bs] == ' ') ++bs;
                                std::size_t be = bs;
                                while (be < as && is_idc_t(static_cast<unsigned char>(tl[be]))) ++be;
                                if (ae > as && be > bs && as > be) {
                                    std::string base(tl.substr(bs, be - bs));
                                    std::string alias(tl.substr(as, ae - as));
                                    if (base != alias && base != "struct" && base != "enum" && base != "union" &&
                                        base != "NS_ENUM" && base != "NS_OPTIONS" && base != "NS_CLOSED_ENUM" &&
                                        std::isalpha(static_cast<unsigned char>(alias[0])) &&
                                        std::isalpha(static_cast<unsigned char>(base[0]))) {
                                        sl.td_cands.emplace_back(std::move(alias), std::move(base), tl.contains('<'));
                                    }
                                }
                            }
                        }
                        const bool has_if = hsrc.contains("@interface");
                        const bool has_pr = hsrc.contains("@protocol");
                        if (has_if || has_pr) {
                            sl.ifaces = swift2ftlc::parse_objc_bridging_header(hsrc);
                        }
                        if (has_pr) {
                            std::size_t q = 0;
                            while ((q = hsrc.find("@protocol", q)) != std::string::npos) {
                                q += 9;
                                while (q < hsrc.size() && std::isspace(static_cast<unsigned char>(hsrc[q]))) ++q;
                                std::size_t ns = q;
                                while (q < hsrc.size() && is_idc_t(static_cast<unsigned char>(hsrc[q]))) ++q;
                                if (q > ns) sl.proto_names.push_back(hsrc.substr(ns, q - ns));
                            }
                        }
                    }
                };
                if (bnt == 1) {
                    bworker();
                } else {
                    std::vector<std::thread> bpool;
                    bpool.reserve(bnt);
                    for (unsigned t = 0; t < bnt; ++t) bpool.emplace_back(bworker);
                    for (auto& th : bpool) th.join();
                }
            }
            for (auto& sl : bslots) {
                for (auto& [alias, base, has_lt] : sl.td_cands) {
                    if (!proxy_map.contains(alias) && (proxy_map.contains(base) || base.starts_with("NS") || has_lt)) {
                        opts.objc_type_aliases.emplace_back(std::move(alias), std::move(base));
                    }
                }
                for (auto& iface : sl.ifaces) {
                    if (iface.name.empty() || objc_value_types.contains(iface.name)) continue;
                    auto it = proxy_map.find(iface.name);
                    if (it == proxy_map.end()) {
                        proxy_map.emplace(iface.name, std::move(iface));
                    } else {
                        if ((it->second.super_name.empty() || it->second.super_name == "NSObject") &&
                            !iface.super_name.empty() && iface.super_name != "NSObject") {
                            it->second.super_name = iface.super_name;
                        }
                        if (!iface.is_protocol) it->second.is_protocol = false;
                        for (auto& pn : iface.protocols) it->second.protocols.push_back(std::move(pn));
                        for (auto& pr : iface.properties) it->second.properties.push_back(std::move(pr));
                        for (auto& m : iface.methods) it->second.methods.push_back(std::move(m));
                    }
                }
            }
            // Propagate adopted Obj-C protocol properties & methods onto conforming classes
            // (skipping members already inherited through the C++ superclass chain)
            for (int pass = 0; pass < 2; ++pass) {
                for (auto& [cname, iface] : proxy_map) {
                    if (iface.protocols.empty()) continue;
                    std::unordered_set<std::string> have_p, have_m;
                    for (const auto& pr : iface.properties) have_p.insert(pr.name);
                    for (const auto& m : iface.methods) have_m.insert((m.is_class ? "+" : "-") + m.selector);
                    if (!iface.is_protocol) {
                        std::string sup = iface.super_name;
                        for (int depth = 0; depth < 12 && !sup.empty() && sup != cname; ++depth) {
                            auto sit = proxy_map.find(sup);
                            if (sit == proxy_map.end() || sit->second.is_protocol) break;
                            for (const auto& pr : sit->second.properties) have_p.insert(pr.name);
                            for (const auto& m : sit->second.methods) have_m.insert((m.is_class ? "+" : "-") + m.selector);
                            sup = sit->second.super_name;
                        }
                    }
                    for (const auto& pn : iface.protocols) {
                        auto pit = proxy_map.find(pn);
                        if (pit == proxy_map.end() || pn == cname) continue;
                        for (const auto& pr : pit->second.properties) {
                            if (have_p.insert(pr.name).second) iface.properties.push_back(pr);
                        }
                        for (const auto& m : pit->second.methods) {
                            if (have_m.insert((m.is_class ? "+" : "-") + m.selector).second) iface.methods.push_back(m);
                        }
                    }
                }
            }
            for (auto& sl : bslots) {
                for (auto& pn : sl.proto_names) {
                    if (!objc_value_types.contains(pn)) {
                        swift2ftlc::ObjCInterface iface;
                        iface.name = pn;
                        iface.is_protocol = true;
                        iface.super_name = "NSObject";
                        proxy_map.try_emplace(std::move(pn), std::move(iface));
                    }
                }
            }
        }
        opts.objc_proxies.reserve(proxy_map.size());
        for (auto& [_, iface] : proxy_map) opts.objc_proxies.push_back(std::move(iface));
        std::sort(opts.objc_proxies.begin(), opts.objc_proxies.end(),
                  [](const auto& a, const auto& b) { return a.name < b.name; });
        std::string bridging_txt;
        if (swift_c_decls && sdk_dir) {
            read_file((std::string(sdk_dir) + "/" + swift_c_decls).c_str(), bridging_txt);
        }
        {
            const std::string& bridging_txt0 = bridging_txt;
            for (const auto& [vt, _] : objc_value_types) {
                if (bridging_txt0.contains("} " + vt + ";") || bridging_txt0.contains("struct " + vt + " ")) {
                    opts.c_struct_types.push_back(vt);
                }
            }
            std::sort(opts.c_struct_types.begin(), opts.c_struct_types.end());
            // Extract top-level C function names declared in bridging_c_decls.hpp so Swift types
            // sharing a C function name (e.g. `NSInteger Foo(void);` vs `struct Foo`) use elaborated lookup.
            {
                std::unordered_set<std::string> seen_cf;
                auto is_idc2 = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
                std::size_t bpos = 0;
                auto next_bline = [&](std::string& out_ln) -> bool {
                    if (bpos >= bridging_txt0.size()) return false;
                    std::size_t nl = bridging_txt0.find('\n', bpos);
                    if (nl == std::string::npos) {
                        out_ln.assign(bridging_txt0.data() + bpos, bridging_txt0.size() - bpos);
                        bpos = bridging_txt0.size();
                    } else {
                        out_ln.assign(bridging_txt0.data() + bpos, nl - bpos);
                        bpos = nl + 1;
                    }
                    if (!out_ln.empty() && out_ln.back() == '\r') out_ln.pop_back();
                    return true;
                };
                std::string bl;
                while (next_bline(bl)) {
                    if (auto cm_pos = bl.find("//"); cm_pos != std::string::npos) bl.erase(cm_pos);
                    if (bl.empty() || bl[0] == '#' || bl[0] == '/' || bl[0] == ' ' || bl[0] == '\t') continue;
                    auto lp = bl.find('(');
                    if (lp == std::string::npos || lp == 0) continue;
                    std::size_t e2 = lp;
                    while (e2 > 0 && bl[e2 - 1] == ' ') --e2;
                    std::size_t s2 = e2;
                    while (s2 > 0 && is_idc2(static_cast<unsigned char>(bl[s2 - 1]))) --s2;
                    if (s2 < e2 && s2 > 0) {
                        std::string fn = bl.substr(s2, e2 - s2);
                        if (fn != "typedef" && fn != "struct" && fn != "enum" && fn != "union" && seen_cf.insert(fn).second) {
                            opts.c_func_names.push_back(fn);
                            std::string ret_part = bl.substr(0, s2);
                            for (const char* q : {"extern ", "static ", "inline ", "const ", "__nullable ", "__nonnull ", "_Nullable ", "_Nonnull "}) {
                                std::size_t qp = 0;
                                while ((qp = ret_part.find(q, qp)) != std::string::npos) ret_part.erase(qp, std::strlen(q));
                            }
                            while (!ret_part.empty() && std::isspace(static_cast<unsigned char>(ret_part.front()))) ret_part.erase(ret_part.begin());
                            while (!ret_part.empty() && std::isspace(static_cast<unsigned char>(ret_part.back()))) ret_part.pop_back();
                            if (!ret_part.empty() && ret_part != "void" && !ret_part.contains('(') && !ret_part.contains('{') &&
                                !ret_part.contains(';') && !ret_part.contains('=') && !ret_part.contains('/')) {
                                opts.c_func_ret_types.emplace_back(fn, std::move(ret_part));
                            }
                            std::string full_proto = bl;
                            auto find_matching_rp = [](const std::string& s, std::size_t open_pos) -> std::size_t {
                                int d = 0;
                                for (std::size_t k = open_pos; k < s.size(); ++k) {
                                    if (s[k] == '(') ++d;
                                    else if (s[k] == ')') { if (--d == 0) return k; }
                                }
                                return std::string::npos;
                            };
                            auto rp = find_matching_rp(full_proto, lp);
                            std::string cont;
                            while (rp == std::string::npos) {
                                if (!next_bline(cont)) break;
                                if (auto cm2 = cont.find("//"); cm2 != std::string::npos) cont.erase(cm2);
                                full_proto += " " + cont;
                                rp = find_matching_rp(full_proto, lp);
                                if (full_proto.size() > 2048) break;
                            }
                            if (rp != std::string::npos && rp > lp + 1) {
                                std::string plist = full_proto.substr(lp + 1, rp - lp - 1);
                                if (plist != "void") {
                                    std::vector<std::string> ptypes;
                                    std::size_t ps = 0;
                                    int pd = 0, ad = 0;
                                    for (std::size_t k = 0; k <= plist.size(); ++k) {
                                        if (k < plist.size()) {
                                            if (plist[k] == '(') ++pd;
                                            else if (plist[k] == ')') --pd;
                                            else if (plist[k] == '<') ++ad;
                                            else if (plist[k] == '>') --ad;
                                        }
                                        if (k == plist.size() || (plist[k] == ',' && pd == 0 && ad == 0)) {
                                            std::string p = plist.substr(ps, k - ps);
                                            while (!p.empty() && std::isspace(static_cast<unsigned char>(p.front()))) p.erase(p.begin());
                                            while (!p.empty() && std::isspace(static_cast<unsigned char>(p.back()))) p.pop_back();
                                            if (p.contains("Block<") || p.contains("(^") || p.contains("(*")) ptypes.push_back("");
                                            else if ((p.contains("char *") || p.contains("char*")) && !p.contains("unichar") && !p.contains("unsigned char") && !p.contains("signed char")) ptypes.push_back("cstr");
                                            else if (p.contains("::ftlc_objc::id") || p.starts_with("id ") || p == "id" ||
                                                     p.contains("NSString") || p.contains("void *") || p.contains("void*")) ptypes.push_back("id");
                                            else if (p.contains('*')) ptypes.push_back("ptr");
                                            else ptypes.push_back("");
                                            ps = k + 1;
                                        }
                                    }
                                    if (!ptypes.empty()) opts.c_func_param_types.emplace_back(fn, std::move(ptypes));
                                }
                            }
                        }
                    }
                }
                // Also scan project C headers (e.g. ThirdParty C libraries & Obj-C C helpers) and SDK C headers for:
                // 1) C functions returning `NSString *` (bridged to Swift `String`)
                // 2) C function prototypes taking `const char *` or raw buffer pointers (`uint8_t *`, `unsigned char *`)
                std::vector<std::string> c_scan_headers = all_header_paths;
                if (sdk_dir && sdk_dir[0] && std::filesystem::exists(sdk_dir)) {
                    std::error_code ec;
                    for (auto it = std::filesystem::recursive_directory_iterator(sdk_dir, ec);
                         !ec && it != std::filesystem::recursive_directory_iterator(); ++it) {
                        if (it->is_regular_file(ec) && it->path().extension() == ".h") {
                            c_scan_headers.push_back(it->path().string());
                        }
                    }
                }
                std::unordered_set<std::string> seen_nss_ret;
                std::unordered_set<std::string> seen_objc_ret;
                std::unordered_set<std::string> known_objc_cls;
                for (const auto& op : opts.objc_proxies) {
                    if (!op.name.empty() && op.name != "NSString" && op.name != "NSObject") known_objc_cls.insert(op.name);
                }
                struct CScanSlot {
                    std::vector<std::string> nss_ret;
                    std::vector<std::pair<std::string, std::string>> objc_ret;
                    std::vector<std::pair<std::string, std::vector<std::string>>> cf_params;
                };
                std::vector<CScanSlot> cslots(c_scan_headers.size());
                auto scan_one_chdr = [&](std::size_t hi) {
                    const std::string& hpath = c_scan_headers[hi];
                    if (hpath.ends_with("-Swift.h")) return;
                    const std::string* hsrc_p = nullptr;
                    std::string disk_tmp;
                    if (auto cit = hdr_content_cache.find(hpath); cit != hdr_content_cache.end()) {
                        hsrc_p = &cit->second;
                    } else if (read_file(hpath.c_str(), disk_tmp)) {
                        hsrc_p = &disk_tmp;
                    }
                    if (!hsrc_p) return;
                    const std::string& hsrc = *hsrc_p;
                    const bool is_sdk_c_hdr = (sdk_dir && sdk_dir[0]) && hpath.starts_with(sdk_dir) && !hsrc.contains("@interface") && !hsrc.contains("@protocol");
                    const bool is_proj_hdr = !(sdk_dir && sdk_dir[0] && hpath.starts_with(sdk_dir));
                    const bool has_charp = hsrc.contains("char *") || hsrc.contains("char*") || (is_sdk_c_hdr && (hsrc.contains("uint8_t *") || hsrc.contains("uint8_t*")));
                    const bool has_nssp = hsrc.contains("NSString *") || hsrc.contains("NSString*");
                    const bool has_star = is_proj_hdr && hsrc.contains('*');
                    if (!has_charp && !has_nssp && !has_star) return;
                    auto& sl = cslots[hi];
                    std::size_t lpos = 0;
                    while (lpos < hsrc.size()) {
                        std::size_t nl_p = hsrc.find('\n', lpos);
                        std::string_view hl = (nl_p == std::string::npos)
                                                  ? std::string_view(hsrc.data() + lpos, hsrc.size() - lpos)
                                                  : std::string_view(hsrc.data() + lpos, nl_p - lpos);
                        lpos = (nl_p == std::string::npos) ? hsrc.size() : (nl_p + 1);
                        if (!hl.empty() && hl.back() == '\r') hl.remove_suffix(1);
                        if (hl.empty() || hl[0] == '#' || hl[0] == '/' || hl[0] == '-' || hl[0] == '+' || hl[0] == '@' || hl[0] == ' ' || hl[0] == '\t') continue;
                        auto lp = hl.find('(');
                        auto rp = (lp != std::string_view::npos) ? hl.find(')', lp + 1) : std::string_view::npos;
                        if (lp == std::string_view::npos || rp == std::string_view::npos || lp == 0) continue;
                        std::size_t e2 = lp;
                        while (e2 > 0 && hl[e2 - 1] == ' ') --e2;
                        std::size_t s2 = e2;
                        while (s2 > 0 && is_idc2(static_cast<unsigned char>(hl[s2 - 1]))) --s2;
                        if (s2 >= e2 || s2 == 0) continue;
                        std::string_view fn_sv = hl.substr(s2, e2 - s2);
                        if (fn_sv == "typedef" || fn_sv == "struct" || fn_sv == "enum" || fn_sv == "union" || fn_sv == "if" || fn_sv == "while" || fn_sv == "for" || fn_sv == "switch" || fn_sv == "return") continue;
                        std::string_view ret_pfx = hl.substr(0, s2);
                        if (has_nssp && (ret_pfx.contains("NSString *") || ret_pfx.contains("NSString*")) &&
                            !ret_pfx.contains('<') && !ret_pfx.contains("typedef") && !ret_pfx.contains(',') && !ret_pfx.contains('@')) {
                            sl.nss_ret.emplace_back(fn_sv);
                        } else if (has_star && ret_pfx.contains('*') && !ret_pfx.contains("typedef") && !ret_pfx.contains(',') && !ret_pfx.contains('@')) {
                            auto sp = ret_pfx.rfind('*');
                            std::size_t ce = sp;
                            while (ce > 0 && std::isspace(static_cast<unsigned char>(ret_pfx[ce - 1]))) --ce;
                            if (ce > 0 && ret_pfx[ce - 1] == '>') {
                                int dep = 1;
                                --ce;
                                while (ce > 0 && dep > 0) {
                                    --ce;
                                    if (ret_pfx[ce] == '>') ++dep;
                                    else if (ret_pfx[ce] == '<') --dep;
                                }
                                while (ce > 0 && std::isspace(static_cast<unsigned char>(ret_pfx[ce - 1]))) --ce;
                            }
                            std::size_t cs = ce;
                            while (cs > 0 && is_idc2(static_cast<unsigned char>(ret_pfx[cs - 1]))) --cs;
                            if (cs < ce) {
                                std::string rcls(ret_pfx.substr(cs, ce - cs));
                                if (known_objc_cls.contains(rcls)) {
                                    sl.objc_ret.emplace_back(std::string(fn_sv), std::move(rcls));
                                }
                            }
                        } else if (ret_pfx.contains("id<") && !ret_pfx.contains("typedef") && !ret_pfx.contains(',') && !ret_pfx.contains('@')) {
                            auto lp_p = ret_pfx.find("id<");
                            auto rp_p = ret_pfx.find('>', lp_p + 3);
                            if (rp_p != std::string_view::npos) {
                                std::string_view rproto = ret_pfx.substr(lp_p + 3, rp_p - (lp_p + 3));
                                std::string clean_p;
                                for (char ch : rproto) if (is_idc2(static_cast<unsigned char>(ch))) clean_p.push_back(ch);
                                if (!clean_p.empty() && known_objc_cls.contains(clean_p)) {
                                    sl.objc_ret.emplace_back(std::string(fn_sv), std::move(clean_p));
                                }
                            }
                        }
                        if (!has_charp || (!hl.contains("char *") && !hl.contains("char*") && !(is_sdk_c_hdr && (hl.contains("uint8_t *") || hl.contains("uint8_t*"))))) continue;
                        std::string_view plist = hl.substr(lp + 1, rp - lp - 1);
                        if (plist.contains('(')) continue;
                        std::vector<std::string> ptypes;
                        bool has_bridge_ptr = false;
                        std::size_t ps = 0;
                        while (ps <= plist.size()) {
                            auto cm = plist.find(',', ps);
                            std::string_view p = (cm == std::string_view::npos) ? plist.substr(ps) : plist.substr(ps, cm - ps);
                            if (p.contains("unsigned char *") || p.contains("unsigned char*") || p.contains("uint8_t *") || p.contains("uint8_t*")) {
                                ptypes.emplace_back("ptr"); has_bridge_ptr = true;
                            } else if ((p.contains("char *") || p.contains("char*")) && !p.contains("unichar") && !p.contains("signed char")) {
                                ptypes.emplace_back("cstr"); has_bridge_ptr = true;
                            } else if (p.contains('*')) {
                                ptypes.emplace_back("ptr");
                            } else {
                                ptypes.emplace_back("");
                            }
                            if (cm == std::string_view::npos) break;
                            ps = cm + 1;
                        }
                        if (has_bridge_ptr) {
                            sl.cf_params.emplace_back(std::string(fn_sv), std::move(ptypes));
                        }
                    }
                };
                if (c_scan_headers.size() < 64) {
                    for (std::size_t hi = 0; hi < c_scan_headers.size(); ++hi) scan_one_chdr(hi);
                } else {
                    std::atomic<std::size_t> cnext{0};
                    const unsigned cnt = std::min<unsigned>(hw_threads, static_cast<unsigned>(c_scan_headers.size()));
                    std::vector<std::thread> cpool;
                    cpool.reserve(cnt);
                    for (unsigned t = 0; t < cnt; ++t) {
                        cpool.emplace_back([&]() {
                            while (true) {
                                std::size_t hi = cnext.fetch_add(1, std::memory_order_relaxed);
                                if (hi >= c_scan_headers.size()) break;
                                scan_one_chdr(hi);
                            }
                        });
                    }
                    for (auto& th : cpool) th.join();
                }
                for (auto& sl : cslots) {
                    for (auto& fn : sl.nss_ret) {
                        if (seen_nss_ret.insert(fn).second) opts.c_func_nsstring_ret.push_back(std::move(fn));
                    }
                    for (auto& [fn, cls] : sl.objc_ret) {
                        if (seen_objc_ret.insert(fn).second) opts.c_func_objc_ret.emplace_back(std::move(fn), std::move(cls));
                    }
                    for (auto& [fn, pts] : sl.cf_params) {
                        if (seen_cf.insert(fn).second) {
                            opts.c_func_names.push_back(fn);
                            opts.c_func_param_types.emplace_back(std::move(fn), std::move(pts));
                        }
                    }
                }
                // Extract NSNotificationName and NSString *const globals for Swift bridging
                std::unordered_set<std::string> seen_notif;
                std::unordered_set<std::string> seen_nssg;
                std::size_t npos = 0;
                while (npos < bridging_txt0.size()) {
                    std::size_t nl_p = bridging_txt0.find('\n', npos);
                    std::string_view nl = (nl_p == std::string::npos)
                                              ? std::string_view(bridging_txt0.data() + npos, bridging_txt0.size() - npos)
                                              : std::string_view(bridging_txt0.data() + npos, nl_p - npos);
                    npos = (nl_p == std::string::npos) ? bridging_txt0.size() : (nl_p + 1);
                    if (!nl.empty() && nl.back() == '\r') nl.remove_suffix(1);
                    if (nl.starts_with("#define ") && nl.contains("::ftlc_objc::ns_string(")) {
                        std::size_t ms = 8;
                        while (ms < nl.size() && nl[ms] == ' ') ++ms;
                        std::size_t me = ms;
                        while (me < nl.size() && is_idc2(static_cast<unsigned char>(nl[me]))) ++me;
                        if (me > ms && (me >= nl.size() || nl[me] != '(')) {
                            std::string mname(nl.substr(ms, me - ms));
                            if (seen_nssg.insert(mname).second) opts.objc_nsstring_globals.push_back(mname);
                        }
                        continue;
                    }
                    if (nl.starts_with("#define ")) {
                        // Capture Obj-C class alias macros (`#define Alias TargetClass`)
                        std::size_t ms = 8;
                        while (ms < nl.size() && nl[ms] == ' ') ++ms;
                        std::size_t me = ms;
                        while (me < nl.size() && is_idc2(static_cast<unsigned char>(nl[me]))) ++me;
                        if (me > ms && me < nl.size() && nl[me] == ' ') {
                            std::size_t vs = me;
                            while (vs < nl.size() && nl[vs] == ' ') ++vs;
                            std::size_t ve = vs;
                            while (ve < nl.size() && is_idc2(static_cast<unsigned char>(nl[ve]))) ++ve;
                            std::size_t tail = ve;
                            while (tail < nl.size() && (nl[tail] == ' ' || nl[tail] == '\r')) ++tail;
                            if (ve > vs && (tail == nl.size() || (tail + 1 < nl.size() && nl[tail] == '/' && nl[tail + 1] == '/'))) {
                                std::string alias(nl.substr(ms, me - ms));
                                std::string target(nl.substr(vs, ve - vs));
                                if (!alias.empty() && !target.empty() && alias != target &&
                                    !objc_value_types.contains(alias) && !proxy_map.contains(alias) &&
                                    std::isupper(static_cast<unsigned char>(alias[0])) &&
                                    std::isupper(static_cast<unsigned char>(target[0]))) {
                                    opts.objc_type_aliases.emplace_back(std::move(alias), std::move(target));
                                }
                            }
                        }
                        continue;
                    }
                    if (nl.starts_with("typedef ") && !nl.contains('(') && !nl.contains('{')) {
                        auto semi = nl.rfind(';');
                        if (semi != std::string_view::npos) {
                            std::size_t ae = semi;
                            while (ae > 8 && nl[ae - 1] == ' ') --ae;
                            std::size_t as = ae;
                            while (as > 8 && is_idc2(static_cast<unsigned char>(nl[as - 1]))) --as;
                            std::size_t bs = 8;
                            while (bs < as && nl[bs] == ' ') ++bs;
                            std::size_t be = bs;
                            while (be < as && is_idc2(static_cast<unsigned char>(nl[be]))) ++be;
                            if (ae > as && be > bs && as > be) {
                                std::string base(nl.substr(bs, be - bs));
                                std::string alias(nl.substr(as, ae - as));
                                if (base != alias && base != "struct" && base != "enum" && base != "union" &&
                                    base != "NS_ENUM" && base != "NS_OPTIONS" && base != "NS_CLOSED_ENUM" &&
                                    !objc_value_types.contains(alias) && !proxy_map.contains(alias) &&
                                    std::isupper(static_cast<unsigned char>(alias[0])) &&
                                    std::isupper(static_cast<unsigned char>(base[0]))) {
                                    opts.objc_type_aliases.emplace_back(std::move(alias), std::move(base));
                                }
                            }
                        }
                        continue;
                    }
                    if (!nl.starts_with("extern ")) continue;
                    std::string_view nl_code = nl;
                    if (auto cm = nl_code.find("//"); cm != std::string_view::npos) nl_code = nl_code.substr(0, cm);
                    auto semi = nl_code.rfind(';');
                    if (semi == std::string_view::npos) continue;
                    std::size_t e2 = semi;
                    while (e2 > 0 && nl_code[e2 - 1] == ' ') --e2;
                    std::size_t s2 = e2;
                    while (s2 > 0 && is_idc2(static_cast<unsigned char>(nl_code[s2 - 1]))) --s2;
                    if (s2 >= e2) continue;
                    std::string nname(nl_code.substr(s2, e2 - s2));
                    if ((nl_code.contains("NSString *") || nl_code.contains("NSString*") || nl_code.contains("NSNotificationName") ||
                         (nl_code.contains("::ftlc_objc::id") && nl_code.contains("const "))) &&
                        !nl_code.contains('(') && seen_nssg.insert(nname).second) {
                        opts.objc_nsstring_globals.push_back(nname);
                    }
                    if (nl.contains("NSNotificationName") ||
                        (!nl.contains('(') && nname.ends_with("Notification") && nname.size() > 12)) {
                        if (seen_notif.insert(nname).second) opts.objc_notification_names.push_back(nname);
                        if (nname.ends_with("Notification") && nname.size() > 12) {
                            std::string stripped = nname.substr(0, nname.size() - 12);
                            if (seen_notif.insert(stripped).second) opts.objc_notification_names.push_back(stripped);
                        }
                    }
                }
            }
        }

        // Also scan all project Obj-C headers for GPB_ENUM / NS_ENUM / NS_OPTIONS so Swift EnumName.caseName resolves cleanly
        {
            std::unordered_map<std::string, swift2ftlc::ObjCEnumDef> enum_map;
            auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
            auto strip_enum_prefix = [](const std::string& ename, const std::string& raw_case) -> std::string {
                std::string s = raw_case;
                if (s.starts_with(ename)) {
                    s = s.substr(ename.size());
                    if (!s.empty() && s[0] == '_') s = s.substr(1);
                } else if (s.starts_with("k" + ename)) {
                    s = s.substr(ename.size() + 1);
                    if (!s.empty() && s[0] == '_') s = s.substr(1);
                }
                if (s.empty()) return raw_case;
                // Lowercase leading uppercase letter UNLESS it's an acronym (e.g. AI, URL, TTY, RGB, HTML)
                if (std::isupper(static_cast<unsigned char>(s[0])) &&
                    (s.size() == 1 || !std::isupper(static_cast<unsigned char>(s[1])))) {
                    s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
                }
                return s;
            };
            // Load Apple SDK enums from sdk_enums.txt (NSUnderlineStyle, NSWindowStyleMask, CGImageAlphaInfo, etc.)
            if (sdk_dir) {
                std::string se_txt;
                if (read_file((std::string(sdk_dir) + "/sdk_enums.txt").c_str(), se_txt)) {
                    enum_map.reserve(2048);
                    std::size_t p = 0;
                    while (p < se_txt.size()) {
                        std::size_t nl = se_txt.find('\n', p);
                        std::string_view ln = (nl == std::string::npos)
                                                  ? std::string_view(se_txt.data() + p, se_txt.size() - p)
                                                  : std::string_view(se_txt.data() + p, nl - p);
                        if (!ln.empty() && ln.back() == '\r') ln.remove_suffix(1);
                        auto tab = ln.find('\t');
                        if (tab != std::string_view::npos) {
                            std::string ename(ln.substr(0, tab));
                            std::string raw_c(ln.substr(tab + 1));
                            auto& ed = enum_map[ename];
                            if (ed.name.empty()) ed.name = ename;
                            ed.cases.emplace_back(strip_enum_prefix(ename, raw_c), std::move(raw_c));
                        }
                        if (nl == std::string::npos) break;
                        p = nl + 1;
                    }
                }
            }
            std::vector<std::vector<swift2ftlc::ObjCEnumDef>> hdr_enums(all_header_paths.size());
            auto scan_enum_hdr = [&](std::size_t hi) {
                const std::string& hpath = all_header_paths[hi];
                if (hpath.ends_with("-Swift.h")) return;
                const std::string* hsrc_p = nullptr;
                if (auto cit = hdr_content_cache.find(hpath); cit != hdr_content_cache.end()) hsrc_p = &cit->second;
                if (!hsrc_p) return;
                const std::string& hsrc = *hsrc_p;
                const bool is_proto_hdr = hpath.ends_with(".pbobjc.h");
                auto& out_vec = hdr_enums[hi];
                auto get_local_ed = [&](const std::string& en) -> swift2ftlc::ObjCEnumDef& {
                    for (auto& e : out_vec) if (e.name == en) return e;
                    out_vec.push_back({});
                    out_vec.back().name = en;
                    return out_vec.back();
                };
                if (hsrc.contains("NS_EXTENSIBLE_STRING_ENUM") || hsrc.contains("NS_TYPED_EXTENSIBLE_ENUM") || hsrc.contains("NS_TYPED_ENUM")) {
                    std::unordered_set<std::string> str_enums;
                    std::size_t q = 0;
                    while (q < hsrc.size()) {
                        std::size_t nl = hsrc.find('\n', q);
                        std::string_view line = (nl == std::string::npos) ? std::string_view(hsrc).substr(q) : std::string_view(hsrc).substr(q, nl - q);
                        q = (nl == std::string::npos) ? hsrc.size() : nl + 1;
                        if (line.contains("typedef") && (line.contains("NS_EXTENSIBLE_STRING_ENUM") || line.contains("NS_TYPED_EXTENSIBLE_ENUM") || line.contains("NS_TYPED_ENUM"))) {
                            std::size_t kwpos = line.find("NS_EXTENSIBLE_STRING_ENUM");
                            if (kwpos == std::string_view::npos) kwpos = line.find("NS_TYPED_EXTENSIBLE_ENUM");
                            if (kwpos == std::string_view::npos) kwpos = line.find("NS_TYPED_ENUM");
                            std::size_t ce = kwpos;
                            while (ce > 0 && std::isspace(static_cast<unsigned char>(line[ce - 1]))) --ce;
                            std::size_t cs = ce;
                            while (cs > 0 && (std::isalnum(static_cast<unsigned char>(line[cs - 1])) || line[cs - 1] == '_')) --cs;
                            if (cs < ce) {
                                std::string en(line.substr(cs, ce - cs));
                                str_enums.insert(en);
                                (void)get_local_ed(en);
                            }
                        } else if (!str_enums.empty() && line.contains("extern ")) {
                            for (const auto& en : str_enums) {
                                auto ep = line.find(en);
                                if (ep == std::string_view::npos) continue;
                                std::size_t p2 = ep + en.size();
                                if (p2 < line.size() && (std::isalnum(static_cast<unsigned char>(line[p2])) || line[p2] == '_')) continue;
                                while (p2 < line.size() && (std::isspace(static_cast<unsigned char>(line[p2])) || line[p2] == '*')) ++p2;
                                if (line.substr(p2).starts_with("const ")) {
                                    p2 += 6;
                                    while (p2 < line.size() && std::isspace(static_cast<unsigned char>(line[p2]))) ++p2;
                                }
                                std::size_t cs = p2;
                                while (p2 < line.size() && (std::isalnum(static_cast<unsigned char>(line[p2])) || line[p2] == '_')) ++p2;
                                if (p2 > cs) {
                                    std::string cname(line.substr(cs, p2 - cs));
                                    std::string pfx = en;
                                    if (pfx.ends_with("Key") && pfx.size() > 3) pfx = pfx.substr(0, pfx.size() - 3);
                                    std::string sw_c = cname;
                                    if (cname.starts_with(en) && cname.size() > en.size()) sw_c = cname.substr(en.size());
                                    else if (cname.starts_with(pfx) && cname.size() > pfx.size()) sw_c = cname.substr(pfx.size());
                                    if (!sw_c.empty()) {
                                        sw_c[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(sw_c[0])));
                                        get_local_ed(en).cases.emplace_back(std::move(sw_c), std::move(cname));
                                    }
                                }
                            }
                        }
                    }
                }
                if (!hsrc.contains("GPB_ENUM(") && !hsrc.contains("NS_ENUM(") && !hsrc.contains("NS_OPTIONS(")) return;
                for (const char* kw : {"GPB_ENUM(", "NS_ENUM(", "NS_OPTIONS("}) {
                    const std::size_t kwlen = std::strlen(kw);
                    const bool is_gpb = (kw[0] == 'G');
                    std::size_t q = 0;
                    while ((q = hsrc.find(kw, q)) != std::string::npos) {
                        q += kwlen;
                        std::size_t rp = hsrc.find(')', q);
                        if (rp == std::string::npos || rp - q > 120) continue;
                        std::string inside = hsrc.substr(q, rp - q);
                        std::string ename;
                        if (is_gpb) {
                            ename = inside;
                        } else {
                            auto cm = inside.find(',');
                            if (cm == std::string::npos) { q = rp + 1; continue; }
                            ename = inside.substr(cm + 1);
                            if (auto cm2 = ename.find(','); cm2 != std::string::npos) ename = ename.substr(0, cm2);
                        }
                        while (!ename.empty() && std::isspace(static_cast<unsigned char>(ename.front()))) ename.erase(ename.begin());
                        while (!ename.empty() && std::isspace(static_cast<unsigned char>(ename.back()))) ename.pop_back();
                        if (ename.empty() || !std::isalpha(static_cast<unsigned char>(ename[0]))) { q = rp + 1; continue; }
                        std::size_t lb = hsrc.find('{', rp + 1);
                        std::size_t sc = hsrc.find(';', rp + 1);
                        if (lb == std::string::npos || (sc != std::string::npos && sc < lb)) { q = rp + 1; continue; }
                        int depth = 1;
                        std::size_t p = lb + 1;
                        while (p < hsrc.size() && depth > 0) {
                            if (hsrc[p] == '{') ++depth;
                            else if (hsrc[p] == '}') --depth;
                            ++p;
                        }
                        if (depth != 0) { q = rp + 1; continue; }
                        std::string_view body(hsrc.data() + lb + 1, (p - 1) - lb - 1);
                        auto& ed = get_local_ed(ename);
                        if ((is_gpb || is_proto_hdr) && !bridging_txt.contains(ename)) ed.is_gpb_enum = true;
                        std::size_t cur = 0;
                        long long next_v = 0;
                        while (cur < body.size()) {
                            while (cur < body.size()) {
                                if (std::isspace(static_cast<unsigned char>(body[cur])) || body[cur] == ',') { ++cur; continue; }
                                if (cur + 1 < body.size() && body[cur] == '/' && body[cur + 1] == '/') {
                                    while (cur < body.size() && body[cur] != '\n') ++cur;
                                    continue;
                                }
                                if (cur + 1 < body.size() && body[cur] == '/' && body[cur + 1] == '*') {
                                    cur += 2;
                                    while (cur + 1 < body.size() && !(body[cur] == '*' && body[cur + 1] == '/')) ++cur;
                                    if (cur + 1 < body.size()) cur += 2;
                                    continue;
                                }
                                break;
                            }
                            if (cur >= body.size()) break;
                            std::size_t comma = cur;
                            int pd = 0;
                            while (comma < body.size() && !(body[comma] == ',' && pd == 0)) {
                                if (body[comma] == '(') ++pd;
                                else if (body[comma] == ')') --pd;
                                ++comma;
                            }
                            std::string_view item = body.substr(cur, comma - cur);
                            cur = (comma < body.size()) ? comma + 1 : body.size();
                            std::size_t ie = 0;
                            while (ie < item.size() && is_idc(static_cast<unsigned char>(item[ie]))) ++ie;
                            if (ie == 0) continue;
                            std::string raw_c(item.substr(0, ie));
                            std::string sw_c = strip_enum_prefix(ename, raw_c);
                            std::string val_s;
                            if (ed.is_gpb_enum) {
                                auto eq = item.find('=', ie);
                                if (eq != std::string_view::npos) {
                                    std::string vs(item.substr(eq + 1));
                                    while (!vs.empty() && std::isspace(static_cast<unsigned char>(vs.front()))) vs.erase(vs.begin());
                                    if (auto cm_p = vs.find("//"); cm_p != std::string::npos) vs.resize(cm_p);
                                    while (!vs.empty() && std::isspace(static_cast<unsigned char>(vs.back()))) vs.pop_back();
                                    char* ep = nullptr;
                                    long long parsed = std::strtoll(vs.c_str(), &ep, 0);
                                    if (ep && *ep == '\0' && !vs.empty()) {
                                        next_v = parsed + 1;
                                        val_s = std::to_string(parsed);
                                    } else {
                                        val_s = std::to_string(next_v++);
                                    }
                                } else {
                                    val_s = std::to_string(next_v++);
                                }
                            } else {
                                val_s = raw_c;
                            }
                            ed.cases.emplace_back(std::move(sw_c), std::move(val_s));
                        }
                        q = p;
                    }
                }
            };
            if (all_header_paths.size() < 64) {
                for (std::size_t hi = 0; hi < all_header_paths.size(); ++hi) scan_enum_hdr(hi);
            } else {
                std::atomic<std::size_t> enext{0};
                const unsigned ent = std::min<unsigned>(hw_threads, static_cast<unsigned>(all_header_paths.size()));
                std::vector<std::thread> epool;
                epool.reserve(ent);
                for (unsigned t = 0; t < ent; ++t) {
                    epool.emplace_back([&]() {
                        while (true) {
                            std::size_t hi = enext.fetch_add(1, std::memory_order_relaxed);
                            if (hi >= all_header_paths.size()) break;
                            scan_enum_hdr(hi);
                        }
                    });
                }
                for (auto& th : epool) th.join();
            }
            for (auto& slot : hdr_enums) {
                for (auto& src_ed : slot) {
                    auto& dst = enum_map[src_ed.name];
                    if (dst.name.empty()) dst.name = src_ed.name;
                    if (src_ed.is_gpb_enum) dst.is_gpb_enum = true;
                    for (auto& c : src_ed.cases) dst.cases.push_back(std::move(c));
                }
            }
            opts.objc_enums.reserve(enum_map.size());
            for (auto& [_, ed] : enum_map) {
                if (ed.cases.empty()) continue;
                // Also apply Apple Clang Importer longest-common-prefix stripping (e.g. `PSMTab_LeftTab` -> `leftTab`)
                if (!ed.is_gpb_enum && ed.cases.size() >= 2) {
                    std::string lcp = ed.cases[0].second;
                    for (std::size_t ci = 1; ci < ed.cases.size(); ++ci) {
                        const std::string& raw = ed.cases[ci].second;
                        std::size_t k = 0;
                        while (k < lcp.size() && k < raw.size() && lcp[k] == raw[k]) ++k;
                        lcp.resize(k);
                    }
                    // Trim LCP back to word/underscore boundary
                    while (!lcp.empty() && lcp.back() != '_' &&
                           !(lcp.size() >= 2 && std::islower(static_cast<unsigned char>(lcp.back())))) {
                        lcp.pop_back();
                    }
                    if (lcp.size() >= 3) {
                        std::vector<std::pair<std::string, std::string>> extra;
                        for (const auto& [sw_c, raw_c] : ed.cases) {
                            if (raw_c.size() > lcp.size() && raw_c.starts_with(lcp)) {
                                std::string s = raw_c.substr(lcp.size());
                                if (!s.empty() && s[0] == '_') s.erase(s.begin());
                                if (!s.empty() && std::isalpha(static_cast<unsigned char>(s[0]))) {
                                    if (std::isupper(static_cast<unsigned char>(s[0])) &&
                                        (s.size() == 1 || !std::isupper(static_cast<unsigned char>(s[1])))) {
                                        s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
                                    }
                                    if (s != sw_c) extra.emplace_back(std::move(s), raw_c);
                                }
                            }
                        }
                        for (auto& ex : extra) ed.cases.push_back(std::move(ex));
                    }
                }
                // Always add stripped-prefix aliases for `k...` and shared-word-prefix C enum constants
                // (even for 1-case C enums, e.g. `kLeafLayoutNode` -> `leafLayoutNode`)
                // Also apply SE-0005 leading-acronym lowercasing (`URLRegex` -> `urlRegex`).
                if (!ed.is_gpb_enum) {
                    auto lc_acro = [](std::string s) -> std::string {
                        std::size_t run = 0;
                        while (run < s.size() && std::isupper(static_cast<unsigned char>(s[run]))) ++run;
                        if (run >= 2) {
                            std::size_t end = (run < s.size() && std::islower(static_cast<unsigned char>(s[run]))) ? (run - 1) : run;
                            for (std::size_t k = 0; k < end; ++k) s[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[k])));
                            return s;
                        }
                        if (!s.empty() && std::isupper(static_cast<unsigned char>(s[0]))) {
                            s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
                        }
                        return s;
                    };
                    std::vector<std::pair<std::string, std::string>> extra;
                    for (const auto& [sw_c, raw_c] : ed.cases) {
                        std::string al = lc_acro(sw_c);
                        if (!al.empty() && al != sw_c) extra.emplace_back(std::move(al), raw_c);
                        if (raw_c.size() >= 2 && raw_c[0] == 'k' && std::isupper(static_cast<unsigned char>(raw_c[1]))) {
                            std::string s = lc_acro(raw_c.substr(1));
                            if (s != sw_c) extra.emplace_back(std::move(s), raw_c);
                        }
                        std::size_t cp = 0;
                        while (cp < ed.name.size() && cp < raw_c.size() && ed.name[cp] == raw_c[cp]) ++cp;
                        if (cp >= 2 && cp < raw_c.size() && std::isupper(static_cast<unsigned char>(raw_c[cp]))) {
                            std::string s = lc_acro(raw_c.substr(cp));
                            if (!s.empty() && s != sw_c) extra.emplace_back(std::move(s), raw_c);
                        }
                    }
                    for (auto& ex : extra) ed.cases.push_back(std::move(ex));
                }
                opts.objc_enums.push_back(std::move(ed));
            }
            std::sort(opts.objc_enums.begin(), opts.objc_enums.end(),
                      [](const auto& a, const auto& b) { return a.name < b.name; });

            // Collect global C++ integer enum constants and active object-like macros actually declared in
            // Cocoa.hpp + AppleSDK_c_types.hpp + bridging_c_decls.hpp so Swift leading-dot `.ENUM_CASE`
            // comparisons and conversions resolve to declared C++ global enumerators with zero false symbols.
            struct HarvestOut {
                std::vector<std::string> syms;
                std::vector<std::pair<bool, std::string>> macro_ops;
            };
            auto harvest_c_int_enums = [&](std::string_view htxt, HarvestOut& hout) {
                if (htxt.empty()) return;
                const bool may_have_enums = htxt.contains("enum") || htxt.contains("_ENUM") || htxt.contains("_OPTIONS");
                std::string clean;
                if (may_have_enums) clean.reserve(htxt.size());
                std::string line_buf;
                std::string sline;
                int dead_pp = 0;
                bool in_block_comment = false;
                std::size_t pos = 0;
                while (pos < htxt.size()) {
                    std::size_t nl = htxt.find('\n', pos);
                    std::string_view raw_ln = (nl == std::string_view::npos) ? htxt.substr(pos) : htxt.substr(pos, nl - pos);
                    pos = (nl == std::string_view::npos) ? htxt.size() : (nl + 1);
                    while (!raw_ln.empty() && raw_ln.back() == '\r') raw_ln.remove_suffix(1);
                    std::string_view line_sv = raw_ln;
                    if (!raw_ln.empty() && raw_ln.back() == '\\' && pos < htxt.size()) {
                        line_buf.assign(raw_ln.data(), raw_ln.size());
                        while (!line_buf.empty() && line_buf.back() == '\\' && pos < htxt.size()) {
                            line_buf.pop_back();
                            std::size_t nl2 = htxt.find('\n', pos);
                            std::string_view cont = (nl2 == std::string_view::npos) ? htxt.substr(pos) : htxt.substr(pos, nl2 - pos);
                            pos = (nl2 == std::string_view::npos) ? htxt.size() : (nl2 + 1);
                            while (!cont.empty() && cont.back() == '\r') cont.remove_suffix(1);
                            line_buf.push_back(' ');
                            line_buf.append(cont.data(), cont.size());
                        }
                        line_sv = line_buf;
                    }
                    std::string_view sv_clean = line_sv;
                    bool needs_strip = in_block_comment;
                    if (!needs_strip) {
                        for (std::size_t i = 0; i < line_sv.size(); ++i) {
                            const char c = line_sv[i];
                            if (c == '"' || c == '\'' || (c == '/' && i + 1 < line_sv.size() && (line_sv[i + 1] == '/' || line_sv[i + 1] == '*'))) {
                                needs_strip = true;
                                break;
                            }
                        }
                    }
                    if (needs_strip) {
                        sline.clear();
                        for (std::size_t i = 0; i < line_sv.size(); ++i) {
                            if (in_block_comment) {
                                if (i + 1 < line_sv.size() && line_sv[i] == '*' && line_sv[i + 1] == '/') {
                                    in_block_comment = false;
                                    ++i;
                                }
                                sline.push_back(' ');
                                continue;
                            }
                            if (i + 1 < line_sv.size() && line_sv[i] == '/' && line_sv[i + 1] == '/') break;
                            if (i + 1 < line_sv.size() && line_sv[i] == '/' && line_sv[i + 1] == '*') {
                                in_block_comment = true;
                                ++i;
                                sline.push_back(' ');
                                continue;
                            }
                            if (line_sv[i] == '"' || line_sv[i] == '\'') {
                                const char q = line_sv[i];
                                sline.push_back(' ');
                                ++i;
                                while (i < line_sv.size() && line_sv[i] != q) {
                                    if (line_sv[i] == '\\' && i + 1 < line_sv.size()) ++i;
                                    ++i;
                                }
                                continue;
                            }
                            sline.push_back(line_sv[i]);
                        }
                        sv_clean = sline;
                    }
                    std::size_t ls = 0;
                    while (ls < sv_clean.size() && std::isspace(static_cast<unsigned char>(sv_clean[ls]))) ++ls;
                    std::string_view tv = sv_clean.substr(ls);
                    if (!tv.empty() && tv[0] == '#') {
                        std::size_t ks = 1;
                        while (ks < tv.size() && std::isspace(static_cast<unsigned char>(tv[ks]))) ++ks;
                        std::string_view directive = tv.substr(ks);
                        if (dead_pp > 0) {
                            if (directive.starts_with("if")) ++dead_pp;
                            else if (directive.starts_with("else") && dead_pp == 1) dead_pp = 0;
                            else if (directive.starts_with("endif")) --dead_pp;
                            continue;
                        }
                        if (directive.starts_with("if 0") || directive.starts_with("if !1") ||
                            directive.starts_with("if ! 1") || directive.starts_with("if __BIG_ENDIAN__")) {
                            dead_pp = 1;
                            continue;
                        }
                        if (directive.starts_with("define ")) {
                            std::size_t ms = 7;
                            while (ms < directive.size() && std::isspace(static_cast<unsigned char>(directive[ms]))) ++ms;
                            std::size_t me = ms;
                            while (me < directive.size() && is_idc(static_cast<unsigned char>(directive[me]))) ++me;
                            if (me > ms && (me >= directive.size() || directive[me] != '(')) {
                                hout.macro_ops.emplace_back(true, std::string(directive.substr(ms, me - ms)));
                            }
                        } else if (directive.starts_with("undef ")) {
                            std::size_t ms = 6;
                            while (ms < directive.size() && std::isspace(static_cast<unsigned char>(directive[ms]))) ++ms;
                            std::size_t me = ms;
                            while (me < directive.size() && is_idc(static_cast<unsigned char>(directive[me]))) ++me;
                            if (me > ms) hout.macro_ops.emplace_back(false, std::string(directive.substr(ms, me - ms)));
                        }
                        continue;
                    }
                    if (dead_pp > 0) continue;
                    if ((tv.starts_with("inline constexpr ") || tv.starts_with("static constexpr ") || tv.starts_with("constexpr ")) &&
                        tv.contains('=') && tv.contains(';') && !tv.contains('*') && !tv.contains("NSString") &&
                        !tv.contains("::ftlc_objc::id") && !tv.contains("double") && !tv.contains("float") &&
                        !tv.contains("CGFloat") && !tv.contains("CGRect") && !tv.contains("CGSize") &&
                        !tv.contains("CGPoint") && !tv.contains("CGAffineTransform") && !tv.contains("CATransform3D") &&
                        !tv.contains("char")) {
                        auto eq = tv.find('=');
                        std::size_t ne = eq;
                        while (ne > 0 && std::isspace(static_cast<unsigned char>(tv[ne - 1]))) --ne;
                        std::size_t ns = ne;
                        while (ns > 0 && is_idc(static_cast<unsigned char>(tv[ns - 1]))) --ns;
                        if (ne > ns && std::isalpha(static_cast<unsigned char>(tv[ns]))) {
                            hout.syms.emplace_back(tv.substr(ns, ne - ns));
                        }
                    }
                    if (may_have_enums) {
                        clean.append(sv_clean.data(), sv_clean.size());
                        clean.push_back('\n');
                    }
                }
                if (!may_have_enums) return;
                int bdepth = 0;
                std::size_t i = 0;
                while (i < clean.size()) {
                    const char ch = clean[i];
                    if (ch == '{') { ++bdepth; ++i; continue; }
                    if (ch == '}') { if (bdepth > 0) --bdepth; ++i; continue; }
                    if (bdepth == 0 && (std::isalpha(static_cast<unsigned char>(ch)) || ch == '_')) {
                        std::size_t ts = i;
                        while (i < clean.size() && is_idc(static_cast<unsigned char>(clean[i]))) ++i;
                        std::string_view tok(clean.data() + ts, i - ts);
                        const bool is_macro_enum = (tok == "NS_ENUM" || tok == "NS_OPTIONS" || tok == "NS_CLOSED_ENUM" ||
                                                    tok == "CF_ENUM" || tok == "CF_OPTIONS");
                        if (tok == "enum" || is_macro_enum) {
                            std::size_t k = i;
                            while (k < clean.size() && std::isspace(static_cast<unsigned char>(clean[k]))) ++k;
                            if (is_macro_enum) {
                                if (k >= clean.size() || clean[k] != '(') continue;
                                int pd = 1;
                                ++k;
                                while (k < clean.size() && pd > 0) {
                                    if (clean[k] == '(') ++pd;
                                    else if (clean[k] == ')') --pd;
                                    ++k;
                                }
                            } else if (k < clean.size() && (std::isalpha(static_cast<unsigned char>(clean[k])) || clean[k] == '_')) {
                                std::size_t w0 = k;
                                while (k < clean.size() && is_idc(static_cast<unsigned char>(clean[k]))) ++k;
                                std::string_view nxt(clean.data() + w0, k - w0);
                                if (nxt == "class" || nxt == "struct") continue;
                            }
                            while (k < clean.size() && clean[k] != '{' && clean[k] != ';') ++k;
                            if (k < clean.size() && clean[k] == '{') {
                                int edepth = 1;
                                std::size_t eb = k + 1;
                                std::size_t p = eb;
                                while (p < clean.size() && edepth > 0) {
                                    if (clean[p] == '{') ++edepth;
                                    else if (clean[p] == '}') --edepth;
                                    ++p;
                                }
                                if (edepth == 0) {
                                    std::string_view body(clean.data() + eb, (p - 1) - eb);
                                    std::size_t cur = 0;
                                    while (cur < body.size()) {
                                        while (cur < body.size() && (std::isspace(static_cast<unsigned char>(body[cur])) || body[cur] == ',')) ++cur;
                                        if (cur >= body.size()) break;
                                        std::size_t comma = cur;
                                        int pd = 0;
                                        while (comma < body.size() && !(body[comma] == ',' && pd == 0)) {
                                            if (body[comma] == '(') ++pd;
                                            else if (body[comma] == ')') --pd;
                                            ++comma;
                                        }
                                        std::string_view item = body.substr(cur, comma - cur);
                                        cur = (comma < body.size()) ? (comma + 1) : body.size();
                                        std::size_t ie = 0;
                                        while (ie < item.size() && is_idc(static_cast<unsigned char>(item[ie]))) ++ie;
                                        if (ie > 0 && (std::isalpha(static_cast<unsigned char>(item[0])) || item[0] == '_')) {
                                            hout.syms.emplace_back(item.substr(0, ie));
                                        }
                                    }
                                    i = p;
                                    continue;
                                }
                            }
                        }
                        continue;
                    }
                    ++i;
                }
            };
            {
                HarvestOut houts[3];
                std::thread t0([&]() {
                    std::string cocoa_txt;
                    std::filesystem::path exe_root = std::filesystem::path(argv[0]).parent_path().parent_path();
                    std::filesystem::path cocoa_p = exe_root / "include" / "fw" / "Cocoa.hpp";
                    if (!std::filesystem::exists(cocoa_p)) cocoa_p = std::filesystem::path("include/fw/Cocoa.hpp");
                    if (std::filesystem::exists(cocoa_p)) read_file(cocoa_p.string().c_str(), cocoa_txt);
                    harvest_c_int_enums(cocoa_txt, houts[0]);
                });
                std::thread t1([&]() {
                    if (sdk_dir && sdk_dir[0]) {
                        std::string sdk_ct_txt;
                        if (read_file((std::string(sdk_dir) + "/AppleSDK_c_types.hpp").c_str(), sdk_ct_txt)) {
                            harvest_c_int_enums(sdk_ct_txt, houts[1]);
                        }
                    }
                });
                harvest_c_int_enums(bridging_txt, houts[2]);
                t0.join();
                t1.join();
                std::unordered_set<std::string> c_int_syms;
                std::unordered_set<std::string> c_macros;
                c_int_syms.reserve(houts[0].syms.size() + houts[1].syms.size() + houts[2].syms.size() + 64);
                c_macros.reserve(houts[0].macro_ops.size() + houts[1].macro_ops.size() + houts[2].macro_ops.size() + 64);
                for (int k = 0; k < 3; ++k) {
                    for (auto& s : houts[k].syms) c_int_syms.insert(std::move(s));
                    for (auto& [is_def, m] : houts[k].macro_ops) {
                        if (is_def) c_macros.insert(std::move(m));
                        else c_macros.erase(m);
                    }
                }
                opts.c_global_int_enums.assign(c_int_syms.begin(), c_int_syms.end());
                std::sort(opts.c_global_int_enums.begin(), opts.c_global_int_enums.end());
                opts.c_defined_macros.assign(c_macros.begin(), c_macros.end());
                std::sort(opts.c_defined_macros.begin(), opts.c_defined_macros.end());
            }
        }

        if (std::getenv("STLC_SW_TIME")) std::fprintf(stderr, "[sw_t] objc_hdr+sdk_scrape: %.3fs\n", _sw_s());
        // Disambiguate colliding `private`/`fileprivate` top-level types per-file before lowering
        // so separate files defining e.g. `private final class ReorderGestureRecognizer` or `ComponentState`
        // do not merge into one C++ struct.
        {
            using swift2ftlc::Decl;
            using swift2ftlc::Expr;
            using swift2ftlc::Stmt;
            using swift2ftlc::TypeRef;
            auto is_top_nominal = [](Decl::Kind k) {
                return k == Decl::Kind::Struct || k == Decl::Kind::Class ||
                       k == Decl::Kind::Actor || k == Decl::Kind::Enum ||
                       k == Decl::Kind::Protocol;
            };
            auto is_priv_decl = [](const Decl* d) {
                for (const auto& m : d->modifiers) {
                    if (m == "private" || m == "fileprivate") return true;
                }
                return false;
            };
            auto is_pub_decl = [](const Decl* d) {
                for (const auto& m : d->modifiers) {
                    if (m == "public" || m == "open") return true;
                }
                return false;
            };
            auto mod_of = [](const std::string& p) -> std::string {
                if (auto sp = p.find("/Sources/"); sp != std::string::npos) return p.substr(0, sp);
                return "";
            };
            auto fn_arity = [](const Decl* d) -> std::pair<std::size_t, std::size_t> {
                std::size_t lo = d->params.size();
                while (lo > 0 && d->params[lo - 1].default_val) --lo;
                return {lo, d->params.size()};
            };
            std::unordered_map<std::string, std::unordered_set<std::size_t>> type_files;
            std::unordered_map<std::string, std::unordered_set<std::string>> type_mods;
            std::unordered_map<std::string, std::unordered_set<std::size_t>> var_files;
            struct FnOcc { std::size_t fi; std::size_t lo; std::size_t hi; };
            std::unordered_map<std::string, std::vector<FnOcc>> func_occs;
            std::unordered_map<std::string, std::size_t> mod_ids;
            std::vector<std::string> file_mods(parsed_files.size());
            std::unordered_map<std::string, std::unordered_map<std::string, std::string>> mod_ren;
            for (std::size_t fi = 0; fi < parsed_files.size(); ++fi) {
                file_mods[fi] = mod_of(parsed_files[fi].path);
                if (!file_mods[fi].empty() && !mod_ids.contains(file_mods[fi])) {
                    mod_ids[file_mods[fi]] = mod_ids.size() + 1;
                }
                auto scan = [&](const Decl* d, auto& self) -> void {
                    if (!d) return;
                    if (d->kind == Decl::Kind::IfConfig) {
                        for (const auto& br : d->if_config_branches)
                            for (const auto& sub : br.decls) self(sub.get(), self);
                        return;
                    }
                    if (is_top_nominal(d->kind) && !d->name.empty()) {
                        type_files[d->name].insert(fi);
                        if (!file_mods[fi].empty()) type_mods[d->name].insert(file_mods[fi]);
                    }
                    if (d->kind == Decl::Kind::Func && !d->name.empty() && std::isalpha(static_cast<unsigned char>(d->name[0]))) {
                        auto [lo, hi] = fn_arity(d);
                        func_occs[d->name].push_back({fi, lo, hi});
                    }
                    if (d->kind == Decl::Kind::Var) {
                        for (const auto& b : d->bindings) {
                            if (!b.name.empty() && b.name != "_") var_files[b.name].insert(fi);
                        }
                    }
                };
                for (const auto& d : parsed_files[fi].decls) scan(d.get(), scan);
            }
            for (std::size_t fi = 0; fi < parsed_files.size(); ++fi) {
                const std::string& fm = file_mods[fi];
                if (fm.empty()) continue;
                auto find_int = [&](const Decl* d, auto& self) -> void {
                    if (!d) return;
                    if (d->kind == Decl::Kind::IfConfig) {
                        for (const auto& br : d->if_config_branches)
                            for (const auto& sub : br.decls) self(sub.get(), self);
                        return;
                    }
                    if (is_top_nominal(d->kind) && !d->name.empty() && !is_priv_decl(d) && !is_pub_decl(d) &&
                        type_mods[d->name].size() >= 2) {
                        mod_ren[fm][d->name] = "M" + std::to_string(mod_ids[fm]) + "_" + d->name;
                    }
                };
                for (const auto& d : parsed_files[fi].decls) find_int(d.get(), find_int);
            }
            for (std::size_t fi = 0; fi < parsed_files.size(); ++fi) {
                std::unordered_map<std::string, std::string> ren;
                if (auto mit = mod_ren.find(file_mods[fi]); mit != mod_ren.end()) {
                    ren = mit->second;
                }
                auto find_priv = [&](const Decl* d, auto& self) -> void {
                    if (!d) return;
                    if (d->kind == Decl::Kind::IfConfig) {
                        for (const auto& br : d->if_config_branches)
                            for (const auto& sub : br.decls) self(sub.get(), self);
                        return;
                    }
                    if (is_top_nominal(d->kind) && !d->name.empty() && is_priv_decl(d) &&
                        type_files[d->name].size() >= 2) {
                        ren[d->name] = "Z" + std::to_string(fi) + "_" + d->name;
                    }
                    if (d->kind == Decl::Kind::Func && !d->name.empty() && is_priv_decl(d) &&
                        d->generic_params.empty() && std::isalpha(static_cast<unsigned char>(d->name[0]))) {
                        auto [lo, hi] = fn_arity(d);
                        bool other_overlap = false;
                        int same_file_cnt = 0;
                        for (const auto& o : func_occs[d->name]) {
                            if (o.fi == fi) ++same_file_cnt;
                            else if (lo <= o.hi && o.lo <= hi) other_overlap = true;
                        }
                        if (other_overlap && same_file_cnt == 1) {
                            ren[d->name] = "Z" + std::to_string(fi) + "_" + d->name;
                        }
                    }
                    if (d->kind == Decl::Kind::Var && is_priv_decl(d)) {
                        for (const auto& b : d->bindings) {
                            if (!b.name.empty() && b.name != "_" && var_files[b.name].size() >= 2) {
                                ren[b.name] = "Z" + std::to_string(fi) + "_" + b.name;
                            }
                        }
                    }
                };
                for (const auto& d : parsed_files[fi].decls) find_priv(d.get(), find_priv);
                if (ren.empty()) continue;
                auto rw_name = [&](std::string& s) {
                    if (auto it = ren.find(s); it != ren.end()) { s = it->second; return; }
                    if (auto dot = s.find('.'); dot != std::string::npos) {
                        if (auto it = ren.find(s.substr(0, dot)); it != ren.end()) {
                            s = it->second + s.substr(dot);
                        }
                    }
                };
                auto rw_type = [&](TypeRef* t, auto& self) -> void {
                    if (!t) return;
                    if (t->kind == TypeRef::Kind::Named) rw_name(t->name);
                    self(t->inner.get(), self);
                    self(t->value_type.get(), self);
                    for (auto& a : t->args) self(a.get(), self);
                };
                std::function<void(Stmt*)> rw_stmt;
                std::function<void(Decl*, bool)> rw_decl;
                std::unordered_set<std::string> shadowed_vars;
                auto rw_expr = [&](Expr* e, auto& self) -> void {
                    if (!e) return;
                    if (e->kind == Expr::Kind::Ident) {
                        if (!shadowed_vars.contains(e->text)) {
                            if (auto it = ren.find(e->text); it != ren.end()) e->text = it->second;
                        }
                    }
                    for (auto& sp : e->string_parts) self(sp.expr.get(), self);
                    for (auto& el : e->elements) self(el.get(), self);
                    for (auto& kv : e->dict_entries) { self(kv.first.get(), self); self(kv.second.get(), self); }
                    for (auto& a : e->args) self(a.value.get(), self);
                    self(e->lhs.get(), self);
                    self(e->rhs.get(), self);
                    self(e->third.get(), self);
                    rw_type(e->type_ref.get(), rw_type);
                    for (auto& ta : e->type_args) rw_type(ta.get(), rw_type);
                    for (auto& cp : e->closure_params) rw_type(cp.type.get(), rw_type);
                    for (auto& cc : e->closure_captures) self(cc.second.get(), self);
                    {
                        auto saved_sh_cl = shadowed_vars;
                        for (auto& cp : e->closure_params) if (!cp.name.empty()) shadowed_vars.insert(cp.name);
                        for (auto& st : e->closure_stmts) rw_stmt(st.get());
                        shadowed_vars = std::move(saved_sh_cl);
                    }
                    auto saved_sh_e = shadowed_vars;
                    for (auto& c : e->conditions) {
                        rw_type(c.binding_type.get(), rw_type);
                        self(c.expr.get(), self);
                        if (!c.binding_name.empty()) shadowed_vars.insert(c.binding_name);
                    }
                    for (auto& st : e->then_stmts) rw_stmt(st.get());
                    shadowed_vars = std::move(saved_sh_e);
                    for (auto& st : e->else_stmts) rw_stmt(st.get());
                    self(e->else_if.get(), self);
                    for (auto& sc : e->switch_cases) {
                        for (auto& p : sc.patterns) self(p.get(), self);
                        self(sc.where_expr.get(), self);
                        for (auto& st : sc.stmts) rw_stmt(st.get());
                    }
                };
                rw_stmt = [&](Stmt* s) {
                    if (!s) return;
                    if (s->kind == Stmt::Kind::Guard) {
                        for (auto& c : s->conditions) {
                            rw_type(c.binding_type.get(), rw_type);
                            rw_expr(c.expr.get(), rw_expr);
                        }
                        for (auto& st : s->else_stmts) rw_stmt(st.get());
                        for (auto& c : s->conditions) {
                            if (!c.binding_name.empty()) shadowed_vars.insert(c.binding_name);
                        }
                        return;
                    }
                    if (s->kind == Stmt::Kind::If || s->kind == Stmt::Kind::While) {
                        auto saved_sh = shadowed_vars;
                        for (auto& c : s->conditions) {
                            rw_type(c.binding_type.get(), rw_type);
                            rw_expr(c.expr.get(), rw_expr);
                            if (!c.binding_name.empty()) shadowed_vars.insert(c.binding_name);
                        }
                        for (auto& st : s->stmts) rw_stmt(st.get());
                        shadowed_vars = std::move(saved_sh);
                        for (auto& st : s->else_stmts) rw_stmt(st.get());
                        rw_stmt(s->sub_stmt.get());
                        return;
                    }
                    for (auto& st : s->stmts) rw_stmt(st.get());
                    for (auto& st : s->else_stmts) rw_stmt(st.get());
                    rw_stmt(s->sub_stmt.get());
                    rw_decl(s->decl.get(), false);
                    rw_expr(s->expr.get(), rw_expr);
                    rw_expr(s->pattern_expr.get(), rw_expr);
                    rw_type(s->cast_type.get(), rw_type);
                    rw_expr(s->where_expr.get(), rw_expr);
                    for (auto& c : s->conditions) { rw_type(c.binding_type.get(), rw_type); rw_expr(c.expr.get(), rw_expr); }
                    for (auto& sc : s->cases) {
                        for (auto& p : sc.patterns) rw_expr(p.get(), rw_expr);
                        rw_expr(sc.where_expr.get(), rw_expr);
                        for (auto& st : sc.stmts) rw_stmt(st.get());
                    }
                    for (auto& cc : s->catches) {
                        rw_expr(cc.pattern.get(), rw_expr);
                        rw_expr(cc.where_expr.get(), rw_expr);
                        for (auto& st : cc.body) rw_stmt(st.get());
                    }
                    for (auto& br : s->if_config_branches) {
                        for (auto& sd : br.decls) rw_decl(sd.get(), false);
                        for (auto& st : br.stmts) rw_stmt(st.get());
                    }
                };
                rw_decl = [&](Decl* d, bool is_top) {
                    if (!d) return;
                    if (is_top && (is_top_nominal(d->kind) || d->kind == Decl::Kind::Extension || d->kind == Decl::Kind::Func)) {
                        rw_name(d->name);
                    }
                    for (auto& gp : d->generic_params) rw_type(gp.constraint.get(), rw_type);
                    for (auto& we : d->where_eq) rw_type(we.second.get(), rw_type);
                    for (auto& inh : d->inheritance) rw_type(inh.get(), rw_type);
                    for (auto& pr : d->params) { rw_type(pr.type.get(), rw_type); rw_expr(pr.default_val.get(), rw_expr); }
                    rw_type(d->ret_type.get(), rw_type);
                    for (auto& m : d->members) rw_decl(m.get(), false);
                    for (auto& st : d->body) rw_stmt(st.get());
                    for (auto& b : d->bindings) {
                        if (is_top && d->kind == Decl::Kind::Var) {
                            if (auto it = ren.find(b.name); it != ren.end()) b.name = it->second;
                        }
                        rw_type(b.type.get(), rw_type);
                        rw_expr(b.init.get(), rw_expr);
                        for (auto& st : b.getter_body) rw_stmt(st.get());
                        for (auto& st : b.setter_body) rw_stmt(st.get());
                    }
                    for (auto& ec : d->enum_cases) {
                        for (auto& pr : ec.associated) { rw_type(pr.type.get(), rw_type); rw_expr(pr.default_val.get(), rw_expr); }
                        rw_expr(ec.raw_value.get(), rw_expr);
                    }
                    for (auto& br : d->if_config_branches) {
                        for (auto& sd : br.decls) rw_decl(sd.get(), is_top);
                        for (auto& st : br.stmts) rw_stmt(st.get());
                    }
                };
                for (auto& d : parsed_files[fi].decls) rw_decl(d.get(), true);
                for (auto& st : parsed_files[fi].top_level_stmts) rw_stmt(st.get());
            }
        }
        std::filesystem::create_directories(emit_units_dir);
        auto units = swift2ftlc::lower_to_cpp23_units(parsed_files, opts);
        if (std::getenv("STLC_SW_TIME")) std::fprintf(stderr, "[sw_t] lower_to_cpp23_units: %.3fs\n", _sw_s());
        const std::string decls_path = std::string(emit_units_dir) + "/swift_decls.hpp";
        std::atomic<bool> decls_ok{true};
        std::thread decls_writer([&]() {
            if (!write_file_if_changed(decls_path.c_str(), units.decls_hpp)) decls_ok.store(false);
        });
        struct JoinGuard { std::thread& t; ~JoinGuard() { if (t.joinable()) t.join(); } } decls_guard{decls_writer};
        auto join_decls = [&]() -> bool {
            if (decls_writer.joinable()) decls_writer.join();
            if (!decls_ok.load()) {
                std::fprintf(stderr, "swift2ftlc: cannot write %s\n", decls_path.c_str());
                return false;
            }
            return true;
        };
        std::unordered_set<std::string> keep_names;
        if (emit_shards > 0 && units.unit_cpps.size() >= 64) {
            if (objc_exports.has_exports && !objc_exports.cpp_registration.empty()) {
                units.unit_cpps.emplace_back("zzzz_swift_objc_exports.cpp", std::move(objc_exports.cpp_registration));
            }
            const int esh = std::max(1, std::min(32, emit_shards));
            std::string extra_inc_pfx;
            for (const auto& h : shard_extra_headers) {
                extra_inc_pfx += "#include \"" + h + "\"\n";
            }
            std::vector<std::pair<std::size_t, std::size_t>> sized;
            sized.reserve(units.unit_cpps.size());
            for (std::size_t i = 0; i < units.unit_cpps.size(); ++i) {
                const std::string& content = units.unit_cpps[i].second;
                std::size_t sz = content.size();
                if (units.unit_cpps[i].first == "zzzz_swift_objc_exports.cpp") {
                    sz /= 5;
                } else {
                    std::size_t tmpl_cnt = 0;
                    for (std::size_t p = 0; (p = content.find("_ftlc_", p)) != std::string::npos; p += 6) ++tmpl_cnt;
                    sz += tmpl_cnt * 250;
                }
                sized.emplace_back(sz, i);
            }
            std::sort(sized.rbegin(), sized.rend());
            std::vector<std::size_t> load(static_cast<std::size_t>(esh), 0);
            std::vector<std::size_t> byte_load(static_cast<std::size_t>(esh), 0);
            std::vector<std::vector<std::size_t>> bins(static_cast<std::size_t>(esh));
            for (const auto& [sz, idx] : sized) {
                std::size_t best = 0;
                for (std::size_t b = 1; b < load.size(); ++b) if (load[b] < load[best]) best = b;
                bins[best].push_back(idx);
                load[best] += sz + 64;
                byte_load[best] += units.unit_cpps[idx].second.size() + 64;
            }
            if (emit_fork_bundle) {
                std::size_t total_sz = extra_inc_pfx.size() + 1024;
                for (int s = 0; s < esh; ++s) total_sz += byte_load[static_cast<std::size_t>(s)] + 64;
                std::string bundle;
                bundle.reserve(total_sz);
                bundle += extra_inc_pfx;
                bundle += "#include \"swift_decls.hpp\"\n";
                for (int s = 0; s < esh; ++s) {
                    bundle += "__ftlc_shard_mark_" + std::to_string(s) + "__;\n";
                    auto& bin = bins[static_cast<std::size_t>(s)];
                    std::sort(bin.begin(), bin.end());
                    for (std::size_t idx : bin) {
                        const std::string& fname = units.unit_cpps[idx].first;
                        const std::string& content = units.unit_cpps[idx].second;
                        std::size_t start = 0;
                        if (content.starts_with("#include \"swift_decls.hpp\"")) {
                            auto nl = content.find('\n');
                            start = (nl == std::string::npos) ? content.size() : nl + 1;
                        }
                        if (start < content.size()) {
                            bundle += "#line 2 \"" + fname + "\"\n";
                            bundle.append(content, start, content.size() - start);
                            if (bundle.back() != '\n') bundle.push_back('\n');
                        }
                    }
                }
                const std::string bpath = std::string(emit_units_dir) + "/swift_fork_bundle.cpp";
                if (!write_file_if_changed(bpath.c_str(), bundle)) { join_decls(); return 1; }
                if (!join_decls()) return 1;
                std::printf("swift2ftlc fork-bundle: 1 decls header + %d shards (%zu units) emitted to %s\n",
                            esh, units.unit_cpps.size(), emit_units_dir);
                std::fflush(nullptr);
                ::_exit(0);
            }
            std::atomic<bool> sfail{false};
            std::vector<std::thread> spool;
            spool.reserve(static_cast<std::size_t>(esh));
            for (int s = 0; s < esh; ++s) {
                char namebuf[64];
                std::snprintf(namebuf, sizeof(namebuf), "swift_shard_%02d.cpp", s);
                std::string sname(namebuf);
                keep_names.insert(sname);
                spool.emplace_back([&, s, sname = std::move(sname)]() {
                    auto& bin = bins[static_cast<std::size_t>(s)];
                    std::sort(bin.begin(), bin.end());
                    std::string body;
                    body.reserve(load[static_cast<std::size_t>(s)] + extra_inc_pfx.size() + 256);
                    body += extra_inc_pfx;
                    body += "#include \"swift_decls.hpp\"\n";
                    for (std::size_t idx : bin) {
                        const std::string& fname = units.unit_cpps[idx].first;
                        const std::string& content = units.unit_cpps[idx].second;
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
                    const std::string spath = std::string(emit_units_dir) + "/" + sname;
                    if (!write_file_if_changed(spath.c_str(), body)) sfail.store(true, std::memory_order_relaxed);
                });
            }
            for (auto& th : spool) th.join();
            if (sfail.load()) return 1;
            std::printf("swift2ftlc shards: 1 decls header + %d shards (%zu units) emitted to %s\n",
                        esh, units.unit_cpps.size(), emit_units_dir);
            return 0;
        }
        keep_names.reserve(units.unit_cpps.size() + 2);
        for (const auto& [fname, _] : units.unit_cpps) keep_names.insert(fname);
        if (units.unit_cpps.size() < 16) {
            for (const auto& [fname, content] : units.unit_cpps) {
                const std::string fpath = std::string(emit_units_dir) + "/" + fname;
                if (!write_file_if_changed(fpath.c_str(), content)) {
                    std::fprintf(stderr, "swift2ftlc: cannot write %s\n", fpath.c_str());
                    return 1;
                }
            }
        } else {
            std::atomic<std::size_t> wnext{0};
            std::atomic<bool> wfail{false};
            const unsigned wnt = std::min<unsigned>(hw_threads, static_cast<unsigned>(units.unit_cpps.size()));
            std::vector<std::thread> wpool;
            wpool.reserve(wnt);
            for (unsigned t = 0; t < wnt; ++t) {
                wpool.emplace_back([&]() {
                    while (!wfail.load(std::memory_order_relaxed)) {
                        const std::size_t wi = wnext.fetch_add(1, std::memory_order_relaxed);
                        if (wi >= units.unit_cpps.size()) break;
                        const std::string fpath = std::string(emit_units_dir) + "/" + units.unit_cpps[wi].first;
                        if (!write_file_if_changed(fpath.c_str(), units.unit_cpps[wi].second)) {
                            std::fprintf(stderr, "swift2ftlc: cannot write %s\n", fpath.c_str());
                            wfail.store(true, std::memory_order_relaxed);
                            break;
                        }
                    }
                });
            }
            for (auto& th : wpool) th.join();
            if (wfail.load()) return 1;
        }
        if (objc_exports.has_exports && !objc_exports.cpp_registration.empty()) {
            const std::string exp_name = "zzzz_swift_objc_exports.cpp";
            keep_names.insert(exp_name);
            const std::string exp_path = std::string(emit_units_dir) + "/" + exp_name;
            if (!write_file_if_changed(exp_path.c_str(), objc_exports.cpp_registration)) {
                std::fprintf(stderr, "swift2ftlc: cannot write %s\n", exp_path.c_str());
                return 1;
            }
        }
        for (const auto& ent : std::filesystem::directory_iterator(emit_units_dir)) {
            if (ent.is_regular_file() && ent.path().extension() == ".cpp" &&
                !keep_names.contains(ent.path().filename().string())) {
                std::error_code ec;
                std::filesystem::remove(ent.path(), ec);
            }
        }
        std::printf("swift2ftlc units: 1 decls header + %zu .cpp files emitted to %s\n",
                    units.unit_cpps.size(), emit_units_dir);
        return 0;
    }

    const std::string cpp = swift2ftlc::lower_to_cpp23(parsed_files, opts);
    if (!write_file(out_path, cpp)) {
        std::fprintf(stderr, "swift2ftlc: cannot write %s\n", out_path);
        return 1;
    }
    return 0;
}
