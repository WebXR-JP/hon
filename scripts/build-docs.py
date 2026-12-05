"""Produce the template catalog and finished showcase through hon's native renderer.

Usage: python scripts/build-docs.py <hon-exe> <out-dir>
No GUI automation or MCP smoke-test loop is needed for artifact generation.
Existing export protection still rejects overflow and missing images.
"""
import json
import os
from pathlib import Path
import subprocess
import sys


def main():
    exe = Path(sys.argv[1]).resolve()
    out = Path(sys.argv[2]).resolve()
    repo = Path(__file__).resolve().parents[1]
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software')
    subprocess.run([str(exe), '--export-catalog', str(out / 'templates')], env=env, check=True)
    # Export into a fresh directory: hon refuses to overwrite unrelated existing books.
    subprocess.run([str(exe), str(repo / 'examples/first-xrift.hon.json'),
                    '--export-book', str(out / 'first-xrift'), '--page-images'], env=env, check=True)
    catalog = json.loads((out / 'templates/catalog.json').read_text(encoding='utf-8'))
    book = json.loads((out / 'first-xrift/book.hon.json').read_text(encoding='utf-8'))
    (out / 'manifest.json').write_text(json.dumps({
        'templates': len(catalog), 'books': [{'name': 'first-xrift', 'pages': len(book['pages'])}]
    }, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'Created catalog ({len(catalog)} templates) and showcase ({len(book["pages"])} pages)')


if __name__ == '__main__':
    main()
