#!/usr/bin/env bash
# Install the pinned Ghidra release (target.toml `ghidra`) in /opt/ghidra with this repo's patches and the Xbox 360
# language. Needs JDK 25 (Ghidra 12.2's minimum) and GH_TOKEN. The heap comes from GHIDRA_HEADLESS_MAXMEM.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
version=$(python3 -c "import tomllib; print(tomllib.load(open('$here/../../target.toml','rb'))['ghidra'])")
tag="Ghidra_${version}_build"
gh release download "$tag" --repo NationalSecurityAgency/ghidra --pattern 'ghidra_*_PUBLIC_*.zip' --dir /tmp
sha256sum /tmp/ghidra_*.zip
unzip -q /tmp/ghidra_*.zip -d /opt && mv /opt/ghidra_* /opt/ghidra && rm /tmp/ghidra_*.zip
"$here/patch_ghidra.sh" /opt/ghidra "$tag"
python3 "$here/xenon/build_language.py" /opt/ghidra
