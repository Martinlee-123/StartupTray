"""Usage: python packaging/package.py StartupTray-src path/to/StartupTray.exe test_dir NEW_DIR"""
import argparse, os, re, base64, hashlib, subprocess, sys, tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
from make_msi import author,verify
prefix='StartupTray-v0.9.13-RC2-'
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
def sign(path, thumbprint):
    tools = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10/bin"
    sdk = sorted(tools.glob("10.*/x64/signtool.exe"), reverse=True)
    if not sdk or not re.fullmatch(r"[0-9a-fA-F]{40}", thumbprint):
        raise RuntimeError("Expected Windows SDK and a code-signing certificate thumbprint")
    # The thumbprint selects a certificate in CurrentUser/My. No key is exported.
    subprocess.run([str(sdk[0]), "sign", "/sha1", thumbprint, "/fd", "SHA256",
                    "/tr", "https://timestamp.digicert.com", "/td", "SHA256", str(path)],
                   check=True, timeout=120)
    subprocess.run([str(sdk[0]), "verify", "/pa", "/all", "/tw", str(path)], check=True, timeout=120)
    shell = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
    subprocess.run([str(shell), "-NoProfile", "-NonInteractive", "-Command",
        "$s=Get-AuthenticodeSignature -LiteralPath $env:ST_FILE; "
        "if ($s.Status -ne 'Valid' -or !$s.TimeStamperCertificate -or "
        "$s.SignerCertificate.Thumbprint -ne $env:ST_EXPECTED) { exit 1 }"],
        env={**os.environ, "ST_FILE":str(path), "ST_EXPECTED":thumbprint}, check=True, timeout=120)


def main(src,exe,screens,out,thumbprint=None):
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
    data=exe.read_bytes()
    if thumbprint is not None:
        with tempfile.TemporaryDirectory(dir=out) as scratch:
            target=Path(scratch)/"StartupTray.exe"
            target.write_bytes(data)
            sign(target,thumbprint)
            data=target.read_bytes()
    portable={**base,'StartupTray.exe':data,
              'Open-Manager.cmd':b'@echo off\r\nstart "" "%~dp0StartupTray.exe" --details\r\n',
              'Try-Demo.cmd':b'@echo off\r\nstart "" "%~dp0StartupTray.exe" --demo\r\n'}
    portable['SHA256SUMS.txt']=sums(portable)
    msi_name=prefix+'Setup-x64.msi'
    with tempfile.TemporaryDirectory(dir=out) as folder:
        root=Path(folder)
        inputs=root/'source'
        inputs.mkdir()
        for name in ['Start.html','StartupTray.exe']:
            (inputs/name).write_bytes(portable[name])
        msi=root/msi_name
        author(msi,inputs,root)
        if thumbprint is not None:
            sign(msi,thumbprint)
        verify(msi,inputs,root)
        msi.replace(out/msi_name)
    pack(out/(prefix+'Portable-x64.zip'),portable)
    source={'StartupTray-src/'+p.name:p.read_bytes() for p in src.iterdir() if p.is_file() and
            p.suffix in {'.cpp','.hpp','.ico','.js','.manifest','.rc','.ps1','.md'}}
    for name in ['verify_demo.py','verify_install.py','verify_desktop.py','verify_signing.ps1',
                 'verify_trust.cpp','make_msi.py','package.py','Start.template.html','README.en.md']:
        source['packaging/'+name]=(here/name).read_bytes()
    source.update(docs)
    # Repository builds use BUILD.md. In the standalone source archive it is the root README.
    build_doc=next(p for p in (here.parent/'BUILD.md',here/'BUILD.md',here.parent/'README.md') if p.is_file())
    source['README.md']=build_doc.read_bytes()
    source['SHA256SUMS.txt']=sums(source)
    pack(out/(prefix+'Source.zip'),source)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", type=Path, nargs=4)
    parser.add_argument("--sign-thumbprint", help="Trusted, timestamped EXE and MSI signing")
    args=parser.parse_args()
    main(*(p.resolve() for p in args.paths),thumbprint=args.sign_thumbprint)
