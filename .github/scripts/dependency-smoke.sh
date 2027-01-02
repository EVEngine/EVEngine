#!/usr/bin/env bash
set -euo pipefail

changed=$(git diff --name-only HEAD^1 HEAD)
checked=false

if grep -qE '^\.github/(workflows|actions)/' <<< "$changed"; then
  # Lint the whole call graph, including callers of updated local actions.
  go install github.com/rhysd/actionlint/cmd/actionlint@v1.7.9
  "$(go env GOPATH)/bin/actionlint" -shellcheck= -pyflakes=
  checked=true
fi

for dir in tools/eve-mcp tools/vscode-eve-debug; do
  if grep -qE "^$dir/package(-lock)?[.]json$" <<< "$changed"; then
    (
      cd "$dir"
      if [[ -f package-lock.json ]]; then
        npm ci --dry-run --ignore-scripts --no-audit --no-fund
      else
        npm install --dry-run --ignore-scripts --no-audit --no-fund
      fi
    )
    checked=true
  fi
done

# Resolve metadata only. Avoid installing Blender or the GPU inference stack.
uv_bin="$RUNNER_TEMP/dependency-check/bin/uv"
while IFS= read -r manifest; do
  [[ $manifest =~ ^tools/([a-zA-Z0-9_-]+/)+requirements[a-zA-Z0-9_-]*\.txt$ ]] || continue
  if [[ ! -x $uv_bin ]]; then
    python3 -m venv "$RUNNER_TEMP/dependency-check"
    "$RUNNER_TEMP/dependency-check/bin/pip" install --quiet uv
  fi
  echo "Resolving $manifest"
  "$uv_bin" pip compile --python-version 3.13 --no-build "$manifest" > /dev/null
  checked=true
done <<< "$changed"

if [[ $checked != true ]]; then
  echo "::error::No supported dependency manifest or workflow changed"
  exit 1
fi
