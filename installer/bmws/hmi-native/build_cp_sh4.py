#!/usr/bin/env python3
"""Compile a pinned-source CP HMI candidate; never create an installable USB."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile

PROFILE = Path(__file__).with_name("cp-pr2-abi.json")
FLAGS = [
    "-m4", "-ml", "-Wa,--isa=sh4", "-std=gnu++98", "-fPIC", "-Os",
    "-Wall", "-ffreestanding", "-fno-builtin", "-fno-exceptions",
    "-fno-rtti", "-fcheck-new", "-fno-stack-protector",
    "-fno-threadsafe-statics", "-fno-use-cxa-atexit",
    "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
]


def run(*args):
    return subprocess.check_output([str(x) for x in args], text=True,
                                   env={**os.environ, "LC_ALL": "C"})


def imports(nm, obj, dynamic=False):
    return {line.split()[-1] for line in run(nm, *(["-D"] if dynamic else []), "-u", obj).splitlines()
            if line.strip()}


def allowed_imports(profile):
    return set().union(*map(set, profile["providers"].values()))


def check_imports(names, profile):
    unknown = names - allowed_imports(profile)
    if unknown:
        raise ValueError("Unverified imports: " + ", ".join(sorted(unknown)))


def check_elf(path, profile, prefix="", reference=False):
    data = path.read_bytes()
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        raise ValueError("Not little-endian ELF32")
    kind, machine = struct.unpack_from("<HH", data, 16)
    flags = struct.unpack_from("<I", data, 36)[0]
    if (kind, machine, flags) != (3, 42, profile["reference_flags" if reference else "candidate_flags"]):
        raise ValueError("Unexpected ELF type, architecture or ISA flags")
    digest = hashlib.sha256(data).hexdigest()
    if reference and digest != profile["reference_sha256"]:
        raise ValueError("Incorrect reference binary")
    phoff = struct.unpack_from("<I", data, 28)[0]
    entsize, count = struct.unpack_from("<HH", data, 42)
    if entsize != 32 or phoff + entsize * count > len(data):
        raise ValueError("Invalid program headers")
    headers = [struct.unpack_from("<8I", data, phoff + i*entsize) for i in range(count)]
    types = {h[0] for h in headers}
    if not {1, 2} <= types or types - {1, 2, 0x6474e551}:
        raise ValueError("Unexpected program header")
    loads = [h for h in headers if h[0] == 1]
    if sorted({h[7] for h in loads}) != profile["load_alignments"]:
        raise ValueError("Load alignment changed")
    if any((h[6] & 3) == 3 for h in loads):
        raise ValueError("Writable executable LOAD")
    readelf, nm = prefix+"readelf", prefix+"nm"
    dyn = run(readelf, "-dW", path)
    needed = re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", dyn)
    if needed != list(profile["providers"]):
        raise ValueError("DT_NEEDED order changed: " + str(needed))
    if not re.search(r"\(SONAME\).*?\[CPPlugin\.so\]", dyn):
        raise ValueError("Wrong SONAME")
    tags = set(re.findall(r"\(([A-Z_0-9]+)\)", dyn))
    if tags - set(profile["dynamic_tags"]) or not {"HASH", "STRTAB", "SYMTAB"} <= tags:
        raise ValueError("Unexpected dynamic tags: " + str(tags-set(profile["dynamic_tags"])))
    und = imports(nm, path, True)
    check_imports(und, profile)
    if reference and und != allowed_imports(profile):
        raise ValueError("Reference import set changed")
    relocs = set(re.findall(r"\bR_SH_\w+", run(readelf, "-rW", path)))
    allowed_relocs = set(profile["relocations"])
    if not reference:
        allowed_relocs.update(profile["additional_field_proven_relocations"])
    if relocs - allowed_relocs:
        raise ValueError("Unverified relocations: " + str(relocs-allowed_relocs))
    if "GLIBC" in run(readelf, "-VW", path):
        raise ValueError("Linux ABI dependency")
    symtab = run(readelf, "--dyn-syms", "-W", path)
    for symbol in ("cpl_create", "cpl_destroy"):
        if not re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"\s*$",symtab,re.M):
            raise ValueError("Missing export: "+symbol)
    if not re.search(r"\b20\s+OBJECT\s+GLOBAL\s+DEFAULT\s+\d+\s+pluginAppInfo\s*$",symtab,re.M):
        raise ValueError("Wrong pluginAppInfo ABI")
    return {"sha256":digest,"flags":flags,"needed":needed,"imports":sorted(und),
            "dynamic_tags":sorted(tags),"relocations":sorted(relocs),
            "program_header_types":sorted(types),"load_alignments":profile["load_alignments"],
            "status":"REFERENCE_CHECKED" if reference else "STATIC_ONLY_NOT_FOR_INSTALL",
            "runtime_verified":False}


def build(upstream, out, prefix, profile):
    from native_menu_candidate import candidate, manifest_candidate, git_blob, CP_SHA, MANIFEST_SHA, XML_SHA
    src = upstream/"cpl/src/plugin"
    raw = [(src/name).read_bytes() for name in ("CPPlugin.cpp","CPPlugin.manifest","CPPlugin.xml")]
    if [git_blob(r) for r in raw] != [CP_SHA,MANIFEST_SHA,XML_SHA]:
        raise ValueError("Source identity mismatch")
    with tempfile.TemporaryDirectory(prefix="bmws-cp-sh4-") as tmp:
        work = Path(tmp)
        cpp = work/"CPPlugin.cpp"
        cpp.write_text(candidate(raw[0].decode()))
        obj = work/"CPPlugin.o"
        cc, assembler, ld, nm = [prefix+x for x in ("g++","as","ld","nm")]
        run(cc,*FLAGS,"-I"+str(src),"-I"+str(upstream/"cpl/src/cic"),
            "-c",cpp,"-o",obj)
        check_imports(imports(nm,obj)-{"_GLOBAL_OFFSET_TABLE_"},profile)
        libs=[]
        for i,(soname,names) in enumerate(profile["providers"].items()):
            asm=work/f"stub{i}.s"
            stubobj=work/f"stub{i}.o"
            stub=work/f"stub{i}.so"
            lines=[".text",".align 2"]
            for name in names:
                if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*",name):
                    raise ValueError("Invalid symbol")
                lines += [f".global {name}",f".type {name}, @function",f"{name}:","trapa #0",f".size {name}, .-{name}"]
            asm.write_text("\n".join(lines)+"\n")
            run(assembler,"-little","--isa=sh4","-o",stubobj,asm)
            run(ld,"-EL","-shared","--hash-style=sysv","-soname",soname,"-o",stub,stubobj)
            libs.append(stub)
        result=work/"CPPlugin.experimental.so"
        run(ld,"-EL","-shared","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs",
            "-soname","CPPlugin.so","-o",result,obj,*libs)
        report=check_elf(result,profile,prefix)
        report.update({"compiler":run(cc,"--version").splitlines()[0],
                       "upstream_commit":profile["upstream_commit"],
                       "reference_sha256":profile["reference_sha256"]})
        out.mkdir(parents=True,exist_ok=False)
        shutil.copyfile(result,out/result.name)
        (out/"CPPlugin.manifest").write_text(manifest_candidate(raw[1].decode()))
        (out/"CPPlugin.xml").write_bytes(raw[2])
        (out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        (out/"NOT-FOR-INSTALL.txt").write_text("Static ABI checks only. No CIC validation. No installer.\n")
        print(json.dumps(report,indent=2))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference",type=Path)
    parser.add_argument("--upstream",type=Path)
    parser.add_argument("--out",type=Path)
    parser.add_argument("--prefix",default="sh4-linux-gnu-")
    args=parser.parse_args()
    profile=json.loads(PROFILE.read_text())
    if args.reference:
        print(json.dumps(check_elf(args.reference,profile,reference=True),indent=2))
    elif args.upstream and args.out:
        build(args.upstream.resolve(),args.out,args.prefix,profile)
    else:
        parser.error("Provide --reference, or --upstream and --out")


if __name__=="__main__":
    main()
