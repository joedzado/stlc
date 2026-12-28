# stlc — Swifter-Than-Light Compiler

Experimental Swift (`swift2ftlc`) and Objective-C/Objective-C++ (`objc2ftlc`) frontends, C++23 Swift runtime (`swift_rt.hpp`), Apple framework headers (`include/fw/`), and Mach-O dyld binder/signer (`ftlc-bind`) built on top of [FTLC](https://rysana.com/ftlc) (`0.5.0`, `a64-macos`) with zero `swiftc` and zero Clang.

## Architecture

```
[.swift]              [.m / .mm]
   │                      │
   ▼                      ▼
swift2ftlc            objc2ftlc      multi-core Swift + Obj-C/Obj-C++ frontends -> C++23
   │                      │
   ▼                      ▼
swift_rt.hpp         ftlc_objc.hpp   Swift stdlib (-DSWIFTRT_PURE_STDLIB) + libobjc / include/fw/*
   └──────────┬───────────┘
              ▼
         ftlc 0.5.0                  native arm64 Mach-O codegen
              │
              ▼
          ftlc-bind                  Apple frameworks (LC_LOAD_DYLIB / dyld) + ad-hoc codesign + entitlements
              │
              ▼
     [Signed arm64 Binary]
```

## Cold End-to-End Benchmarks (`ftlc 0.4.26`, arm64 macOS)

123,478 lines of Swift across 705 `.swift` files (cold `swift2ftlc` + `ftlc -Os` vs clean `swift build -c release`):

| Project | `.swift` Files | Stubs | `ftlc 0.4.26` E2E | `swift build -c release` | Speedup | Notes |
| --- | ---: | --- | ---: | ---: | ---: | --- |
| `apple/container` | 395 | ext deps | **0.15 s** | 53.07 s | **354×** | Signed + entitled, matches `--version`, boots Linux 6.18 VM via `Virtualization.framework` |
| `swift-system` | 48 | 0 | **0.04 s** | 9.57 s | **239×** | `-DSWIFTRT_PURE_STDLIB`, core-API CLI harness |
| `swift-argument-parser` | 57 | 0 | **0.11 s** | 17.11 s | **155×** | `-DSWIFTRT_PURE_STDLIB`, core-API CLI harness |
| `swift-log` | 12 | 0 | **0.10 s** | 10.07 s | **100×** | `-DSWIFTRT_PURE_STDLIB`, 0-byte diff vs SwiftPM output |
| `SwiftFormat` | 193/194 | 0 | **0.62 s** | 60.17 s | **97×** | `-DSWIFTRT_PURE_STDLIB`, library minus `CommandLine.swift`, core-API CLI harness (169 rules) |
| **Total** | **705** | — | **1.02 s** | **149.99 s** | **147×** | **5/5 green** |

## Build

Requires `ftlc` (`0.5.0+`, `a64-macos`) on `PATH`:

```sh
make -j
```

This builds `build/swift2ftlc`, `build/objc2ftlc`, `build/ftlc-bind`, `build/gen_sdk_fw`, and `build/stlc`.

### Build a mixed C / Obj-C / Swift Xcode project

```sh
./build/stlc build --xcodeproj path/to/App.xcodeproj --out build/app
```

### Transpile & compile Swift sources

```sh
./build/swift2ftlc -o build/Module.hpp path/to/*.swift
ftlc -std=c++23 -Os -DSWIFTRT_PURE_STDLIB -Iinclude -Ibuild main.cpp -o build/app
```

### Transpile & compile Objective-C / Objective-C++ sources

```sh
./build/objc2ftlc -o build/app.cpp path/to/app.m
ftlc -Os -Iinclude build/app.cpp -o build/app
./build/ftlc-bind build/app
```

Or run the bundled Obj-C and bidirectional mixed Swift↔Obj-C E2E checks:

```sh
make -j test-objc test-mixed
```

### Mixed Swift ↔ Objective-C bridging

`swift2ftlc` ingests Obj-C bridging headers (`--bridging-header`) to generate typed Swift proxies (`String`↔`NSString`, `Array`↔`NSArray`, selector mapping) and exports `@objc` Swift classes into `libobjc` (`objc_allocateClassPair` + `class_addMethod`) plus a generated `*-Swift.h` (`--emit-objc-header`) that `objc2ftlc` imports directly:

```sh
./build/swift2ftlc --bridging-header ObjCGreeter.h --emit-objc-header Mixed-Swift.h -o MixedApp.hpp App.swift
./build/objc2ftlc -I . -o ObjCGreeter.cpp ObjCGreeter.m
```

### Build `apple/container`

```sh
CONTAINER_SRC=/path/to/container make -j container
./build/container --version
```

## Layout

- `src/lexer.{hpp,cpp}`, `src/parser.{hpp,cpp}`, `src/ast.hpp`, `src/codegen.{hpp,cpp}`, `src/swift2ftlc.cpp` — multi-core Swift frontend
- `src/objc2ftlc.cpp` — Objective-C / Objective-C++ frontend
- `include/swift_rt.hpp` — C++23 Swift runtime (`-DSWIFTRT_PURE_STDLIB` for zero-stub builds)
- `src/ftlc_bind.cpp`, `include/ftlc_bind.hpp`, `include/ftlc_objc.hpp`, `include/fw/` — Mach-O dyld binder, `libobjc` bridge, Apple framework headers (`CoreFoundation`, `CoreGraphics`, `CoreText`, `Foundation`, `ImageIO`, `Virtualization`), and in-process ad-hoc codesigner with entitlements
- `examples/` — E2E drivers for `swift-log`, `swift-argument-parser`, `swift-system`, `SwiftFormat`, `apple/container`, and Obj-C (`examples/objc/`)
