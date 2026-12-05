#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
if [[ "$(uname -s)" == Darwin ]]; then
  export HON_BUILD_DIR=${HON_BUILD_DIR:-"$root/build-macos-debug"}
  executable="$HON_BUILD_DIR/hon.app/Contents/MacOS/hon"
else
  export HON_BUILD_DIR=${HON_BUILD_DIR:-"$root/build-linux-debug"}
  executable="$HON_BUILD_DIR/hon"
fi
export HON_BUILD_TYPE=Debug
bash "$root/build.sh"
exec "$executable" "$@" --hot-reload "$root/qml" --i18n "$root/resources/i18n"
