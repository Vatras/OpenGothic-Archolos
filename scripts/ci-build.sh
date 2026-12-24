#!/usr/bin/env bash
set -euo pipefail
# Cache measurement for #28 with unchanged C and C++ inputs.

flags=(-DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
if [[ $(uname -s) == Darwin ]]; then
  flags+=(-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_CXX_FLAGS=-Wno-error=nonnull)
else
  flags+=(-G Ninja)
fi

cmake -S tests -B build-tests "${flags[@]}"
cmake --build build-tests --parallel 4
ctest --test-dir build-tests --output-on-failure --no-tests=error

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
