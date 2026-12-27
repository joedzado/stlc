#!/bin/sh
set -eu
ROOT="/Users/joedzado/ftlc-swift"
TMP="/tmp/ftlc_parity_mods"
rm -rf "$TMP"
mkdir -p "$TMP"

# 1. Batch-transpile all 17 apple/container modules and prove 0-byte diff vs golden
"$ROOT/build/swift2ftlc" --batch-dir /Users/joedzado/src/container/Sources --out-dir "$TMP"
diff -ru "$ROOT/.perf/golden_mods" "$TMP"

# 2. Verify build/container --version matches official swiftc binary byte-for-byte
diff -u <(/Users/joedzado/src/container/bin/container --version) <("$ROOT/build/container" --version)

# 3. Verify Mach-O code signature & virtualization entitlement
codesign -v --strict "$ROOT/build/container"
codesign -d --entitlements - "$ROOT/build/container" 2>&1 | rg -q "com.apple.security.virtualization"
