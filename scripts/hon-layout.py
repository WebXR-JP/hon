"""Inspect a book with HON's native typography, without opening or saving it."""
import argparse
import json
import subprocess
from pathlib import Path
from hon_runtime import native_executable


def check_layout(book, executable=None):
    executable = Path(executable) if executable else native_executable()
    result = subprocess.run([str(executable), '--check-layout', str(Path(book).resolve())],
                            capture_output=True, encoding='utf-8')
    if result.returncode not in (0, 1):
        raise RuntimeError(result.stderr or 'HON could not read the document')
    return json.loads(result.stdout)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('book')
    parser.add_argument('--hon', help='Path to the native HON executable')
    parser.add_argument('--output', help='Save the JSON measurements to this file')
    args = parser.parse_args()
    report = check_layout(args.book, args.hon)
    data = json.dumps(report, ensure_ascii=False, indent=2)
    if args.output:
        Path(args.output).write_text(data + '\n', encoding='utf-8')
    else:
        print(data)
    raise SystemExit(0 if report['valid'] else 1)
