#!/bin/bash
# URL-to-filesystem traversal tests. Expects BASE to be set.

test_path_traversal() {
  echo "--- path traversal ---"
  # %2e%2e%2f decodes to "../" — should be blocked.
  assert_status "%2e%2e%2f (.. encoded)" \
    "${BASE}/%2e%2e%2fetc%2fpasswd" "403"
  # --path-as-is prevents curl from normalizing ../ in the URL path.
  assert_status "%2e%2e/ (.. literal)" \
    "${BASE}/../etc/passwd" "403" --path-as-is
  # Double encoding produces a literal percent sign in the filesystem.
  assert_status "double-encoded %252e%252e%252f (404, not traversal)" \
    "${BASE}/%252e%252e%252fetc%252fpasswd" "404"
  echo ""
}
