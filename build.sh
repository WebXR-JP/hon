#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
platform=$(uname -s)
if [[ "$platform" == Darwin ]]; then
  default_build_dir="$root/build-macos"
else
  default_build_dir="$root/build-linux"
fi
build_dir=${HON_BUILD_DIR:-"$default_build_dir"}
build_type=${HON_BUILD_TYPE:-Release}
cmake_args=("-DCMAKE_BUILD_TYPE=$build_type" -DBUILD_TESTING=OFF)
if ! command -v cmake >/dev/null 2>&1; then
  printf 'CMake was not found. Install CMake and Ninja; see README.md.\n' >&2
  exit 1
fi
if [[ "$platform" == Darwin ]]; then
  # Respect an explicit SDK and an existing build tree before trying Homebrew.
  explicit_qt=false
  explicit_toolchain=false
  explicit_sysroot=false
  explicit_deployment_target=false
  requested_qt_prefix=""
  requested_qt_dir=${Qt6_DIR:-}
  for arg in "$@"; do
    case "$arg" in
      -DCMAKE_PREFIX_PATH=*|-DCMAKE_PREFIX_PATH:*=*)
        explicit_qt=true; requested_qt_prefix=${arg#*=} ;;
      -DQt6_DIR=*|-DQt6_DIR:*=*)
        explicit_qt=true; requested_qt_dir=${arg#*=} ;;
      -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH=*|-DQT_ADDITIONAL_PACKAGES_PREFIX_PATH:*=*)
        explicit_qt=true ;;
      -DCMAKE_TOOLCHAIN_FILE=*|-DCMAKE_TOOLCHAIN_FILE:*=*|--toolchain|--toolchain=*)
        explicit_toolchain=true ;;
      -DCMAKE_OSX_SYSROOT=*|-DCMAKE_OSX_SYSROOT:*=*)
        explicit_sysroot=true ;;
      -DCMAKE_OSX_DEPLOYMENT_TARGET=*|-DCMAKE_OSX_DEPLOYMENT_TARGET:*=*)
        explicit_deployment_target=true ;;
    esac
  done
  cached_qt_dir=""
  if [[ -f "$build_dir/CMakeCache.txt" ]]; then
    cached_qt_dir=$(sed -n 's/^Qt6_DIR:PATH=//p' "$build_dir/CMakeCache.txt")
  fi
  qt_prefix=${HON_QT_PATH:-${QTDIR:-}}
  if [[ -n "$qt_prefix" ]]; then
    cmake_args+=("-DCMAKE_PREFIX_PATH=$qt_prefix" "-DQT_ADDITIONAL_PACKAGES_PREFIX_PATH=$qt_prefix")
  elif [[ "$explicit_qt" == false && -z "${CMAKE_PREFIX_PATH:-}" && -z "${Qt6_DIR:-}" ]] \
      && ! [[ -f "$cached_qt_dir/Qt6Config.cmake" && -f "$build_dir/build.ninja" ]]; then
    # Qt's installer exposes qtpaths; accept only Qt 6 installations.
    for qtpaths_tool in qtpaths6 qtpaths; do
      if command -v "$qtpaths_tool" >/dev/null 2>&1; then
        candidate=$("$qtpaths_tool" --query QT_INSTALL_PREFIX 2>/dev/null || true)
        if [[ -f "$candidate/lib/cmake/Qt6/Qt6Config.cmake" && -f "$candidate/lib/cmake/Qt6Qml/Qt6QmlConfig.cmake" ]]; then
          qt_prefix="$candidate"
          break
        fi
      fi
    done
    if [[ -z "$qt_prefix" ]] && command -v brew >/dev/null 2>&1; then
      brew_prefix=$(brew --prefix)
      for candidate in "$brew_prefix/opt/qt" "$brew_prefix/opt/qt@6"; do
        if [[ -f "$candidate/lib/cmake/Qt6/Qt6Config.cmake" && -f "$candidate/lib/cmake/Qt6Qml/Qt6QmlConfig.cmake" ]]; then
          qt_prefix="$candidate"
          break
        fi
      done
      # Newer Homebrew releases split the Qt SDK into component formulae.
      if [[ -z "$qt_prefix" && -f "$brew_prefix/opt/qtbase/lib/cmake/Qt6/Qt6Config.cmake" \
          && -f "$brew_prefix/opt/qtdeclarative/lib/cmake/Qt6Qml/Qt6QmlConfig.cmake" ]]; then
        qt_prefix="$brew_prefix/opt/qtbase;$brew_prefix/opt/qtdeclarative"
      fi
    fi
    if [[ -n "$qt_prefix" ]]; then
      cmake_args+=("-DCMAKE_PREFIX_PATH=$qt_prefix" "-DQT_ADDITIONAL_PACKAGES_PREFIX_PATH=$qt_prefix")
    fi
  fi
  # On a new build, inherit the selected SDK's minimum supported macOS rather
  # than the host OS version. Keep existing/custom toolchains untouched.
  if [[ "$explicit_toolchain" == false && -z "${CMAKE_TOOLCHAIN_FILE:-}" \
      && ! -f "$build_dir/CMakeCache.txt" ]]; then
    toolchain_prefix=${requested_qt_prefix:-${qt_prefix:-${CMAKE_PREFIX_PATH:-}}}
    toolchain_prefix=${toolchain_prefix%%;*}
    toolchain_prefix=${toolchain_prefix%%:*}
    qt_toolchain="$toolchain_prefix/lib/cmake/Qt6/qt.toolchain.cmake"
    if [[ -n "$requested_qt_dir" ]]; then
      qt_toolchain="$requested_qt_dir/qt.toolchain.cmake"
    fi
    if [[ -f "$qt_toolchain" ]]; then
      cmake_args+=("-DCMAKE_TOOLCHAIN_FILE=$qt_toolchain")
      if [[ "$explicit_sysroot" == false ]]; then
        # Homebrew's toolchain can name an SDK path from its build machine.
        osx_sysroot=${CMAKE_OSX_SYSROOT:-${SDKROOT:-}}
        if [[ -z "$osx_sysroot" ]] && command -v xcrun >/dev/null 2>&1; then
          osx_sysroot=$(xcrun --show-sdk-path 2>/dev/null || true)
        fi
        if [[ -n "$osx_sysroot" ]]; then
          cmake_args+=("-DCMAKE_OSX_SYSROOT=$osx_sysroot")
        fi
      fi
      if [[ "$explicit_deployment_target" == false && -n "${MACOSX_DEPLOYMENT_TARGET:-}" ]]; then
        cmake_args+=("-DCMAKE_OSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET")
      fi
    fi
  fi
fi
cmake -S "$root" -B "$build_dir" -G Ninja \
  "${cmake_args[@]}" "$@"
cmake --build "$build_dir" --config "$build_type" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
if [[ "$platform" == Darwin ]]; then
  printf 'Built %s\n' "$build_dir/hon.app"
else
  printf 'Built %s\n' "$build_dir/hon"
fi
