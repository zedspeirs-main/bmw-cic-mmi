#!/usr/bin/env python3
"""Offline check of strong imports against the actual exported CIC libraries.
Only reads local ELF files; never executes them or modifies the head unit.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

def info(p):
    """Use the loader's PT_DYNAMIC / SysV DT_HASH, not section metadata.
    Real CIC libc has no .dynsym/.dynamic sections despite valid mapped tables.
    Reject unsupported versioned or GNU-hash-only files, not empty exports.
    """
    data=p.read_bytes()
    if data[:7]!=b"\x7fELF\x01\x01\x01" or len(data)<52 or struct.unpack_from("<H",data,18)[0]!=42:
        raise ValueError(f"{p}: not a little-endian SH ELF32")
    def require(ok, msg):
        if not ok: raise ValueError(f"{p}: {msg}")
    kind=struct.unpack_from("<H",data,16)[0]
    phoff=struct.unpack_from("<I",data,28)[0]
    entsize,count=struct.unpack_from("<HH",data,42)
    require(entsize==32 and count>0 and phoff+entsize*count<=len(data),"invalid program headers")
    headers=[struct.unpack_from("<8I",data,phoff+i*entsize) for i in range(count)]
    loads=[h for h in headers if h[0]==1]
    require(bool(loads),"missing load segment")
    for h in loads:
        require(h[1]+h[4]<=len(data) and h[4]<=h[5],"invalid load segment")
    def mapped(addr,size):
        positions=[h[1]+addr-h[2] for h in loads if addr>=h[2] and addr+size<=h[2]+h[4]]
        require(len(positions)==1,"unmapped or ambiguous dynamic pointer")
        return positions[0]
    dynamics=[h for h in headers if h[0]==2]
    require(len(dynamics)==1,"missing or duplicate PT_DYNAMIC")
    h=dynamics[0]; dynoff,dynsize=h[1],h[4]
    require(dynsize>=8 and dynsize%8==0 and mapped(h[2],dynsize)==dynoff,"invalid PT_DYNAMIC")
    tags={}
    for off in range(dynoff,dynoff+dynsize,8):
        tag,val=struct.unpack_from("<II",data,off)
        if tag==0:break
        tags.setdefault(tag,[]).append(val)
    else: raise ValueError(f"{p}: unterminated dynamic table")
    def one(tag):
        vals=tags.get(tag,[])
        require(len(vals)==1,f"missing or duplicate dynamic tag {tag:#x}")
        return vals[0]
    require(not any(tag in tags for tag in (0x6ffffff0,0x6ffffffc,0x6ffffffe)),
            "versioned symbols require separate ABI review")
    strsz=one(10); require(strsz>0,"empty dynamic strings")
    stroff=mapped(one(5),strsz)
    strings=data[stroff:stroff+strsz]
    def string(offset):
        require(offset<len(strings),"invalid string offset")
        end=strings.find(b"\0",offset)
        require(end>=0,"unterminated dynamic string")
        return strings[offset:end].decode("ascii")
    require(one(11)==16,"unexpected dynamic symbol entry size")
    haddr=one(4); hoff=mapped(haddr,8)
    nb,nc=struct.unpack_from("<II",data,hoff)
    require(nb>0 and nc>0 and nb+nc<=len(data)//4,"invalid SysV hash dimensions")
    hoff=mapped(haddr,8+4*(nb+nc))
    require(all(v[0]<nc for v in struct.iter_unpack("<I",data[hoff+8:hoff+8+4*(nb+nc)])),
            "invalid SysV hash index")
    symoff=mapped(one(6),16*nc)
    imports=set();exports=set()
    for i in range(1,nc):
        name,_,_,info,other,shndx=struct.unpack_from("<IIIBBH",data,symoff+16*i)
        bind=info>>4; vis=other&3
        if not name:continue
        name=string(name)
        if shndx==0:
            if bind==1:imports.add(name)
        elif bind in (1,2) and vis in (0,3):exports.add(name)
    needed=[string(n) for n in tags.get(1,[])]
    soname=string(one(14)) if 14 in tags else p.name
    return {"path":str(p),"sha256":hashlib.sha256(data).hexdigest(),"kind":kind,
            "needed":needed,"soname":soname,"imports":imports,"exports":exports}

def audit(candidate, libraries):
    return audit_profiles(info(candidate),[info(path) for path in libraries])

def audit_profiles(c,libraries):
    """Compare interface metadata; callers distinguish ELF from CI profiles."""
    by={}
    for lib in libraries:
        if lib["kind"]!=3:raise ValueError("not a shared object: "+lib["path"])
        key=lib["soname"]
        if key in by:raise ValueError("duplicate library SONAME: "+key)
        by[key]=lib
    queue=list(c["needed"]);seen=set();missing=set();available=set()
    while queue:
        name=queue.pop(0)
        if name in seen:continue
        seen.add(name)
        if name not in by:missing.add(name);continue
        available.update(by[name]["exports"])
        queue.extend(by[name]["needed"])
    missing_symbols=sorted(c["imports"]-available)
    return {"candidate":c["path"],"candidate_sha256":c["sha256"],
            "required_libraries":sorted(seen),"missing_libraries":sorted(missing),
            "missing_strong_imports":missing_symbols,
            "providers":[{"soname":name,"sha256":by[name]["sha256"],"path":by[name]["path"]}
                         for name in sorted(seen) if name in by],
            "passed":not missing and not missing_symbols,"runtime_verified":False}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("candidate",type=Path)
    p.add_argument("libraries",type=Path,nargs="+")
    a=p.parse_args()
    result=audit(a.candidate,a.libraries)
    print(json.dumps(result,indent=2))
    raise SystemExit(0 if result["passed"] else 1)
if __name__=="__main__":
    main()
