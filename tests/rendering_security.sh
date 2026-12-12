#!/bin/bash
# HTML and response-header tests. Expects BASE and mdserve's root ./md.

test_rendering_security() {
  echo "--- X-Content-Type-Options ---"
  assert_header "nosniff on HTML response" \
    "${BASE}/" "X-Content-Type-Options" "nosniff"
  assert_header "nosniff on 404" \
    "${BASE}/nonexistent" "X-Content-Type-Options" "nosniff"
  assert_header "raw Markdown has markdown content type" \
    "${BASE}/index.md?raw=true" "Content-Type" "text/markdown"
  assert_body_contains "raw Markdown includes source frontmatter" \
    "${BASE}/index.md?raw=true" "publish: true"
  assert_body_not_contains "raw Markdown is not rendered as HTML" \
    "${BASE}/index.md?raw=true" "<h1>"

  echo ""
  echo "--- frontmatter publication policy ---"
  cat > ./md/_mdserve_unpublished.md <<'EOF'
---
publish: false
---

# Must stay private
EOF
  printf '# Missing publication frontmatter\n' > ./md/_mdserve_no_frontmatter.md
  assert_status "publish false Markdown is not served" \
    "${BASE}/_mdserve_unpublished.md" "404"
  assert_status "Markdown without frontmatter is not served" \
    "${BASE}/_mdserve_no_frontmatter.md" "404"
  assert_body_not_contains "unpublished Markdown is omitted from listings" \
    "${BASE}/" "_mdserve_unpublished.md"
  assert_body_not_contains "Markdown without frontmatter is omitted from listings" \
    "${BASE}/" "_mdserve_no_frontmatter.md"
  rm -f ./md/_mdserve_unpublished.md ./md/_mdserve_no_frontmatter.md

  echo ""
  echo "--- XSS in rendered Markdown ---"
  # md4c must not pass raw HTML or javascript: links through to the response.
  printf '%s\n' \
    '---' \
    'publish: true' \
    '---' \
    '<script>alert("mdserve-audit")</script>' \
    '[unsafe](javascript:alert(mdserve-audit))' > ./md/_mdserve_xss.md
  assert_body_not_contains "raw HTML is escaped or removed" \
    "${BASE}/_mdserve_xss.md" '<script>alert("mdserve-audit")</script>'
  assert_body_not_contains "javascript URL is rejected or sanitized" \
    "${BASE}/_mdserve_xss.md" 'href="javascript:alert(mdserve-audit)"'
  rm -f ./md/_mdserve_xss.md

  echo ""
  echo "--- XSS in filename (directory listing) ---"
  touch "./md/\"><script>alert(1)</script>.md" 2>/dev/null || true
  listing=$(curl -s "${BASE}/" 2>/dev/null || echo "")
  if echo "$listing" | grep -q "<script>alert(1)</script>"; then
    fail "XSS payload in filename rendered unescaped"
  else
    pass "XSS payload in filename escaped"
  fi
  rm -f "./md/\"><script>alert(1)</script>.md"
  echo ""
}
