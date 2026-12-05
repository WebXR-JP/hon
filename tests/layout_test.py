"""Native regression: clipped glyph tops must fail even when line boxes fit."""
import json
import pathlib
import subprocess
import sys
import tempfile

executable = str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as tmp:
    path = pathlib.Path(tmp) / 'fixture.hon.json'
    frame = dict(id='text', type='text', x=18, y=18, width=174, height=7.1,
                 text='文字の下端が途切れない', fontFamily='Noto Sans JP',
                 fontSize=20, lineHeight=1)
    doc = dict(version=5, title='Glyph bounds', pageSize='A4',
               pages=[dict(id='page', frames=[frame])], header=[], footer=[])

    def inspect():
        path.write_text(json.dumps(doc, ensure_ascii=False), encoding='utf-8')
        result = subprocess.run([executable, '--check-layout', str(path)],
                                capture_output=True, encoding='utf-8')
        assert result.returncode in (0, 1), result.stderr
        return result.returncode, json.loads(result.stdout)

    code, report = inspect()
    assert code == 1 and report['frames'][0]['overflow'], report
    assert report['frames'][0]['inkTopMm'] < 0, report
    frame.update(height=30, lineHeight=1.65)
    code, report = inspect()
    assert code == 0 and report['valid'], report
    assert report['frames'][0]['scope'] == 'page' and report['frames'][0]['id'] == 'text'
    # Header variables must be measured after expansion on every applicable page.
    doc['header'] = [dict(frame, id='header', text='{title}', width=10)]
    doc['title'] = 'Long title ' * 60
    code, report = inspect()
    assert code == 1 and any(f['scope'] == 'header' and f['overflow'] for f in report['frames'])
print('Native glyph clipping, readable text and shared header checks passed')
