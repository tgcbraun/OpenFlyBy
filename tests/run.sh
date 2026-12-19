#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Wpedantic ${CXXFLAGS:-} -Isrc/core src/core/*.cpp tests/tests.cpp -o "$work/tests"
"$work/tests" config/OpenFlyBy.ini
