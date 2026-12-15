#!/usr/bin/env bash
# P02/P04: production-path SP DMA transfer fixtures (see
# tools/tests/rsp-dd-dma-transfer-test.cpp for the case matrix and the
# docs/P01_DMA_POLICY_LEDGER.md oracle contract).
#
# The production internal RSP DMA path implements Ares/hardware semantics
# unconditionally (docs/P01_DMA_POLICY_LEDGER.md section 4), independent of
# the DD runtime policy seam.  The suite runs the same hardware oracle with
# the seam driven both off ("legacy") and on ("corrected") as hard gates.
set -euo pipefail
cd "$(dirname "$0")/.."

binary="$(mktemp)"
trap 'rm -f "$binary"' EXIT

# Production translation units are compiled with the same strict warnings as
# the other host suites. PARALLEL_INTEGRATION selects the production DMA path;
# dd_policy.cpp is the real policy receiver the fixture drives.
${CXX:-c++} -std=c++14 -Wall -Wextra -Werror -DPARALLEL_INTEGRATION -DM64P_PLUGIN_API \
	-I mupen64plus-rsp-parallel/upstream \
	-I mupen64plus-rsp-parallel/upstream/api \
	-I mupen64plus-rsp-parallel/upstream/arch/simd/rsp \
	tools/tests/rsp-dd-dma-transfer-test.cpp \
	mupen64plus-rsp-parallel/upstream/rsp/cp0.cpp \
	mupen64plus-rsp-parallel/upstream/dd_policy.cpp \
	-o "$binary"

"$binary" legacy
"$binary" corrected
echo "DD DMA transfer tests passed (policy seam off and on)"
