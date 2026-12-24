#!/usr/bin/env bash
set -euo pipefail

flags=(-DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
if [[ $(uname -s) == Darwin ]]; then
  flags+=(-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_CXX_FLAGS=-Wno-error=nonnull)
else
  flags+=(-G Ninja)
fi

mkdir -p build-ci
"${CXX:-c++}" -std=c++20 -Icommon tests/legostring.cpp -o build-ci/test-legostring
./build-ci/test-legostring
echo "LeGo string decoding passed"
"${CXX:-c++}" -std=c++20 -Icommon tests/containercontents.cpp -o build-ci/test-containercontents
./build-ci/test-containercontents
echo "Container parsing passed"
cmake -S . -B build-ci "${flags[@]}"
cmake --build build-ci --target Gothic2Notr Spacer --parallel 4

if [[ $(uname -s) == Darwin ]]; then
  for target in Gothic2Notr Spacer; do
    binary="build-ci/opengothic/$target"
    lipo "$binary" -verify_arch arm64
    printf '%s: arm64 verified\n' "$target"
  done
  shasum -a 256 build-ci/opengothic/{Gothic2Notr,Spacer}
fi
