"""Locate the native executable produced by the repository's build scripts."""
import os
import sys
from pathlib import Path


def build_directory():
    repo = Path(__file__).resolve().parents[1]
    default = 'build-macos' if sys.platform == 'darwin' else 'build' if os.name == 'nt' else 'build-linux'
    return Path(os.environ.get('HON_BUILD_DIR', repo / default)).resolve()


def native_executable():
    if os.environ.get('HON_EXECUTABLE'):
        return Path(os.environ['HON_EXECUTABLE']).resolve()
    build = build_directory()
    if sys.platform == 'darwin':
        return build / 'hon.app/Contents/MacOS/hon'
    return build / ('Release/hon.exe' if os.name == 'nt' else 'hon')
