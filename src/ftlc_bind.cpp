#include "ftlc_bind.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr std::uint32_t kMachMagic64 = 0xFEEDFACFU;
constexpr std::uint32_t kLcSegment64 = 0x19U;
constexpr std::uint32_t kLcLoadDylib = 0x0CU;
constexpr std::uint32_t kLcLoadWeakDylib = 0x80000018U;
constexpr std::uint32_t kLcReexportDylib = 0x8000001FU;
constexpr std::uint32_t kLcLazyLoadDylib = 0x20U;
constexpr std::uint32_t kLcLoadUpwardDylib = 0x80000023U;
constexpr std::uint32_t kLcCodeSignature = 0x1DU;
constexpr std::uint32_t kLcDyldInfoOnly = 0x80000022U;
constexpr std::uint32_t kLcRpath = 0x8000001CU;

constexpr std::uint64_t kSlotPatchedMarker = 0x5041544348454431ULL;  // "PATCHED1"

inline bool is_dylib_ordinal_cmd(std::uint32_t cmd) {
    return cmd == kLcLoadDylib || cmd == kLcLoadWeakDylib || cmd == kLcReexportDylib ||
           cmd == kLcLazyLoadDylib || cmd == kLcLoadUpwardDylib;
}

constexpr std::uint8_t kBindOpcodeDone = 0x00U;
constexpr std::uint8_t kBindOpcodeSetDylibOrdinalImm = 0x10U;
constexpr std::uint8_t kBindOpcodeSetDylibOrdinalUleb = 0x20U;
constexpr std::uint8_t kBindOpcodeSetSymbolTrailingFlagsImm = 0x40U;
constexpr std::uint8_t kBindOpcodeSetTypeImm = 0x50U;
constexpr std::uint8_t kBindOpcodeSetSegmentAndOffsetUleb = 0x70U;
constexpr std::uint8_t kBindOpcodeDoBind = 0x90U;
constexpr std::uint8_t kBindTypePointer = 1U;

// Mach-O embedded code signature constants (big-endian on disk).
constexpr std::uint32_t kCsMagicEmbeddedSignature = 0xFADE0CC0U;
constexpr std::uint32_t kCsMagicCodeDirectory = 0xFADE0C02U;
constexpr std::uint32_t kCsMagicEmbeddedEntitlements = 0xFADE7171U;
constexpr std::uint32_t kCsSlotCodeDirectory = 0U;
constexpr std::uint32_t kCsSlotEntitlements = 5U;
constexpr std::uint32_t kCsCodeDirectoryVersion = 0x00020400U;
constexpr std::uint32_t kCsAdhoc = 0x00000002U;
constexpr std::uint32_t kCsLinkerSigned = 0x00020000U;
constexpr std::uint8_t kCsHashTypeSha256 = 2U;
constexpr std::uint8_t kCsHashSizeSha256 = 32U;
constexpr std::uint8_t kCsPageShift = 12U;
constexpr std::size_t kCsPageSize = 4096U;

struct MachHeader64 {
    std::uint32_t magic;
    std::uint32_t cputype;
    std::uint32_t cpusubtype;
    std::uint32_t filetype;
    std::uint32_t ncmds;
    std::uint32_t sizeofcmds;
    std::uint32_t flags;
    std::uint32_t reserved;
};

struct LoadCommand {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
};

struct SegmentCommand64 {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
    char segname[16];
    std::uint64_t vmaddr;
    std::uint64_t vmsize;
    std::uint64_t fileoff;
    std::uint64_t filesize;
    std::uint32_t maxprot;
    std::uint32_t initprot;
    std::uint32_t nsects;
    std::uint32_t flags;
};

struct Section64 {
    char sectname[16];
    char segname[16];
    std::uint64_t addr;
    std::uint64_t size;
    std::uint32_t offset;
    std::uint32_t align;
    std::uint32_t reloff;
    std::uint32_t nreloc;
    std::uint32_t flags;
    std::uint32_t reserved1;
    std::uint32_t reserved2;
    std::uint32_t reserved3;
};

struct DyldInfoCommand {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
    std::uint32_t rebase_off;
    std::uint32_t rebase_size;
    std::uint32_t bind_off;
    std::uint32_t bind_size;
    std::uint32_t weak_bind_off;
    std::uint32_t weak_bind_size;
    std::uint32_t lazy_bind_off;
    std::uint32_t lazy_bind_size;
    std::uint32_t export_off;
    std::uint32_t export_size;
};

struct DylibCommand {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
    std::uint32_t name_offset;
    std::uint32_t timestamp;
    std::uint32_t current_version;
    std::uint32_t compatibility_version;
};

struct LinkeditDataCommand {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
    std::uint32_t dataoff;
    std::uint32_t datasize;
};

struct RpathCommand {
    std::uint32_t cmd;
    std::uint32_t cmdsize;
    std::uint32_t path_offset;
};

struct FoundStub {
    std::uint64_t stub_vmaddr;
    std::uint64_t target_vmaddr;
};

struct FoundSlot {
    std::uint64_t seg_offset;
    std::string dylib;
    std::string symbol;
    std::uint32_t seg_index;
    std::uint32_t dylib_ordinal;
};

// Minimal self-contained SHA-256 (FIPS 180-4) so ftlc-bind has zero external deps.
inline std::uint32_t rotr(std::uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

void sha256_block(std::uint32_t state[8], const std::uint8_t block[64]) {
    static constexpr std::uint32_t k[64] = {
        0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
        0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
        0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
        0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
        0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
        0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
        0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
        0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
    };
    std::uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<std::uint32_t>(block[i * 4]) << 24) |
               (static_cast<std::uint32_t>(block[i * 4 + 1]) << 16) |
               (static_cast<std::uint32_t>(block[i * 4 + 2]) << 8) |
               static_cast<std::uint32_t>(block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    std::uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; ++i) {
        const std::uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        const std::uint32_t ch = (e & f) ^ ((~e) & g);
        const std::uint32_t t1 = h + s1 + ch + k[i] + w[i];
        const std::uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t t2 = s0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

void sha256(const std::uint8_t* data, std::size_t len, std::uint8_t out[32]) {
    std::uint32_t state[8] = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U,
    };
    std::size_t pos = 0;
    while (pos + 64 <= len) {
        sha256_block(state, data + pos);
        pos += 64;
    }
    std::uint8_t tail[128]{};
    const std::size_t rem = len - pos;
    if (rem > 0) std::memcpy(tail, data + pos, rem);
    tail[rem] = 0x80U;
    const std::size_t pad_len = (rem < 56) ? 64 : 128;
    const std::uint64_t bit_len = static_cast<std::uint64_t>(len) * 8ULL;
    for (int i = 0; i < 8; ++i) {
        tail[pad_len - 1 - i] = static_cast<std::uint8_t>(bit_len >> (i * 8));
    }
    sha256_block(state, tail);
    if (pad_len == 128) sha256_block(state, tail + 64);
    for (int i = 0; i < 8; ++i) {
        out[i * 4] = static_cast<std::uint8_t>(state[i] >> 24);
        out[i * 4 + 1] = static_cast<std::uint8_t>(state[i] >> 16);
        out[i * 4 + 2] = static_cast<std::uint8_t>(state[i] >> 8);
        out[i * 4 + 3] = static_cast<std::uint8_t>(state[i]);
    }
}

void write_be32(std::uint8_t* p, std::uint32_t v) {
    p[0] = static_cast<std::uint8_t>(v >> 24);
    p[1] = static_cast<std::uint8_t>(v >> 16);
    p[2] = static_cast<std::uint8_t>(v >> 8);
    p[3] = static_cast<std::uint8_t>(v);
}

void write_be64(std::uint8_t* p, std::uint64_t v) {
    write_be32(p, static_cast<std::uint32_t>(v >> 32));
    write_be32(p + 4, static_cast<std::uint32_t>(v));
}

void append_uleb128(std::vector<std::uint8_t>& out, std::uint64_t value) {
    do {
        std::uint8_t byte = static_cast<std::uint8_t>(value & 0x7FU);
        value >>= 7;
        if (value != 0) byte |= 0x80U;
        out.push_back(byte);
    } while (value != 0);
}

std::uint64_t align_up(std::uint64_t v, std::uint64_t a) {
    return (v + a - 1) & ~(a - 1);
}

bool read_file(const char* path, std::vector<std::uint8_t>& buf) {
    const int fd = ::open(path, O_RDONLY);
    if (fd < 0) return false;
    struct stat st{};
    if (::fstat(fd, &st) != 0 || st.st_size <= 0) {
        ::close(fd);
        return false;
    }
    buf.resize(static_cast<std::size_t>(st.st_size));
    std::size_t done = 0;
    while (done < buf.size()) {
        const ssize_t n = ::read(fd, buf.data() + done, buf.size() - done);
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        done += static_cast<std::size_t>(n);
    }
    ::close(fd);
    return true;
}

bool write_file(const char* path, const std::vector<std::uint8_t>& buf) {
    const int fd = ::open(path, O_WRONLY | O_TRUNC | O_CREAT, 0755);
    if (fd < 0) return false;
    std::size_t done = 0;
    while (done < buf.size()) {
        const ssize_t n = ::write(fd, buf.data() + done, buf.size() - done);
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        done += static_cast<std::size_t>(n);
    }
    ::close(fd);
    return true;
}

std::string read_cstr(const char* p, std::size_t max_len) {
    std::size_t n = 0;
    while (n < max_len && p[n] != '\0') ++n;
    return std::string(p, n);
}

std::uint32_t find_or_add_dylib(std::vector<std::string>& existing,
                                std::vector<std::string>& added,
                                const std::string& name) {
    for (std::size_t i = 0; i < existing.size(); ++i) {
        if (existing[i] == name) return static_cast<std::uint32_t>(i + 1);
    }
    existing.push_back(name);
    added.push_back(name);
    return static_cast<std::uint32_t>(existing.size());
}

std::size_t adhoc_sig_size(std::size_t code_limit,
                           const std::string& ident,
                           const std::vector<std::uint8_t>& entitlements) {
    const std::size_t n_code_slots = (code_limit + kCsPageSize - 1) / kCsPageSize;
    const std::size_t ident_bytes = ident.size() + 1;
    const bool has_ent = !entitlements.empty();
    const std::size_t n_special_slots = has_ent ? 5 : 0;
    // CodeDirectory v0x20400 header is 88 bytes (matches Apple linker-signed layout).
    const std::size_t cd_len = 88 + ident_bytes + (n_special_slots + n_code_slots) * kCsHashSizeSha256;
    const std::size_t n_blobs = has_ent ? 2 : 1;
    const std::size_t ent_blob_len = has_ent ? (8 + entitlements.size()) : 0;
    return align_up(12 + n_blobs * 8 + cd_len + ent_blob_len, 16);
}

void write_adhoc_sig(std::uint8_t* dst,
                     std::size_t total_sig_size,
                     const std::uint8_t* code,
                     std::size_t code_limit,
                     const std::string& ident,
                     std::uint64_t exec_seg_limit,
                     const std::vector<std::uint8_t>& entitlements) {
    const std::size_t n_code_slots = (code_limit + kCsPageSize - 1) / kCsPageSize;
    const std::size_t ident_off = 88;
    const std::size_t ident_bytes = ident.size() + 1;
    const bool has_ent = !entitlements.empty();
    const std::size_t n_special_slots = has_ent ? 5 : 0;
    const std::size_t hash_off = ident_off + ident_bytes + n_special_slots * kCsHashSizeSha256;
    const std::size_t cd_len = hash_off + n_code_slots * kCsHashSizeSha256;
    const std::size_t n_blobs = has_ent ? 2 : 1;
    const std::size_t cd_off = 12 + n_blobs * 8;
    const std::size_t ent_off = cd_off + cd_len;
    const std::size_t ent_blob_len = has_ent ? (8 + entitlements.size()) : 0;

    std::memset(dst, 0, total_sig_size);
    // SuperBlob header.
    write_be32(dst + 0, kCsMagicEmbeddedSignature);
    write_be32(dst + 4, static_cast<std::uint32_t>(total_sig_size));
    write_be32(dst + 8, static_cast<std::uint32_t>(n_blobs));
    // BlobIndex[0] -> CodeDirectory.
    write_be32(dst + 12, kCsSlotCodeDirectory);
    write_be32(dst + 16, static_cast<std::uint32_t>(cd_off));
    if (has_ent) {
        // BlobIndex[1] -> Entitlements XML blob (CSSLOT_ENTITLEMENTS = 5).
        write_be32(dst + 20, kCsSlotEntitlements);
        write_be32(dst + 24, static_cast<std::uint32_t>(ent_off));
        std::uint8_t* eb = dst + ent_off;
        write_be32(eb + 0, kCsMagicEmbeddedEntitlements);
        write_be32(eb + 4, static_cast<std::uint32_t>(ent_blob_len));
        std::memcpy(eb + 8, entitlements.data(), entitlements.size());
    }

    std::uint8_t* cd = dst + cd_off;
    write_be32(cd + 0, kCsMagicCodeDirectory);
    write_be32(cd + 4, static_cast<std::uint32_t>(cd_len));
    write_be32(cd + 8, kCsCodeDirectoryVersion);
    write_be32(cd + 12, has_ent ? kCsAdhoc : (kCsAdhoc | kCsLinkerSigned));
    write_be32(cd + 16, static_cast<std::uint32_t>(hash_off));
    write_be32(cd + 20, static_cast<std::uint32_t>(ident_off));
    write_be32(cd + 24, static_cast<std::uint32_t>(n_special_slots));
    write_be32(cd + 28, static_cast<std::uint32_t>(n_code_slots));
    write_be32(cd + 32, static_cast<std::uint32_t>(code_limit));
    cd[36] = kCsHashSizeSha256;
    cd[37] = kCsHashTypeSha256;
    cd[38] = 0U;  // platform
    cd[39] = kCsPageShift;
    write_be64(cd + 64, 0ULL);               // execSegBase
    write_be64(cd + 72, exec_seg_limit);     // execSegLimit
    write_be64(cd + 80, 1ULL);               // CS_EXECSEG_MAIN_BINARY

    std::memcpy(cd + ident_off, ident.c_str(), ident_bytes);

    std::uint8_t* hashes = cd + hash_off;
    if (has_ent) {
        // Special slot -5 (entitlements) sits at hashes - 5 * 32.
        sha256(dst + ent_off, ent_blob_len, hashes - 5 * kCsHashSizeSha256);
    }
    for (std::size_t i = 0; i < n_code_slots; ++i) {
        const std::size_t off = i * kCsPageSize;
        const std::size_t n = (off + kCsPageSize <= code_limit) ? kCsPageSize : (code_limit - off);
        sha256(code + off, n, hashes + i * kCsHashSizeSha256);
    }
}

std::string basename_of(const char* path) {
    const char* slash = std::strrchr(path, '/');
    return std::string(slash ? slash + 1 : path);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: ftlc-bind <mach-o-binary> [--dry-run] [--verbose] [--no-sign]\n");
        return 2;
    }
    const char* path = argv[1];
    bool dry_run = false;
    bool verbose = false;
    bool do_sign = true;
    const char* entitlements_path = nullptr;
    std::vector<std::string> req_rpaths;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--dry-run") == 0) dry_run = true;
        else if (std::strcmp(argv[i], "--verbose") == 0) verbose = true;
        else if (std::strcmp(argv[i], "--no-sign") == 0) do_sign = false;
        else if (std::strcmp(argv[i], "--entitlements") == 0 && i + 1 < argc) entitlements_path = argv[++i];
        else if (std::strcmp(argv[i], "--rpath") == 0 && i + 1 < argc) req_rpaths.emplace_back(argv[++i]);
    }

    std::vector<std::uint8_t> entitlements;
    if (entitlements_path && !read_file(entitlements_path, entitlements)) {
        std::fprintf(stderr, "ftlc-bind: failed to read entitlements %s\n", entitlements_path);
        return 1;
    }

    std::vector<std::uint8_t> buf;
    if (!read_file(path, buf) || buf.size() < sizeof(MachHeader64)) {
        std::fprintf(stderr, "ftlc-bind: failed to read %s\n", path);
        return 1;
    }

    MachHeader64 hdr{};
    std::memcpy(&hdr, buf.data(), sizeof(hdr));
    if (hdr.magic != kMachMagic64) {
        std::fprintf(stderr, "ftlc-bind: not a 64-bit Mach-O binary\n");
        return 1;
    }

    std::uint32_t seg_count = 0;
    std::size_t text_first_fileoff = buf.size();
    std::uint64_t text_vmaddr = 0;
    std::uint64_t text_fileoff = 0;
    std::uint64_t text_filesize = 0;
    std::uint64_t data_vmaddr = 0;
    std::uint64_t data_filesize = 0;
    std::uint64_t exec_seg_limit = 0;
    std::size_t dyld_info_cmd_off = 0;
    std::size_t linkedit_cmd_off = 0;
    std::size_t codesig_cmd_off = 0;
    std::uint32_t codesig_index = 0;
    std::size_t cmd_end_off = sizeof(MachHeader64) + hdr.sizeofcmds;

    std::vector<std::string> dylibs;
    std::vector<std::string> new_dylibs;
    std::vector<std::string> existing_rpaths;
    std::vector<std::string> new_rpaths;
    std::vector<FoundSlot> slots;
    std::vector<FoundStub> stubs;
    dylibs.reserve(8);
    new_dylibs.reserve(4);
    slots.reserve(16);
    stubs.reserve(8);

    std::size_t off = sizeof(MachHeader64);
    for (std::uint32_t i = 0; i < hdr.ncmds; ++i) {
        if (off + sizeof(LoadCommand) > buf.size()) return 1;
        LoadCommand lc{};
        std::memcpy(&lc, buf.data() + off, sizeof(lc));
        if (lc.cmd == kLcSegment64) {
            SegmentCommand64 seg{};
            std::memcpy(&seg, buf.data() + off, sizeof(seg));
            const std::uint32_t cur_seg_idx = seg_count++;
            if (std::strncmp(seg.segname, "__LINKEDIT", 16) == 0) {
                linkedit_cmd_off = off;
            } else if (std::strncmp(seg.segname, "__TEXT", 16) == 0) {
                text_vmaddr = seg.vmaddr;
                text_fileoff = seg.fileoff;
                text_filesize = seg.filesize;
                exec_seg_limit = seg.filesize;
                std::size_t soff = off + sizeof(SegmentCommand64);
                for (std::uint32_t s = 0; s < seg.nsects; ++s) {
                    Section64 sect{};
                    std::memcpy(&sect, buf.data() + soff, sizeof(sect));
                    if (sect.offset > 0 && sect.offset < text_first_fileoff) {
                        text_first_fileoff = sect.offset;
                    }
                    soff += sizeof(Section64);
                }
            } else if (std::strncmp(seg.segname, "__DATA", 16) == 0 &&
                       seg.fileoff + seg.filesize <= buf.size()) {
                data_vmaddr = seg.vmaddr;
                data_filesize = seg.filesize;
                // Fast scan: compare 8-byte magic0/magic1 before touching the 288-byte struct.
                const std::size_t start = static_cast<std::size_t>(seg.fileoff);
                const std::size_t end = start + static_cast<std::size_t>(seg.filesize);
                for (std::size_t p = start; p + sizeof(ftlc_bind::ImportSlot) <= end; p += 8) {
                    std::uint64_t m0 = 0, m1 = 0, reserved = 0;
                    std::memcpy(&m0, buf.data() + p, 8);
                    if (m0 != ftlc_bind::kMagic0) continue;
                    std::memcpy(&m1, buf.data() + p + 8, 8);
                    if (m1 != ftlc_bind::kMagic1) continue;
                    std::memcpy(&reserved, buf.data() + p + 16, 8);
                    if (reserved == kSlotPatchedMarker) continue;
                    if (cur_seg_idx > 15U) {
                        std::fprintf(stderr, "ftlc-bind: __DATA segment index %u > 15\n", cur_seg_idx);
                        return 1;
                    }
                    std::memcpy(buf.data() + p + 16, &kSlotPatchedMarker, 8);
                    ftlc_bind::ImportSlot s{};
                    std::memcpy(&s, buf.data() + p, sizeof(s));
                    FoundSlot fs;
                    fs.seg_index = cur_seg_idx;
                    fs.seg_offset = (p - start) + offsetof(ftlc_bind::ImportSlot, target);
                    fs.dylib = read_cstr(s.dylib, sizeof(s.dylib));
                    fs.symbol = read_cstr(s.symbol, sizeof(s.symbol));
                    fs.dylib_ordinal = 0;
                    slots.push_back(fs);
                }
            }
        } else if (is_dylib_ordinal_cmd(lc.cmd)) {
            DylibCommand dc{};
            std::memcpy(&dc, buf.data() + off, sizeof(dc));
            if (dc.name_offset < lc.cmdsize) {
                const char* np = reinterpret_cast<const char*>(buf.data() + off + dc.name_offset);
                dylibs.push_back(read_cstr(np, lc.cmdsize - dc.name_offset));
            }
        } else if (lc.cmd == kLcRpath) {
            RpathCommand rc{};
            std::memcpy(&rc, buf.data() + off, sizeof(rc));
            if (rc.path_offset < lc.cmdsize) {
                const char* np = reinterpret_cast<const char*>(buf.data() + off + rc.path_offset);
                existing_rpaths.push_back(read_cstr(np, lc.cmdsize - rc.path_offset));
            }
        } else if (lc.cmd == kLcDyldInfoOnly) {
            dyld_info_cmd_off = off;
        } else if (lc.cmd == kLcCodeSignature) {
            codesig_cmd_off = off;
            codesig_index = i;
        }
        off += lc.cmdsize;
    }

    for (const auto& rp : req_rpaths) {
        bool found = false;
        for (const auto& erp : existing_rpaths) if (erp == rp) { found = true; break; }
        if (!found) {
            existing_rpaths.push_back(rp);
            new_rpaths.push_back(rp);
        }
    }

    if (slots.empty() && new_rpaths.empty()) {
        if (verbose) std::printf("ftlc-bind: no FTLCBIND import slots in %s\n", path);
        return 0;
    }
    if ((!slots.empty() && dyld_info_cmd_off == 0) || linkedit_cmd_off == 0) {
        std::fprintf(stderr, "ftlc-bind: missing LC_DYLD_INFO_ONLY or __LINKEDIT\n");
        return 1;
    }

    for (auto& s : slots) {
        s.dylib_ordinal = find_or_add_dylib(dylibs, new_dylibs, s.dylib);
        if (verbose) {
            std::printf("  seg[%u]+0x%llx  %s  (ord %u: %s)\n",
                        s.seg_index,
                        static_cast<unsigned long long>(s.seg_offset),
                        s.symbol.c_str(),
                        s.dylib_ordinal,
                        s.dylib.c_str());
        }
    }
    if (dry_run) return 0;

    // Discover FTLC_FW_STUB functions in __TEXT by scanning for the 4-instruction
    // load of 0x53545542434C5446ULL ("FTLCSTUB"), walking back to the prologue,
    // and decoding the adrp+add referencing ImportSlot in __DATA.
    if (text_filesize > 0 && data_filesize > 0) {
        const std::size_t t_start = static_cast<std::size_t>(text_fileoff + text_first_fileoff - text_fileoff);
        const std::size_t t_end = static_cast<std::size_t>(text_fileoff + text_filesize);
        for (std::size_t p = t_start; p + 16 <= t_end; p += 4) {
            std::uint32_t i0 = 0, i1 = 0, i2 = 0, i3 = 0;
            std::memcpy(&i0, buf.data() + p + 0, 4);
            // movz xRd, #0x5446
            if ((i0 & 0xFFE00000U) != 0xD2800000U) continue;
            const std::uint32_t rd = i0 & 0x1FU;
            if (((i0 >> 5) & 0xFFFFU) != 0x5446U) continue;
            std::memcpy(&i1, buf.data() + p + 4, 4);
            std::memcpy(&i2, buf.data() + p + 8, 4);
            std::memcpy(&i3, buf.data() + p + 12, 4);
            if (i1 != (0xF2A00000U | (0x434CU << 5) | rd)) continue;
            if (i2 != (0xF2C00000U | (0x5542U << 5) | rd)) continue;
            if (i3 != (0xF2E00000U | (0x5354U << 5) | rd)) continue;

            // Walk backward up to 4 instructions to reach function entry (before sub sp / stp / str).
            std::size_t entry = p;
            for (int back = 0; back < 4 && entry >= t_start + 4; ++back) {
                std::uint32_t prev = 0;
                std::memcpy(&prev, buf.data() + entry - 4, 4);
                // sub sp, sp, #imm  or  stp/str ..., [sp, ...]
                if ((prev & 0xFF0003FFU) == 0xD10003FFU || (prev & 0xFFC003E0U) == 0xA90003E0U ||
                    (prev & 0xFFC003E0U) == 0xA98003E0U || (prev & 0xFFC003E0U) == 0xA9BF03E0U ||
                    (prev & 0xFFC003E0U) == 0xF90003E0U) {
                    entry -= 4;
                } else {
                    break;
                }
            }

            // Walk forward up to 16 instructions to find adrp + add referencing __DATA.
            std::uint64_t slot_addr = 0;
            std::uint64_t last_adrp_page = 0;
            std::uint32_t last_adrp_rd = 32;
            for (std::size_t q = p + 16; q + 4 <= t_end && q <= p + 80; q += 4) {
                std::uint32_t insn = 0;
                std::memcpy(&insn, buf.data() + q, 4);
                if (insn == 0xD4200000U) break;  // brk #0
                if ((insn & 0x9F000000U) == 0x90000000U) {
                    const std::uint32_t immlo = (insn >> 29) & 0x3U;
                    const std::uint32_t immhi = (insn >> 5) & 0x7FFFFU;
                    std::int64_t imm = static_cast<std::int64_t>((immhi << 2) | immlo);
                    if (imm & (1LL << 20)) imm |= ~0x1FFFFFLL;
                    const std::uint64_t pc = text_vmaddr + (q - text_fileoff);
                    last_adrp_page = (pc & ~0xFFFULL) + (imm << 12);
                    last_adrp_rd = insn & 0x1FU;
                } else if ((insn & 0xFF800000U) == 0x91000000U) {
                    const std::uint32_t rn = (insn >> 5) & 0x1FU;
                    const std::uint32_t imm12 = (insn >> 10) & 0xFFFU;
                    if (rn == last_adrp_rd) {
                        const std::uint64_t candidate = last_adrp_page + imm12;
                        if (candidate >= data_vmaddr && candidate < data_vmaddr + data_filesize) {
                            slot_addr = candidate;
                            break;
                        }
                    }
                }
            }
            if (slot_addr != 0) {
                // Find the ImportSlot.target (offset +0x18) covering slot_addr.
                const std::uint64_t stub_vmaddr = text_vmaddr + (entry - text_fileoff);
                std::uint64_t target_vmaddr = slot_addr;
                for (const auto& s : slots) {
                    const std::uint64_t t = data_vmaddr + s.seg_offset;
                    if (slot_addr >= t - 0x18 && slot_addr <= t + 0x100) {
                        target_vmaddr = t;
                        break;
                    }
                }
                stubs.push_back(FoundStub{stub_vmaddr, target_vmaddr});
            }
        }
    }

    // Rewrite any FTLC_FW_STUB entry points in __TEXT to:
    //   adrp x16, target@PAGE; ldr x16, [x16, target@PAGEOFF]; br x16.
    for (const auto& st : stubs) {
        if (st.stub_vmaddr < text_vmaddr || st.stub_vmaddr + 12 > text_vmaddr + text_filesize) continue;
        const std::size_t stub_fileoff = static_cast<std::size_t>(text_fileoff + (st.stub_vmaddr - text_vmaddr));
        if (stub_fileoff + 12 > buf.size()) continue;
        if ((st.target_vmaddr & 7ULL) != 0) {
            std::fprintf(stderr, "ftlc-bind: unaligned stub target 0x%llx\n",
                         static_cast<unsigned long long>(st.target_vmaddr));
            return 1;
        }
        const std::int64_t page_delta = static_cast<std::int64_t>((st.target_vmaddr & ~0xFFFULL) - (st.stub_vmaddr & ~0xFFFULL)) >> 12;
        if (page_delta < -(1LL << 20) || page_delta >= (1LL << 20)) {
            std::fprintf(stderr, "ftlc-bind: adrp out of range for stub 0x%llx\n",
                         static_cast<unsigned long long>(st.stub_vmaddr));
            return 1;
        }
        const std::uint32_t udelta = static_cast<std::uint32_t>(page_delta) & 0x1FFFFFU;
        const std::uint32_t insn_adrp = 0x90000010U | ((udelta & 0x3U) << 29) | (((udelta >> 2) & 0x7FFFFU) << 5);
        const std::uint32_t insn_ldr = 0xF9400210U | static_cast<std::uint32_t>(((st.target_vmaddr & 0xFFFULL) >> 3) << 10);
        const std::uint32_t insn_br = 0xD61F0200U;
        std::memcpy(buf.data() + stub_fileoff + 0, &insn_adrp, 4);
        std::memcpy(buf.data() + stub_fileoff + 4, &insn_ldr, 4);
        std::memcpy(buf.data() + stub_fileoff + 8, &insn_br, 4);
        if (verbose) {
            std::printf("  stub 0x%llx -> target 0x%llx\n",
                        static_cast<unsigned long long>(st.stub_vmaddr),
                        static_cast<unsigned long long>(st.target_vmaddr));
        }
    }

    // Discover and rewrite FTLC_NATIVE_PTR getters in __TEXT:
    // Scan for 4-instruction load of 0x424354414E434C54ULL ("TLCNATCB"), walk back
    // to getter entry, find the first `bl <target>` within 32 instructions, and
    // rewrite entry to: adrp x0, target@PAGE; add x0, x0, #target@PAGEOFF; ret.
    if (text_filesize > 0) {
        const std::size_t t_start = static_cast<std::size_t>(text_fileoff + text_first_fileoff - text_fileoff);
        const std::size_t t_end = static_cast<std::size_t>(text_fileoff + text_filesize);
        for (std::size_t p = t_start; p + 16 <= t_end; p += 4) {
            std::uint32_t i0 = 0, i1 = 0, i2 = 0, i3 = 0;
            std::memcpy(&i0, buf.data() + p + 0, 4);
            if ((i0 & 0xFFE00000U) != 0xD2800000U) continue;
            const std::uint32_t rd = i0 & 0x1FU;
            if (((i0 >> 5) & 0xFFFFU) != 0x4C54U) continue;
            std::memcpy(&i1, buf.data() + p + 4, 4);
            std::memcpy(&i2, buf.data() + p + 8, 4);
            std::memcpy(&i3, buf.data() + p + 12, 4);
            if (i1 != (0xF2A00000U | (0x4E43U << 5) | rd)) continue;
            if (i2 != (0xF2C00000U | (0x5441U << 5) | rd)) continue;
            if (i3 != (0xF2E00000U | (0x4243U << 5) | rd)) continue;

            std::size_t entry = 0;
            for (int back = 1; back <= 24 && p >= t_start + static_cast<std::size_t>(back) * 4; ++back) {
                std::size_t cand = p - static_cast<std::size_t>(back) * 4;
                std::uint32_t prev = 0;
                std::memcpy(&prev, buf.data() + cand, 4);
                // Function prologue: stp x29, x30, [sp, #-imm]! OR stp x29, x30, [sp, #imm]
                if ((prev & 0xFFC07FFFU) == 0xA9807BFDU || (prev & 0xFFC07FFFU) == 0xA9007BFDU) {
                    entry = cand;
                    // Check if preceded by `sub sp, sp, #imm` and/or 5-insn stack-probe loop (`mov x16, #N; sub sp, #4096; str xzr, [sp]; subs x16, #1; b.ne -12`)
                    while (entry >= t_start + 4) {
                        std::uint32_t prev2 = 0;
                        std::memcpy(&prev2, buf.data() + entry - 4, 4);
                        if ((prev2 & 0xFF8003FFU) == 0xD10003FFU) {
                            entry -= 4;
                        } else if (prev2 == 0x54FFFFA1U && entry >= t_start + 20) {
                            entry -= 20;
                        } else {
                            break;
                        }
                    }
                    break;
                }
            }
            if (entry == 0) {
                std::fprintf(stderr, "ftlc-bind: WARN no prologue for native-cb at 0x%llx\n",
                             static_cast<unsigned long long>(text_vmaddr + (p - text_fileoff)));
                continue;
            }
            if (entry >= t_start + 4) {
                std::uint32_t before = 0;
                std::memcpy(&before, buf.data() + entry - 4, 4);
                bool ok_prev = (before == 0xD65F03C0U /* ret */) || (before == 0xD503201FU /* nop */) ||
                               ((before & 0xFC000000U) == 0x14000000U /* b */) || ((before & 0xFFE0001FU) == 0xD4200000U /* brk */);
                if (!ok_prev) {
                    static int bad_cnt = 0;
                    if (++bad_cnt <= 15) {
                        std::fprintf(stderr, "ftlc-bind: BAD ENTRY 0x%llx (prev insn=0x%08x, p=0x%llx)\n",
                                     static_cast<unsigned long long>(text_vmaddr + (entry - text_fileoff)),
                                     before,
                                     static_cast<unsigned long long>(text_vmaddr + (p - text_fileoff)));
                    }
                }
            }

            std::vector<std::uint64_t> bl_targets;
            for (std::size_t q = p + 16; q + 4 <= t_end && q < p + 16 + 512; q += 4) {
                std::uint32_t insn = 0;
                std::memcpy(&insn, buf.data() + q, 4);
                // Stop at `cmp xN, #2` (start of `if (_v == 2ULL)`) or `ret`
                if (!bl_targets.empty() &&
                    ((insn & 0xFFFFFC1FU) == 0xF100081FU || insn == 0xD65F03C0U)) {
                    break;
                }
                if ((insn & 0xFC000000U) == 0x94000000U) {
                    std::int32_t imm26 = static_cast<std::int32_t>(insn & 0x03FFFFFFU);
                    if (imm26 & 0x02000000) imm26 |= static_cast<std::int32_t>(0xFC000000U);
                    const std::uint64_t bl_vmaddr = text_vmaddr + (q - text_fileoff);
                    const std::uint64_t tgt = static_cast<std::uint64_t>(
                        static_cast<std::int64_t>(bl_vmaddr) + (static_cast<std::int64_t>(imm26) << 2));
                    // Skip __ftl_tls_loc_* / __ftl_errno_loc runtime TLS getters emitted after calls in --macho-obj shards.
                    bool is_tls_getter = false;
                    if (tgt >= text_vmaddr && tgt + 12 <= text_vmaddr + text_filesize) {
                        const std::size_t toff = static_cast<std::size_t>(text_fileoff + (tgt - text_vmaddr));
                        std::uint32_t ti2 = 0;
                        std::memcpy(&ti2, buf.data() + toff + 8, 4);
                        if (ti2 == 0xD53BD060U) is_tls_getter = true;  // mrs x0, TPIDRRO_EL0
                    }
                    if (!is_tls_getter) bl_targets.push_back(tgt);
                }
            }
            // In `if (_v == 1ULL) { target(tmp1, ..., tmpN); }`, N arg ctors precede `target`
            // and N arg dtors follow `target`, so `target` is at `bl_targets.size() / 2`.
            std::uint64_t target_vmaddr = bl_targets.empty() ? 0 : bl_targets[bl_targets.size() / 2];
            if (target_vmaddr == 0) {
                std::fprintf(stderr, "ftlc-bind: WARN no bl for native-cb at 0x%llx\n",
                             static_cast<unsigned long long>(text_vmaddr + (p - text_fileoff)));
            }
            if (target_vmaddr != 0 && entry + 12 <= t_end) {
                const std::uint64_t entry_vmaddr = text_vmaddr + (entry - text_fileoff);
                const std::int64_t page_delta = static_cast<std::int64_t>((target_vmaddr & ~0xFFFULL) - (entry_vmaddr & ~0xFFFULL)) >> 12;
                const std::uint32_t udelta = static_cast<std::uint32_t>(page_delta) & 0x1FFFFFU;
                const std::uint32_t insn_adrp = 0x90000000U | ((udelta & 0x3U) << 29) | (((udelta >> 2) & 0x7FFFFU) << 5);
                const std::uint32_t insn_add = 0x91000000U | static_cast<std::uint32_t>((target_vmaddr & 0xFFFULL) << 10);
                const std::uint32_t insn_ret = 0xD65F03C0U;
                std::memcpy(buf.data() + entry + 0, &insn_adrp, 4);
                std::memcpy(buf.data() + entry + 4, &insn_add, 4);
                std::memcpy(buf.data() + entry + 8, &insn_ret, 4);
                if (verbose) {
                    std::printf("  native-cb 0x%llx -> target 0x%llx\n",
                                static_cast<unsigned long long>(entry_vmaddr),
                                static_cast<unsigned long long>(target_vmaddr));
                }
            }
        }
    }

    // Strip old LC_CODE_SIGNATURE if present.
    if (codesig_cmd_off != 0) {
        LinkeditDataCommand sig{};
        std::memcpy(&sig, buf.data() + codesig_cmd_off, sizeof(sig));
        if (codesig_index != hdr.ncmds - 1) {
            std::memmove(buf.data() + codesig_cmd_off,
                         buf.data() + codesig_cmd_off + sig.cmdsize,
                         cmd_end_off - (codesig_cmd_off + sig.cmdsize));
        }
        if (dyld_info_cmd_off > codesig_cmd_off) dyld_info_cmd_off -= sig.cmdsize;
        if (linkedit_cmd_off > codesig_cmd_off) linkedit_cmd_off -= sig.cmdsize;
        cmd_end_off -= sig.cmdsize;
        hdr.ncmds -= 1;
        hdr.sizeofcmds -= sig.cmdsize;
        std::memset(buf.data() + cmd_end_off, 0, sig.cmdsize);
        if (sig.dataoff > 0 && sig.dataoff + sig.datasize == buf.size()) {
            buf.resize(sig.dataoff);
        }
    }

    // Append new LC_LOAD_DYLIB commands into Mach-O header padding.
    for (const auto& dylib : new_dylibs) {
        const std::size_t name_bytes = dylib.size() + 1;
        const std::uint32_t cmdsize = static_cast<std::uint32_t>(align_up(sizeof(DylibCommand) + name_bytes, 8));
        if (cmd_end_off + cmdsize > text_first_fileoff) {
            std::fprintf(stderr, "ftlc-bind: insufficient header padding for %s\n", dylib.c_str());
            return 1;
        }
        DylibCommand dc{};
        dc.cmd = kLcLoadDylib;
        dc.cmdsize = cmdsize;
        dc.name_offset = sizeof(DylibCommand);
        dc.timestamp = 2;
        dc.current_version = 0x00010000U;
        dc.compatibility_version = 0x00010000U;
        std::memset(buf.data() + cmd_end_off, 0, cmdsize);
        std::memcpy(buf.data() + cmd_end_off, &dc, sizeof(dc));
        std::memcpy(buf.data() + cmd_end_off + sizeof(dc), dylib.c_str(), name_bytes);
        cmd_end_off += cmdsize;
        hdr.ncmds += 1;
        hdr.sizeofcmds += cmdsize;
    }

    // Append new LC_RPATH commands into Mach-O header padding.
    for (const auto& rp : new_rpaths) {
        const std::size_t path_bytes = rp.size() + 1;
        const std::uint32_t cmdsize = static_cast<std::uint32_t>(align_up(sizeof(RpathCommand) + path_bytes, 8));
        if (cmd_end_off + cmdsize > text_first_fileoff) {
            std::fprintf(stderr, "ftlc-bind: insufficient header padding for rpath %s\n", rp.c_str());
            return 1;
        }
        RpathCommand rc{};
        rc.cmd = kLcRpath;
        rc.cmdsize = cmdsize;
        rc.path_offset = sizeof(RpathCommand);
        std::memset(buf.data() + cmd_end_off, 0, cmdsize);
        std::memcpy(buf.data() + cmd_end_off, &rc, sizeof(rc));
        std::memcpy(buf.data() + cmd_end_off + sizeof(rc), rp.c_str(), path_bytes);
        cmd_end_off += cmdsize;
        hdr.ncmds += 1;
        hdr.sizeofcmds += cmdsize;
    }

    // Extend dyld bind opcodes.
    DyldInfoCommand di{};
    if (!slots.empty()) {
        std::memcpy(&di, buf.data() + dyld_info_cmd_off, sizeof(di));
        std::vector<std::uint8_t> new_bind;
        new_bind.reserve(di.bind_size + slots.size() * 48 + 1);
        if (di.bind_off > 0 && di.bind_size > 0 && di.bind_off + di.bind_size <= buf.size()) {
            const std::uint8_t* old_bind = buf.data() + di.bind_off;
            std::size_t keep = di.bind_size;
            while (keep > 0 && old_bind[keep - 1] == kBindOpcodeDone) --keep;
            new_bind.assign(old_bind, old_bind + keep);
        }

        for (const auto& s : slots) {
            if (s.dylib_ordinal <= 0x0FU) {
                new_bind.push_back(static_cast<std::uint8_t>(kBindOpcodeSetDylibOrdinalImm | s.dylib_ordinal));
            } else {
                new_bind.push_back(kBindOpcodeSetDylibOrdinalUleb);
                append_uleb128(new_bind, s.dylib_ordinal);
            }
            new_bind.push_back(static_cast<std::uint8_t>(kBindOpcodeSetTypeImm | kBindTypePointer));
            new_bind.push_back(kBindOpcodeSetSymbolTrailingFlagsImm);
            new_bind.insert(new_bind.end(), s.symbol.begin(), s.symbol.end());
            new_bind.push_back(0);
            new_bind.push_back(static_cast<std::uint8_t>(kBindOpcodeSetSegmentAndOffsetUleb | (s.seg_index & 0x0FU)));
            append_uleb128(new_bind, s.seg_offset);
            new_bind.push_back(kBindOpcodeDoBind);
        }
        new_bind.push_back(kBindOpcodeDone);

        const std::size_t new_bind_off = static_cast<std::size_t>(align_up(buf.size(), 8));
        buf.resize(new_bind_off + new_bind.size(), 0);
        std::memcpy(buf.data() + new_bind_off, new_bind.data(), new_bind.size());

        di.bind_off = static_cast<std::uint32_t>(new_bind_off);
        di.bind_size = static_cast<std::uint32_t>(new_bind.size());
        std::memcpy(buf.data() + dyld_info_cmd_off, &di, sizeof(di));
    }

    // Optionally emit an ad-hoc SHA-256 LC_CODE_SIGNATURE in-process (avoids codesign spawn).
    std::size_t sig_off = 0;
    std::size_t sig_size = 0;
    std::string ident;
    if (do_sign) {
        if (cmd_end_off + sizeof(LinkeditDataCommand) > text_first_fileoff) {
            std::fprintf(stderr, "ftlc-bind: insufficient header padding for LC_CODE_SIGNATURE\n");
            return 1;
        }
        ident = basename_of(path);
        sig_off = static_cast<std::size_t>(align_up(buf.size(), 16));
        sig_size = adhoc_sig_size(sig_off, ident, entitlements);
        LinkeditDataCommand sig_cmd{};
        sig_cmd.cmd = kLcCodeSignature;
        sig_cmd.cmdsize = sizeof(LinkeditDataCommand);
        sig_cmd.dataoff = static_cast<std::uint32_t>(sig_off);
        sig_cmd.datasize = static_cast<std::uint32_t>(sig_size);
        std::memcpy(buf.data() + cmd_end_off, &sig_cmd, sizeof(sig_cmd));
        cmd_end_off += sizeof(sig_cmd);
        hdr.ncmds += 1;
        hdr.sizeofcmds += sizeof(sig_cmd);
        buf.resize(sig_off + sig_size, 0);
    }

    // Finalize __LINKEDIT and Mach-O header BEFORE computing SHA-256 page hashes.
    SegmentCommand64 le{};
    std::memcpy(&le, buf.data() + linkedit_cmd_off, sizeof(le));
    le.filesize = buf.size() - le.fileoff;
    le.vmsize = align_up(le.filesize, 0x4000ULL);
    std::memcpy(buf.data() + linkedit_cmd_off, &le, sizeof(le));
    std::memcpy(buf.data(), &hdr, sizeof(hdr));

    if (do_sign) {
        write_adhoc_sig(buf.data() + sig_off, sig_size, buf.data(), sig_off, ident, exec_seg_limit, entitlements);
    }

    if (!write_file(path, buf)) {
        std::fprintf(stderr, "ftlc-bind: failed to write %s\n", path);
        return 1;
    }
    if (verbose) {
        std::printf("ftlc-bind: patched %s (+%zu dylib(s), bind=%u bytes, sig=%zu bytes)\n",
                    path, new_dylibs.size(), di.bind_size, sig_size);
    }
    return 0;
}
