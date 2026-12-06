#!/usr/bin/env bash
set -euo pipefail

version="${GODOT_VERSION:-4.3}"
version_tag="${version}-stable"
archive="Godot_v${version_tag}_linux.x86_64.zip"
templates="Godot_v${version_tag}_export_templates.tpz"
base="https://github.com/godotengine/godot-builds/releases/download/${version_tag}"
install_dir="${RUNNER_TEMP:-/tmp}/godot-${version}"
template_dir="${HOME}/.local/share/godot/export_templates/${version}.stable"

mkdir -p "$install_dir" "$template_dir"
curl --fail --location --retry 3 "${base}/${archive}" -o "${install_dir}/${archive}"
curl --fail --location --retry 3 "${base}/${templates}" -o "${install_dir}/${templates}"
unzip -q "${install_dir}/${archive}" -d "$install_dir"
unzip -j -q -o "${install_dir}/${templates}" 'templates/*' -d "$template_dir"

godot_bin="${install_dir}/Godot_v${version}-stable_linux.x86_64"
chmod +x "$godot_bin"
echo "GODOT_BIN=${godot_bin}" >> "${GITHUB_ENV:?GITHUB_ENV must be set by GitHub Actions}"
"$godot_bin" --version
