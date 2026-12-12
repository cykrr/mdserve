#!/bin/bash
# Static-site generator tests.

test_static_site_security() {
  local build_src build_out

  echo "--- static-site Markdown safety ---"
  # mdbuild shares the Markdown renderer with mdserve. Use a temporary tree.
  build_src=$(mktemp -d)
  build_out=$(mktemp -d)
  cat > "$build_src/index.md" <<'EOF'
---
publish: true
---
<script>alert("mdbuild-audit")</script>

[unsafe](javascript:alert(mdbuild-audit))
EOF
  if ./mdbuild "$build_src" "$build_out" >/dev/null 2>&1; then
    assert_file_not_contains "mdbuild removes raw HTML" \
      "$build_out/index.html" '<script>alert("mdbuild-audit")</script>'
    assert_file_not_contains "mdbuild removes javascript URLs" \
      "$build_out/index.html" 'href="javascript:alert(mdbuild-audit)"'
  else
    fail "mdbuild test fixture did not build"
  fi
  rm -rf "$build_src" "$build_out"
  echo ""
}
