#!/usr/bin/env bash
# intents.sh <least macOS> <program to make> <folder for Metadata.appintents>
# Compiles Homeport's window and writes down what Siri and the Shortcuts app can ask of it. Xcode does the second for its own projects: the
# compiler puts the fixed values of such types in files, and Apple's appintentsmetadataprocessor makes the list from them.
set -euo pipefail
trap 'echo "$0 stopped at line $LINENO" >&2' ERR
cd "$(dirname "$0")/window"
least=$1 program=$2 resources=$3
work=$(mktemp -d)
trap 'rm -r "${work:?}"' EXIT
echo '["AppIntent", "EntityQuery", "AppEntity", "AppEnum", "AppShortcutsProvider", "DynamicOptionsProvider", "AppIntentsPackage", "AnyResolverProviding", "TransientAppEntity"]' > "$work/protocols.json"
# One object from all files, so that there is one file of values.
swiftc -O -wmo -parse-as-library -module-name Homeport -target "arm64-apple-macos$least" -emit-const-values -emit-const-values-path "$work/values.swiftconstvalues" \
    -Xfrontend -const-gather-protocols-file -Xfrontend "$work/protocols.json" -o "$program" ./*.swift
for file in "$PWD"/*.swift; do echo "$file"; done > "$work/sources"
echo "$work/values.swiftconstvalues" > "$work/values"
xcrun appintentsmetadataprocessor --toolchain-dir "$(dirname "$(dirname "$(dirname "$(xcrun --find swiftc)")")")" --module-name Homeport --sdk-root "$(xcrun --show-sdk-path)" \
    --xcode-version "$(xcodebuild -version | awk '/Build version/ { print $3 }')" --platform-family macOS --deployment-target "$least" \
    --target-triple "arm64-apple-macos$least" --source-file-list "$work/sources" --swift-const-vals-list "$work/values" --force \
    --output "$resources" > "$work/log" 2>&1 || { cat "$work/log" >&2; exit 1; }
grep -q PlayGame "$resources/Metadata.appintents/extract.actionsdata" || { cat "$work/log" >&2; echo 'the list for Shortcuts is empty' >&2; exit 1; }
