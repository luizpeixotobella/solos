"""Protect a stale Explorer draft from a serial commit, including cold boot."""
import argparse
from pathlib import Path
import tempfile
from scratch import create
from smoke import Console, boot_qmp, qmp
import importlib.util
spec = importlib.util.spec_from_file_location("smoke_editor", Path(__file__).with_name("smoke-editor.py"))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
key, open_document = module.key, module.open_document

p = argparse.ArgumentParser()
p.add_argument('qemu')
p.add_argument('iso')
a = p.parse_args()
with tempfile.TemporaryDirectory(prefix='aurora-conflict-') as tmp:
    disk = Path(tmp) / 'scratch.img'
    create(disk)
    with boot_qmp(a.qemu, a.iso, disk) as (process, stream):
        c = Console(process)
        open_document(c, stream)
        key(stream, 'ret'); c.expect(b'UI:EDIT\r\n')
        key(stream, 'a'); c.expect(b'UI:EDIT\r\n')
        assert b'documento salvo em DISCO' in c.send(b'salvar Sol')
        key(stream, 'ret')
        conflict = c.expect(b'UI:CONFLICT\r\n')
        assert b'documento salvo' not in conflict
        assert b'documento: Sol\r\n' in c.send(b'documento')
        key(stream, 'ret'); c.expect(b'UI:EDIT\r\n')
        assert b'documento salvo em DISCO' in c.send(b'salvar Novo')
        # The pointer starts near the center; click the Explorer save button.
        qmp(stream, 'input-send-event', {'events': [
            {'type': 'rel', 'data': {'axis': 'x', 'value': 50}},
            {'type': 'rel', 'data': {'axis': 'y', 'value': 10}}]})
        import time
        time.sleep(.15)
        for down in (True, False):
            qmp(stream, 'input-send-event', {'events': [
                {'type': 'btn', 'data': {'button': 'left', 'down': down}}]})
            time.sleep(.11)
        c.expect(b'UI:CONFLICT\r\n')
        assert b'documento: Novo\r\n' in c.send(b'documento')
        key(stream, 'ret'); c.expect(b'UI:EDIT\r\n')
        key(stream, 'x'); c.expect(b'UI:EDIT\r\n')
        key(stream, 'ret')
        assert b'documento salvo em DISCO' in c.expect(b'UI:DOCUMENT\r\n')
        assert b'documento: Novox\r\n' in c.send(b'documento')
    with boot_qmp(a.qemu, a.iso, disk) as (process, stream):
        c = Console(process)
        c.expect(b'aurora> ', 25)
        assert b'documento: Novox\r\n' in c.send(b'documento')
print('PASS: stale edit rejected; explicit reopen, fresh save and cold boot verified')
