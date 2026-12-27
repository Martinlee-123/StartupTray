"""Usage: python packaging/package.py StartupTray-src path/to/StartupTray.exe test_dir NEW_DIR"""
import base64, hashlib, subprocess, sys, tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
from make_msi import author,verify
prefix='StartupTray-v0.9.12-RC1-'
here=Path(__file__).resolve().parent
def sha(b): return hashlib.sha256(b).hexdigest()
def pack(path,items):
    with ZipFile(path,'x',compression=ZIP_DEFLATED) as z:
        for key,data in sorted(items.items()):
            meta=ZipInfo(key,(2026,12,28,0,0,0))
            meta.compress_type=ZIP_DEFLATED
            meta.create_system=0
            meta.external_attr=32
            z.writestr(meta,data)
    with ZipFile(path) as z:
        assert z.testzip() is None and set(z.namelist())==set(items)
        for key,data in items.items():
            assert z.read(key)==data
    print('PASS archive',path.name,len(items),sha(path.read_bytes()))
def sums(items):
    return ''.join(f'{sha(b)}  {name}\r\n' for name,b in sorted(items.items())).encode()
def main(src,exe,screens,out):
    if not __debug__: raise RuntimeError('Do not use -O')
    out.mkdir(parents=True,exist_ok=False)
    template=(here/'Start.template.html').read_text('utf-8')
    docs={}
    for name in ['Demo','Timeline','Impact','Tour','Sources']:
        png=(screens/(name+'.png')).read_bytes()
        assert png[:8]==b'\x89PNG\r\n\x1a\n'
        docs['samples/'+name+'.png']=png
        template=template.replace('{{'+name+'}}',base64.b64encode(png).decode('ascii'))
    assert '{{' not in template
    base={'Start.html':template.encode('utf-8'),'README.zh-CN.md':(src/'README.md').read_bytes(),
          'README.en.md':(here/'README.en.md').read_bytes()}
    portable={**base,'StartupTray.exe':exe.read_bytes(),
              'Open-Manager.cmd':b'@echo off\r\nstart "" "%~dp0StartupTray.exe" --details\r\n',
              'Try-Demo.cmd':b'@echo off\r\nstart "" "%~dp0StartupTray.exe" --demo\r\n'}
    portable['SHA256SUMS.txt']=sums(portable)
    pack(out/(prefix+'Portable-x64.zip'),portable)
    msi=out/(prefix+'Setup-x64.msi')
    with tempfile.TemporaryDirectory(dir=out) as folder:
        root=Path(folder)
        inputs=root/'source'
        inputs.mkdir()
        for name in ['Start.html','StartupTray.exe']:
            (inputs/name).write_bytes(portable[name])
        author(msi,inputs,root)
        verify(msi,inputs,root)
    source={'StartupTray-src/'+p.name:p.read_bytes() for p in src.iterdir() if p.is_file() and
            p.suffix in {'.cpp','.hpp','.ico','.js','.manifest','.rc','.ps1','.md'}}
    for name in ['verify_demo.py','verify_install.py','make_msi.py','package.py','Start.template.html','README.en.md']:
        source['packaging/'+name]=(here/name).read_bytes()
    source.update(docs)
    # Repository builds use BUILD.md. In the standalone source archive it is the root README.
    build_doc=next(p for p in (here.parent/'BUILD.md',here/'BUILD.md',here.parent/'README.md') if p.is_file())
    source['README.md']=build_doc.read_bytes()
    source['SHA256SUMS.txt']=sums(source)
    pack(out/(prefix+'Source.zip'),source)
if __name__=='__main__':
    main(*(Path(s).resolve() for s in sys.argv[1:]))
