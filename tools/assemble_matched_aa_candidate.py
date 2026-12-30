#!/usr/bin/env python3
"""Assemble a same-revision AA inspection bundle, never an installer."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parent
COMPONENTS = ("aa-hmi", "aa-backend", "radio-processes")
RADIO = {
    "cic_radio_provider": "cic_radio_provider32",
    "cic_radio_supervisor": "cic_radio_supervisor32",
    "cic_radio_pair": "cic_radio_pair_ui32",
}
AA_FLASH = "/mnt/EFS_RO/Hmi/data/ro/Plugins/AAP/"
AA_RADIO = "/mnt/hbdebug/aap/radio/"
PHONE_EXPORTS = {
    "cicaa_phone_snapshot_v1", "cicaa_phone_change_v1",
    "cicaa_phone_name_v1", "cicaa_phone_display_v1",
    "cicaa_phone_display_name_v1", "cicaa_start_auto_intent",
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    require(path.is_file() and not path.is_symlink(), f"missing/unsafe {path}")
    return path.read_bytes()


def checked(data, report, kind):
    require(report.get("sha256") == sha(data), "report digest mismatch")
    if "size" in report:
        require(report["size"] == len(data), "report size mismatch")
    require(len(data) >= 52 and data[:7] == b"\x7fELF\x01\x01\x01",
            "expected ELF32 little endian")
    require(struct.unpack_from("<HH", data, 16) == (kind, 42) and
            struct.unpack_from("<I", data, 36)[0] == 9, "wrong SH4 ELF type")


def assemble(inputs, output, commit, baseline):
    require(re.fullmatch(r"[0-9a-f]{40}", commit), "expected exact source SHA")
    require(not output.exists() and not output.is_symlink(), "output already exists")
    reports = {}
    files = {}
    for component in COMPONENTS:
        d = inputs / component
        require(d.is_dir() and not d.is_symlink(), f"unsafe component {component}")
        require(read(d / "SOURCE-COMMIT.txt").decode().strip() == commit,
                f"mixed source revisions: {component}")
        report_bytes = read(d / "abi-report.json")
        report = json.loads(report_bytes)
        require(report.get("status") == "EXPERIMENTAL_NOT_FOR_DEPLOYMENT",
                f"unexpected build status: {component}")
        require(report.get("runtime_verified" if component == "aa-hmi"
                           else "target_runtime_verified") is False,
                f"unexpected target runtime claim: {component}")
        reports[component] = report
        files[f"reports/{component}.json"] = report_bytes
    hmi, backend, radio = (reports[c] for c in COMPONENTS)
    require(hmi.get("phone_manager") is True and backend.get("phone_manager") is True,
            "not a matched phone-manager build")
    require(PHONE_EXPORTS <= set(backend.get("exports", [])), "backend API missing")
    require(set(radio.get("programs", {})) == set(RADIO), "radio process set mismatch")
    rows = []

    def add(component, name, report, kind, target):
        data = read(inputs / component / name)
        checked(data, report, kind)
        key = f"review/{component}/{name}"
        files[key] = data
        rows.append({"file": key, "planned_target": target,
                     "sha256": sha(data), "size": len(data)})

    add("aa-hmi", "AAPlugin.experimental.so", hmi, 3, AA_FLASH + "AAPlugin.so")
    xml = read(inputs / "aa-hmi" / "AAPlugin.xml")
    require(sha(xml) == hmi.get("xml_sha256"), "XML digest mismatch")
    app = ET.fromstring(xml).find("pluginApp")
    require(app is not None and app.get("text") == "Android Auto" and
            app.find("hmiStates/hmiState[@id='260']") is not None and
            app.find("hmiStates/hmiState[@id='280']") is not None,
            "wrong AA phone-manager menu")
    files["review/aa-hmi/AAPlugin.xml"] = xml
    rows.append({"file": "review/aa-hmi/AAPlugin.xml",
                 "planned_target": AA_FLASH + "AAPlugin.xml",
                 "sha256": sha(xml), "size": len(xml)})
    add("aa-backend", "libcicaa.experimental.so", backend, 3,
        AA_RADIO + "libcicaa.launch32.so")
    for name, target in RADIO.items():
        add("radio-processes", name + ".experimental", radio["programs"][name],
            2, AA_RADIO + target)
    require(baseline["profile"] == "BMWS_CLEAN_R4", "wrong baseline")
    plan = {"status": "REVIEW_ONLY_NOT_FOR_INSTALLATION", "source_commit": commit,
            "target_runtime_verified": False, "baseline": baseline,
            "files": rows, "carplay": "R4 binary unchanged; newer CP source not built",
            "preserve": ["both plugin manifests", "AA and CP credentials",
                         "radio/bonds211", "radio/entropy.bin",
                         "CarPlay state", "all factory files", "existing DSP images"],
            "release_blockers": ["actual field ABI verification",
                                 "transactional upgrade and rollback",
                                 "parked vehicle runtime and phone tests",
                                 "new CarPlay native backend build"]}
    files["PLAN.json"] = (json.dumps(plan, indent=2) + "\n").encode()
    files["NOT-FOR-INSTALLATION.txt"] = (
        "BMWS CIC review-only matched AA build. No autorun script.\n"
        "Do not copy these files to the CIC or rename them for deployment.\n"
        "The existing R4 remains the verified baseline.\n").encode()
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            z.writestr(name, data)
    return plan


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--inputs", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--commit", required=True)
    a = p.parse_args()
    baseline = json.loads(read(ROOT / "abi-profiles/bmws-clean-r4-baseline.json"))
    plan = assemble(a.inputs, a.out, a.commit, baseline)
    print(f"Matched {len(plan['files'])} components: {a.out}; NOT FOR INSTALLATION")


if __name__ == "__main__":
    main()
