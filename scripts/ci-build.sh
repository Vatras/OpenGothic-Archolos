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
cmake -S . -B build-ci "${flags[@]}"
cmake --build build-ci --target Gothic2Notr Spacer --parallel 4
