#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

bool ends_with(const std::string& s, const char* suf) {
    const std::size_t n = std::strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

void scan_code(const std::string& dir, std::size_t& swift_bytes, std::size_t& other_bytes,
               std::vector<std::string>& swift_files) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (struct dirent* ent = readdir(d)) {
        if (ent->d_name[0] == '.') continue;
        std::string full = dir + "/" + ent->d_name;
        struct stat st {};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            scan_code(full, swift_bytes, other_bytes, swift_files);
        } else if (S_ISREG(st.st_mode)) {
            if (ends_with(full, ".swift")) {
                swift_bytes += static_cast<std::size_t>(st.st_size);
                swift_files.push_back(full);
            } else if (ends_with(full, ".c") || ends_with(full, ".cpp") || ends_with(full, ".cc") ||
                       ends_with(full, ".m") || ends_with(full, ".mm") || ends_with(full, ".h") ||
                       ends_with(full, ".hpp") || ends_with(full, ".py") || ends_with(full, ".rb") ||
                       ends_with(full, ".js") || ends_with(full, ".ts") || ends_with(full, ".go") ||
                       ends_with(full, ".rs")) {
                other_bytes += static_cast<std::size_t>(st.st_size);
            }
        }
    }
    closedir(d);
}

double time_cmd_ms(const std::string& cmd, int& exit_code) {
    auto t0 = Clock::now();
    int rc = std::system(cmd.c_str());
    auto t1 = Clock::now();
    exit_code = WIFEXITED(rc) ? WEXITSTATUS(rc) : rc;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

}  // namespace

int main() {
    const char* repos[] = {
        "swift-argument-parser",
        "swift-log",
        "swift-collections",
        "swift-algorithms",
        "swift-system",
        "vapor",
        "Alamofire",
        "swift-composable-architecture",
        "SwiftLint",
        "SwiftFormat",
    };

    const std::string base = "/Users/joedzado/src/swift-bench";
    const std::string s2f = "/Users/joedzado/ftlc-swift/build/swift2ftlc";

    std::printf("%-30s | %6s | %5s | %8s | %8s | %8s | %7s | %7s\n",
                "Repo", "Swift%", "Files", "swiftc", "s2f-prs", "s2f-gen", "Prs Nx", "Gen Nx");
    std::printf("%-30s-+--------+-------+----------+----------+----------+---------+--------\n",
                "------------------------------");

    double sum_swiftc = 0, sum_parse = 0, sum_trans = 0;
    std::size_t total_files = 0;

    for (const char* name : repos) {
        std::string rdir = base + "/" + name;
        std::string sdir = rdir + "/Sources";
        struct stat st {};
        if (stat(sdir.c_str(), &st) != 0) sdir = rdir + "/Source";

        std::size_t sb = 0, ob = 0;
        std::vector<std::string> all_swift;
        scan_code(rdir, sb, ob, all_swift);
        double pct = (sb + ob) > 0 ? (100.0 * static_cast<double>(sb) / static_cast<double>(sb + ob)) : 0.0;

        // Collect Sources .swift files
        std::size_t ssb = 0, sob = 0;
        std::vector<std::string> src_swift;
        scan_code(sdir, ssb, sob, src_swift);
        total_files += src_swift.size();

        // 1. 10-core swiftc -parse across subdirectories of Sources (apples-to-apples)
        std::string swiftc_cmd =
            "sh -c 'for d in \"" + sdir + "\"/*/; do "
            "f=$(fd -e swift . \"$d\" 2>/dev/null); [ -z \"$f\" ] && continue; "
            "swiftc -parse $f >/dev/null 2>&1 & done; "
            "top=$(fd -d 1 -e swift . \"" + sdir + "\" 2>/dev/null); "
            "[ -n \"$top\" ] && swiftc -parse $top >/dev/null 2>&1 & wait'";
        int rc1 = 0;
        double ms_swiftc = time_cmd_ms(swiftc_cmd, rc1);

        // 2. swift2ftlc --parse-only (10-core) on Sources .swift
        std::string parse_cmd =
            "sh -c '" + s2f + " --parse-only $(fd -e swift . \"" + sdir + "\") >/tmp/s2f_p.out 2>&1'";
        int rc2 = 0;
        double ms_parse = time_cmd_ms(parse_cmd, rc2);

        // 3. swift2ftlc --batch-dir (10-core parse + C++23 codegen for all modules)
        std::string out_dir = "/tmp/s2f_10/" + std::string(name);
        std::string trans_cmd =
            "sh -c 'rm -rf \"" + out_dir + "\" && mkdir -p \"" + out_dir + "\" && " +
            s2f + " --batch-dir \"" + sdir + "\" --out-dir \"" + out_dir + "\" >/dev/null 2>&1'";
        int rc3 = 0;
        double ms_trans = time_cmd_ms(trans_cmd, rc3);

        // If Sources has flat top-level .swift (e.g. Alamofire/Source), run single-module -o
        if (ms_trans < 2.0 || rc3 != 0) {
            std::string single_cmd =
                "sh -c 'rm -rf \"" + out_dir + "\" && mkdir -p \"" + out_dir + "\" && " +
                s2f + " -o \"" + out_dir + "/" + name + ".hpp\" $(fd -e swift . \"" + sdir + "\") >/dev/null 2>&1'";
            ms_trans = time_cmd_ms(single_cmd, rc3);
        }

        double prs_nx = ms_parse > 0.1 ? ms_swiftc / ms_parse : 0.0;
        double gen_nx = ms_trans > 0.1 ? ms_swiftc / ms_trans : 0.0;
        sum_swiftc += ms_swiftc;
        sum_parse += ms_parse;
        sum_trans += ms_trans;

        std::printf("%-30s | %5.1f%% | %5zu | %6.0f ms | %6.1f ms | %6.1f ms | %6.1fx | %6.1fx\n",
                    name, pct, src_swift.size(), ms_swiftc, ms_parse, ms_trans, prs_nx, gen_nx);
        std::fflush(stdout);
    }

    std::printf("%-30s-+--------+-------+----------+----------+----------+---------+--------\n",
                "------------------------------");
    std::printf("%-30s | %6s | %5zu | %6.0f ms | %6.1f ms | %6.1f ms | %6.1fx | %6.1fx\n",
                "TOTAL (10 repos)", ">=80%", total_files, sum_swiftc, sum_parse, sum_trans,
                sum_swiftc / sum_parse, sum_swiftc / sum_trans);
    return 0;
}
