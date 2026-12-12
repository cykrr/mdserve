#!/bin/bash
# Shared assertions for mdserve's shell regression tests.

PASSED=0
FAILED=0

pass() {
  echo "  PASS: $1"
  PASSED=$((PASSED + 1))
}

fail() {
  echo "  FAIL: $1"
  FAILED=$((FAILED + 1))
}

assert_status() {
  local desc="$1" url="$2" expected="$3"
  shift 3
  local actual
  actual=$(curl -s -o /dev/null -w "%{http_code}" "$@" "$url" 2>/dev/null || echo "000")
  if [ "$actual" = "$expected" ]; then
    pass "$desc ($expected)"
  else
    fail "$desc — expected $expected, got $actual"
  fi
}

assert_header() {
  local desc="$1" url="$2" header="$3" expected="$4"
  local actual
  actual=$(curl -sI "$url" 2>/dev/null | grep -i "^${header}:" | tr -d '\r' || echo "")
  if echo "$actual" | grep -q "$expected"; then
    pass "$desc"
  else
    fail "$desc — expected '$expected' in '$actual'"
  fi
}

assert_body_contains() {
  local desc="$1" url="$2" required="$3"
  local body
  body=$(curl -s "$url" 2>/dev/null || echo "")
  if printf '%s' "$body" | grep -Fq -- "$required"; then
    pass "$desc"
  else
    fail "$desc — missing '$required'"
  fi
}

assert_body_not_contains() {
  local desc="$1" url="$2" forbidden="$3"
  local body
  body=$(curl -s "$url" 2>/dev/null || echo "")
  if printf '%s' "$body" | grep -Fq -- "$forbidden"; then
    fail "$desc — found '$forbidden'"
  else
    pass "$desc"
  fi
}

assert_file_not_contains() {
  local desc="$1" file="$2" forbidden="$3"
  if grep -Fq -- "$forbidden" "$file" 2>/dev/null; then
    fail "$desc — found '$forbidden'"
  else
    pass "$desc"
  fi
}
