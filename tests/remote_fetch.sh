#!/bin/bash
# Remote-fetch integration tests. The production server remains the process
# used for SSRF tests; mdserve-test is separate and only enables the loopback
# fixture for exercising successful fetch handling.

REMOTE_FIXTURE_PID=""
REMOTE_FIXTURE_LOG=""
REMOTE_PORT=""
FETCH_SERVER_PID=""
FETCH_SERVER_PORT="${FETCH_TEST_PORT:-18100}"

start_remote_fixture() {
  REMOTE_FIXTURE_LOG=$(mktemp)
  python3 -u tests/remote_server.py 0 > "$REMOTE_FIXTURE_LOG" 2>&1 &
  REMOTE_FIXTURE_PID=$!

  for _ in $(seq 1 30); do
    if grep -q '^PORT=' "$REMOTE_FIXTURE_LOG"; then
      REMOTE_PORT=$(sed -n 's/^PORT=//p' "$REMOTE_FIXTURE_LOG" | head -1)
      return 0
    fi
    sleep 0.1
  done

  cat "$REMOTE_FIXTURE_LOG" >&2
  return 1
}

start_fetch_server() {
  ./mdserve-test "http://127.0.0.1:${FETCH_SERVER_PORT}" ./md >/dev/null 2>&1 &
  FETCH_SERVER_PID=$!

  for _ in $(seq 1 30); do
    if curl -s -o /dev/null "http://127.0.0.1:${FETCH_SERVER_PORT}/" 2>/dev/null; then
      return 0
    fi
    sleep 0.1
  done
  return 1
}

remote_fixture_cleanup() {
  if [ -n "$FETCH_SERVER_PID" ]; then
    kill "$FETCH_SERVER_PID" 2>/dev/null || true
    wait "$FETCH_SERVER_PID" 2>/dev/null || true
    FETCH_SERVER_PID=""
  fi
  if [ -n "$REMOTE_FIXTURE_PID" ]; then
    kill "$REMOTE_FIXTURE_PID" 2>/dev/null || true
    wait "$REMOTE_FIXTURE_PID" 2>/dev/null || true
    REMOTE_FIXTURE_PID=""
  fi
  [ -z "$REMOTE_FIXTURE_LOG" ] || rm -f "$REMOTE_FIXTURE_LOG"
}

test_remote_fetch() {
  local remote_url fetch_base

  echo "--- remote fetch integration ---"
  if ! start_remote_fixture || ! start_fetch_server; then
    fail "Python remote fixture started"
    remote_fixture_cleanup
    echo ""
    return
  fi

  fetch_base="http://127.0.0.1:${FETCH_SERVER_PORT}"
  remote_url="${fetch_base}/remote/http%3A%2F%2F127.0.0.1%3A${REMOTE_PORT}%2Fsmall.md"
  assert_status "successful remote Markdown fetch" "$remote_url" "200"
  assert_body_contains "remote body is rendered" "$remote_url" \
    "This came from the Python upstream."

  remote_url="${fetch_base}/remote/http%3A%2F%2F127.0.0.1%3A${REMOTE_PORT}%2Flarge.md"
  assert_status "oversized remote body is rejected" "$remote_url" "413"

  remote_fixture_cleanup
  echo ""
}
