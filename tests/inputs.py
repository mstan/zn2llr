"""Exercise the native importer/ZIP reader, including original-byte protection."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

with tempfile.TemporaryDirectory(prefix='zn2-inputs-owned-') as temp:
    root=Path(temp)
    originals={'bios':b'\x10\x20\x30\x40','game':bytes(range(128))*8,'qsound':b'\xa1\xb2\xc3\xd4'}
    paths={}
    for name,data in originals.items():
        paths[name]=root/(name+'.zip' if name!='qsound' else 'dsp.bin')
        if name=='qsound': paths[name].write_bytes(data)
        else:
            with zipfile.ZipFile(paths[name],'w',zipfile.ZIP_DEFLATED if name=='game' else zipfile.ZIP_STORED) as archive:
                archive.writestr('nested/'+name+'.rom',data)
    manifest=root/'board.toml'
    text='[board]\nid="SYNTHETIC"\nset="test"\n'
    for name,role in [('bios','bios'),('game','game'),('qsound','aux')]:
        text+=f'\n[[input]]\nid="{name}"\nrole="{role}"\nlabel="{name}"\n'
    for name,data in originals.items():
        text+=f'\n[[region]]\nname="{name}"\nsize={len(data)+4}\n'
        text+=f'\n[[rom]]\nsource="{name}"\nfile="{name}.rom"\nregion="{name}"\nsize={len(data)}\noffset=2\nsha1="{hashlib.sha1(data).hexdigest()}"\n'
        if name=='qsound': text+='transform="swap16"\n'
    manifest.write_text(text,encoding='utf8')
    before={path:hashlib.sha256(path.read_bytes()).hexdigest() for path in paths.values()}
    def run(state,game=None,dsp=None):
        return subprocess.run([sys.argv[1],str(manifest),str(state),str(paths['bios']),
            str(game or paths['game']),str(dsp or paths['qsound'])],capture_output=True,text=True)
    state=root/'private'
    result=run(state)
    assert result.returncode==0,result.stderr
    cache=Path(result.stdout.strip())
    for name,data in originals.items():
        if name=='qsound': data=b''.join(data[i:i+2][::-1] for i in range(0,len(data),2))
        assert (cache/(name+'.bin')).read_bytes()==b'\xff\xff'+data+b'\xff\xff'
    assert run(state).returncode==0
    bad=root/'bad.bin';bad.write_bytes(b'BAD!')
    assert run(root/'rejected',dsp=bad).returncode!=0
    assert not (root/'rejected/roms').exists()
    duplicate=root/'duplicate.zip'
    with zipfile.ZipFile(duplicate,'w') as archive:
        archive.writestr('a/game.rom',originals['game']);archive.writestr('b/game.rom',originals['game'])
    assert run(root/'duplicate-state',game=duplicate).returncode!=0
    assert not (root/'duplicate-state/roms').exists()
    corrupt=cache/'game.bin';corrupt.write_bytes(b'preserve corrupt cache')
    assert run(state).returncode!=0
    assert corrupt.read_bytes()==b'preserve corrupt cache'
    assert before=={path:hashlib.sha256(path.read_bytes()).hexdigest() for path in paths.values()}
print('Native ZIP/raw input validation, wiring, persistence, duplicate/hash refusal and cache protection pass')
