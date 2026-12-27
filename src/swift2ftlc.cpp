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
#include <thread>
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
    return write_file(path, data);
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

    bool parse_only = false;
    bool debug_build = false;
    const char* out_path = nullptr;
    const char* batch_dir = nullptr;
    const char* out_dir = nullptr;
    const char* emit_objc_header = nullptr;
    const char* objc_inc_dirs_file = nullptr;
    std::vector<std::string> objc_reexport_headers;
    std::vector<const char*> bridging_headers;
    std::vector<std::string> manifest_owned;
    std::vector<const char*> inputs;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--parse-only") == 0) {
            parse_only = true;
        } else if (std::strcmp(argv[i], "--debug") == 0) {
            debug_build = true;
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (std::strcmp(argv[i], "--batch-dir") == 0 && i + 1 < argc) {
            batch_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--out-dir") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--bridging-header") == 0 && i + 1 < argc) {
            bridging_headers.push_back(argv[++i]);
        } else if (std::strcmp(argv[i], "--emit-objc-header") == 0 && i + 1 < argc) {
            emit_objc_header = argv[++i];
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

    if (inputs.empty() || (!parse_only && !out_path)) {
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

    std::vector<swift2ftlc::SourceFile> parsed_files;
    parsed_files.reserve(inputs.size());
    for (const char* path : inputs) {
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
        parsed_files.push_back(std::move(res.file));
    }

    swift2ftlc::CodegenOptions opts;
    opts.debug_build = debug_build;
    if (!bridging_headers.empty()) {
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
    if (objc_inc_dirs_file) {
        std::string df;
        if (read_file(objc_inc_dirs_file, df)) {
            auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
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
                    inc_header_paths.try_emplace(bn, ent.path().string());
                    if (bn.ends_with("-Swift.h") || bn.ends_with(".pbobjc.h")) continue;
                    std::string hsrc;
                    if (!read_file(ent.path().string().c_str(), hsrc)) continue;
                    // Discover `NS_ENUM(..., Name)` / `NS_OPTIONS(..., Name)` / `typedef struct ... { ... } Name;`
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
                                if (ne > ns) objc_value_types.try_emplace(hsrc.substr(ns, ne - ns), bn);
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
                        if (c > ns) objc_value_types.try_emplace(hsrc.substr(ns, c - ns), bn);
                    }
                }
            }
        }
    }
    std::string extra_reexport_decls;
    std::unordered_set<std::string> all_objc_classes;
    {
        auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
        for (const auto& [bn, hpath] : inc_header_paths) {
            std::string hsrc;
            if (!read_file(hpath.c_str(), hsrc)) continue;
            std::size_t q = 0;
            while ((q = hsrc.find("@interface", q)) != std::string::npos) {
                q += 10;
                while (q < hsrc.size() && std::isspace(static_cast<unsigned char>(hsrc[q]))) ++q;
                std::size_t ns = q;
                while (q < hsrc.size() && is_idc(static_cast<unsigned char>(hsrc[q]))) ++q;
                if (q > ns) all_objc_classes.insert(hsrc.substr(ns, q - ns));
            }
        }
    }
    if (!objc_reexport_headers.empty()) {
        std::unordered_set<std::string> rx_classes;
        std::unordered_set<std::string> rx_extern_lines;
        std::unordered_map<std::string, std::string> rx_enum_blocks;
        std::unordered_set<std::string> visited_reexport;
        auto is_idc = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
        auto scan_reexport_hdr = [&](auto&& self, const std::string& hpath) -> void {
            if (!visited_reexport.insert(hpath).second) return;
            std::string hsrc;
            if (!read_file(hpath.c_str(), hsrc)) return;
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
    const auto objc_exports = swift2ftlc::emit_swift_objc_exports(
        parsed_files,
        objc_value_types.empty() ? nullptr : &objc_value_types,
        extra_reexport_decls.empty() ? nullptr : &extra_reexport_decls,
        all_objc_classes.empty() ? nullptr : &all_objc_classes);
    if (objc_exports.has_exports) {
        opts.objc_swift_exports = objc_exports.cpp_registration;
    }
    if (emit_objc_header) {
        const std::string hdr = objc_exports.has_exports
                                    ? objc_exports.objc_header
                                    : std::string("#pragma once\n#import <Foundation/Foundation.h>\n");
        if (!write_file_if_changed(emit_objc_header, hdr)) {
            std::fprintf(stderr, "swift2ftlc: cannot write %s\n", emit_objc_header);
            return 1;
        }
    }
    const std::string cpp = swift2ftlc::lower_to_cpp23(parsed_files, opts);
    if (!write_file(out_path, cpp)) {
        std::fprintf(stderr, "swift2ftlc: cannot write %s\n", out_path);
        return 1;
    }
    return 0;
}
