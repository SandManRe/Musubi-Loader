"""Run with Python 3.11+ and a read-only game root argument from this project."""
import hashlib, re, shutil, struct, subprocess, sys, tempfile, time
from pathlib import Path
sys.path.insert(0,'tools')
import musubi as sdk

game=Path(sys.argv[1])/'archive'
build=Path('build').resolve()
exe=build/'Release/PackageTest.exe'
owner='JingyuniaoDatabaseProbe'
other='OverrideFixture'
MiB=1<<20

def digest(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def package(id, sizes, override=False):
    folder=lab/'mods'/id
    res=folder/'resources'
    res.mkdir(parents=True,exist_ok=True)
    with (folder/'fixture.txt').open('w') as desc,(folder/'Package.h').open('w') as header,(res/'archives.tsv').open('w') as manifest:
        print('static constexpr HybridArchiveEntry resources[]={',file=header)
        for i,n in enumerate(sizes):
            name=key if override else 'MODEL'+str(i)
            file=res/(str(i)+'.bin')
            if override:
                shutil.copyfile(export,file)
                with file.open('r+b') as f:f.write(b'X')
            else:
                with file.open('wb') as f:
                    f.seek(n-1)
                    f.write(bytes([1+i]))
            sha=digest(file)
            mode,slot,base=('Override',1,white) if override else ('NativeAdd',0,'-')
            print(name,sha,1 if override else 2,slot,0,file=desc)
            print(name,file.name,base,sep='\t',file=manifest)
            print(f'{{"{name}","{sha}",HybridArchiveMode::{mode},{slot},0}},',file=header)
        print('};',file=header)
    return id,folder

def clean():
    for _ in range(600):
        if not (store/'session.lock').exists():break
        time.sleep(.05)
    assert not (store/'session.lock').exists() and not any(f.exists() for f in leaves)
    assert not list(store.glob('*.partial'))

def run(label,mods,expected='built',stale=False):
    rows=sdk.validate([baseArc],mods)
    mode='large-override' if len(mods)>1 else 'large'
    start=time.perf_counter()
    p=subprocess.Popen([exe,mode,'hold'],cwd=lab,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    try:
        lines=''
        for line in p.stdout:
            lines+=line
            if 'fixture-ready' in line:break
        elapsed=time.perf_counter()-start
        assert 'fixture-ready' in lines and 'archive-objects '+expected in lines,lines
        if stale:assert 'archive-cache reused' in lines
        peak=int(re.search('assembly-peak-commit=([0-9]+)',lines)[1])/MiB
        pack=sdk.Archive(arc,20)
        assert pack.names==sorted(rows)
        for i,k in enumerate(pack.names):assert pack.transfer(i)==rows[k][2]
        objects=[store/(digest(f).upper()+'.bin') for f in leaves]
        assert all(f.samefile(obj) for f,obj in zip(leaves,objects))
        out=p.communicate('x\n',timeout=90)[0]
        assert p.returncode==0 and 'large-copy-ok' in out,out
        clean()
        print(f'PASS {label} {elapsed:.3f}s peak private commit {peak:.2f} MiB',flush=True)
        return {f:f.stat().st_mtime_ns for f in objects}
    finally:
        if p.poll() is None:p.kill();p.wait()

def reject(mod,reason):
    try:sdk.validate([baseArc],[mod])
    except ValueError:pass
    else:raise AssertionError('accepted by SDK')
    r=subprocess.run([exe,'oversize'],cwd=lab,capture_output=True,text=True,timeout=60)
    assert r.returncode==0 and reason in r.stdout,r.stdout
    clean()
    print('PASS',reason)

with tempfile.TemporaryDirectory(prefix='fixture-',dir=build) as root:
    lab=Path(root)
    arc=lab/'archive'
    arc.mkdir()
    store=arc/'.musubi-20'
    leaves=[arc/n for n in ['archive_20.lnk','lfm_order_20.bin','load_inf_20.bin']]
    (lab/'lab-only').touch()
    shutil.copyfile(exe.with_name('MusubiArchiveCleanup.exe'),lab/'MusubiArchiveCleanup.exe')
    for name in ['archive_00.lnk','load_inf_00.bin']+[f'lfm_order_{i:02}.bin' for i in range(20)]:
        shutil.copyfile(game/name,arc/name)
    # Remap the original texture to row zero of a miniature test archive.
    export=lab/'white.bin'
    subprocess.run([sys.executable,'-B','tools/musubi.py','export',game,'1','1696',export],check=True)
    key=sdk.Archive(game,1).names[1696][1:].decode()
    white=digest(export)
    assert white=='11ce2841275820cc199db43263bf8f578e42dd3852f9cf92464a07e20a7ac0bb'
    n=export.stat().st_size
    size=2048+((n+2047)&~2047)
    with (arc/'archive_01.lnk').open('wb') as f,export.open('rb') as source:
        f.write(struct.pack('<8s7Q',b'K300',1,size,2048,2048,n,n,0))
        f.seek(2048)
        shutil.copyfileobj(source,f)
        f.truncate(size)
    (arc/'load_inf_01.bin').write_bytes(struct.pack('<4I',1,0,n,0))
    (arc/'lfm_order_01.bin').write_bytes(struct.pack('<4s12I',b'LFMO',1,1,32,40,52,53,0,0,52,0,0,53)+b'\0/'+key.encode()+b'\0')
    baseArc=sdk.Archive(arc,1)
    x=package(other,[n],True)
    y=package(owner,[319014720,1])
    stamp=run('304.24 MiB cold',[y])
    assert run('304.24 MiB warm',[y],'reused')==stamp
    for f,obj in zip(leaves,stamp):f.hardlink_to(obj)
    assert run('stale recovery',[y],'reused',True)==stamp
    run('with White Tiger override',[y,x])
    with (y[1]/'resources/0.bin').open('r+b') as f:f.write(b'x')
    reject(y,'size-or-content-mismatch')
    run('384 + 128 MiB',[package(owner,[384*MiB,128*MiB])])
    reject(package(owner,[384*MiB+1,1]),'bad-size')
    reject(package(owner,[384*MiB,128*MiB-1,1]),'archive-budget')
