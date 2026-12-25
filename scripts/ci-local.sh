#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

echo "==> [1/3] Recovery execution safety lock guard"
if grep -nE "(rollback|repair)_execution_enabled[[:space:]]*[:=][[:space:]]*true" services/recovery/src/recovery_service.rs; then
  echo "ERROR: Recovery execution safety lock must remain false!" >&2
  exit 1
fi
grep -q "rollback_execution_enabled: false" services/recovery/src/recovery_service.rs
grep -q "repair_execution_enabled: false" services/recovery/src/recovery_service.rs
echo "OK: Recovery safety locks intact."

echo "==> [2/3] Critical Rust unit tests"
for crate in services/security services/vault services/recovery; do
  echo "  -> cargo test ($crate)"
  cargo test --manifest-path "$crate/Cargo.toml" --offline
done

echo "==> [3/3] Control Center QTest (offscreen)"
BUILD_DIR="${TMPDIR:-/tmp}/zethropol-ci-local/control-center"
cmake -S "$ROOT_DIR/desktop/control-center" -B "$BUILD_DIR" -DBUILD_TESTING=ON
cmake --build "$BUILD_DIR" --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "ALL CI CHECKS PASSED."
