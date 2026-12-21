#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
for test in archive_auth archive_login session_file video pcm landscape stream tour_save gallery; do
    clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
      -DGAME_COUNT="$(grep -c '^{' generated/screens.h)" "tests/${test}_test.cpp" -o "build/check-$test"
    "build/check-$test"
done
python3 tools/build.py preview
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined tests/source_test.cpp src/app.cpp -o build/check-sources
build/check-sources
