#!/bin/sh
# Prints the notes of a version's release on GitHub, such as
# "scripts/release-notes.sh 0.115.0", which are its section of CHANGELOG.md,
# from its "## 0.115.0" line to the next "## ", without the heading. A link to
# a file in the repository becomes one to the file at the version's tag, as a
# release's page has no folder for a relative link to start from. The
# repository is GITHUB_REPOSITORY's, which the workflow sets, and the public
# one on a laptop.
set -eu

if [ $# -ne 1 ]; then
  echo "release-notes: give the version, such as scripts/release-notes.sh 0.115.0" >&2
  exit 1
fi
version=${1#v}
repository=${GITHUB_REPOSITORY:-nenuadrian/nanoMMO}
at="https://github.com/$repository/blob/v$version"
cd "$(dirname "$0")/.."

# A link that starts with a letter, a digit or a dot and holds no colon is a
# path in the repository, while https:, mailto: and #a-heading stay as they
# are. The blank lines at the section's start and end are left out.
awk -v version="$version" -v at="$at" '
  function absolute(text,    out) {
    out = ""
    while (match(text, /]\([A-Za-z0-9._][^):]*\)/)) {
      out = out substr(text, 1, RSTART + 1) at "/" substr(text, RSTART + 2, RLENGTH - 2)
      text = substr(text, RSTART + RLENGTH)
    }
    return out text
  }
  /^## / {
    if (inside) exit
    inside = ($2 == version)
    found = found || inside
    next
  }
  inside && (n > 0 || $0 != "") { line[++n] = absolute($0) }
  END {
    if (!found) exit 2
    while (n > 0 && line[n] == "") n--
    for (i = 1; i <= n; i++) print line[i]
  }
' CHANGELOG.md || {
  echo "release-notes: CHANGELOG.md has no section for $version" >&2
  exit 1
}
cat <<END

What a release holds, and how to check a download, is in
[GitHub releases]($at/docs/releases.md#github-releases).
END
