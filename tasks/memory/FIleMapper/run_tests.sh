#!/bin/bash

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log_info() { echo -e "${YELLOW}[INFO]${NC} $1"; }
log_ok() { echo -e "${GREEN}[OK]${NC} $1"; }
log_fail() { echo -e "${RED}[FAIL]${NC} $1"; }

# Build if needed
if [[ ! -f "${BUILD_DIR}/sort_data" ]]; then
    log_info "Building project..."
    mkdir -p "${BUILD_DIR}"
    cmake -S "${SCRIPT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
    cmake --build "${BUILD_DIR}"
fi

GENERATOR="${BUILD_DIR}/generator"
SORT_DATA="${BUILD_DIR}/sort_data"
VALIDATOR="${BUILD_DIR}/validator"

run_test() {
    local name="$1"
    local size_mb="$2"
    local test_file="${BUILD_DIR}/test_${name}.bin"

    echo ""
    log_info "=== Test: ${name} (${size_mb} MB) ==="

    log_info "Generating test data..."
    "${GENERATOR}" "${test_file}" "${size_mb}"

    log_info "Sorting..."
    "${SORT_DATA}" "${test_file}"

    log_info "Validating..."
    if "${VALIDATOR}" "${test_file}"; then
        log_ok "Test ${name} passed!"
        rm -f "${test_file}"
        return 0
    else
        log_fail "Test ${name} failed!"
        rm -f "${test_file}"
        return 1
    fi
}

# Parse arguments
TEST_SIZE="${1:-all}"

case "${TEST_SIZE}" in
    small)
        run_test "small" 10
        ;;
    medium)
        run_test "medium" 100
        ;;
    large)
        run_test "large" 1024
        ;;
    all)
        run_test "small" 10
        run_test "medium" 100
        run_test "large" 1024
        ;;
    *)
        echo "Usage: $0 [small|medium|large|all]"
        echo "  small  - 10 MB test"
        echo "  medium - 100 MB test"
        echo "  large  - 1 GB test"
        echo "  all    - run all tests (default)"
        exit 1
        ;;
esac

echo ""
log_ok "All tests passed!"
