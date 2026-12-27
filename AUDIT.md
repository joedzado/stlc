# FTLC Reachability Audit — Cloned Swift Repos

Scanned on `smol-boi` (`arm64-macos`) with `rg` across `~/src/container`, `~/src/Swiftfin`, `~/src/firefox-ios`, and `~/src/iTerm2`.

Classification rules:
- **UI-bound (stays on `swiftc`/`clang`)**: files importing `SwiftUI`, `UIKit`, `AppKit`, `Cocoa`, `WebKit`, `Metal`, `SceneKit`, `SpriteKit`, `ARKit`, `WidgetKit`, `CarPlay`, or `AVKit`.
- **Tests (stays on `swiftc`/`clang`)**: files importing `XCTest` or `Testing`.
- **Non-UI, non-test (C-ABI candidate slice)**: Swift files with neither UI nor test imports; can be compiled into a Swift dylib or incrementally ported to C++/FTLC behind `@_cdecl` C-ABI boundaries (avoiding struct returns > 16 B; use out-pointers).

Note: a small number of test files also import UI frameworks, so `UI` and `Test` counts can slightly overlap; `% Prod Reachable` is `Non-UI Non-Test / (Total Swift - Test)`.

## Summary Table

| Repo | Swift | Obj-C | C/C++ | Headers | UI Swift | Test Swift | Non-UI Non-Test | % Total Swift | % Prod Reachable | Primary Blocker |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| `container` | 395 | 0 | 2 | 2 | 0 | 94 | 301 | 76.2% | 100.0% | `Foundation`, `Containerization*`, `ContainerXPC`, `NIO`, `SystemPackage` |
| `Swiftfin` | 940 | 0 | 0 | 0 | 632 | 9 | 299 | 31.8% | 32.1% | `SwiftUI` (596), `UIKit` (48), `Combine` (76), `CoreStore` (18) |
| `firefox-ios` | 3,539 | 4 | 0 | 16 | 1,139 | 1,059 | 1,483 | 41.9% | 59.8% | `UIKit` (778), `WebKit` (222), `SwiftUI` (200), `MozillaAppServices` (358) |
| `iTerm2` | 3,122 | 1,137 | 81 | 1,244 | 703 | 1,467 | 1,100 | 35.2% | 66.5% | `AppKit` (533), `WebKit` (97), `Cocoa` (48), `Metal` (19), Obj-C legacy |

## Top Imports per Repo

### `container` (`~/src/container`)
- **Swift (395 files)**: `Foundation` (280), `ContainerizationError` (117), `ContainerAPIClient` (108), `Testing` (93), `ArgumentParser` (89), `ContainerResource` (77), `ContainerizationExtras` (68), `Logging` (64), `SystemPackage` (55), `Containerization` (54), `ContainerizationOCI` (48), `ContainerXPC` (44), `ContainerPersistence` (44), `ContainerizationOS` (40), `TerminalProgress` (32), `ContainerPlugin` (27), `NIO` (17).
- **Obj-C (0 files)**: none.
- **Reachable slices**: CLI/APIServer/DNSServer/SocketForwarder/ContainerBuild/ContainerResource/ContainerVersion/TerminalProgress (all non-UI). `ContainerXPC` and `Virtualization`/macOS frameworks stay behind Swift/Obj-C shims; pure parsing, OCI manifest handling, CLI dispatch, and socket forwarding are direct FTLC C-ABI candidates.

### `Swiftfin` (`~/src/Swiftfin`)
- **Swift (940 files)**: `SwiftUI` (596), `JellyfinAPI` (374), `Foundation` (192), `Defaults` (77), `Combine` (76), `FactoryKit` (56), `UIKit` (48), `Logging` (22), `OrderedCollections` (20), `CoreStore` (18), `Engine` (14), `Get` (12), `CollectionVGrid` (10), `Nuke` (9), `MediaPlayer` (7), `MPVUI` (6).
- **Obj-C (0 files)**: none.
- **Reachable slices**: `Shared/Objects`, `Shared/Errors`, `Shared/Logging`, `Shared/Services` (non-UI API models/networking/caching). Nearly two-thirds of the codebase is SwiftUI views/coordinators and must stay on `swiftc`.

### `firefox-ios` (`~/src/firefox-ios`)
- **Swift (3,539 files)**: `Foundation` (1,489), `Common` (1,332), `XCTest` (1,036), `UIKit` (778), `Shared` (666), `MozillaAppServices` (358), `WebKit` (222), `Redux` (212), `Storage` (210), `SwiftUI` (200), `Glean` (183), `ComponentLibrary` (107), `TestKit` (84), `MozillaRustComponents` (38), `SiteImageView` (37), `WebEngine` (35).
- **Obj-C (4 files)**: `sys` (2), `SafariServices` (2), `Foundation` (2).
- **Reachable slices**: `BrowserKit` headless kits (`Redux`, `TabDataStore`, `ContentBlockingGenerator`, `ExecutableContentBlockingGenerator`, `JWTKit`, `MLPAKit`, `WebDataTransfer`, `Storage`, `Common`, `Shared`). Already decoupled from UIKit in large part; `MozillaRustComponents`/`MozillaAppServices` already expose C/UniFFI ABIs.

### `iTerm2` (`~/src/iTerm2`)
- **Swift (3,122 files)**: `XCTest` (1,467), `Foundation` (973), `AppKit` (533), `ObjectiveC` (104), `WebKit` (97), `CompanionProtocol` (74), `Cocoa` (48), `UniformTypeIdentifiers` (37), `CryptoKit` (35), `ProtobufRuntime` (33), `SwiftUI` (29), `os` (28), `Carbon` (28), `ArgumentParser` (20), `Metal` (19), `CoreGraphics` (19), `QuartzCore` (18), `Security` (16).
- **Obj-C (1,137 files)**: `XCTest` (151), `Foundation` (61), `objc` (41), `Cocoa` (40), `AppKit` (35), `UniformTypeIdentifiers` (21), `QuartzCore` (20), `Carbon` (16), `sys` (14), `os` (12), `CommonCrypto` (7), `WebKit` (5), `sqlite3` (5), `ColorPicker` (5), `Security` (4).
- **C/C++ (81 files, 1,244 headers)**: existing native surface.
- **Reachable slices**: `CompanionProtocol`, `ProtobufRuntime`, `CryptoKit`/framing, terminal VT parsing, `API`, `CharacterSets`, `Actions`, and `ClaudeCode` helpers. `AppKit`/`Metal`/`WebKit`/`Carbon` UI layers and the 1,137 Obj-C files stay on `clang`/`swiftc`.

## Takeaway
- Best first real target: **`container`** (0 UI files, 100% of prod files non-UI, CLI + daemon + networking + OCI logic).
- Second best: **`firefox-ios`** `BrowserKit` headless modules (already factored around Redux/UniFFI).
- **`Swiftfin`** and **`iTerm2`** are UI-heavy; use the `ftlc-swift` C-ABI bridge only for isolated headless cores (models, parsers, protocol codecs).
