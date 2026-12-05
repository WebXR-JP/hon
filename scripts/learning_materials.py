"""Copy and package the beginner tutorial's prerequisites independently of page images."""
import hashlib
import json
from pathlib import Path
import shutil
import zipfile

def copy_learning_materials(root, destination):
    root = Path(root).resolve()
    destination = Path(destination).resolve()
    source = root / 'resources/technical-book'
    manifest = json.loads((source / 'materials-source.json').read_text(encoding='utf-8'))
    records = []
    for item in manifest['files'] + manifest['notices']:
        origin = (root / item['source']).resolve()
        target = (destination / item['packagePath']).resolve()
        if not origin.is_relative_to(root) or not target.is_relative_to(destination):
            raise ValueError('Learning material path escapes its root')
        if not origin.is_file():
            raise FileNotFoundError('Required learning material: ' + str(origin))
        data = origin.read_bytes()
        if origin.suffix == '.png' and not data.startswith(b'\x89PNG\r\n\x1a\n'):
            raise ValueError('Invalid PNG material: ' + str(origin))
        if origin.suffix == '.glb' and not data.startswith(b'glTF'):
            raise ValueError('Invalid GLB material: ' + str(origin))
        target.parent.mkdir(parents=True, exist_ok=True)
        if origin != target:
            shutil.copy2(origin, target)
        records.append(dict(path=item['packagePath'], bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
    destination.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source / 'materials-README.txt', destination / 'LEARNING-MATERIALS.txt')
    (destination / 'first-xrift-materials.json').write_text(json.dumps(dict(schemaVersion=1, distribution=manifest.get('distribution', 'files'), files=records, storeEntries=manifest.get('storeEntries', [])), ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return records

def package_learning_materials(destination, records):
    destination = Path(destination)
    archive = destination / 'first-xrift-materials.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as bundle:
        for name in [r['path'] for r in records] + ['LEARNING-MATERIALS.txt', 'first-xrift-materials.json']:
            bundle.write(destination / name, name)
    with zipfile.ZipFile(archive) as bundle:
        if bundle.testzip() is not None:
            raise ValueError('Learning materials ZIP failed its CRC check')
        for r in records:
            if hashlib.sha256(bundle.read(r['path'])).hexdigest() != r['sha256']:
                raise ValueError('Learning material differs from its source: ' + r['path'])
    return archive
