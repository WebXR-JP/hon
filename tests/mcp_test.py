"""Start the actual GUI executable and exercise its embedded HTTP MCP server."""
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import time
import stat
import struct
import zlib
import urllib.request
import urllib.error

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    config = root / 'connection.json'
    env = dict(os.environ, QT_QPA_PLATFORM='windows' if sys.platform == 'win32' else 'offscreen', QT_QUICK_BACKEND='software')
    if sys.platform.startswith('linux'):
        # Reproduce the old world-readable QSettings file in an isolated profile.
        env['XDG_CONFIG_HOME'] = str(root / 'settings')
        legacy = root / 'settings' / 'hon' / 'hon.conf'
        legacy.parent.mkdir(parents=True)
        legacy_token = '01234567-89ab-cdef-0123-456789abcdef' * 2
        legacy.write_text('[mcp]\ntoken=' + legacy_token + '\n')
        legacy.chmod(0o644)
    proc = subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()), '--mcp', '--mcp-port', '0', '--mcp-config', str(config)], env=env)
    try:
        deadline = time.monotonic()+30
        while not config.exists():
            assert proc.poll() is None, 'GUI process exited before starting MCP'
            assert time.monotonic()<deadline, 'MCP did not start'
            time.sleep(0.1)
        connection = json.loads(config.read_text())['mcpServers']['hon']
        if sys.platform.startswith('linux'):
            assert connection['headers']['Authorization'] == 'Bearer ' + legacy_token
            token_file = root / 'settings' / 'hon' / 'hon' / 'mcp-token'
            assert token_file.read_text() == legacy_token
            assert stat.S_IMODE(token_file.stat().st_mode) == 0o600
            assert legacy_token not in legacy.read_text()
        headers = dict(connection['headers'], **{'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'})
        counter = 0
        def request(method, params=None):
            global counter
            counter += 1
            data = json.dumps(dict(jsonrpc='2.0', id=counter, method=method, params=params or {})).encode()
            req = urllib.request.Request(connection['url'], data=data, headers=headers)
            with urllib.request.urlopen(req, timeout=20) as response:
                parsed = json.load(response)
            assert parsed['id'] == counter
            return parsed
        def call(name, args=None):
            response = request('tools/call', {'name': name, 'arguments': args or {}})['result']
            if response['isError']:
                return None
            return json.loads(response['content'][0]['text'])
        assert request('initialize', {'protocolVersion': '2025-03-26', 'capabilities': {}, 'clientInfo': {'name': 'test', 'version': '1'}})['result']['protocolVersion'] == '2025-03-26'
        names = {item['name'] for item in request('tools/list')['result']['tools']}
        assert {'get_document', 'set_document', 'check_layout', 'preview_page', 'replace_image'} <= names
        initial = call('get_document')
        templates = call('list_templates')
        assert templates.pop('revision') == initial['revision']
        assert set(templates) == {'book-tech', 'cover-tech', 'toc-tech', 'toc-editorial',
                                  'chapter-tech', 'chapter-soft', 'body-tech', 'steps', 'video-guide'}
        assert call('get_template', {'id': 'guide'}) is None
        doc = templates['chapter-tech']
        assert call('set_document', {'document': doc, 'expectedRevision': initial['revision']})
        loaded = call('get_document')
        report = call('check_layout', {'expectedRevision': loaded['revision']})
        assert report is not None and 'frames' in report and 'warnings' in report
        assert call('check_layout', {'expectedRevision': 'stale'}) is None
        assert loaded['document'] == doc and loaded['dirty']
        assert not (root / 'book.hon.json').exists()  # live editor, no implicit disk write
        assert call('set_document', {'document': doc, 'expectedRevision': 'stale'}) is None
        doc['title'] = '日本語の本'
        body = doc['pages'][0]['frames'][1]
        body['spans'] = [{'start': 0, 'length': 3, 'bold': True, 'italic': True, 'underline': True, 'strikeOut': True, 'highlight': '#ffee99'}]
        doc['header'] = [dict(id='shared-header', type='text', x=20, y=5, width=160, height=12, text='共通ヘッダー', background='#eeeecc')]
        assert call('set_document', {'document': doc, 'expectedRevision': loaded['revision']})
        assert call('save_document', {'path': str(root/'book.hon.json'), 'expectedRevision': call('get_document')['revision']})
        assert json.loads((root/'book.hon.json').read_text(encoding='utf-8')) == doc
        assert call('export_pdf', {'filename': 'book.pdf'})
        assert (root / 'book.pdf').read_bytes().startswith(b'%PDF')
        assert call('export_png', {'filename': 'page.png', 'page': 0, 'dpi': 144})
        assert call('export_png', {'filename': '../outside.png', 'page': 0, 'dpi': 144}) is None

        # Create tiny valid images without requiring external imaging packages.
        def image_file(path, rgb):
            def chunk(kind, data):
                return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
            raw = b''.join(b'\0' + bytes(rgb) * 4 for _ in range(4))
            path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 4, 4, 8, 2, 0, 0, 0))
                             + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
        first_image, replacement = root / 'first.png', root / 'replacement.png'
        image_file(first_image, (240, 30, 20)); image_file(replacement, (20, 30, 240))
        state = call('get_document')
        assert call('place_image', {'path': str(first_image), 'scope': 'page', 'page': 0,
                                    'x': 25, 'y': 110, 'expectedRevision': state['revision']})
        state = call('get_document')
        image_frame = state['document']['pages'][0]['frames'][-1]
        # A shared header frame exercises replacement outside the current page/scope.
        image_frame = dict(image_frame, id='replace-header-image', x=25, y=5, width=20, height=10, fit='contain')
        doc = state['document']
        doc['header'].append(image_frame)
        assert call('set_document', {'document': doc, 'expectedRevision': state['revision']})
        before = call('get_document')
        args = {'path': str(replacement), 'scope': 'header', 'page': 0,
                'frameId': 'replace-header-image', 'expectedRevision': before['revision']}
        for changes in ({'expectedRevision': 'stale'}, {'frameId': 'missing'},
                        {'frameId': 'shared-header'}, {'scope': 'invalid'},
                        {'path': str(root / 'missing.png')}):
            assert call('replace_image', dict(args, **changes)) is None
            assert call('get_document') == before
        result = call('replace_image', args)
        assert result and result['frameId'] == 'replace-header-image'
        after = call('get_document')
        assert result['revision'] == after['revision'] != before['revision']
        assert (after['page'], after['scope'], after['selection']) == (before['page'], before['scope'], before['selection'])
        updated = after['document']['header'][-1]
        assert updated['source'] != image_frame['source']
        assert dict(updated, source=image_frame['source']) == image_frame
        assert (root / updated['source']).read_bytes() == replacement.read_bytes()
        assert call('replace_image', args) is None  # old revision must not overwrite the edit
        assert call('get_document') == after
        assert request('tools/call', {'name': 'unknown'})['error']['code'] == -32602
        for changed, status in [({'Authorization':'Bearer wrong'},401), ({'Origin':'https://untrusted.example'},403)]:
            req = urllib.request.Request(connection['url'],data=b'{}',headers=dict(headers,**changed))
            try:
                urllib.request.urlopen(req,timeout=5)
                raise AssertionError('Unauthenticated or cross-origin request accepted')
            except urllib.error.HTTPError as exc:
                assert exc.code == status
        req = urllib.request.Request(connection['url'],headers=headers)
        try:
            urllib.request.urlopen(req,timeout=5)
            raise AssertionError('GET should return 405')
        except urllib.error.HTTPError as exc:
            assert exc.code == 405
        notification = b'{"jsonrpc":"2.0","method":"notifications/initialized"}'
        with urllib.request.urlopen(urllib.request.Request(connection['url'],data=notification,headers=headers),timeout=5) as response:
            assert response.status == 202 and response.read() == b''
        assert request('ping')['result'] == {}
    finally:
        proc.terminate()
        proc.wait(timeout=10)
    if sys.platform.startswith('linux'):
        # A second process must retain the migrated credential and repair loose
        # permissions left by a user or an older installation.
        token_file.chmod(0o644)
        config.unlink()
        proc = subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()), '--mcp', '--mcp-port', '0', '--mcp-config', str(config)], env=env)
        try:
            deadline = time.monotonic()+30
            while not config.exists():
                assert proc.poll() is None, 'GUI process exited before restarting MCP'
                assert time.monotonic()<deadline, 'MCP did not restart'
                time.sleep(0.1)
            assert json.loads(config.read_text())['mcpServers']['hon']['headers']['Authorization'] == 'Bearer ' + legacy_token
            assert stat.S_IMODE(token_file.stat().st_mode) == 0o600
        finally:
            proc.terminate()
            proc.wait(timeout=10)
        # Refuse to follow a substituted token file; never start with an
        # inaccessible or unsafe credential store.
        token_file.unlink()
        sentinel = root / 'sentinel'
        sentinel.write_text('unchanged')
        token_file.symlink_to(sentinel)
        config.unlink()
        failed = subprocess.run([str(pathlib.Path(sys.argv[1]).resolve()), '--mcp', '--mcp-port', '0', '--mcp-config', str(config)], env=env, timeout=30)
        assert failed.returncode != 0 and not config.exists()
        assert sentinel.read_text() == 'unchanged'
print('Embedded MCP integration passed')
