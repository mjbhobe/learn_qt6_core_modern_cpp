#!/usr/bin/env bash

# 1. Compiler
clang++ --version

# 2. Qt's CMake and Ninja
~/Qt/Tools/CMake/bin/cmake --version
~/Qt/Tools/Ninja/ninja --version

# 3. Qt itself
~/Qt/6.12.1/gcc_64/bin/qtpaths --qt-version

# 4. std::print probe
mkdir -p ~/qt-probe && cd ~/qt-probe
cat > print_probe.cpp <<'EOF'
#include <print>

int main()
{
    std::println("std::print works. __cplusplus = {}", __cplusplus);
}
EOF
clang++ -std=c++23 print_probe.cpp -o print_probe && ./print_probe
