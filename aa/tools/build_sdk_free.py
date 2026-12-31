#!/usr/bin/env python3
"""Experimental SH4 AAPlugin build. No QNX SDK, no deployment."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
# Additional libc calls declared in AAPlugin.cpp but not in the historical
# link_providers.json. The 1.1.2 release imports all of them; actual CIC
# provider export tables still need to be checked.
LIBC_PROVISIONAL = {
    "access", "memset", "mkdir", "mmap", "pthread_detach", "pthread_join",
    "pthread_mutex_init", "pthread_self", "shm_open", "spawnl",
    "unlink", "waitpid",
}
FLAGS = [
    "-m4", "-ml", "-Wa,--isa=sh4", "-std=gnu++98", "-fPIC", "-Os",
    "-Wall", "-ffreestanding", "-fno-builtin", "-fno-exceptions",
    "-fno-rtti", "-fcheck-new", "-fno-stack-protector",
    "-fno-threadsafe-statics", "-fno-use-cxa-atexit",
    "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
]
EXPORTS = {"aap_create", "aap_destroy", "pluginAppInfo"}
SONAMES = {"libCoreFramework.A.so", "libAppFramework.A.so", "libecpp-ne.so.4", "libc.so.2"}


def run(*args):
    args = [str(x) for x in args]
    print("+", shlex.join(args), flush=True)
    return subprocess.check_output(args, text=True, env={**os.environ, "LC_ALL": "C"})


def imports(nm, obj, dynamic=False):
    args = ["-D"] if dynamic else []
    return {line.split()[-1] for line in run(nm, *args, "-u", obj).splitlines()
            if line.strip()}


def check_imports(names, allowed):
    unknown = names - allowed - {"_GLOBAL_OFFSET_TABLE_"}
    if unknown:
        raise ValueError("Unapproved imports: " + ", ".join(sorted(unknown)))


def validate_elf(path, readelf, nm, allowed):
    data = path.read_bytes()
    if data[:7] != b"\x7fELF\x01\x01\x01":
        raise ValueError("Expected little-endian ELF32")
    kind, machine = struct.unpack_from("<HH", data, 16)
    flags = struct.unpack_from("<I", data, 36)[0]
    if (kind, machine, flags) != (3, 42, 9):
        raise ValueError("Expected ET_DYN / EM_SH / EF_SH4 (not SH4A)")
    dyn = run(readelf, "-dW", path)
    needed = set(re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", dyn))
    if needed != SONAMES:
        raise ValueError(f"Unexpected DT_NEEDED: {sorted(needed)}")
    if "(HASH)" not in dyn or any(tag in dyn for tag in
                                   ("(GNU_HASH)", "(RPATH)", "(RUNPATH)", "(RELR)", "(TEXTREL)",
                                    "(INIT_ARRAY)", "(FINI_ARRAY)", "(RELACOUNT)")):
        raise ValueError("Unexpected dynamic tags")
    if not re.search(r"\(SONAME\).*?\[AAPlugin\.so\]", dyn):
        raise ValueError("Unexpected SONAME")
    if "GLIBC" in run(readelf, "-VW", path):
        raise ValueError("Linux symbol version dependency")
    und = imports(nm, path, True)
    check_imports(und, allowed)
    defined = {line.split()[-1] for line in run(nm, "-D", "--defined-only", path).splitlines()
               if line.strip()}
    if not EXPORTS <= defined:
        raise ValueError("Missing plugin entry points: " + str(EXPORTS - defined))
    symtab = run(readelf, "--dyn-syms", "-W", path)
    if not re.search(r"\b20\s+OBJECT\s+GLOBAL\s+DEFAULT\s+\d+\s+pluginAppInfo\s*$",
                     symtab, re.MULTILINE):
        raise ValueError("pluginAppInfo must be a 20-byte object")
    return {"needed": sorted(needed), "imports": sorted(und),
            "additional_manifest_libc_imports": sorted(und & LIBC_PROVISIONAL),
            "entry_points": sorted(EXPORTS),
            "dynamic_tags": sorted(set(re.findall(r"\(([A-Z_0-9]+)\)", dyn))),
            "loader_review": ["SH relocation processing and segment alignment",
                              "GCC 3.3.5 versus modern GCC C++ ABI"],
            "relocations": sorted(set(re.findall(r"\bR_SH_\w+", run(readelf, "-rW", path))))}


def elf_profile(path, readelf, nm):
    """Observe loader-facing properties without executing a target binary."""
    data = path.read_bytes()
    if data[:7] != b"\x7fELF\x01\x01\x01" or len(data) < 52:
        raise ValueError(f"{path}: expected little-endian ELF32")
    kind, machine = struct.unpack_from("<HH", data, 16)
    if (kind, machine) != (3, 42):
        raise ValueError(f"{path}: expected SuperH shared object")
    entry, phoff = struct.unpack_from("<II", data, 24)
    flags = struct.unpack_from("<I", data, 36)[0]
    entsize, count = struct.unpack_from("<HH", data, 42)
    if entsize != 32 or phoff + entsize * count > len(data):
        raise ValueError(f"{path}: invalid program headers")
    headers = [struct.unpack_from("<8I", data, phoff + i * entsize)
               for i in range(count)]
    dyn = run(readelf, "-dW", path)
    return {
        "sha256": hashlib.sha256(data).hexdigest(),
        "elf_flags": flags,
        "entry": entry,
        "program_header_types": sorted(set(h[0] for h in headers)),
        "load_alignments": sorted(set(h[7] for h in headers if h[0] == 1)),
        "needed": re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", dyn),
        "dynamic_tags": sorted(set(re.findall(r"\(([A-Z_0-9]+)\)", dyn))),
        "imports": sorted(imports(nm, path, True)),
        "relocations": sorted(set(re.findall(r"\bR_SH_\w+", run(readelf, "-rW", path)))),
    }


def compare_profiles(candidate, reference):
    """Block newly introduced imports, dynamic tags and relocation types.
    Differences in entry/flags/program headers still require manual review.
    """
    result = {"reference_sha256": reference["sha256"]}
    blockers = []
    for field in ("imports", "dynamic_tags", "relocations"):
        added = sorted(set(candidate[field]) - set(reference[field]))
        result["added_" + field] = added
        result["removed_" + field] = sorted(set(reference[field]) - set(candidate[field]))
        if added:
            blockers.append("new " + field)
    for field in ("needed", "load_alignments"):
        if candidate[field] != reference[field]:
            blockers.append("changed " + field)
    result["review_differences"] = {
        field: {"reference": reference[field], "candidate": candidate[field]}
        for field in ("elf_flags", "entry", "program_header_types", "needed", "load_alignments")
        if candidate[field] != reference[field]
    }
    result["blockers"] = blockers
    result["runtime_verified"] = False
    return result


def build(args):
    cc = args.cxx
    assembler, ld, nm, readelf = (args.prefix + x for x in ("as", "ld", "nm", "readelf"))
    providers = json.loads((ROOT / "tools/link_providers.json").read_text())
    symbols = {p["soname"]: set(p["symbols"]) for p in providers}
    if set(symbols) != SONAMES:
        raise ValueError("Provider list changed; review ABI before continuing")
    symbols["libc.so.2"].update(LIBC_PROVISIONAL)
    allowed = set().union(*symbols.values())
    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cic-sh4-") as workdir:
        work = Path(workdir)
        obj = work / "AAPlugin.o"
        version = run(cc, "--version").splitlines()[0]
        run(cc, *FLAGS, *(["-DAAP_ALPHA_FORCE_HU=1"] if args.alpha_hungarian else []), *(["-DAAP_EXPERIMENTAL_AUTO_TRANSPORT=1"] if args.auto_transport else []), *(["-DAAP_COMPAT_HMI=1"] if args.compat_hmi else []), *(["-DAAP_MATCHED_PHONE_MANAGER=1"] if args.phone_manager else []), "-I" + str(ROOT / "src/plugin"),
            "-I" + str(ROOT / "src/common"), "-c", ROOT / "src/plugin/AAPlugin.cpp", "-o", obj)
        und = imports(nm, obj)
        check_imports(und, allowed)
        libs = []
        # Link-time symbols only. A trap ensures no stub is a functional
        # implementation. None of these DSOs is copied to the output directory.
        for index, (soname, names) in enumerate(symbols.items()):
            asm, stub_obj, stub = (work / f"stub-{index}{ext}" for ext in (".s", ".o", ".so"))
            lines = [".text", ".align 2"]
            for name in sorted(names):
                if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
                    raise ValueError("Invalid stub symbol: " + name)
                lines.extend([f".global {name}", f".type {name}, @function",
                              f"{name}:", "trapa #0", f".size {name}, .-{name}"])
            asm.write_text("\n".join(lines) + "\n")
            run(assembler, "-little", "--isa=sh4", "-o", stub_obj, asm)
            run(ld, "-EL", "-shared", "--hash-style=sysv", "-soname", soname, "-o", stub, stub_obj)
            libs.append(stub)
        candidate = work / "AAPlugin.experimental.so"
        run(ld, "-EL", "-shared", "--hash-style=sysv", "-z", "norelro", "-z", "nocombreloc",
            "-z", "max-page-size=4096", "-z", "common-page-size=4096", "-z", "defs",
            "-soname", "AAPlugin.so", "-o", candidate, obj, *libs)
        report = validate_elf(candidate, readelf, nm, allowed)
        if args.reference:
            candidate_profile = elf_profile(candidate, readelf, nm)
            reference_profile = elf_profile(args.reference, readelf, nm)
            comparison = compare_profiles(candidate_profile, reference_profile)
            if comparison["blockers"]:
                raise ValueError("Reference comparison failed: " + json.dumps(comparison))
            report["reference_comparison"] = comparison
        report.update({"compiler": version, "status": "EXPERIMENTAL_NOT_FOR_DEPLOYMENT",
                       "runtime_verified": False,"phone_manager":args.phone_manager,
                       "sha256":hashlib.sha256(candidate.read_bytes()).hexdigest()})
        (args.out / "AAPlugin.experimental.so").write_bytes(candidate.read_bytes())
        (args.out / "abi-report.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Static checks passed; NOT validated on CIC. No USB bundle generated.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", default="sh4-linux-gnu-")
    parser.add_argument("--cxx", help="C++ cross compiler (default: PREFIXg++)")
    parser.add_argument("--reference", type=Path, help="Existing AAPlugin.so for static ABI comparison")
    parser.add_argument("--alpha-hungarian", action="store_true", help="Force Hungarian text for the isolated HMI alpha build")
    parser.add_argument("--auto-transport", action="store_true", help="Build isolated experimental transport selector and XML")
    parser.add_argument("--compat-hmi", action="store_true", help="Reuse exact field-tested 0.1.0 XML and existing menu IDs")
    parser.add_argument("--phone-manager",action="store_true",help="Build matched six-row phone manager profile")
    parser.add_argument("--out", type=Path, default=ROOT / "out/sdk-free-experimental")
    parser.add_argument("--experimental", action="store_true", required=True,
                        help="Acknowledge this is not a deployable plugin")
    args = parser.parse_args()
    args.cxx = args.cxx or args.prefix + "g++"
    if args.compat_hmi and not args.auto_transport: parser.error("--compat-hmi requires --auto-transport")
    if args.phone_manager and not args.compat_hmi: parser.error("--phone-manager requires --compat-hmi")
    try:
        build(args)
        if args.phone_manager:
            (args.out/"AAPlugin.xml").write_bytes((ROOT/"src/plugin/AAPlugin.phone-manager.xml").read_bytes())
            report_path=args.out/"abi-report.json"
            report=json.loads(report_path.read_text())
            report["xml_sha256"]=hashlib.sha256((args.out/"AAPlugin.xml").read_bytes()).hexdigest()
            report_path.write_text(json.dumps(report,indent=2)+"\n")
        elif args.auto_transport and not args.compat_hmi:
            xml=ET.parse(ROOT/"src/plugin/AAPlugin.xml")
            root=xml.getroot().find("pluginApp")
            # BMWS CIC is the product name; keep distinct projection menu entries.
            root.set("text","Android Auto")
            ET.SubElement(root.find("actions"),"raAction",id="192")
            ET.SubElement(root.find("models"),"raDataModel",id="246")
            ET.SubElement(root.find("actions"),"raAction",id="193")
            ET.SubElement(root.find("models"),"raDataModel",id="247")
            ET.SubElement(root.find("models"),"raDataModel",id="248")
            components=root.find("hmiStates/hmiState/components")
            ET.SubElement(components,"button",id="18",action="192",text="Connection: automatic",model="246")
            ET.SubElement(components,"button",id="19",action="193",text="Pair phone",model="247")
            ET.SubElement(components,"label",id="20",text="Pairing not active",model="248")
            xml.write(args.out/"AAPlugin.xml",encoding="utf-8",xml_declaration=True)
    except (ValueError, OSError, subprocess.SubprocessError) as err:
        parser.exit(1, f"SDK-free build failed: {err}\n")


if __name__ == "__main__":
    main()
