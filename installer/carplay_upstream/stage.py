#!/usr/bin/env python3
"""Stage pinned upstream QNX CarPlay binaries alongside AA 0.2.17 references.

NOT a USB installer: deliberately no executable root copie_scr.sh, no private
identity, no claim of cooperative radio ownership in the upstream binaries.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile

CP_SHA = "db7e73d3206aed616681d98e04578892f8676471b0caf6936fb58cbcf6f51177"
AA_SHA = "edae46e1496d42808167afa11f9d38a2cf2ea7514f6d36ca539038d7890aebcb"
CP_URL = "https://github.com/wdijahah/bmw-cic-mmi/releases/download/2026.12.19-pr2/cic_install-2026.12.19-pr2.zip"
CP_BIN = ("CPPlugin.so", "libcicplay.so", "cicaalive", "dspload", "auxsrc")
AA_PREFIX = "CICMMI217/"

def sha(data):
    return hashlib.sha256(data).hexdigest()

def require(condition, message):
    if not condition:
        raise ValueError(message)

def verified(path, expected):
    require(sha(path.read_bytes()) == expected, "Unexpected archive SHA256: " + path.name)
    return zipfile.ZipFile(path)

def elf(data, name):
    require(data[:7] == b"\x7fELF\x01\x01\x01", "Not little-endian ELF32: " + name)
    kind, machine = struct.unpack_from("<HH", data, 16)
    expected = 3 if name.endswith(".so") else 2
    require(machine == 42 and kind == expected, "Wrong ELF machine/type: " + name)
    if expected == 2:
        require(b"/usr/lib/ldqnx.so.2\0" in data, "Wrong native loader: " + name)
    with tempfile.TemporaryDirectory() as tmp:
        f = Path(tmp)/name
        f.write_bytes(data)
        syms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(f)], text=True)
        for symbol in {"CPPlugin.so": ("pluginAppInfo",), "libcicplay.so": ("cicplay_hmi_bind", "cicplay_start")}.get(name, ()):
            require(any(line.split()[-1:] == [symbol] and " UND " not in line for line in syms.splitlines()),
                    "Missing native export: " + symbol)

def stage(cp, aa, out):
    require(not out.exists(), "Use a new empty staging path")
    files = {}
    with verified(cp, CP_SHA) as c, verified(aa, AA_SHA) as a:
        require(c.testzip() is None and a.testzip() is None, "ZIP CRC failure")
        for name in CP_BIN:
            elf(c.read("CPL/"+name), name)
        for info in c.infolist():
            name = info.filename
            p = Path(name)
            if info.is_dir():
                continue
            require(not p.is_absolute() and ".." not in p.parts, "Unsafe ZIP path")
            if p.parts[0] in ("CPL", "CPLSET", "ICONS") or name in (
                    "VERSION", "LICENSE", "NOTICE", "AAPLUGIN-LICENSE.md", "AAPLUGIN-NOTICE.md",
                    "LICENCE.rtlwifi-firmware.txt", "INSTMENU-LICENSE.md", "INSTMENU-NOTICE.md"):
                files["PAYLOAD/"+name] = c.read(name)
        # Keep upstream installer source for inspection, not a root entrypoint.
        files["SOURCE/cpl.sh"] = c.read("INSTMENU/cpl.sh")
        files["SOURCE/uninstall.sh"] = c.read("INSTMENU/uninstall.sh")
        files["PAYLOAD/CPLSET/autostart.off"] = b""
        require(b"autostart.off" in files["PAYLOAD/CPLSET/switches.list"], "CP auto-off not supported")
        cp_xml = ET.fromstring(files["PAYLOAD/CPL/CPPlugin.xml"])
        require(cp_xml.find("pluginApp").get("text") == "Apple CarPlay", "Unexpected CP menu")
        for suffix in ("BASE216/AAPlugin.xml", "BASE216/AAPlugin.manifest", "NEXT/AAPlugin.so"):
            files["AA-REFERENCE/"+Path(suffix).name] = a.read(AA_PREFIX+suffix)
        old = files["AA-REFERENCE/AAPlugin.xml"]
        doc = ET.fromstring(old)
        app = doc.find("pluginApp")
        require(app.get("text") == "BMW CIC MMI", "Unexpected AA baseline menu")
        app.set("text", "Android Auto")
        state = app.find("hmiStates/hmiState")
        require(state.get("text") == "BMW CIC MMI", "Unexpected AA baseline state")
        state.set("text", "Android Auto")
        files["CANDIDATE/AAPlugin.xml"] = ET.tostring(doc, encoding="utf-8", xml_declaration=True)
    metadata = {"product": "BMWS CIC", "status": "STAGING_ONLY_NOT_INSTALLABLE",
                "upstream_url": CP_URL, "upstream_sha256": CP_SHA, "aa_reference_sha256": AA_SHA,
                "radio_ownership": "upstream binaries do not contain fork's cooperative claim",
                "mfi": "not included; use an authorized identity only",
                "files": {p: sha(data) for p, data in sorted(files.items())}}
    files["PROVENANCE.json"] = (json.dumps(metadata, indent=2)+"\n").encode()
    for name, data in files.items():
        dest = out/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    print("STAGING_PASS", len(files), "files; no root installer; no MFi identity")

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--carplay", type=Path, required=True)
    p.add_argument("--aa", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    args = p.parse_args()
    try:
        stage(args.carplay, args.aa, args.out)
    except (ValueError, OSError, zipfile.BadZipFile, subprocess.CalledProcessError) as e:
        p.exit(1, str(e)+"\n")
