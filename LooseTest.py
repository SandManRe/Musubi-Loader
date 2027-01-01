"""Integration tests for 2.2 loose packages. All writes go to an isolated fixture."""
from pathlib import Path
import hashlib, shutil, subprocess, sys, tempfile, time
sys.path.insert(0,'tools')
import musubi

game=Path(sys.argv[1])
bin=Path('build/Release').resolve()
with tempfile.TemporaryDirectory(prefix='fixture-',dir='build') as temp:
    lab=Path(temp).resolve()
    (lab/'lab-only').touch()
    archive=lab/'archive'
    archive.mkdir()
    for file in ('archive_00.lnk','load_inf_00.bin',*(f'lfm_order_{i:02}.bin' for i in range(20))):
        shutil.copyfile(game/'archive'/file,archive/file)
    for name in ('OverrideFixture','JingyuniaoDatabaseProbe'):
        p=lab/'mods'/name
        p.mkdir(parents=True)
        (p/'fixture.txt').write_text(('x '+'0'*64+' 0 0 0\n')*(1 if name=='OverrideFixture' else 2))
    left=lab/'mods/Example.Folder'
    right=lab/'mods/Second'
    def package(root,rows):
        folder=root/'resources'
        folder.mkdir(parents=True,exist_ok=True)
        decl=[]
        tsv=[]
        for k,file,mode,tag in rows:
            data=(root.name+file).encode()*8
            (folder/file).write_bytes(data)
            decl.append(f'{k} {hashlib.sha256(data).hexdigest()} {mode} 0 0\n')
            tsv.append(f'{k}\t{file}\t{tag}\n')
        (root/'fixture.txt').write_text(''.join(decl))
        (folder/'archives.tsv').write_text(''.join(tsv))
    def test(mode,expected):
        p=subprocess.run([bin/'PackageTest.exe',mode],cwd=lab,text=True,capture_output=True,timeout=15)
        assert not p.returncode and expected in p.stdout,(mode,p.stdout,p.stderr)
        for _ in range(200):
            if not (archive/'.musubi-20/session.lock').exists():break
            time.sleep(.025)
        assert not any((archive/n).exists() for n in ['archive_20.lnk','lfm_order_20.bin','load_inf_20.bin'])
        print('PASS',mode,expected)
    a=[('Hero/Model','hero.mdltexpk',3,'loose-model'),('Hero/Texture','blue.g1t',4,'loose-texture')]
    b=[('Hero/Texture','blue.g1t',4,'loose-texture')]
    package(left,a)
    package(right,b)
    test('loose','loose-ok')
    for mod in (left,right):
        subprocess.run([sys.executable,'-B','tools/musubi.py','loose',mod],check=True)
        try:musubi.loose_header(mod)
        except FileExistsError:pass
        else:raise AssertionError('overwrite')
    assert len(musubi.validate([], [('Alpha',left),('Beta',right)]))==3
    subprocess.run([sys.executable,'-B','tools/musubi.py','verify',game/'archive','Alpha='+str(left),'Beta='+str(right)],check=True)
    shutil.copyfile(bin/'MusubiArchiveCleanup.exe',lab/'MusubiArchiveCleanup.exe')
    package(left,[('Hero/Model','hero.mdltexpk',3,'-'),('Hero/Texture','blue.g1t',2,'loose-texture'),('Legacy','kept.bin',2,'-')])
    test('mixed','loose-ok')
    for rows,reason in [
        ([('Hero/Model','hero.g1t',3,'-')],'loose-type'),
        ([('Hero/Model','hero.mdltexpk',0,'loose-model')],'loose-mode'),
        ([('Hero/Model','hero.mdltexpk',3,'loose-texture')],'loose-mode'),
        (a+[('Other','blue.g1t',4,'-')],'loose-path-collision'),
        (a+[('mods/Example.Folder/resources/hero.mdltexpk','keep.bin',0,'-')],'loose-path-collision'),
        ([('k'+str(i),str(i)+'.g1t',4,'-') for i in range(64)],'loose-key-capacity')]:
        package(left,rows)
        test('reject-loose',reason)
    package(left,a)
    (left/'resources/blue.g1t').write_bytes(b'wrong')
    test('reject-loose','size-or-content-mismatch')
    package(left,a)
    (left/'resources/archives.tsv').write_text('Hero/Model\t../hero.mdltexpk\tloose-model\n')
    test('reject-loose','invalid-filename')
    for name in ['CON.g1t','LPT1.mdltexpk','../blue.g1t','..','bad name']:
        try:musubi.portable_leaf(name)
        except ValueError:pass
        else:raise AssertionError(name)
    print('PASS invalid paths')
