#!/bin/bash
# Filesystem boundary tests. Expects BASE and mdserve's root ./md.

test_filesystem_boundaries() {
  echo "--- symlink traversal ---"
  # Markdown symlinks are checked by render_markdown(). Static symlinks must
  # be checked too: otherwise mg_http_serve_dir() follows one outside root.
  rm -f ./md/_test_symlink.md ./md/_test_symlink.txt
  ln -sf /etc/passwd ./md/_test_symlink.md 2>/dev/null || true
  ln -sf /etc/passwd ./md/_test_symlink.txt 2>/dev/null || true
  assert_status "markdown symlink to /etc/passwd" \
    "${BASE}/_test_symlink.md" "404"
  assert_status "static symlink to /etc/passwd" \
    "${BASE}/_test_symlink.txt" "404"
  rm -f ./md/_test_symlink.md ./md/_test_symlink.txt

  echo ""
  echo "--- hidden file exposure ---"
  printf 'secret\n' > ./md/.mdserve-test-secret
  assert_status "direct access to hidden file" \
    "${BASE}/.mdserve-test-secret" "404"
  rm -f ./md/.mdserve-test-secret
  echo ""
}
