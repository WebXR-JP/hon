"""Exercise real QML reloads and retention of the live MCP document."""
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request

repo = pathlib.Path(__file__).resolve().parents[1]
executable = pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='hon-reload-') as tmp:
    root = pathlib.Path(tmp)
    qml = root / 'qml'
    shutil.copytree(repo / 'qml', qml)
    config = root / 'connection.json'
    logfile = root / 'app.log'
    env = dict(os.environ, QT_FORCE_STDERR_LOGGING='1')
    if os.name != 'nt':
        env.update(QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software',
                   XDG_CONFIG_HOME=str(root / 'settings'))
    with logfile.open('wb') as log:
        proc = subprocess.Popen(
            [str(executable), '--hot-reload', str(qml), '--mcp', '--mcp-port', '0', '--mcp-config', str(config)],
            env=env,
            stdout=log, stderr=log)
        try:
            def wait_for(predicate):
                deadline = time.monotonic() + 20
                while not predicate():
                    assert proc.poll() is None, f'Exit {proc.returncode}: ' + logfile.read_text(errors='replace')
                    assert time.monotonic() < deadline, logfile.read_text(errors='replace')
                    time.sleep(0.1)

            wait_for(config.exists)
            connection = json.loads(config.read_text())['mcpServers']['hon']
            headers = dict(connection['headers'], **{'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'})
            request_id = 0

            def call(name, arguments=None):
                global request_id
                request_id += 1
                payload = dict(jsonrpc='2.0', id=request_id, method='tools/call',
                               params={'name': name, 'arguments': arguments or {}})
                req = urllib.request.Request(connection['url'], data=json.dumps(payload).encode(), headers=headers)
                with urllib.request.urlopen(req, timeout=10) as response:
                    result = json.load(response)['result']
                assert not result['isError'], result
                return json.loads(result['content'][0]['text'])

            # The first HTTP response is served after the UI load and event loop startup.
            initial = call('get_document')
            document = initial['document']
            document['title'] = 'Unsaved reload regression'
            call('set_document', {'document': document, 'expectedRevision': initial['revision']})
            before = call('get_document')
            assert before['dirty']

            def assert_retained():
                after = call('get_document')
                assert after['document'] == before['document']
                assert after['revision'] == before['revision']
                assert after['dirty']

            def reload_count():
                return logfile.read_text(errors='replace').count('hon: QML reloaded')

            main = qml / 'Main.qml'
            original = main.read_bytes()
            count = reload_count()
            # Simulate an editor's atomic save (rename over the watched file).
            replacement = qml / 'Main.qml.tmp'
            replacement.write_bytes(original + b'\n// atomic save\n')
            os.replace(replacement, main)
            wait_for(lambda: reload_count() > count)
            assert_retained()

            main.write_bytes(b'import QtQuick\nApplicationWindow { invalid syntax !!!\n')
            wait_for(lambda: 'hon: QML reload failed' in logfile.read_text(errors='replace'))
            assert_retained()
            count = reload_count()
            main.write_bytes(original)
            wait_for(lambda: reload_count() > count)
            assert_retained()

            component = qml / 'EntryField.qml'
            count = reload_count()
            component.write_bytes(component.read_bytes() + b'\n// component edit\n')
            wait_for(lambda: reload_count() > count)
            assert_retained()
        except BaseException:
            # Show what the app wrote, so a failure on CI can be diagnosed.
            log.flush()
            print(f'hon exit code: {proc.poll()}', file=sys.stderr)
            print(logfile.read_text(errors='replace'), file=sys.stderr)
            raise
        finally:
            proc.terminate()
            proc.wait(timeout=10)
print('Hot reload passed: atomic save, error recovery, component edit, unsaved document and MCP retention')
