#!/bin/bash
set -e
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
clang++ -std=c++17 -o /tmp/uni_sysex_test "$SCRIPT_DIR/Tests/SysExTest.cpp"
/tmp/uni_sysex_test
