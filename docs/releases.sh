#!/usr/bin/env bash
# Run from the repository root after building main. Rebuild each release with
# its own sources, API generator configuration and locked site dependencies.
set -euo pipefail
while read -r tag; do
    [[ -z "$tag" || "$tag" == "#"* ]] && continue
    [[ "$tag" =~ ^v[0-9][a-zA-Z0-9.-]*$ ]] || exit 1
    (
        work=$(mktemp -d)
        trap 'rm -rf "$work"' EXIT
        git archive "refs/tags/$tag" | tar -x -C "$work"
        npm ci --prefix "$work/docs"
        cmake -S "$work/docs" -B "$work/build-docs"
        DOCS_VERSION="$tag" DOCS_BASE="${DOCS_BASE:-/}versions/$tag/" \
            cmake --build "$work/build-docs" --target docs
        mkdir -p docs/build/versions
        mv "$work/docs/build" "docs/build/versions/$tag"
    )
done < docs/versions.txt
