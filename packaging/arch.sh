#!/usr/bin/env bash
# Native Arch x86-64 bundle. Qt is provided by pacman. The SDK remains opt-in.
set -euo pipefail
cd "$(dirname "$0")/.."
version="$(tr -d '\r\n' < VERSION.txt)"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && "$(uname -m)" = x86_64 ]]
build="$(mktemp -d)"
trap 'rm -rf -- "$build"' EXIT
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QML_DISABLE_DISK_CACHE=1
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build "$build" --parallel 3
ctest --test-dir "$build" --output-on-failure --timeout 150 --no-tests=error
stage="$build/Polybook"
mkdir -p "$stage/ui" "$stage/docs" release
install -m 755 "$build/polybook" setup-trading.sh register-icon.sh "$stage/"
install -m 644 README.md README.ru.md README.zh-CN.md "$stage/"
install -m 644 docs/BUILD.md docs/orderbook-{en,ru,zh-CN}.png "$stage/docs/"
install -m 644 ui/icon.png "$stage/ui/"
strip --strip-unneeded "$stage/polybook"
timeout 90 "$stage/polybook" --self-test
tar -czf "release/Polybook-$version-Arch-x86_64.tar.gz" --owner=0 --group=0 -C "$stage" \
    polybook setup-trading.sh register-icon.sh README.md README.ru.md README.zh-CN.md ui/icon.png docs
