"""Musubi offline resource tools. Python 3.10+."""
from pathlib import Path
from bisect import bisect_left
from hashlib import sha256
from struct import unpack_from
import argparse, csv, re, struct, stat
import sys
LIMIT = 64 << 20  # effects only
ARCHIVE_LIMIT = 384 << 20
BUDGET = 512 << 20
CHUNK = 1 << 20

def transfer_bytes(src, length, out=None):
    check(0 < length <= ARCHIVE_LIMIT, 'invalid or oversized payload')
    h = sha256()
    while length:
        block = src.read(min(CHUNK, length))
        check(block, 'short payload')
        h.update(block)
        if out is not None:
            check(out.write(block) == len(block), 'short write')
        length -= len(block)
    return h.hexdigest()





def check(ok, msg):
    if not ok:
        raise ValueError(msg)


def u(b, i):
    return unpack_from("<I", b, i)[0]


def sort_key(s):
    h = 0x811c9dc5
    for b in s:
        h = ((h * 0x1000193) ^ (b if b < 128 else b - 256)) & 0xffffffffffffffff
    return h, s


class Archive:
    def __init__(self, root, slot):
        self.slot = slot
        self.path = root / f"archive_{slot:02}.lnk"
        load = (root / f"load_inf_{slot:02}.bin").read_bytes()
        h = (root / f"lfm_order_{slot:02}.bin").read_bytes()
        with self.path.open("rb") as f:
            magic, n, size, alignment = unpack_from("<8sQQQ", f.read(32))
            check(magic == b"K300\0\0\0\0" and size == self.path.stat().st_size
                  and alignment == 2048 and 0 < n <= 65535, "K300 header")
            directory = f.read(32*n)
        check(len(directory) == 32*n and size % 2048 == 0, "directory")
        check(len(load) == 4 + 12*n and u(load, 0) == n, "load count")
        check(unpack_from("<4s4I", h) == (b"LFMO", 1, n, 32, 40), "LFMO header")
        start = u(h, 24)
        check(40+12*n == u(h, 20) == u(h, 36) < start < len(h)
              and h[start-1] == 0, "LFMO string pool")
        self.names = []
        self.rows = []
        end = 32 + 32*n
        for j in range(n):
            p, length, stored, flag = unpack_from("<4Q", directory, j*32)
            check(p % alignment == 0 and p >= end and p+stored <= size, "extent")
            end = p + stored
            check(flag in (0, 1) and (flag or stored == length), "storage type")
            check(unpack_from("<IIB", load, 4+12*j) == (j, length, flag), "load record")
            idx, off = unpack_from("<II", h, 44+12*j)
            check(idx == j and start <= off < len(h) and h[off] == 47, "LFMO record")
            self.names.append(h[off:h.index(0, off)])
            self.rows.append((p, length, stored, flag))
        self.index = sorted((sort_key(s), j) for j, s in enumerate(self.names))

    def lookup(self, name):
        key = sort_key(name)
        pos = bisect_left(self.index, (key, -1))
        if pos < len(self.index) and self.index[pos][0] == key:
            return self.index[pos][1]

    def transfer(self, j, out=None):
        check(0 <= j < len(self.rows), "row outside archive")
        p, length, stored, flag = self.rows[j]
        check(not flag and stored == length, "compressed entry not supported")
        with self.path.open("rb") as f:
            f.seek(p)
            return transfer_bytes(f, length, out)

    def read(self, j, limit=LIMIT):
        check(0 <= j < len(self.rows), "row outside archive")
        p, length, stored, flag = self.rows[j]
        check(0 < length <= limit, "invalid or oversized payload")
        check(not flag and stored == length, "compressed entry not supported")
        with self.path.open("rb") as f:
            f.seek(p)
            data = f.read(length)
        check(len(data) == length, "short payload")
        return data


def entries(b):
    check(b[:8]==b'EFFRESPK' and u(b,16)==len(b),'container')
    base=u(b,u(b,32))
    check(b[base:base+8]==b'G1E_PACK','pack')
    n=u(b,base+20)
    offsets,sizes,h=[base+u(b,base+k) for k in (32,36,40)]
    count=u(b,h)
    check(h+8+8*count<=base+u(b,base+16)<=len(b),'table')
    seen=set()
    for bucket in range(count):
        key,j=unpack_from('<II',b,h+8+8*bucket)
        if key==0xffffffff:continue
        check(j<n and j not in seen,'row')
        seen.add(j)
        p=base+u(b,offsets+4*j)
        size=u(b,sizes+4*j)
        check(b[p:p+4]==b'XF1G' and u(b,p+8)==size and p+size<=base+u(b,base+16),'effect')
        yield key,j,p,size,bucket,count
    check(len(seen)==n,'coverage')

def slot(k,n):
    v=(9*k)&0x7fffffff
    v^=v>>11
    return ((v*32769+(k>>16))&0x7fffffff)%n

def plain(p, folder=False):
    st=p.lstat()
    check(not getattr(st,'st_file_attributes',0)&stat.FILE_ATTRIBUTE_REPARSE_POINT
          and (stat.S_ISDIR if folder else stat.S_ISREG)(st.st_mode), 'not a plain input')
    return st.st_size

def payload(p, limit=LIMIT):
    n=plain(p)
    check(0<n<=limit,'invalid file size')
    with p.open('rb') as f:
        data=f.read(limit+1)
    check(len(data)==n,'input changed')
    return data

def key(s):
    check(re.fullmatch(r'[a-zA-Z0-9_./-]{1,240}',s) and
          all(part and not part.startswith('.') for part in s.split('/')), 'invalid key')
    return b'/'+s.upper().encode()

def digest(b):
    return sha256(b).hexdigest()

LOOSE = {'loose-model': ('LooseModel', '.mdltexpk'), 'loose-texture': ('LooseTexture', '.g1t')}

def portable_leaf(s):
    check(re.fullmatch(r'[A-Za-z0-9_.-]{1,128}',s) and not s.startswith('.') and not s.endswith('.')
          and not re.fullmatch(r'CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]',s.partition('.')[0].upper()),'invalid loose path component')

def route(root,file,kind):
    plain(root,True)
    leaf=root.resolve().name
    portable_leaf(leaf)
    portable_leaf(file)
    suffix=next(ext for mode,ext in LOOSE.values() if mode==kind)
    check(file.lower().endswith(suffix),'wrong loose extension')
    return key(f'mods/{leaf}/resources/{file}')

def loose_header(root):
    # For a new, loose-only package. Never overwrite an existing declaration.
    folder=root/'resources'
    plain(root,True)
    plain(folder,True)
    rows=[]
    keys=set()
    paths=set()
    for line in payload(folder/'archives.tsv',4<<20).decode('ascii').splitlines():
        fields=line.split()
        check(len(fields)==3 and fields[2] in LOOSE,'expected NAME FILE loose-model or loose-texture')
        name,file,tag=fields
        mode=LOOSE[tag][0]
        path=route(root,file,mode)
        local=key(name)
        check(local not in keys and path not in paths,'duplicate loose key or file')
        keys.add(local)
        paths.add(path)
        check(len(keys)<=64,'native capacity')
        n=plain(folder/file)
        with (folder/file).open('rb') as src:
            sha=transfer_bytes(src,n)
            check(not src.read(1),'file changed')
        rows.append(f'{{"{name}","{sha}",HybridArchiveMode::{mode},0,0}},')
    check(rows,'empty manifest')
    with (root/'Package.h').open('x',encoding='ascii') as out:
        print('static constexpr HybridArchiveEntry resources[]={',*rows,'};',sep='\n',file=out)
    print('PASS',len(rows),'loose declarations')

def validate(archives, mods):
    owners=set()
    routes=set()
    result={}
    total=native=0
    pattern=r'\{\s*"([^"]+)"\s*,\s*"([a-fA-F0-9]{64})"\s*,\s*HybridArchiveMode::(Override|Add|NativeAdd|LooseModel|LooseTexture)\s*,\s*(0|[1-9]\d*)\s*,\s*(0|[1-9]\d*)\s*\},?'
    for owner,root in mods:
        prefix=key(owner)
        check(b'/' not in prefix[1:] and prefix not in owners,'duplicate or invalid owner')
        owners.add(prefix)
        folder=root/'resources'
        plain(folder,True)
        lines=payload(root/'Package.h',4<<20).decode('ascii').strip().splitlines()
        check(3<=len(lines)<=65537 and lines[0].strip()=='static constexpr HybridArchiveEntry resources[]={' and lines[-1].strip()=='};', 'unsupported Package.h format')
        pending={}
        for i,line in enumerate(lines[1:-1],1):
            m=re.fullmatch(pattern,line.strip())
            check(m and (line.rstrip().endswith(',') or i==len(lines)-2),f'{owner} header line {i+1}')
            name,sha,mode,a,j=m.groups()
            k=key(name)
            check(k not in pending,'duplicate local key')
            pending[k]=(sha.lower(),mode,int(a),int(j))
        for line in payload(folder/'archives.tsv',4<<20).decode('ascii').splitlines():
            fields=line.split()
            check(len(fields)==3,'invalid manifest')
            name,file,base=fields
            k=key(name)
            check(k in pending,f'{owner} undeclared or repeated key {name}')
            sha,mode,a,j=pending.pop(k)
            if base in LOOSE:
                target=LOOSE[base][0]
                check(mode in ('NativeAdd',target),'incompatible loose mode')
                mode,base=target,'-'
            loose=mode in ('LooseModel','LooseTexture')
            is_native=loose or mode=='NativeAdd'
            full=prefix+k if is_native else k
            native+=is_native
            check(native<=64 and len(full)<=241,'native capacity or key length')
            if full in result:
                raise ValueError(f'conflict {result[full][0]} + {owner} {full.decode()}')
            check(re.fullmatch(r'[\w.-]{1,128}',file,re.ASCII) and not file.startswith('.') and not file.endswith('.'),'invalid filename')
            hits=[(arc,row) for arc in archives if (row:=arc.lookup(full)) is not None]
            if mode=='Override':
                check(hits and (hits[-1][0].slot,hits[-1][1])==(a,j),name+' override target')
                check(hits[-1][0].transfer(j)==base.lower(),name+' base digest')
            else:
                check(not hits and base=='-' and a==j==0,name+' invalid addition')
            n=plain(folder/file)
            if loose:
                physical=route(root,file,mode)
                check(physical not in routes and all(arc.lookup(physical) is None for arc in archives),'loose path collision')
                routes.add(physical)
            else:
                total+=(n+2047)&~2047
            check(0<n<=ARCHIVE_LIMIT and total<=BUDGET,name+' size or payload digest')
            with (folder/file).open('rb') as src:
                check(transfer_bytes(src,n)==sha and not src.read(1),name+' size or payload digest')
            result[full]=(owner,mode,sha)
        check(not pending,owner+' missing manifest entry')
    check(routes.isdisjoint(result),'loose path conflicts with declared name')
    check(len(result)<=65535,'too many entries')
    return result

def make_pack(fx,atlas):
    for b,magic in ((fx,b'XF1G5200'),(atlas,b'GT1G0600')):
        check(len(b)>=32 and b[:8]==magic and u(b,8)==len(b),'invalid effect or atlas header')
    n=len(fx)
    tex=(256+n+127)&~127
    size=tex+len(atlas)
    check(size<=LIMIT and 0<u(atlas,16)<=4096,'size or texture count')
    b=bytearray(tex)
    struct.pack_into('<8s17I',b,0,b'EFFRESPK',0x1010000,48,size,3,2,0,48,64,0,0,128,0,tex,0,128+n,0,len(atlas))
    struct.pack_into('<8s19I',b,128,b'G1E_PACK',0x1010000,48,128+n,1,1,0,48,64,80,0,128,0,0,0,n,0,0,0,3)
    b[216:240]=b'\xff'*24
    marker=812301  # temporary bucket key, rewritten by the host
    struct.pack_into('<II',b,216+slot(marker,3)*8,marker,0)
    b[256:256+n]=fx
    b=bytes(b)+atlas
    check(list(entries(b))==[(marker,0,256,n,slot(marker,3),3)],'pack self-check')
    return b,struct.pack('<If3I4i',1,1000.,0,0,0,-1,-1,-1,-1)

def fnv(data):
    value=14695981039346656037
    for x in data:
        value=((value^x)*1099511628211)&0xffffffffffffffff
    return value

def effects(arc):
    with arc.path.open('rb') as f:
        for row,(pos,n,stored,flag) in enumerate(arc.rows):
            if flag or stored<8:continue
            f.seek(pos)
            if f.read(8)!=b'EFFRESPK':continue
            b=arc.read(row,128<<20)
            for visual,_,p,size,_,_ in entries(b):
                yield row,visual,b[p:p+size]


def destination(path, archive=None):
    parent=path.parent.resolve(strict=True)
    for d in [parent,*parent.parents]:
        check(not (d/'nioh2.exe').exists() and d!=archive,'output in game or archive')
    check(not path.exists() and not path.is_symlink(),'output already exists')

def report(source,index):
    reader=csv.DictReader(source)
    fields='cast guardian actor motion ms source kind effect slots emitters size verified fnv'.split()
    extra=['submitted','created']
    check(reader.fieldnames in (fields,fields+extra),'unsupported capture columns')
    yield fields+extra+['candidates_slot_row_visual']
    for r in reader:
        check(None not in r and all(v and re.fullmatch('[0-9]{1,20}',v) for v in r.values()),'non-numeric trace')
        if not int(r['effect']):continue
        hits=index.get((int(r['size']),int(r['fnv'])),[]) if int(r['verified']) else []
        yield [r[f] for f in fields]+[r.get(f,'') for f in extra]+['|'.join(hits)]

def main():
    parser=argparse.ArgumentParser()
    sub=parser.add_subparsers(dest='cmd',required=True)
    sub.add_parser('loose',help='generate Package.h for a new loose-only mod').add_argument('source',type=Path)
    for cmd in ('find','export','verify','effects','trace','pack'):
        p=sub.add_parser(cmd)
        if cmd=='pack':
            p.add_argument('g1e',type=Path)
            p.add_argument('g1t',type=Path)
        else:
            p.add_argument('archive',type=Path)
        if cmd in ('find','export'):
            p.add_argument('slot',type=int,choices=range(20))
            p.add_argument('row',type=int,nargs='?' if cmd=='find' else None)
        if cmd=='find':p.add_argument('--name')
        if cmd=='export':p.add_argument('--visual',type=int)
        if cmd in ('export','pack'):p.add_argument('out',type=Path)
        if cmd=='verify':p.add_argument('mods',nargs='+',metavar='OWNER=SOURCE')
        if cmd in ('effects','trace'):p.add_argument('--slots',type=int,nargs='+',choices=range(20))
        if cmd=='trace':
            p.add_argument('csv',type=Path)
            p.add_argument('--resources',action='append',type=Path,default=[])
        if cmd=='effects':p.add_argument('--visual',type=int)
    a=parser.parse_args()
    if a.cmd=='loose':
        loose_header(a.source)
        return
    if a.cmd=='pack':
        pair=make_pack(payload(a.g1e),payload(a.g1t))
        destination(a.out)
        a.out.mkdir()
        for name,b in zip(('arrival.effrespk','arrival.event'),pair):
            with (a.out/name).open('xb') as f:f.write(b)
            print(name,digest(b))
        return
    root=a.archive.resolve(strict=True)
    output=csv.writer(sys.stdout,lineterminator='\n')
    if a.cmd in ('find','export'):
        arc=Archive(root,a.slot)
        if a.cmd=='find':
            output.writerow(['slot','row','name','size','compressed','sha256'])
            for j in ([a.row] if a.row is not None else range(len(arc.rows))):
                check(0<=j<len(arc.rows),'row outside archive')
                name=arc.names[j].decode('ascii','backslashreplace')
                if a.name and a.name.upper() not in name.upper():continue
                _,n,_,flag=arc.rows[j]
                sha=arc.transfer(j) if a.row is not None and not flag and 0<n<=ARCHIVE_LIMIT else ''
                output.writerow([a.slot,j,name,n,flag,sha])
        else:
            destination(a.out,root)
            if a.visual is None:
                out=a.out.open('xb')
                try:
                    with out:
                        sha=arc.transfer(a.row,out)
                except BaseException:
                    a.out.unlink(missing_ok=True)
                    raise
                print(arc.rows[a.row][1],sha)
                return
            b=arc.read(a.row,128<<20)
            if a.visual is not None:
                matches=[(p,n) for k,_,p,n,_,_ in entries(b) if k==a.visual]
                check(len(matches)==1,'missing or ambiguous visual')
                p,n=matches[0]
                check(n<=LIMIT,"oversized visual")
                b=b[p:p+n]
            with a.out.open('xb') as f:f.write(b)
            print(len(b),digest(b))
    elif a.cmd=='verify':
        mods=[]
        for item in a.mods:
            owner,sep,path=item.partition('=')
            check(sep and path,'expected OWNER=SOURCE')
            mods.append((owner,Path(path)))
        rows=validate([Archive(root,i) for i in range(20)],mods)
        print('PASS',len(rows),'resources',len(mods),'mods')
    else:
        index={}
        if a.cmd=='effects':output.writerow(['slot','row','visual','size','fnv'])
        for i in dict.fromkeys(a.slots or range(20)):
            for row,k,b in effects(Archive(root,i)):
                if a.cmd=='effects':
                    if a.visual in (None,k):output.writerow([i,row,k,len(b),fnv(b)])
                else:
                    index.setdefault((len(b),fnv(b)),[]).append(f'{i}/{row}/{k}')
        if a.cmd=='trace':
            for i,folder in enumerate(a.resources):
                plain(folder,True)
                for line in payload(folder/'archives.tsv',4<<20).decode('ascii').splitlines():
                    _,file,_=line.split()
                    check(re.fullmatch(r'[a-zA-Z0-9_.-]{1,128}',file) and not file.startswith('.'),'invalid filename')
                    if file.lower().endswith('.g1e'):
                        b=payload(folder/file)
                        check(b[:4]==b'XF1G' and len(b)==u(b,8),'invalid G1E')
                        index.setdefault((len(b),fnv(b)),[]).append(f'mod{i}/{file}')
                    elif file.lower().endswith('.effrespk'):
                        b=payload(folder/file)
                        for _,row,p,n,_,_ in entries(b):
                            index.setdefault((n,fnv(b[p:p+n])),[]).append(f'mod{i}/{file}/row{row}')
            with a.csv.open(encoding='utf-8-sig',newline='') as f:output.writerows(report(f,index))

if __name__=='__main__':
    try:main()
    except (OSError,ValueError,struct.error,csv.Error) as error:
        sys.exit(error.strerror if isinstance(error,OSError) else str(error))
