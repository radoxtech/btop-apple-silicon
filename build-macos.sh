#!/usr/bin/env bash
# Builds bin/btop on Apple Silicon using Homebrew LLVM
set -euo pipefail
cd "$(dirname "$0")"

for pkg in llvm make coreutils; do
  brew list --formula "$pkg" >/dev/null 2>&1 || brew install "$pkg"
done
LLVM="$(brew --prefix llvm)"

gmake -j"$(sysctl -n hw.ncpu)" \
  CXX="$LLVM/bin/clang++" \
  LDFLAGS="-L$LLVM/lib/c++ -Wl,-rpath,$LLVM/lib/c++" \
  GPU_SUPPORT=true

echo "Built: $(pwd)/bin/btop"
