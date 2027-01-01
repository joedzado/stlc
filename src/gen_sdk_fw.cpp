// gen_sdk_fw: scrapes MacOSX.sdk + embedded project frameworks to generate:
//   1. <out_dir>/sdk_classes.txt    (all Obj-C @interface / @protocol names)
//   2. <out_dir>/sdk_selectors.txt  (selector -> normalized C++ return type)
//   3. <out_dir>/AppleSDK_gen.hpp   (all class aliases, enums/constants, extern data & function shims)
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <thread>
#include <tuple>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

static std::string read_all(const fs::path& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) return {};
    struct stat st {};
    std::string out;
    if (fstat(fileno(f), &st) == 0 && st.st_size >= 0) {
        out.resize(static_cast<std::size_t>(st.st_size));
        if (st.st_size > 0) {
            out.resize(std::fread(out.data(), 1, static_cast<std::size_t>(st.st_size), f));
        }
        std::fclose(f);
        return out;
    }
    char buf[8192];
    while (const std::size_t n = std::fread(buf, 1, sizeof(buf), f)) out.append(buf, n);
    std::fclose(f);
    return out;
}

static void write_all(const fs::path& p, const std::string& data) {
    FILE* f = std::fopen(p.c_str(), "wb");
    if (!f) return;
    if (!data.empty()) std::fwrite(data.data(), 1, data.size(), f);
    std::fclose(f);
}

static std::string strip_comments(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    std::size_t i = 0;
    while (i < src.size()) {
        if (src[i] == '"') {
            out += src[i++];
            while (i < src.size() && src[i] != '"') {
                if (src[i] == '\\' && i + 1 < src.size()) out += src[i++];
                out += src[i++];
            }
            if (i < src.size()) out += src[i++];
        } else if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
        } else if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            if (i + 1 < src.size()) i += 2;
        } else {
            out += src[i++];
        }
    }
    return out;
}

static bool is_id_start(unsigned char c) { return std::isalpha(c) || c == '_'; }
static bool is_id_cont(unsigned char c) { return std::isalnum(c) || c == '_'; }

static std::string trim(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

static std::string compact(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) if (!std::isspace(static_cast<unsigned char>(c))) out += c;
    return out;
}

static bool is_cpp_keyword(std::string_view s) {
    static const std::unordered_set<std::string_view> kKw = {
        "alignas","alignof","and","and_eq","asm","auto","bitand","bitor","bool","break","case",
        "catch","char","char8_t","char16_t","char32_t","class","compl","concept","const","consteval",
        "constexpr","constinit","const_cast","continue","co_await","co_return","co_yield","decltype",
        "default","delete","do","double","dynamic_cast","else","enum","explicit","export","extern",
        "false","float","for","friend","goto","if","inline","int","long","mutable","namespace","new",
        "noexcept","not","not_eq","nullptr","operator","or","or_eq","private","protected","public",
        "register","reinterpret_cast","requires","return","short","signed","sizeof","static",
        "static_assert","static_cast","struct","switch","template","this","thread_local","throw",
        "true","try","typedef","typeid","typename","union","unsigned","using","virtual","void",
        "volatile","wchar_t","while","xor","xor_eq","id","Class","SEL","IMP","BOOL","YES","NO",
        "nil","Nil","NULL","EOF","errno","stdin","stdout","stderr","signal","exit","free","abort",
        "open","close","read","write","select","accept","bind","listen","connect","send","recv",
        "time","clock","div","abs","min","max","log","sin","cos","tan","pow","sqrt","floor","ceil",
        "round","trunc","fabs","fmod","exp","hypot","atan2","asin","acos","atan","sinh","cosh",
        "tanh","index","rindex","link","unlink","remove","rename","remove","pipe","dup","fork",
        "stat","fstat","lstat","chmod","chown","mkdir","rmdir","chdir","getcwd","access","sync",
        "sleep","usleep","alarm","pause","kill","raise","wait","waitpid","system","popen","getenv",
        "setenv","unsetenv","putenv","malloc","calloc","realloc","printf","fprintf","sprintf",
        "snprintf","scanf","sscanf","puts","fputs","gets","fgets","fopen","fclose","fread","fwrite",
        "fseek","ftell","rewind","fflush","ferror","feof","clearerr","fileno","isatty","ttyname",
        "ioctl","fcntl","mmap","munmap","mprotect","msync","madvise","shm_open","shm_unlink",
        "socket","setsockopt","getsockopt","getsockname","getpeername","shutdown","poll","kqueue",
        "kevent","pthread_t","size_t","ssize_t","ptrdiff_t","intptr_t","uintptr_t","off_t","pid_t",
        "uid_t","gid_t","mode_t","dev_t","ino_t","nlink_t","time_t","useconds_t","suseconds_t",
        "int8_t","int16_t","int32_t","int64_t","uint8_t","uint16_t","uint32_t","uint64_t",
        "NSObject","NSString","NSArray","NSDictionary","NSNumber","NSData","NSDate","NSError",
        "NSURL","NSSet","NSValue","NSNull","NSRange","NSPoint","NSSize","NSRect","CGPoint",
        "CGSize","CGRect","CGFloat","NSInteger","NSUInteger","NSEdgeInsets","CGAffineTransform",
        "CATransform3D","CFStringRef","CFTypeRef","CFAllocatorRef","CFArrayRef","CFDictionaryRef",
        "CFDataRef","CFURLRef","CFNumberRef","CFBooleanRef","CFIndex","CFOptionFlags","OSStatus",
        "OSType","FourCharCode","UniChar","UTF8Char","UTF16Char","UTF32Char","Boolean","Byte",
        "SignedByte","Fixed","Fract","Float32","Float64","SInt8","SInt16","SInt32","SInt64",
        "UInt8","UInt16","UInt32","UInt64","Protocol","Object","kCFStringEncodingUTF8",
        "CFStringEncoding","CFStringBuiltInEncodings","NSMutableString","NSMutableArray",
        "NSMutableDictionary","NSMutableData","NSMutableSet","NSAutoreleasePool","NSBundle",
        "NSFileManager","NSProcessInfo","NSRunLoop","NSTimer","NSNotification","NSNotificationCenter",
        "NSThread","NSEnumerator","NSIndexSet","NSCharacterSet","NSLocale","NSCalendar",
        "NSDateFormatter","NSJSONSerialization","NSURLSession","NSURLRequest","NSMutableURLRequest",
        "NSURLResponse","NSHTTPURLResponse","NSUserDefaults","NSException","NSLock","NSRecursiveLock",
        "NSCondition","NSOperation","NSOperationQueue","NSAttributedString","NSMutableAttributedString",
        "NSRegularExpression","NSUUID","NSOperatingSystemVersion","MTLOrigin","MTLSize","MTLRegion",
        "MTLViewport","MTLClearColor","CGVector","CFTypeID","CFHashCode","OSErr","unichar",
        "NSPointPointer","NSPointArray","NSSizePointer","NSRectPointer","NSRectArray","NSRangePointer",
        "CGColorRef","CGColorSpaceRef","CGContextRef","CGImageRef","CGPathRef","CGMutablePathRef",
        "CGFontRef","CGDataProviderRef","CGGradientRef","CGEventRef","CGEventSourceRef",
        "CGDirectDisplayID","CGWindowID","CGGlyph","CTFontRef","CTLineRef","CTRunRef",
        "CTFramesetterRef","CTFontDescriptorRef","CFMutableStringRef","CFMutableArrayRef",
        "CFMutableDictionaryRef","CFErrorRef","CFRunLoopRef","CFRunLoopSourceRef","CFRunLoopTimerRef",
        "CFBundleRef","CFUUIDRef","CFNotificationCenterRef","SecCertificateRef","SecIdentityRef",
        "SecKeyRef","SecTrustRef","SecAccessRef","SecKeychainItemRef","SecKeychainRef",
        "SecCodeRef","SecStaticCodeRef","NSTimeInterval","CFTimeInterval","CFAbsoluteTime",
        "dispatch_queue_t","dispatch_group_t","dispatch_semaphore_t","dispatch_source_t",
        "dispatch_data_t","dispatch_time_t","dispatch_block_t","os_log_t","Ivar","Method",
        "objc_property_t","NSNotFound","NSIntegerMax","NSIntegerMin","NSUIntegerMax"
    };
    return kKw.contains(s);
}

static std::string normalize_ret_type(std::string_view raw_in,
                                      const std::unordered_set<std::string>* string_typedefs = nullptr) {
    // Strip Obj-C qualifiers and generics
    std::string cleaned;
    cleaned.reserve(raw_in.size());
    std::size_t i = 0;
    while (i < raw_in.size()) {
        if (raw_in[i] == '<') {
            int d = 1;
            ++i;
            while (i < raw_in.size() && d > 0) {
                if (raw_in[i] == '<') ++d;
                else if (raw_in[i] == '>') --d;
                ++i;
            }
            continue;
        }
        if (is_id_start(static_cast<unsigned char>(raw_in[i]))) {
            std::size_t s = i;
            while (i < raw_in.size() && is_id_cont(static_cast<unsigned char>(raw_in[i]))) ++i;
            std::string_view tok = raw_in.substr(s, i - s);
            if (tok == "nullable" || tok == "_Nullable" || tok == "nonnull" || tok == "_Nonnull" ||
                tok == "__nullable" || tok == "__nonnull" || tok == "null_unspecified" ||
                tok == "__kindof" || tok == "oneway" || tok == "in" || tok == "out" ||
                tok == "inout" || tok == "bycopy" || tok == "byref" || tok == "__strong" ||
                tok == "__weak" || tok == "__unsafe_unretained" || tok == "__autoreleasing" ||
                tok == "IBAction" || tok == "IBOutlet" || tok == "const" ||
                tok == "NS_RETURNS_INNER_POINTER" || tok == "NS_RETURNS_RETAINED" ||
                tok == "NS_RETURNS_NOT_RETAINED" || tok == "CF_RETURNS_RETAINED" ||
                tok == "CF_RETURNS_NOT_RETAINED") {
                continue;
            }
            if (!cleaned.empty()) cleaned += ' ';
            cleaned += tok;
        } else {
            cleaned += raw_in[i++];
        }
    }
    std::string c = compact(cleaned);
    if (c.empty() || c == "void") return "void";
    if (c == "NSRect" || c == "CGRect") return "NSRect";
    if (c == "NSPoint" || c == "CGPoint") return "NSPoint";
    if (c == "NSSize" || c == "CGSize") return "NSSize";
    if (c == "NSRange") return "NSRange";
    if (c == "NSEdgeInsets") return "NSEdgeInsets";
    if (c == "CGAffineTransform") return "CGAffineTransform";
    if (c == "CATransform3D") return "CATransform3D";
    if (c == "NSOperatingSystemVersion") return "NSOperatingSystemVersion";
    if (c == "NSDecimal") return "NSDecimal";
    if (c == "BOOL" || c == "bool" || c == "Boolean") return "signed char";
    if (c == "double" || c == "CGFloat" || c == "NSTimeInterval" || c == "CFTimeInterval") return "double";
    if (c == "float") return "float";
    if (c == "longlong") return "long long";
    if (c == "unsignedlonglong") return "unsigned long long";
    if (c == "NSInteger" || c == "long" || c == "CFIndex" || c == "int64_t") return "long";
    if (c == "unichar" || c == "UniChar") return "unsigned short";
    if (c == "NSUInteger" || c == "unsignedlong" || c == "size_t" || c == "uint64_t" ||
        c == "CFOptionFlags") return "unsigned long";
    if (c == "int" || c == "int32_t" || c == "OSStatus" || c == "SInt32") return "int";
    if (c == "unsignedint" || c == "uint32_t" || c == "OSType" || c == "FourCharCode" || c == "UInt32") return "unsigned int";
    if (c == "short" || c == "int16_t") return "short";
    if (c == "unsignedshort" || c == "uint16_t") return "unsigned short";
    if (c == "char*" || c == "constchar*") return "const char*";
    if (c == "CGFloat*" || c == "constCGFloat*" || c == "double*" || c == "constdouble*") return "const double*";
    if (c == "void*" || c == "constvoid*" ||
        c == "unsignedchar*" || c == "constunsignedchar*" ||
        c == "uint8_t*" || c == "constuint8_t*" ||
        c == "int32_t*" || c == "constint32_t*" ||
        c == "int*" || c == "constint*" ||
        c == "NSStringEncoding*" || c == "constNSStringEncoding*" ||
        c == "float*" || c == "constfloat*") {
        return "::ftlc_objc::AnyVoidPtr";
    }
    if (c.contains('*') || c == "id" || c == "instancetype" || c == "Class" || c == "SEL" ||
        c == "ObjectType" || c == "KeyType" || c == "ValueType" || c == "ItemType" ||
        c == "ElementType" || c == "FirstType" || c == "SecondType" || c == "ThirdType" ||
        c == "T" || c == "U" ||
        c == "NSModalSession" || c == "IMP" || c == "Ivar" || c == "Method" ||
        c == "dispatch_queue_t" || c == "dispatch_data_t" || c == "dispatch_group_t" ||
        c == "dispatch_semaphore_t" || c == "dispatch_source_t" || c == "dispatch_io_t" ||
        c == "os_log_t" || c.ends_with("Ref") ||
        (string_typedefs && string_typedefs->contains(c))) {
        return "::ftlc_objc::id";
    }
    // Non-pointer integer enum types (e.g. NSWindowStyleMask, NSControlStateValue, MTLPixelFormat)
    return "long";
}

// Higher priority wins when multiple frameworks define the same selector name
static int ret_priority(std::string_view r) {
    if (r == "NSRect" || r == "NSPoint" || r == "NSSize" || r == "NSRange" ||
        r == "NSEdgeInsets" || r == "CGAffineTransform" || r == "CATransform3D" ||
        r == "NSOperatingSystemVersion" || r == "NSDecimal") return 10;
    if (r == "double" || r == "float") return 9;
    if (r == "const char*" || r == "const double*" || r == "::ftlc_objc::AnyVoidPtr") return 8;
    if (r == "::ftlc_objc::id") return 7;
    if (r == "unsigned long" || r == "long" || r == "int" || r == "unsigned int" || r == "signed char") return 5;
    if (r == "void") return 3;
    return 1;
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: gen_sdk_fw <sdk_path> <project_root> <out_dir>\n");
        return 2;
    }
    const fs::path sdk(argv[1]);
    const fs::path project_root(argv[2]);
    const fs::path out_dir(argv[3]);
    const fs::path exe_dir = fs::weakly_canonical(argv[0]).parent_path();
    const fs::path stlc_root = exe_dir.parent_path();
    fs::create_directories(out_dir);

    const std::vector<std::string> sys_fws = {
        "Foundation", "AppKit", "UIKit", "CoreFoundation", "CoreGraphics", "CoreText",
        "QuartzCore", "Metal", "MetalKit", "MetalPerformanceShaders", "WebKit", "CoreData",
        "Security", "UniformTypeIdentifiers", "UserNotifications", "OpenDirectory",
        "SystemConfiguration", "IOKit", "ImageIO", "CoreVideo", "CoreImage",
        "NaturalLanguage", "ScriptingBridge", "AVFoundation", "AVFAudio", "AudioToolbox",
        "GLKit", "OpenGLES", "SceneKit", "SpriteKit", "ARKit", "VisionKit", "OSLog",
        "EventKit", "EventKitUI", "CloudKit", "CoreBluetooth", "CoreNFC", "PushToTalk", "ActivityKit",
        "Carbon", "Quartz", "CoreServices", "ApplicationServices",
        "Contacts", "ContactsUI", "CoreLocation", "ScreenCaptureKit", "LocalAuthentication",
        "QuickLookUI", "QuickLook", "AVKit", "VideoToolbox", "CoreMedia", "JavaScriptCore",
        "ColorSync", "CallKit", "CoreTelephony", "MessageUI", "PassKit", "Photos",
        "PhotosUI", "PushKit", "SafariServices", "StoreKit", "CoreMotion", "CoreHaptics",
        "CoreSpotlight", "Intents", "LinkPresentation", "MapKit", "MediaPlayer",
        "MobileCoreServices", "MultipeerConnectivity", "Network", "ReplayKit", "Speech",
        "Vision", "WatchConnectivity", "WidgetKit", "SwiftUI", "Combine", "Accelerate",
        "CoreAudio", "CoreML", "AuthenticationServices", "BackgroundTasks", "CryptoKit",
        "DeviceCheck", "FileProvider", "GameController", "MetricKit", "PDFKit", "PencilKit"
    };

    unsigned nt = std::thread::hardware_concurrency();
    if (nt == 0) nt = 8;

    std::vector<std::vector<fs::path>> fw_hdrs(sys_fws.size());
    std::vector<fs::path> tp_dirs;
    {
        std::thread proj_th([&]() {
            if (!project_root.empty() && fs::exists(project_root)) {
                for (auto it = fs::recursive_directory_iterator(project_root, fs::directory_options::skip_permission_denied);
                     it != fs::recursive_directory_iterator(); ++it) {
                    if (!it->is_directory()) continue;
                    const std::string fn = it->path().filename().string();
                    if (fn == ".git" || fn == "build" || fn == "DerivedData" || fn == "submodules" || fn == "docs") {
                        it.disable_recursion_pending();
                        continue;
                    }
                    if (it->path().extension() == ".framework") {
                        fs::path hdrs = it->path() / "Headers";
                        if (fs::exists(hdrs)) tp_dirs.push_back(hdrs);
                        it.disable_recursion_pending();
                    }
                }
                std::sort(tp_dirs.begin(), tp_dirs.end());
            }
        });
        std::atomic<std::size_t> fnext{0};
        const unsigned fnt = std::min<unsigned>(nt, static_cast<unsigned>(sys_fws.size()));
        std::vector<std::thread> fpool;
        fpool.reserve(fnt);
        for (unsigned t = 0; t < fnt; ++t) {
            fpool.emplace_back([&]() {
                while (true) {
                    const std::size_t fi = fnext.fetch_add(1, std::memory_order_relaxed);
                    if (fi >= sys_fws.size()) break;
                    fs::path base = sdk / "System/Library/Frameworks" / (sys_fws[fi] + ".framework");
                    std::error_code ec;
                    if (!fs::exists(base, ec)) continue;
                    auto& dst = fw_hdrs[fi];
                    for (auto it = fs::recursive_directory_iterator(base, fs::directory_options::skip_permission_denied | fs::directory_options::follow_directory_symlink, ec);
                         !ec && it != fs::recursive_directory_iterator(); ++it) {
                        if (it->is_regular_file(ec) && it->path().extension() == ".h") {
                            dst.push_back(it->path());
                        }
                    }
                    std::sort(dst.begin(), dst.end());
                }
            });
        }
        for (auto& th : fpool) th.join();
        proj_th.join();
    }

    std::vector<std::pair<fs::path, bool>> header_files;
    for (std::size_t fi = 0; fi < sys_fws.size(); ++fi) {
        const bool is_core = (fi < 2);  // Foundation, AppKit take priority for global selector return types
        for (const auto& hp : fw_hdrs[fi]) {
            header_files.emplace_back(hp, is_core);
        }
    }
    for (const auto& d : tp_dirs) {
        for (auto it = fs::recursive_directory_iterator(d, fs::directory_options::skip_permission_denied);
             it != fs::recursive_directory_iterator(); ++it) {
            if (it->is_regular_file() && it->path().extension() == ".h") {
                header_files.emplace_back(it->path(), false);
            }
        }
    }

    std::unordered_set<std::string> classes;
    std::unordered_set<std::string> protocols;
    std::unordered_map<std::string, std::string> selectors;
    std::unordered_set<std::string> core_selectors;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selectors;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_selector_ret_cls;
    std::unordered_map<std::string, std::string> selector_ret_cls;
    std::unordered_map<std::string, std::string> class_super_map;
    struct SdkPropRec {
        std::string name;
        std::string gsel;
        std::string raw_type;
        bool is_readonly = false;
        bool is_class = false;
    };
    struct SdkMethodRec {
        bool is_class = false;
        std::string sel;
        std::string raw_ret;
        int nargs = 0;
    };
    std::unordered_map<std::string, std::vector<SdkPropRec>> sdk_class_props;
    std::unordered_map<std::string, std::vector<SdkMethodRec>> sdk_class_methods;

    auto extract_ret_class = [](std::string_view raw_in) -> std::string {
        // Extract class/protocol name from `SomeCls *` or `id<SomeProto>`
        std::string s = trim(raw_in);
        if (s.starts_with("id")) {
            auto lt = s.find('<');
            auto gt = (lt != std::string::npos) ? s.find('>', lt) : std::string::npos;
            if (lt != std::string::npos && gt != std::string::npos) {
                std::size_t a = lt + 1;
                while (a < gt && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
                std::size_t b = a;
                while (b < gt && is_id_cont(static_cast<unsigned char>(s[b]))) ++b;
                if (b > a) return s.substr(a, b - a);
            }
            return {};
        }
        if (!s.contains('*')) return {};
        std::string last;
        std::size_t i = 0;
        while (i < s.size() && s[i] != '*') {
            if (s[i] == '<') {
                int d = 1; ++i;
                while (i < s.size() && d > 0) { if (s[i] == '<') ++d; else if (s[i] == '>') --d; ++i; }
                continue;
            }
            if (is_id_start(static_cast<unsigned char>(s[i]))) {
                std::size_t st = i;
                while (i < s.size() && is_id_cont(static_cast<unsigned char>(s[i]))) ++i;
                std::string_view tok(s.data() + st, i - st);
                if (tok != "nullable" && tok != "_Nullable" && tok != "nonnull" && tok != "_Nonnull" &&
                    tok != "__nullable" && tok != "__nonnull" && tok != "__kindof" && tok != "const" &&
                    tok != "struct" && tok != "unsigned" && tok != "signed" && tok != "void" &&
                    tok != "char" && tok != "int" && tok != "long" && tok != "short" && tok != "float" &&
                    tok != "double" && tok != "CGFloat" && tok != "uint8_t" && tok != "int32_t") {
                    last = std::string(tok);
                }
            } else ++i;
        }
        return last;
    };
    std::unordered_map<std::string, std::string> enum_types;     // enum_name -> underlying C type
    std::unordered_map<std::string, std::vector<std::string>> sdk_enum_members; // enum_name -> raw enumerator names
    std::unordered_set<std::string> string_typedefs;             // e.g. NSNotificationName, NSAttributedStringKey
    std::unordered_set<std::string> extern_id_consts;            // e.g. NSFontAttributeName, NSPasteboardTypeString
    std::unordered_set<std::string> extern_void_id_blocks;       // e.g. extern void (^gNMSSHTraceCallback)(NSData *);
    std::unordered_set<std::string> enum_consts;                 // enumerator names (parsed values kept if simple)
    std::unordered_map<std::string, std::string> enum_values;    // enumerator -> value expr
    std::vector<std::pair<std::string, std::string>> global_deferred_aliases;

    auto record_sel = [&](const std::string& cls_name, const std::string& sel, const std::string& rty, bool is_core) {
        if (sel.empty()) return;
        if (!cls_name.empty()) {
            class_selectors[cls_name][sel] = rty;
        }
        auto it = selectors.find(sel);
        if (it == selectors.end()) {
            selectors[sel] = rty;
            if (is_core) core_selectors.insert(sel);
        } else if (is_core) {
            if (!core_selectors.contains(sel) || ret_priority(rty) > ret_priority(it->second)) {
                selectors[sel] = rty;
                core_selectors.insert(sel);
            }
        } else if (!core_selectors.contains(sel) && ret_priority(rty) > ret_priority(it->second)) {
            selectors[sel] = rty;
        }
    };

    std::vector<std::string> stripped_srcs(header_files.size());
    struct Pass0Slot {
        std::vector<std::string> classes;
        std::vector<std::string> protocols;
        std::vector<std::pair<std::string, std::string>> swift_named;
        std::vector<std::string> str_typedefs;
    };
    std::vector<Pass0Slot> p0_slots(header_files.size());
    if (!header_files.empty()) {
        std::atomic<std::size_t> hnext{0};
        const unsigned hnt = std::min<unsigned>(nt, static_cast<unsigned>(header_files.size()));
        std::vector<std::thread> hpool;
        hpool.reserve(hnt);
        for (unsigned t = 0; t < hnt; ++t) {
            hpool.emplace_back([&]() {
                while (true) {
                    const std::size_t si_idx = hnext.fetch_add(1, std::memory_order_relaxed);
                    if (si_idx >= header_files.size()) break;
                    stripped_srcs[si_idx] = strip_comments(read_all(header_files[si_idx].first));
                    const std::string& src = stripped_srcs[si_idx];
                    auto& dst = p0_slots[si_idx];
                    for (const char* skw : {"SWIFT_CLASS_NAMED(\"", "SWIFT_PROTOCOL_NAMED(\""}) {
                        const std::size_t slen = std::strlen(skw);
                        std::size_t sp = 0;
                        while ((sp = src.find(skw, sp)) != std::string::npos) {
                            sp += slen;
                            std::size_t eq = src.find('"', sp);
                            if (eq == std::string::npos || eq <= sp) break;
                            std::string sn = src.substr(sp, eq - sp);
                            if (auto dot = sn.rfind('.'); dot != std::string::npos) sn = sn.substr(dot + 1);
                            bool valid = !sn.empty() && is_id_start(static_cast<unsigned char>(sn[0]));
                            for (char ch : sn) if (!is_id_cont(static_cast<unsigned char>(ch))) { valid = false; break; }
                            if (valid) {
                                if (skw[6] == 'P') dst.protocols.push_back(std::move(sn));
                                else {
                                    auto at_if = src.find("@interface", eq);
                                    if (at_if != std::string::npos && at_if - eq < 160) {
                                        std::size_t ip = at_if + 10;
                                        while (ip < src.size() && std::isspace(static_cast<unsigned char>(src[ip]))) ++ip;
                                        std::size_t ie = ip;
                                        while (ie < src.size() && is_id_cont(static_cast<unsigned char>(src[ie]))) ++ie;
                                        if (ie > ip) {
                                            std::string objc_n = src.substr(ip, ie - ip);
                                            if (objc_n != sn) dst.swift_named.emplace_back(sn, std::move(objc_n));
                                        }
                                    }
                                    dst.classes.push_back(std::move(sn));
                                }
                            }
                            sp = eq + 1;
                        }
                    }
                    const std::size_t n = src.size();
                    for (std::size_t pos = 0; pos < n; ) {
                        std::size_t td = src.find("typedef", pos);
                        if (td == std::string::npos) break;
                        pos = td + 7;
                        if (td > 0 && is_id_cont(static_cast<unsigned char>(src[td - 1]))) continue;
                        if (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) continue;
                        while (pos < n && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
                        if (src.compare(pos, 8, "NSString") == 0) {
                            std::size_t semi = src.find(';', pos);
                            if (semi != std::string::npos && semi - pos < 160) {
                                std::string tail = trim(std::string_view(src).substr(pos + 8, semi - (pos + 8)));
                                if (!tail.empty() && tail[0] == '*') {
                                    std::size_t p2 = 1;
                                    while (p2 < tail.size() && std::isspace(static_cast<unsigned char>(tail[p2]))) ++p2;
                                    std::size_t ne = p2;
                                    while (ne < tail.size() && is_id_cont(static_cast<unsigned char>(tail[ne]))) ++ne;
                                    if (ne > p2) {
                                        std::string tname = tail.substr(p2, ne - p2);
                                        if (!is_cpp_keyword(tname) && tname.size() > 3) dst.str_typedefs.push_back(std::move(tname));
                                    }
                                }
                            }
                        }
                    }
                }
            });
        }
        for (auto& th : hpool) th.join();
    }
    std::unordered_map<std::string, std::string> swift_named_to_objc;
    for (auto& sl : p0_slots) {
        for (auto& c : sl.classes) classes.insert(std::move(c));
        for (auto& p : sl.protocols) protocols.insert(std::move(p));
        for (auto& [sn, on] : sl.swift_named) swift_named_to_objc[sn] = std::move(on);
        for (auto& st : sl.str_typedefs) string_typedefs.insert(std::move(st));
    }
    p0_slots.clear();

    struct Pass1Slot {
        std::vector<std::string> classes;
        std::vector<std::string> protocols;
        std::vector<std::pair<std::string, std::string>> class_super;
        std::vector<std::tuple<std::string, std::string, std::string>> sels;
        std::vector<std::tuple<std::string, std::string, std::string>> ret_cls;
        std::vector<std::pair<std::string, SdkPropRec>> props;
        std::vector<std::pair<std::string, SdkMethodRec>> methods;
        std::vector<std::pair<std::string, std::string>> enum_types;
        std::vector<std::pair<std::string, std::string>> sdk_enum_members;
        std::vector<std::pair<std::string, std::string>> enum_defs;
        std::vector<std::pair<std::string, std::string>> deferred_aliases;
        std::vector<std::string> str_typedefs;
        std::vector<std::pair<std::string, std::string>> anon_enum_defs;
        std::vector<std::string> extern_ids;
        std::vector<std::string> extern_blocks;
    };
    std::vector<Pass1Slot> p1_slots(stripped_srcs.size());
    if (!stripped_srcs.empty()) {
        std::atomic<std::size_t> p1next{0};
        const unsigned p1nt = std::min<unsigned>(nt, static_cast<unsigned>(stripped_srcs.size()));
        std::vector<std::thread> p1pool;
        p1pool.reserve(p1nt);
        for (unsigned t = 0; t < p1nt; ++t) {
            p1pool.emplace_back([&]() {
                while (true) {
                    const std::size_t si_idx = p1next.fetch_add(1, std::memory_order_relaxed);
                    if (si_idx >= stripped_srcs.size()) break;
                    const std::string& src = stripped_srcs[si_idx];
                    auto& dst = p1_slots[si_idx];
                    const std::size_t n = src.size();

                    // 1. Scan @interface / @protocol / @class
                    for (std::size_t pos = 0; pos < n; ) {
                        std::size_t at = src.find('@', pos);
                        if (at == std::string::npos) break;
                        pos = at + 1;
                        std::size_t ks = pos;
                        while (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) ++pos;
                        std::string_view kw = std::string_view(src).substr(ks, pos - ks);
                        if (kw == "interface" || kw == "protocol") {
                            while (pos < n && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
                            std::size_t ns = pos;
                            while (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) ++pos;
                            std::string cur_cls;
                            if (pos > ns) {
                                cur_cls = src.substr(ns, pos - ns);
                                if (kw == "interface") {
                                    dst.classes.push_back(cur_cls);
                                    std::size_t sp = pos;
                                    while (sp < n && std::isspace(static_cast<unsigned char>(src[sp]))) ++sp;
                                    if (sp < n && src[sp] == '<') {
                                        int ad = 1; ++sp;
                                        while (sp < n && ad > 0) { if (src[sp] == '<') ++ad; else if (src[sp] == '>') --ad; ++sp; }
                                        while (sp < n && std::isspace(static_cast<unsigned char>(src[sp]))) ++sp;
                                    }
                                    if (sp < n && src[sp] == ':') {
                                        ++sp;
                                        while (sp < n && std::isspace(static_cast<unsigned char>(src[sp]))) ++sp;
                                        std::size_t ss = sp;
                                        while (sp < n && is_id_cont(static_cast<unsigned char>(src[sp]))) ++sp;
                                        if (sp > ss) dst.class_super.emplace_back(cur_cls, src.substr(ss, sp - ss));
                                    }
                                } else {
                                    dst.protocols.push_back(cur_cls);
                                }
                            }
                            std::size_t p2 = pos;
                            while (p2 < n && std::isspace(static_cast<unsigned char>(src[p2]))) ++p2;
                            if (kw == "protocol" && p2 < n && (src[p2] == ';' || src[p2] == ',')) continue;
                            std::size_t endp = src.find("@end", pos);
                            if (endp == std::string::npos) continue;

                            std::size_t p = pos;
                            while (p < endp) {
                                while (p < endp && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                                if (p >= endp) break;
                                if (src.compare(p, 9, "@property") == 0) {
                                    p += 9;
                                    std::string getter_override;
                                    bool prop_ro = false;
                                    bool prop_cls = false;
                                    while (p < endp && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                                    if (p < endp && src[p] == '(') {
                                        std::size_t ao = p++;
                                        int d = 1;
                                        while (p < endp && d > 0) {
                                            if (src[p] == '(') ++d;
                                            else if (src[p] == ')') --d;
                                            ++p;
                                        }
                                        std::string attrs = src.substr(ao + 1, (p - 1) - ao - 1);
                                        if (attrs.contains("readonly")) prop_ro = true;
                                        if (attrs.contains("class")) prop_cls = true;
                                        if (auto gp = attrs.find("getter="); gp != std::string::npos) {
                                            std::size_t gs = gp + 7;
                                            while (gs < attrs.size() && std::isspace(static_cast<unsigned char>(attrs[gs]))) ++gs;
                                            std::size_t ge = gs;
                                            while (ge < attrs.size() && is_id_cont(static_cast<unsigned char>(attrs[ge]))) ++ge;
                                            if (ge > gs) getter_override = attrs.substr(gs, ge - gs);
                                        }
                                    }
                                    std::size_t semi = src.find(';', p);
                                    if (semi == std::string::npos || semi > endp) break;
                                    std::string decl = trim(std::string_view(src).substr(p, semi - p));
                                    for (const char* mac : {"API_", "NS_AVAILABLE", "NS_DEPRECATED", "NS_SWIFT", "MAC_OS", "__attribute__", "CF_SWIFT",
                                                            "NS_RETURNS_INNER_POINTER", "NS_RETURNS_RETAINED", "NS_AUTOMATED_REFCOUNT_UNAVAILABLE",
                                                            "NS_CLASS_AVAILABLE", "NS_UNAVAILABLE", "_NS_", "CF_RETURNS_", "AVF_", "WK_", "MTL_", "CA_", "SWIFT_"}) {
                                        if (auto mp = decl.find(mac); mp != std::string::npos) {
                                            decl = trim(std::string_view(decl).substr(0, mp));
                                        }
                                    }
                                    while (!decl.empty()) {
                                        std::size_t ei2 = decl.size();
                                        while (ei2 > 0 && std::isspace(static_cast<unsigned char>(decl[ei2 - 1]))) --ei2;
                                        std::size_t si2 = ei2;
                                        while (si2 > 0 && is_id_cont(static_cast<unsigned char>(decl[si2 - 1]))) --si2;
                                        if (si2 == 0 || si2 == ei2) break;
                                        std::string_view last_tok = std::string_view(decl).substr(si2, ei2 - si2);
                                        bool all_caps_macro = last_tok.size() >= 4 && last_tok.contains('_');
                                        for (char ch : last_tok) {
                                            if (!(std::isupper(static_cast<unsigned char>(ch)) || std::isdigit(static_cast<unsigned char>(ch)) || ch == '_')) {
                                                all_caps_macro = false;
                                                break;
                                            }
                                        }
                                        if (!all_caps_macro) break;
                                        decl = trim(std::string_view(decl).substr(0, si2));
                                    }
                                    if (!decl.contains('(')) {
                                        std::size_t ei = decl.size();
                                        while (ei > 0 && std::isspace(static_cast<unsigned char>(decl[ei - 1]))) --ei;
                                        std::size_t si = ei;
                                        while (si > 0 && is_id_cont(static_cast<unsigned char>(decl[si - 1]))) --si;
                                        if (si < ei) {
                                            std::string pname = decl.substr(si, ei - si);
                                            std::string_view raw_pt = std::string_view(decl).substr(0, si);
                                            std::string ptype = normalize_ret_type(raw_pt, &string_typedefs);
                                            std::string gsel = getter_override.empty() ? pname : getter_override;
                                            dst.sels.emplace_back(cur_cls, gsel, ptype);
                                            std::string rcls = extract_ret_class(raw_pt);
                                            if (!rcls.empty()) dst.ret_cls.emplace_back(cur_cls, gsel, rcls);
                                            if (!cur_cls.empty() && pname != "raw") {
                                                dst.props.emplace_back(cur_cls, SdkPropRec{
                                                    pname, gsel, rcls.empty() ? ptype : (rcls + "*"), prop_ro, prop_cls
                                                });
                                            }
                                            std::string setter = "set" + std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(pname[0])))) + pname.substr(1) + ":";
                                            dst.sels.emplace_back(cur_cls, std::move(setter), "void");
                                        }
                                    }
                                    p = semi + 1;
                                    continue;
                                }
                                if ((src[p] == '-' || src[p] == '+') && p + 1 < endp) {
                                    const bool is_cls_m = (src[p] == '+');
                                    std::size_t q = p + 1;
                                    while (q < endp && std::isspace(static_cast<unsigned char>(src[q]))) ++q;
                                    if (q < endp && src[q] == '(') {
                                        std::size_t ro = q++;
                                        int d = 1;
                                        while (q < endp && d > 0) {
                                            if (src[q] == '(') ++d;
                                            else if (src[q] == ')') --d;
                                            ++q;
                                        }
                                        std::string_view raw_rt = std::string_view(src).substr(ro + 1, (q - 1) - ro - 1);
                                        std::string rty = normalize_ret_type(raw_rt, &string_typedefs);
                                        std::string rcls = extract_ret_class(raw_rt);
                                        std::size_t semi = src.find(';', q);
                                        if (semi == std::string::npos || semi > endp) break;
                                        std::string sel;
                                        int nargs = 0;
                                        std::size_t cur = q;
                                        while (cur < semi) {
                                            while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                                            if (cur >= semi) break;
                                            if (is_id_start(static_cast<unsigned char>(src[cur]))) {
                                                std::size_t is = cur;
                                                while (cur < semi && is_id_cont(static_cast<unsigned char>(src[cur]))) ++cur;
                                                std::string part = src.substr(is, cur - is);
                                                while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                                                if (cur < semi && src[cur] == ':') {
                                                    sel += part + ":";
                                                    ++nargs;
                                                    ++cur;
                                                    while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                                                    if (cur < semi && src[cur] == '(') {
                                                        int pd = 1; ++cur;
                                                        while (cur < semi && pd > 0) {
                                                            if (src[cur] == '(') ++pd;
                                                            else if (src[cur] == ')') --pd;
                                                            ++cur;
                                                        }
                                                    }
                                                    while (cur < semi && std::isspace(static_cast<unsigned char>(src[cur]))) ++cur;
                                                    while (cur < semi && is_id_cont(static_cast<unsigned char>(src[cur]))) ++cur;
                                                } else if (sel.empty()) {
                                                    sel = part;
                                                    break;
                                                } else {
                                                    break;
                                                }
                                            } else {
                                                break;
                                            }
                                        }
                                        dst.sels.emplace_back(cur_cls, sel, rty);
                                        if (!cur_cls.empty() && !sel.empty()) {
                                            std::string rt_out = (trim(raw_rt) == "instancetype") ? (cur_cls + "*")
                                                               : (rcls.empty() ? rty : (rcls + "*"));
                                            dst.methods.emplace_back(cur_cls, SdkMethodRec{is_cls_m, std::move(sel), std::move(rt_out), nargs});
                                        }
                                        p = semi + 1;
                                        continue;
                                    }
                                }
                                while (p < endp && src[p] != '\n') ++p;
                            }
                            pos = endp + 4;
                        }
                    }

                    // 2. Scan `typedef NS_ENUM(Type, Name) { ... };` and `typedef NS_OPTIONS(...)`
                    for (std::size_t pos = 0; pos < n; ) {
                        std::size_t td = src.find("typedef", pos);
                        if (td == std::string::npos) break;
                        pos = td + 7;
                        if (td > 0 && is_id_cont(static_cast<unsigned char>(src[td - 1]))) continue;
                        if (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) continue;
                        while (pos < n && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;

                        if (src.compare(pos, 7, "NS_ENUM") == 0 || src.compare(pos, 10, "NS_OPTIONS") == 0 ||
                            src.compare(pos, 14, "NS_CLOSED_ENUM") == 0 || src.compare(pos, 7, "CF_ENUM") == 0 ||
                            src.compare(pos, 10, "CF_OPTIONS") == 0 || src.compare(pos, 10, "SWIFT_ENUM") == 0) {
                            std::size_t lp = src.find('(', pos);
                            std::size_t rp = (lp != std::string::npos) ? src.find(')', lp) : std::string::npos;
                            if (rp != std::string::npos && rp - lp < 120) {
                                std::string inside = src.substr(lp + 1, rp - lp - 1);
                                auto comma = inside.find(',');
                                std::string cur_ename;
                                if (comma != std::string::npos) {
                                    std::string uty = trim(std::string_view(inside).substr(0, comma));
                                    std::string rest = trim(std::string_view(inside).substr(comma + 1));
                                    if (auto c2 = rest.find(','); c2 != std::string::npos) rest = trim(std::string_view(rest).substr(0, c2));
                                    std::string ename = rest;
                                    if (!ename.empty() && is_id_start(static_cast<unsigned char>(ename[0])) && !is_cpp_keyword(ename)) {
                                        std::string norm_u = (uty.contains("UInteger") || uty.contains("unsigned") || uty.contains("uint") || uty.contains("OptionFlags"))
                                                                 ? "unsigned long" : "long";
                                        dst.enum_types.emplace_back(ename, norm_u);
                                        cur_ename = ename;
                                    }
                                }
                                std::size_t p = rp + 1;
                                while (p < n && src[p] != '{' && src[p] != ';') ++p;
                                if (p < n && src[p] == '{') {
                                    std::size_t lb = p++;
                                    int d = 1;
                                    while (p < n && d > 0) {
                                        if (src[p] == '{') ++d;
                                        else if (src[p] == '}') --d;
                                        ++p;
                                    }
                                    if (d == 0) {
                                        std::string body = src.substr(lb + 1, (p - 1) - lb - 1);
                                        std::size_t cur = 0;
                                        long long next_val = 0;
                                        while (cur < body.size()) {
                                            int pd = 0;
                                            std::size_t start = cur;
                                            while (cur < body.size() && !(body[cur] == ',' && pd == 0)) {
                                                if (body[cur] == '(') ++pd;
                                                else if (body[cur] == ')') --pd;
                                                ++cur;
                                            }
                                            std::string item = trim(std::string_view(body).substr(start, cur - start));
                                            if (cur < body.size()) ++cur;
                                            if (item.empty() || item[0] == '#') continue;
                                            std::size_t id_e = 0;
                                            while (id_e < item.size() && is_id_cont(static_cast<unsigned char>(item[id_e]))) ++id_e;
                                            if (id_e == 0 || !is_id_start(static_cast<unsigned char>(item[0]))) continue;
                                            std::string cname = item.substr(0, id_e);
                                            if (is_cpp_keyword(cname) || cname.starts_with("_")) continue;
                                            if (!cur_ename.empty()) dst.sdk_enum_members.emplace_back(cur_ename, cname);
                                            std::size_t eq = item.find('=', id_e);
                                            if (eq != std::string::npos) {
                                                std::string val = trim(std::string_view(item).substr(eq + 1));
                                                for (const char* mac : {"API_", "NS_AVAILABLE", "NS_DEPRECATED", "NS_ENUM_DEPRECATED", "NS_SWIFT", "__attribute__", "CF_SWIFT", "MAC_OS"}) {
                                                    if (auto mp = val.find(mac); mp != std::string::npos) {
                                                        val = trim(std::string_view(val).substr(0, mp));
                                                    }
                                                }
                                                bool simple = !val.empty() && val.size() < 64;
                                                for (char ch : val) {
                                                    if (!(std::isdigit(static_cast<unsigned char>(ch)) ||
                                                          (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F') ||
                                                          ch == 'x' || ch == 'X' || ch == 'U' || ch == 'L' || ch == 'u' || ch == 'l' ||
                                                          ch == '(' || ch == ')' || ch == '<' || ch == '>' || ch == '|' ||
                                                          ch == '&' || ch == '+' || ch == '-' || ch == '~' || ch == ' ')) {
                                                        simple = false;
                                                        break;
                                                    }
                                                }
                                                if (simple) {
                                                    char* ep = nullptr;
                                                    long long parsed = std::strtoll(val.c_str(), &ep, 0);
                                                    if (ep && *ep == '\0') next_val = parsed + 1;
                                                    dst.enum_defs.emplace_back(std::move(cname), std::move(val));
                                                } else if (!val.empty() && is_id_start(static_cast<unsigned char>(val[0]))) {
                                                    bool is_ident = true;
                                                    for (char ch : val) if (!is_id_cont(static_cast<unsigned char>(ch))) { is_ident = false; break; }
                                                    if (is_ident) dst.deferred_aliases.emplace_back(std::move(cname), std::move(val));
                                                }
                                            } else {
                                                dst.enum_defs.emplace_back(std::move(cname), std::to_string(next_val++));
                                            }
                                        }
                                    }
                                }
                            }
                            continue;
                        }
                        if (src.compare(pos, 8, "NSString") == 0) {
                            std::size_t semi = src.find(';', pos);
                            if (semi != std::string::npos && semi - pos < 120) {
                                std::string tail = trim(std::string_view(src).substr(pos + 8, semi - (pos + 8)));
                                if (!tail.empty() && tail[0] == '*') {
                                    std::size_t p2 = 1;
                                    while (p2 < tail.size() && std::isspace(static_cast<unsigned char>(tail[p2]))) ++p2;
                                    std::size_t ne = p2;
                                    while (ne < tail.size() && is_id_cont(static_cast<unsigned char>(tail[ne]))) ++ne;
                                    if (ne > p2) {
                                        std::string tname = tail.substr(p2, ne - p2);
                                        if (!is_cpp_keyword(tname) && tname.size() > 3) dst.str_typedefs.push_back(std::move(tname));
                                    }
                                }
                            }
                        }
                    }

                    // 2b. Scan plain anonymous C `enum { ... };`
                    for (std::size_t pos = 0; pos < n; ) {
                        std::size_t ep = src.find("enum", pos);
                        if (ep == std::string::npos) break;
                        pos = ep + 4;
                        if (ep > 0 && is_id_cont(static_cast<unsigned char>(src[ep - 1]))) continue;
                        if (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) continue;
                        std::size_t p = pos;
                        while (p < n && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                        if (p >= n || src[p] != '{') continue;
                        std::size_t lb = p++;
                        int d = 1;
                        while (p < n && d > 0) {
                            if (src[p] == '{') ++d;
                            else if (src[p] == '}') --d;
                            ++p;
                        }
                        if (d != 0) continue;
                        pos = p;
                        std::string body = src.substr(lb + 1, (p - 1) - lb - 1);
                        std::size_t cur = 0;
                        long long next_val = 0;
                        while (cur < body.size()) {
                            int pd = 0;
                            std::size_t start = cur;
                            while (cur < body.size() && !(body[cur] == ',' && pd == 0)) {
                                if (body[cur] == '(') ++pd;
                                else if (body[cur] == ')') --pd;
                                ++cur;
                            }
                            std::string item = trim(std::string_view(body).substr(start, cur - start));
                            if (cur < body.size()) ++cur;
                            if (item.empty() || item[0] == '#') continue;
                            std::size_t id_e = 0;
                            while (id_e < item.size() && is_id_cont(static_cast<unsigned char>(item[id_e]))) ++id_e;
                            if (id_e == 0 || !is_id_start(static_cast<unsigned char>(item[0]))) continue;
                            std::string cname = item.substr(0, id_e);
                            if (is_cpp_keyword(cname) || cname.starts_with("_") || cname.size() < 4) continue;
                            if (!(cname.starts_with("NS") || cname.starts_with("kVK_") || cname.starts_with("CG") ||
                                  cname.starts_with("CF") || cname.starts_with("kCF") || cname.starts_with("kCG"))) continue;
                            std::size_t eq = item.find('=', id_e);
                            if (eq != std::string::npos) {
                                std::string val = trim(std::string_view(item).substr(eq + 1));
                                for (const char* mac : {"API_", "NS_AVAILABLE", "NS_DEPRECATED", "NS_ENUM_DEPRECATED", "NS_SWIFT", "__attribute__", "CF_SWIFT", "MAC_OS"}) {
                                    if (auto mp = val.find(mac); mp != std::string::npos) {
                                        val = trim(std::string_view(val).substr(0, mp));
                                    }
                                }
                                bool simple = !val.empty() && val.size() < 48;
                                for (char ch : val) {
                                    if (!(std::isdigit(static_cast<unsigned char>(ch)) ||
                                          (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F') ||
                                          ch == 'x' || ch == 'X' || ch == 'U' || ch == 'L' || ch == 'u' || ch == 'l' ||
                                          ch == '(' || ch == ')' || ch == '<' || ch == '>' || ch == '|' ||
                                          ch == '&' || ch == '+' || ch == '-' || ch == '~' || ch == ' ')) {
                                        simple = false;
                                        break;
                                    }
                                }
                                if (simple) {
                                    char* ep2 = nullptr;
                                    long long parsed = std::strtoll(val.c_str(), &ep2, 0);
                                    if (ep2 && *ep2 == '\0') next_val = parsed + 1;
                                    dst.anon_enum_defs.emplace_back(std::move(cname), std::move(val));
                                }
                            } else {
                                dst.anon_enum_defs.emplace_back(std::move(cname), std::to_string(next_val++));
                            }
                        }
                    }

                    // 3. Scan `FOUNDATION_EXPORT` / `APPKIT_EXTERN` / `UT_EXPORT` / etc.
                    for (const char* kw : {"APPKIT_EXTERN", "FOUNDATION_EXPORT", "CA_EXTERN", "WK_EXTERN", "MTL_EXTERN", "COREDATA_EXTERN", "UT_EXPORT", "AVF_EXPORT"}) {
                        const std::size_t kwlen = std::strlen(kw);
                        for (std::size_t pos = 0; pos < n; ) {
                            std::size_t p = src.find(kw, pos);
                            if (p == std::string::npos) break;
                            pos = p + kwlen;
                            std::size_t semi = src.find(';', pos);
                            if (semi == std::string::npos || semi - pos > 200) continue;
                            std::string decl = trim(std::string_view(src).substr(pos, semi - pos));
                            std::string head = decl;
                            for (const char* mac : {"API_", "NS_AVAILABLE", "NS_DEPRECATED", "NS_SWIFT", "NS_REFINED_FOR_SWIFT", "__attribute__"}) {
                                if (auto mp = head.find(mac); mp != std::string::npos) head = trim(std::string_view(head).substr(0, mp));
                            }
                            if (head.contains('(')) continue;
                            std::size_t ei = head.size();
                            while (ei > 0 && std::isspace(static_cast<unsigned char>(head[ei - 1]))) --ei;
                            std::size_t si = ei;
                            while (si > 0 && is_id_cont(static_cast<unsigned char>(head[si - 1]))) --si;
                            if (si < ei) {
                                std::string sym = head.substr(si, ei - si);
                                std::string ty = trim(std::string_view(head).substr(0, si));
                                if (!is_cpp_keyword(sym) && sym.size() > 3 &&
                                    (ty.contains("NSString") || ty.contains("UTType") || ty.contains("Name") || ty.contains("Key") ||
                                     ty.contains("Type") || ty.contains("Mode") || ty.contains("Domain") ||
                                     ty.contains("Exception") || ty.contains("Option") || ty.contains("Attribute") ||
                                     ty.contains("Identifier") || ty.contains("NSApplication"))) {
                                    dst.extern_ids.push_back(std::move(sym));
                                }
                            }
                        }
                    }
                    // 3b. Scan `extern void (^ [nullable/_Nullable] sym)(...);`
                    for (std::size_t pos = 0; pos < n; ) {
                        std::size_t p = src.find("extern", pos);
                        if (p == std::string::npos) break;
                        pos = p + 6;
                        if (p > 0 && is_id_cont(static_cast<unsigned char>(src[p - 1]))) continue;
                        if (pos < n && is_id_cont(static_cast<unsigned char>(src[pos]))) continue;
                        std::size_t semi = src.find(';', pos);
                        if (semi == std::string::npos || semi - pos > 160) continue;
                        std::string_view decl = std::string_view(src).substr(pos, semi - pos);
                        std::size_t caret = decl.find("(^");
                        if (caret == std::string_view::npos) continue;
                        std::size_t rp = decl.find(')', caret + 2);
                        if (rp == std::string_view::npos) continue;
                        std::size_t ei = rp;
                        while (ei > caret + 2 && std::isspace(static_cast<unsigned char>(decl[ei - 1]))) --ei;
                        std::size_t si = ei;
                        while (si > caret + 2 && is_id_cont(static_cast<unsigned char>(decl[si - 1]))) --si;
                        if (si < ei) {
                            std::string sym(decl.substr(si, ei - si));
                            if (!is_cpp_keyword(sym) && sym.size() > 3) {
                                dst.extern_blocks.push_back(std::move(sym));
                            }
                        }
                    }
                }
            });
        }
        for (auto& th : p1pool) th.join();
    }
    stripped_srcs.clear();
    stripped_srcs.shrink_to_fit();

    for (std::size_t si_idx = 0; si_idx < p1_slots.size(); ++si_idx) {
        const bool is_core_fw = header_files[si_idx].second;
        auto& sl = p1_slots[si_idx];
        for (auto& c : sl.classes) classes.insert(std::move(c));
        for (auto& p : sl.protocols) protocols.insert(std::move(p));
        for (auto& [sub, sup] : sl.class_super) class_super_map.try_emplace(sub, std::move(sup));
        for (const auto& [cls, sel, rty] : sl.sels) record_sel(cls, sel, rty, is_core_fw);
        for (const auto& [cls, gsel, rcls] : sl.ret_cls) {
            if (!cls.empty()) class_selector_ret_cls[cls][gsel] = rcls;
            if (is_core_fw || !selector_ret_cls.contains(gsel)) selector_ret_cls[gsel] = rcls;
        }
        for (auto& [cls, pr] : sl.props) sdk_class_props[cls].push_back(std::move(pr));
        for (auto& [cls, m] : sl.methods) sdk_class_methods[cls].push_back(std::move(m));
        for (auto& [en, ut] : sl.enum_types) enum_types[en] = std::move(ut);
        for (auto& [en, cn] : sl.sdk_enum_members) sdk_enum_members[en].push_back(std::move(cn));
        for (auto& [cn, val] : sl.enum_defs) {
            enum_consts.insert(cn);
            enum_values[cn] = std::move(val);
        }
        for (auto& [al_name, al_target] : sl.deferred_aliases) {
            if (auto it = enum_values.find(al_target); it != enum_values.end()) {
                enum_consts.insert(al_name);
                enum_values[al_name] = it->second;
            } else {
                global_deferred_aliases.emplace_back(std::move(al_name), std::move(al_target));
            }
        }
        for (auto& st : sl.str_typedefs) string_typedefs.insert(std::move(st));
        for (auto& [cn, val] : sl.anon_enum_defs) {
            if (!enum_consts.contains(cn)) {
                enum_consts.insert(cn);
                enum_values[cn] = std::move(val);
            }
        }
        for (auto& ex : sl.extern_ids) extern_id_consts.insert(std::move(ex));
        for (auto& eb : sl.extern_blocks) extern_void_id_blocks.insert(std::move(eb));
    }
    p1_slots.clear();
    p1_slots.shrink_to_fit();

    // Resolve cross-header enum aliases (e.g. NSNumberFormatterDecimalStyle = kCFNumberFormatterDecimalStyle)
    for (int pass = 0; pass < 3; ++pass) {
        for (const auto& [al_name, al_target] : global_deferred_aliases) {
            if (!enum_consts.contains(al_name)) {
                if (auto it = enum_values.find(al_target); it != enum_values.end()) {
                    enum_consts.insert(al_name);
                    enum_values[al_name] = it->second;
                }
            }
        }
    }

    // Scrape public Swift classes/structs/properties/methods from prebuilt Swift `.framework` Mach-O binaries
    auto map_swift_demangled_type = [&](std::string t) -> std::string {
        t = trim(t);
        if (t.ends_with("?")) t.pop_back();
        if (t.ends_with("!")) t.pop_back();
        t = trim(t);
        if (t.empty() || t == "()" || t == "Swift.Void") return "void";
        if (t == "Swift.String") return "NSString *";
        if (t == "Swift.Bool") return "BOOL";
        if (t == "Swift.Int" || t == "Swift.Int64") return "NSInteger";
        if (t == "Swift.UInt" || t == "Swift.UInt64") return "NSUInteger";
        if (t == "Swift.Int32") return "int";
        if (t == "Swift.Double" || t == "CoreFoundation.CGFloat" || t == "CoreGraphics.CGFloat") return "CGFloat";
        if (t == "Swift.Float") return "float";
        if (t.starts_with("[")) return "NSArray *";
        if (t.contains('(') || t.contains("->") || t.contains('<')) return "id";
        if (auto dot = t.rfind('.'); dot != std::string::npos) t = t.substr(dot + 1);
        t = trim(t);
        if (t == "NSRect" || t == "CGRect" || t == "NSSize" || t == "CGSize" ||
            t == "NSPoint" || t == "CGPoint" || t == "NSRange") return t;
        if (!t.empty() && is_id_start(static_cast<unsigned char>(t[0]))) {
            bool ok = true;
            for (char ch : t) if (!is_id_cont(static_cast<unsigned char>(ch))) { ok = false; break; }
            if (ok) return t + " *";
        }
        return "id";
    };
    static const std::unordered_set<std::string> kSkipSwiftFwCls = {
        "Element", "Result", "Error", "Style", "State", "Type", "Key", "Value",
        "Position", "Range", "Token", "Node", "Line", "Header", "Scanner", "Parser", "Logger"
    };
    std::string swift_demangle_bin = "xcrun swift demangle";
    if (fs::exists("/Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/bin/swift-demangle")) {
        swift_demangle_bin = "/Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/bin/swift-demangle";
    } else if (fs::exists("/Library/Developer/CommandLineTools/usr/bin/swift-demangle")) {
        swift_demangle_bin = "/Library/Developer/CommandLineTools/usr/bin/swift-demangle";
    }
    for (const auto& hdr_dir : tp_dirs) {
        fs::path fw_dir = hdr_dir.parent_path();
        std::string fw_name = fw_dir.stem().string();
        fs::path bin_path = fw_dir / fw_name;
        if (!fs::exists(bin_path)) continue;
        {
            std::string bin_bytes = read_all(bin_path);
            if (!bin_bytes.contains("_$s") && !bin_bytes.contains("$s")) continue;
        }
        std::string cmd = "/usr/bin/nm -gU \"" + bin_path.string() + "\" 2>/dev/null | " + swift_demangle_bin + " 2>/dev/null";
        FILE* pipe = ::popen(cmd.c_str(), "r");
        if (!pipe) continue;
        char buf[4096];
        std::string all_dem;
        while (std::fgets(buf, sizeof(buf), pipe)) all_dem += buf;
        ::pclose(pipe);

        std::istringstream iss(all_dem);
        std::string ln;
        std::string mod_pfx = fw_name + ".";
        while (std::getline(iss, ln)) {
            auto sp1 = ln.find(' ');
            if (sp1 == std::string::npos) continue;
            auto sp2 = ln.find(' ', sp1 + 1);
            if (sp2 == std::string::npos) continue;
            std::string sym = trim(std::string_view(ln).substr(sp2 + 1));
            if (sym.starts_with("dispatch thunk of ")) sym = sym.substr(18);
            bool is_static = false;
            if (sym.starts_with("static ")) { is_static = true; sym = sym.substr(7); }

            // 1. Property descriptor: `property descriptor for Mod.Cls.prop : RetType`
            if (sym.starts_with("property descriptor for ")) {
                std::string rest = sym.substr(24);
                if (rest.starts_with("static ")) { is_static = true; rest = rest.substr(7); }
                if (!rest.starts_with(mod_pfx)) continue;
                auto colon = rest.find(" : ");
                if (colon == std::string::npos) continue;
                std::string lhs = trim(std::string_view(rest).substr(mod_pfx.size(), colon - mod_pfx.size()));
                std::string rty = trim(std::string_view(rest).substr(colon + 3));
                auto dot = lhs.find('.');
                if (dot == std::string::npos || lhs.find('.', dot + 1) != std::string::npos) continue;
                std::string cls = lhs.substr(0, dot);
                std::string prop = lhs.substr(dot + 1);
                if (cls.empty() || prop.empty() || prop[0] == '_' || prop == "raw" || kSkipSwiftFwCls.contains(cls)) continue;
                if (!is_id_start(static_cast<unsigned char>(cls[0])) || !is_id_start(static_cast<unsigned char>(prop[0]))) continue;
                classes.insert(cls);
                std::string objc_ty = map_swift_demangled_type(rty);
                sdk_class_props[cls].push_back(SdkPropRec{prop, prop, objc_ty, false, is_static});
                continue;
            }
            // 1b. Default argument thunk: `default argument N of Mod.Cls.method(...) -> RetType`
            if (sym.starts_with("default argument ")) {
                std::size_t p = 17;
                int def_idx = 0;
                while (p < sym.size() && std::isdigit(static_cast<unsigned char>(sym[p]))) {
                    def_idx = def_idx * 10 + (sym[p++] - '0');
                }
                if (sym.compare(p, 4, " of ") == 0) {
                    std::string drest = sym.substr(p + 4);
                    bool def_static = false;
                    if (drest.starts_with("static ")) { def_static = true; drest = drest.substr(7); }
                    if (drest.starts_with(mod_pfx)) {
                        std::string mrest = drest.substr(mod_pfx.size());
                        auto lp = mrest.find('(');
                        auto arrow = mrest.rfind(" -> ");
                        if (lp != std::string::npos && arrow != std::string::npos && lp < arrow) {
                            std::string qual = mrest.substr(0, lp);
                            auto dot = qual.find('.');
                            if (dot != std::string::npos && qual.find('.', dot + 1) == std::string::npos) {
                                std::string cls = qual.substr(0, dot);
                                std::string meth = qual.substr(dot + 1);
                                if (!cls.empty() && !meth.empty() && meth[0] != '_' && meth != "init" && meth != "deinit" &&
                                    !kSkipSwiftFwCls.contains(cls) && def_idx >= 0 && def_idx <= 5) {
                                    std::string sel = meth;
                                    for (int k = 0; k < def_idx; ++k) sel += (k == 0 ? ":" : "a:");
                                    std::string rty = map_swift_demangled_type(mrest.substr(arrow + 4));
                                    classes.insert(cls);
                                    sdk_class_methods[cls].push_back(SdkMethodRec{def_static, sel, rty, def_idx});
                                }
                            }
                        }
                    }
                }
                continue;
            }
            // 2. Method: `Mod.Cls.method(arg1: T1, arg2: T2) -> RetType`
            if (!sym.starts_with(mod_pfx)) continue;
            std::string rest = sym.substr(mod_pfx.size());
            auto lp = rest.find('(');
            auto arrow = rest.rfind(" -> ");
            if (lp == std::string::npos || arrow == std::string::npos || lp > arrow) continue;
            auto rp = rest.rfind(')', arrow);
            if (rp == std::string::npos || rp < lp) continue;
            std::string qual = rest.substr(0, lp);
            auto dot = qual.find('.');
            if (dot == std::string::npos || qual.find('.', dot + 1) != std::string::npos) continue;
            std::string cls = qual.substr(0, dot);
            std::string meth = qual.substr(dot + 1);
            if (cls.empty() || meth.empty() || meth[0] == '_' || meth == "init" || meth == "deinit" || kSkipSwiftFwCls.contains(cls)) continue;
            if (meth.ends_with(".getter") || meth.ends_with(".setter") || meth.ends_with(".modify")) continue;
            bool ok_id = is_id_start(static_cast<unsigned char>(cls[0])) && is_id_start(static_cast<unsigned char>(meth[0]));
            for (char ch : cls) if (!is_id_cont(static_cast<unsigned char>(ch))) ok_id = false;
            for (char ch : meth) if (!is_id_cont(static_cast<unsigned char>(ch))) ok_id = false;
            if (!ok_id) continue;
            std::string plist = trim(std::string_view(rest).substr(lp + 1, rp - lp - 1));
            int nargs = 0;
            if (!plist.empty()) {
                nargs = 1;
                int depth = 0;
                for (char ch : plist) {
                    if (ch == '(' || ch == '[' || ch == '<') ++depth;
                    else if (ch == ')' || ch == ']' || ch == '>') --depth;
                    else if (ch == ',' && depth == 0) ++nargs;
                }
            }
            if (nargs > 6) continue;
            std::string sel = meth;
            for (int k = 0; k < nargs; ++k) sel += (k == 0 ? ":" : "a:");
            std::string rty = map_swift_demangled_type(rest.substr(arrow + 4));
            classes.insert(cls);
            sdk_class_methods[cls].push_back(SdkMethodRec{is_static, sel, rty, nargs});
            // Swift methods whose trailing parameter is Optional (`T?`) often have a trivial `= nil` default
            // that Swift inlines at call sites without emitting a default-argument thunk symbol.
            if (nargs >= 1 && plist.ends_with("?")) {
                std::string sel0 = meth;
                for (int k = 0; k < nargs - 1; ++k) sel0 += (k == 0 ? ":" : "a:");
                sdk_class_methods[cls].push_back(SdkMethodRec{is_static, sel0, rty, nargs - 1});
            }
        }
    }

    // Propagate superclass, properties, and methods from `@objc(ObjcName)` to `SWIFT_CLASS_NAMED("SwiftName")`
    for (const auto& [sn, on] : swift_named_to_objc) {
        if (auto sit = class_super_map.find(on); sit != class_super_map.end() && !class_super_map.contains(sn)) {
            class_super_map[sn] = sit->second;
        }
        if (auto pit = sdk_class_props.find(on); pit != sdk_class_props.end()) {
            for (const auto& pr : pit->second) sdk_class_props[sn].push_back(pr);
        }
        if (auto mit = sdk_class_methods.find(on); mit != sdk_class_methods.end()) {
            for (const auto& m : mit->second) sdk_class_methods[sn].push_back(m);
        }
    }

    // Harvest identifiers referenced in project_root (+ stlc include/codegen) in parallel so AppleSDK_c_types.hpp
    // only emits C/Obj-C constants, typedefs, and extern shims the project can actually reference (~50x smaller C++ parse).
    std::unordered_set<std::string> proj_idents;
    std::unordered_set<std::string> proj_dot_idents;
    bool has_proj_filter = false;
    {
        std::vector<fs::path> scan_files;
        auto want_ext = [](const fs::path& p) {
            const std::string ext = p.extension().string();
            return ext == ".h" || ext == ".hpp" || ext == ".c" || ext == ".cc" || ext == ".cpp" ||
                   ext == ".m" || ext == ".mm" || ext == ".pch" || ext == ".swift";
        };
        std::error_code ec;
        std::size_t proj_src_count = 0;
        if (fs::exists(project_root, ec)) {
            for (auto it = fs::recursive_directory_iterator(project_root, fs::directory_options::skip_permission_denied, ec);
                 !ec && it != fs::recursive_directory_iterator(); ++it) {
                if (it->is_directory(ec)) {
                    const std::string dn = it->path().filename().string();
                    if (dn == ".git" || dn == "build" || dn == ".build" || dn == ".perf" ||
                        dn == "ModernTests" || dn == "PerformanceTests" || dn == "tests" || dn == "Tests" ||
                        dn == "docs" || dn.ends_with(".xcassets") || dn.ends_with(".app")) {
                        it.disable_recursion_pending();
                    }
                    continue;
                }
                if (it->is_regular_file(ec) && want_ext(it->path())) {
                    scan_files.push_back(it->path());
                    ++proj_src_count;
                }
            }
        }
        if (proj_src_count > 0) {
            has_proj_filter = true;
            const fs::path inc_dir = stlc_root / "include";
            if (fs::exists(inc_dir, ec)) {
                for (auto it = fs::recursive_directory_iterator(inc_dir, fs::directory_options::skip_permission_denied, ec);
                     !ec && it != fs::recursive_directory_iterator(); ++it) {
                    if (it->is_regular_file(ec) && want_ext(it->path())) scan_files.push_back(it->path());
                }
            }
            for (const char* extra_rel : {"src/codegen.cpp", "src/macos_dylib_shims.cpp"}) {
                fs::path ep = stlc_root / extra_rel;
                if (fs::exists(ep, ec)) scan_files.push_back(std::move(ep));
            }
            const unsigned snt = std::max<unsigned>(1, std::min<unsigned>(nt, static_cast<unsigned>(scan_files.size())));
            std::vector<std::unordered_set<std::string>> t_ids(snt);
            std::vector<std::unordered_set<std::string>> t_dots(snt);
            std::atomic<std::size_t> snext{0};
            std::vector<std::thread> spool;
            spool.reserve(snt);
            for (unsigned t = 0; t < snt; ++t) {
                spool.emplace_back([&, t]() {
                    auto& lids = t_ids[t];
                    auto& ldots = t_dots[t];
                    lids.reserve(4096);
                    ldots.reserve(1024);
                    while (true) {
                        const std::size_t fi = snext.fetch_add(1, std::memory_order_relaxed);
                        if (fi >= scan_files.size()) break;
                        const bool is_swift = (scan_files[fi].extension() == ".swift");
                        const std::string txt = read_all(scan_files[fi]);
                        const std::size_t n = txt.size();
                        std::size_t i = 0;
                        while (i < n) {
                            const unsigned char c = static_cast<unsigned char>(txt[i]);
                            if (is_id_start(c)) {
                                const bool had_dot = (is_swift && i > 0 && txt[i - 1] == '.');
                                const std::size_t s = i++;
                                while (i < n && is_id_cont(static_cast<unsigned char>(txt[i]))) ++i;
                                const std::size_t len = i - s;
                                if (len >= 2 && len <= 96) {
                                    std::string tok(txt.data() + s, len);
                                    if (had_dot) ldots.insert(tok);
                                    lids.insert(std::move(tok));
                                }
                            } else {
                                ++i;
                            }
                        }
                    }
                });
            }
            for (auto& th : spool) th.join();
            std::size_t total_ids = 0, total_dots = 0;
            for (unsigned t = 0; t < snt; ++t) {
                total_ids += t_ids[t].size();
                total_dots += t_dots[t].size();
            }
            proj_idents.reserve(total_ids);
            proj_dot_idents.reserve(total_dots);
            for (unsigned t = 0; t < snt; ++t) {
                for (auto& s : t_ids[t]) proj_idents.insert(std::move(s));
                for (auto& s : t_dots[t]) proj_dot_idents.insert(std::move(s));
            }
        }
    }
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
        if (std::isupper(static_cast<unsigned char>(s[0])) &&
            (s.size() == 1 || !std::isupper(static_cast<unsigned char>(s[1])))) {
            s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
        }
        return s;
    };

    // Write all SDK table and C++ header files in parallel using buffered fwrite
    {
        std::string cls_buf;
        {
            std::vector<std::string> all_cls(classes.begin(), classes.end());
            std::sort(all_cls.begin(), all_cls.end());
            cls_buf.reserve(all_cls.size() * 24);
            for (const auto& c : all_cls) { cls_buf += c; cls_buf += '\n'; }
        }
        std::string pro_buf;
        {
            std::vector<std::string> all_pro(protocols.begin(), protocols.end());
            std::sort(all_pro.begin(), all_pro.end());
            pro_buf.reserve(all_pro.size() * 28);
            for (const auto& p : all_pro) { pro_buf += p; pro_buf += '\n'; }
        }
        std::string sel_buf;
        {
            std::vector<std::pair<std::string, std::string>> all_sels(selectors.begin(), selectors.end());
            std::sort(all_sels.begin(), all_sels.end());
            sel_buf.reserve(all_sels.size() * 36);
            for (const auto& [s, r] : all_sels) { sel_buf += s; sel_buf += '\t'; sel_buf += r; sel_buf += '\n'; }
        }
        std::string csel_buf;
        csel_buf.reserve(class_selectors.size() * 128);
        for (const auto& [cls, smap] : class_selectors) {
            for (const auto& [s, r] : smap) {
                csel_buf += cls; csel_buf += '\t'; csel_buf += s; csel_buf += '\t'; csel_buf += r; csel_buf += '\n';
            }
        }
        std::vector<std::string> all_ex(extern_id_consts.begin(), extern_id_consts.end());
        std::sort(all_ex.begin(), all_ex.end());
        std::string ex_buf;
        ex_buf.reserve(all_ex.size() * 32);
        for (const auto& ex : all_ex) { ex_buf += ex; ex_buf += '\n'; }

        std::unordered_set<std::string> defined_names;
        std::vector<std::string> all_types;
        all_types.reserve(classes.size() + protocols.size());
        for (const auto& c : classes) all_types.push_back(c);
        for (const auto& p : protocols) all_types.push_back(p);
        std::sort(all_types.begin(), all_types.end());
        all_types.erase(std::unique(all_types.begin(), all_types.end()), all_types.end());

        std::string gen_buf;
        gen_buf.reserve(all_types.size() * 32 + 256);
        gen_buf += "#pragma once\n"
                   "// Auto-generated Obj-C class/protocol aliases from MacOSX.sdk + ThirdParty frameworks by gen_sdk_fw.\n"
                   "#include \"ftlc_objc.hpp\"\n"
                   "#include \"AppleSDK_c_types.hpp\"\n\n"
                   "#ifndef FTLC_SWIFT_OBJC_CLASSES\n";
        for (const auto& t : all_types) {
            if (is_cpp_keyword(t) || !defined_names.insert(t).second) continue;
            gen_buf += "using " + t + " = void;\n";
        }
        gen_buf += "#endif\n";

        std::vector<std::string> all_st(string_typedefs.begin(), string_typedefs.end());
        std::sort(all_st.begin(), all_st.end());

        std::string sw_gen_buf;
        sw_gen_buf.reserve(all_st.size() * 64 + 128);
        sw_gen_buf += "#pragma once\n"
                      "// Auto-generated Swift extensible NSStringName aliases for namespace ftlc_swift.\n";
        for (const auto& st : all_st) {
            if (is_cpp_keyword(st) || defined_names.contains(st)) continue;
            sw_gen_buf += "using " + st + " = ::ftlc_bridge::NSStringName;\n";
        }

        std::unordered_set<std::string> kept_ec_set;
        if (has_proj_filter) {
            std::vector<std::string> ec_work;
            kept_ec_set.reserve(1024);
            for (const auto& ec : enum_consts) {
                if (proj_idents.contains(ec)) {
                    kept_ec_set.insert(ec);
                    ec_work.push_back(ec);
                    continue;
                }
                static constexpr std::string_view kFwPfxs[] = {
                    "NS", "UI", "CG", "CF", "CA", "CT", "CI", "WK", "MK", "AV", "UT", "UN", "SC", "IO", "LA",
                    "Sec", "kCF", "kCG", "kCA", "kCT", "kCV", "kCM", "kSec", "kAudio"
                };
                for (std::string_view pfx : kFwPfxs) {
                    if (ec.size() > pfx.size() + 2 && ec.starts_with(pfx) &&
                        std::isupper(static_cast<unsigned char>(ec[pfx.size()]))) {
                        std::string sw = ec.substr(pfx.size());
                        if (sw.size() == 1 || !std::isupper(static_cast<unsigned char>(sw[1]))) {
                            sw[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(sw[0])));
                        }
                        if (proj_dot_idents.contains(sw) || proj_idents.contains(sw)) {
                            kept_ec_set.insert(ec);
                            ec_work.push_back(ec);
                            break;
                        }
                    }
                }
            }
            if (!proj_dot_idents.empty()) {
                for (const auto& [ename, clist] : sdk_enum_members) {
                    for (const auto& cn : clist) {
                        if (enum_consts.contains(cn) && !kept_ec_set.contains(cn)) {
                            if (proj_dot_idents.contains(strip_enum_prefix(ename, cn))) {
                                kept_ec_set.insert(cn);
                                ec_work.push_back(cn);
                            }
                        }
                    }
                }
            }
            while (!ec_work.empty()) {
                std::string cur = std::move(ec_work.back());
                ec_work.pop_back();
                auto vit = enum_values.find(cur);
                if (vit == enum_values.end()) continue;
                const std::string& rhs = vit->second;
                std::size_t i = 0;
                while (i < rhs.size()) {
                    if (is_id_start(static_cast<unsigned char>(rhs[i]))) {
                        std::size_t s = i++;
                        while (i < rhs.size() && is_id_cont(static_cast<unsigned char>(rhs[i]))) ++i;
                        std::string dep(rhs.data() + s, i - s);
                        if (enum_consts.contains(dep) && kept_ec_set.insert(dep).second) {
                            ec_work.push_back(std::move(dep));
                        }
                    } else {
                        ++i;
                    }
                }
            }
        }

        std::string c_types_buf;
        c_types_buf.reserve((has_proj_filter ? kept_ec_set.size() : enum_consts.size()) * 80 + 8192);
        c_types_buf += "#pragma once\n"
                       "// Auto-generated shared SDK C/Obj-C typedefs, enums, and extern symbols (identical in Obj-C and Swift).\n"
                       "#include \"ftlc_objc.hpp\"\n\n";
        for (const auto& st : all_st) {
            if ((has_proj_filter && !proj_idents.contains(st)) || is_cpp_keyword(st) || !defined_names.insert(st).second) continue;
            c_types_buf += "using " + st + " = ::ftlc_objc::id;\n";
        }
        c_types_buf += "\n";

        std::vector<std::pair<std::string, std::string>> all_et(enum_types.begin(), enum_types.end());
        std::sort(all_et.begin(), all_et.end());
        for (const auto& [en, ut] : all_et) {
            if ((has_proj_filter && !proj_idents.contains(en)) || is_cpp_keyword(en) || !defined_names.insert(en).second) continue;
            c_types_buf += "using " + en + " = " + ut + ";\n";
        }
        c_types_buf += "\n";

        std::vector<std::string> all_ec;
        if (has_proj_filter) {
            all_ec.assign(kept_ec_set.begin(), kept_ec_set.end());
        } else {
            all_ec.assign(enum_consts.begin(), enum_consts.end());
        }
        std::sort(all_ec.begin(), all_ec.end());
        for (const auto& ec : all_ec) {
            if (is_cpp_keyword(ec) || !defined_names.insert(ec).second) continue;
            c_types_buf += "inline constexpr long long " + ec + " = static_cast<long long>(" + enum_values[ec] + ");\n";
        }
        c_types_buf += "\nnamespace ftlc_sdk_sym {\n"
                       "inline ::ftlc_objc::id& load_id(const char* name) {\n"
                       "    static ::ftlc_objc::id dummy = nullptr;\n"
                       "    auto* p = reinterpret_cast<::ftlc_objc::id*>(::ftlc_objc::dlsym_default(name));\n"
                       "    return p ? *p : dummy;\n"
                       "}\n"
                       "}  // namespace ftlc_sdk_sym\n\n";
        for (const auto& ex : all_ex) {
            if ((has_proj_filter && !proj_idents.contains(ex)) || is_cpp_keyword(ex) || !defined_names.insert(ex).second) continue;
            c_types_buf += "inline ::ftlc_objc::id& __ftlc_sym_" + ex + "() { "
                           "static ::ftlc_objc::id& ref = ::ftlc_sdk_sym::load_id(\"" + ex + "\"); return ref; }\n"
                           "#define " + ex + " (__ftlc_sym_" + ex + "())\n";
        }
        std::vector<std::string> all_eb(extern_void_id_blocks.begin(), extern_void_id_blocks.end());
        std::sort(all_eb.begin(), all_eb.end());
        for (const auto& eb : all_eb) {
            if ((has_proj_filter && !proj_idents.contains(eb)) || is_cpp_keyword(eb) || !defined_names.insert(eb).second) continue;
            c_types_buf += "inline ::ftlc_objc::Block<void(::ftlc_objc::id)> " + eb + " = nullptr;\n";
        }

        std::string sup_buf;
        sup_buf.reserve(class_super_map.size() * 32);
        for (const auto& [sub, sup] : class_super_map) { sup_buf += sub; sup_buf += '\t'; sup_buf += sup; sup_buf += '\n'; }

        std::string retc_buf;
        retc_buf.reserve(65536);
        for (const auto& [cls, smap] : class_selector_ret_cls) {
            for (const auto& [sel, rc] : smap) {
                retc_buf += cls; retc_buf += '\t'; retc_buf += sel; retc_buf += '\t'; retc_buf += rc; retc_buf += '\n';
            }
        }
        for (const auto& [sel, rc] : selector_ret_cls) {
            retc_buf += "*\t"; retc_buf += sel; retc_buf += '\t'; retc_buf += rc; retc_buf += '\n';
        }

        std::string mem_buf;
        mem_buf.reserve(1024 * 1024);
        for (const auto& [cls, plist] : sdk_class_props) {
            std::unordered_set<std::string> seen;
            for (const auto& pr : plist) {
                if (!seen.insert(pr.name).second) continue;
                mem_buf += "P\t"; mem_buf += cls; mem_buf += '\t'; mem_buf += pr.name; mem_buf += '\t';
                mem_buf += pr.gsel; mem_buf += '\t'; mem_buf += pr.raw_type; mem_buf += '\t';
                mem_buf += (pr.is_readonly ? '1' : '0'); mem_buf += '\t';
                mem_buf += (pr.is_class ? '1' : '0'); mem_buf += '\n';
            }
        }
        for (const auto& [cls, mlist] : sdk_class_methods) {
            std::unordered_set<std::string> seen;
            for (const auto& m : mlist) {
                std::string k = (m.is_class ? "+" : "-") + m.sel;
                if (!seen.insert(k).second) continue;
                mem_buf += "M\t"; mem_buf += cls; mem_buf += '\t';
                mem_buf += (m.is_class ? '1' : '0'); mem_buf += '\t';
                mem_buf += m.sel; mem_buf += '\t'; mem_buf += m.raw_ret; mem_buf += '\t';
                mem_buf += std::to_string(m.nargs); mem_buf += '\n';
            }
        }

        std::string enum_buf;
        enum_buf.reserve(262144);
        for (const auto& [ename, clist] : sdk_enum_members) {
            std::unordered_set<std::string> seen;
            for (const auto& cn : clist) {
                if (enum_consts.contains(cn) && seen.insert(cn).second) {
                    enum_buf += ename; enum_buf += '\t'; enum_buf += cn; enum_buf += '\n';
                }
            }
        }

        write_all(out_dir / "sdk_classes.txt", cls_buf);
        write_all(out_dir / "sdk_protocols.txt", pro_buf);
        write_all(out_dir / "sdk_selectors.txt", sel_buf);
        write_all(out_dir / "sdk_class_selectors.txt", csel_buf);
        write_all(out_dir / "sdk_extern_ids.txt", ex_buf);
        write_all(out_dir / "AppleSDK_gen.hpp", gen_buf);
        write_all(out_dir / "AppleSDK_swift_gen.hpp", sw_gen_buf);
        write_all(out_dir / "AppleSDK_c_types.hpp", c_types_buf);
        write_all(out_dir / "sdk_super.txt", sup_buf);
        write_all(out_dir / "sdk_ret_class.txt", retc_buf);
        write_all(out_dir / "sdk_members.txt", mem_buf);
        write_all(out_dir / "sdk_enums.txt", enum_buf);

        // Emit forwarding umbrella headers (<Fw>/<Fw>.h and <Fw>/<SubHdr>.h) so plain C/C++ headers
        // that #include <CoreVideo/CoreVideo.h>, <UIKit/UIKit.h>, etc. resolve cleanly under ftlc.
        const std::string fw_shim = "#pragma once\n#include \"fw/Cocoa.hpp\"\n";
        for (std::size_t fi = 0; fi < sys_fws.size(); ++fi) {
            fs::path fdir = out_dir / sys_fws[fi];
            fs::create_directories(fdir);
            write_all(fdir / (sys_fws[fi] + ".h"), fw_shim);
            for (const auto& hp : fw_hdrs[fi]) {
                std::string hs = hp.string();
                const bool is_real_c_gles = (sys_fws[fi] == "OpenGLES") &&
                    (hs.contains("/ES2/") || hs.contains("/ES3/") || hs.ends_with("/gltypes.h") || hs.ends_with("/OpenGLESAvailability.h"));
                const std::string body = is_real_c_gles
                    ? ("#pragma once\n#include \"" + hs + "\"\n")
                    : fw_shim;
                write_all(fdir / hp.filename(), body);
                if (auto pos = hs.find("/Headers/"); pos != std::string::npos) {
                    fs::path rel = hs.substr(pos + 9);
                    if (rel.has_parent_path()) {
                        fs::create_directories(fdir / rel.parent_path());
                        write_all(fdir / rel, body);
                    }
                }
            }
        }
        {
            fs::path cc_dir = out_dir / "CommonCrypto";
            fs::create_directories(cc_dir);
            for (const char* ch : {"CommonCrypto.h", "CommonDigest.h", "CommonHMAC.h", "CommonCryptor.h", "CommonKeyDerivation.h", "CommonRandom.h"}) {
                write_all(cc_dir / ch, fw_shim);
            }
        }
    }

    std::printf("gen_sdk_fw complete:\n"
                "  headers scanned: %zu\n"
                "  classes:         %zu\n"
                "  protocols:       %zu\n"
                "  selectors:       %zu\n"
                "  enum types:      %zu\n"
                "  enum constants:  %zu\n"
                "  string typedefs: %zu\n"
                "  extern id syms:  %zu\n",
                header_files.size(), classes.size(), protocols.size(), selectors.size(),
                enum_types.size(), enum_consts.size(), string_typedefs.size(), extern_id_consts.size());
    std::fflush(nullptr);
    ::_exit(0);
}
