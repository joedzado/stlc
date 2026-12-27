# stlc — Swifter-Than-Light Compiler

Experimental Swift frontend (`swift2ftlc`), C++23 Swift runtime (`swift_rt.hpp`), and Mach-O dyld binder/signer (`ftlc-bind`) built on top of [FTLC](https://rysana.com/ftlc) (`0.4.26`, `a64-macos`) with zero `swiftc` and zero Clang.

## Architecture

```
[.swift]
   │
   ▼
1. Frontend   swift2ftlc     multi-core Swift lexer + recursive-descent AST + C++23 lowerer
   │
   ▼
2. Runtime    swift_rt.hpp   Swift stdlib primitives (Array, Dict, Set, Optional, String, Range, Date)
   │                         -DSWIFTRT_PURE_STDLIB enables zero-stub mode
   ▼
3. Compiler   ftlc 0.4.26    native arm64 Mach-O codegen
   │
   ▼
4. Binder     ftlc-bind      wires Apple frameworks (LC_LOAD_DYLIB / dyld) + ad-hoc codesign + entitlements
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

Requires `ftlc` (`0.4.26+`, `a64-macos`) on `PATH`:

```sh
make -j
```

This builds `build/swift2ftlc` and `build/ftlc-bind`.

### Transpile & compile Swift sources

```sh
./build/swift2ftlc -o build/Module.hpp path/to/*.swift
ftlc -std=c++23 -Os -DSWIFTRT_PURE_STDLIB -Iinclude -Ibuild main.cpp -o build/app
```

### Build `apple/container`

```sh
CONTAINER_SRC=/path/to/container make -j container
./build/container --version
```

## Layout

- `src/lexer.{hpp,cpp}`, `src/parser.{hpp,cpp}`, `src/ast.hpp`, `src/codegen.{hpp,cpp}`, `src/swift2ftlc.cpp` — multi-core Swift frontend
- `include/swift_rt.hpp` — C++23 Swift runtime (`-DSWIFTRT_PURE_STDLIB` for zero-stub builds)
- `src/ftlc_bind.cpp`, `include/ftlc_bind.hpp`, `include/ftlc_objc.hpp`, `include/fw/Virtualization.hpp` — Mach-O dyld binder, Obj-C runtime bridge, and in-process ad-hoc codesigner with entitlements
- `examples/` — E2E driver binaries for `swift-log`, `swift-argument-parser`, `swift-system`, `SwiftFormat`, and `apple/container`
