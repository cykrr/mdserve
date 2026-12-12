#!/bin/bash
# Remote-fetch URL validation tests. Expects BASE to be set.

test_ssrf() {
  echo "--- IPv4 SSRF ---"
  assert_status "127.0.0.1" \
    "${BASE}/remote/http%3A%2F%2F127.0.0.1%2Ftest.md" "403"
  assert_status "10.0.0.1 (private)" \
    "${BASE}/remote/http%3A%2F%2F10.0.0.1%2Ftest.md" "403"
  assert_status "192.168.1.1 (private)" \
    "${BASE}/remote/http%3A%2F%2F192.168.1.1%2Ftest.md" "403"
  assert_status "169.254.169.254 (link-local)" \
    "${BASE}/remote/http%3A%2F%2F169.254.169.254%2Ftest.md" "403"

  echo ""
  echo "--- IPv6 SSRF ---"
  assert_status "[::1] (loopback)" \
    "${BASE}/remote/http%3A%2F%2F%5B%3A%3A1%5D%2Ftest.md" "403"

  echo ""
  echo "--- scheme / path restrictions ---"
  assert_status "ftp:// blocked" \
    "${BASE}/remote/ftp%3A%2F%2Fexample.com%2Ftest.md" "400"
  assert_status "file:// blocked" \
    "${BASE}/remote/file%3A%2F%2F%2Fetc%2Fpasswd" "400"
  assert_status "no .md extension" \
    "${BASE}/remote/https%3A%2F%2Fexample.com%2F" "400"
  assert_status "empty path" \
    "${BASE}/remote/https%3A%2F%2Fexample.com" "400"
  echo ""
}
