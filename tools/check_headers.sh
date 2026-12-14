#!/bin/bash
# Verify every header compiles on its own (no hidden include-order dependencies).
cd "$(dirname "$0")/.."
fail=0
for h in $(find src -name '*.h' | sort); do
    if ! echo "#include \"${h#src/}\"" | ${CXX:-g++} -std=c++17 -Isrc -fsyntax-only -x c++ - 2> /tmp/hdr.$$; then
        echo "NOT SELF-CONTAINED: $h"
        head -5 /tmp/hdr.$$
        fail=1
    fi
done
rm -f /tmp/hdr.$$
[ $fail = 0 ] && echo "All headers are self-contained."
exit $fail
