#!/bin/bash
# test.sh — regression-test runner for mdserve.
# Individual suites live under tests/; this file owns only the test server.
set -euo pipefail

PORT="${TEST_PORT:-18099}"
BASE="http://127.0.0.1:${PORT}"
SERVER_PID=""

# shellcheck source=/dev/null
source tests/testlib.sh
source tests/path_security.sh
source tests/ssrf_security.sh
source tests/remote_fetch.sh
source tests/filesystem_security.sh
source tests/rendering_security.sh
source tests/static_security.sh

cleanup() {
  rm -f \
    ./md/_test_symlink.md \
    ./md/_test_symlink.txt \
    ./md/.mdserve-test-secret \
    ./md/_mdserve_xss.md \
    ./md/_mdserve_unpublished.md \
    ./md/_mdserve_no_frontmatter.md \
    "./md/\"><script>alert(1)</script>.md"
  remote_fixture_cleanup 2>/dev/null || true
  if [ -n "$SERVER_PID" ]; then
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
  fi
}
trap cleanup EXIT

start_server() {
  ./mdserve "http://127.0.0.1:${PORT}" ./md &
  SERVER_PID=$!
  sleep 0.5
  for _ in $(seq 1 20); do
    curl -s -o /dev/null "$BASE/" 2>/dev/null && return 0
    sleep 0.1
  done
  echo "FATAL: server didn't start"
  exit 1
}

echo "=== mdserve regression tests ==="
start_server
echo ""

test_path_traversal
test_ssrf
test_remote_fetch
test_filesystem_boundaries
test_rendering_security
test_static_site_security

echo "========================================"
echo "Results: ${PASSED} passed, ${FAILED} failed"
[ "$FAILED" -eq 0 ] && echo "All tests passed!" || echo "Some tests FAILED!"
exit "$FAILED"
