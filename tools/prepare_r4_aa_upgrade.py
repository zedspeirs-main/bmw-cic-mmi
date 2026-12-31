#!/usr/bin/env python3
"""Prepare a private BMWSUP staging ZIP from a matched review and original R4.

No autorun, no executable installer, no credentials. This is a staging-only
input for the future installer; neither ZIP nor its content is deployable.
"""
import argparse
import json
from pathlib import Path
import re
import zipfile
import xml.etree.ElementTree as ET

from assemble_matched_aa_candidate import AA_FLASH, AA_RADIO, checked, require, sha

PROFILE = Path(__file__).parent / "abi-profiles/bmws-clean-r4-baseline.json"
CP_FLASH = AA_FLASH.replace("/AAP/", "/CPL/")
OLD = {
    **{AA_FLASH + n: "flash/AAP/" + n for n in
       ("AAPlugin.manifest", "AAPlugin.so", "AAPlugin.xml")},
    **{CP_FLASH + n: "flash/CPL/" + n for n in ("CPPlugin.manifest", "CPPlugin.so", "CPPlugin.xml")},
    "/mnt/hbdebug/cpl/libcicplay.so": "hdd/cpl/libcicplay.so",
    "/mnt/hbdebug/cpl/CPPlugin.xml": "hdd/cpl/CPPlugin.xml",
    **{AA_RADIO + n: "hdd/aap/radio/" + n for n in
       ("libcicaa.launch214.so", "cic_radio_provider212",
        "cic_radio_supervisor212", "cic_radio_pair_ui213")},
}
NEW = {
    AA_FLASH + "AAPlugin.so": ("review/aa-hmi/AAPlugin.experimental.so", 3),
    AA_FLASH + "AAPlugin.xml": ("review/aa-hmi/AAPlugin.xml", None),
    AA_RADIO + "libcicaa.launch32.so": ("review/aa-backend/libcicaa.experimental.so", 3),
    AA_RADIO + "cic_radio_provider32": ("review/radio-processes/cic_radio_provider.experimental", 2),
    AA_RADIO + "cic_radio_supervisor32": ("review/radio-processes/cic_radio_supervisor.experimental", 2),
    AA_RADIO + "cic_radio_pair_ui32": ("review/radio-processes/cic_radio_pair.experimental", 2),
}


def check_menu(data, label, page, terminal):
    app = ET.fromstring(data).find("pluginApp")
    require(app is not None and app.get("text") == label, "wrong menu label: " + label)
    state = app.find(f"hmiStates/hmiState[@id='{page}']")
    term = app.find(f"hmiStates/terminalUI[@id='{terminal}']")
    require(state is not None and state.get("text") == label and term is not None,
            "wrong menu page: " + label)
    if label == "Apple CarPlay":
        require(term.get("text") == label, "wrong Apple CarPlay terminal label")


def member(z, name, limit=8 * 1024 * 1024):
    matches = [i for i in z.infolist() if i.filename == name]
    require(len(matches) == 1, "missing or duplicate member: " + name)
    info = matches[0]
    require(0 < info.file_size <= limit, "invalid member size: " + name)
    return z.read(info)


def prepare(r4, review, output, commit, baseline):
    require(re.fullmatch(r"[0-9a-f]{40}", commit), "exact commit required")
    require(not output.exists() and not output.is_symlink(), "output exists")
    require(baseline["profile"] == "BMWS_CLEAN_R4", "wrong baseline")
    files = {}
    with zipfile.ZipFile(r4) as old, zipfile.ZipFile(review) as new:
        plan = json.loads(member(new, "PLAN.json"))
        require(plan.get("status") == "REVIEW_ONLY_NOT_FOR_INSTALLATION" and
                plan.get("target_runtime_verified") is False and
                plan.get("source_commit") == commit, "wrong review revision/status")
        require(plan.get("baseline") == baseline, "wrong review baseline")
        rows = plan["files"]
        require(len(rows) == len(NEW) and
                {r["planned_target"] for r in rows} == set(NEW), "unexpected targets")
        for target, path in OLD.items():
            data = member(old, "BMWSCLEAN/" + path)
            ref = baseline["files"][target]
            require(len(data) == ref["size"] and sha(data) == ref["sha256"],
                    "R4 baseline mismatch: " + target)
            if target == AA_FLASH + "AAPlugin.xml":
                check_menu(data, "Android Auto", 10, 210)
            if target.endswith("/CPPlugin.xml"):
                check_menu(data, "Apple CarPlay", 20, 410)
            # HDD copy has a different archive name; do not shadow the flash reference.
            name = "CPPlugin.hdd.xml" if target == "/mnt/hbdebug/cpl/CPPlugin.xml" else target.rsplit("/", 1)[1]
            files["BMWSUP/old/" + name] = data
        for row in rows:
            target = row["planned_target"]
            name, kind = NEW[target]
            require(row["file"] == name, "wrong review member for " + target)
            data = member(new, name)
            require(len(data) == row["size"] and sha(data) == row["sha256"],
                    "review digest mismatch: " + target)
            if kind is not None:
                checked(data, row, kind)
            if target == AA_FLASH + "AAPlugin.xml":
                check_menu(data, "Android Auto", 10, 210)
            files["BMWSUP/new/" + target.rsplit("/", 1)[1]] = data
    files["BMWSUP/ID"] = b"BMWS_R4_AA32\n"
    files["BMWSUP/SOURCE-COMMIT.txt"] = (commit + "\n").encode()
    files["NOT-FOR-INSTALLATION.txt"] = (
        "Private staging input only. No autorun or installer.\n"
        "The candidate is not verified on the CIC. Keep R4 installed.\n").encode()
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            z.writestr(name, data)
    return len(files)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--r4", type=Path, required=True)
    p.add_argument("--review", type=Path, required=True)
    p.add_argument("--commit", required=True)
    p.add_argument("--out", type=Path, required=True)
    a = p.parse_args()
    count = prepare(a.r4, a.review, a.out, a.commit, json.loads(PROFILE.read_text()))
    print(f"{count} staging members; NOT FOR INSTALLATION")


if __name__ == "__main__":
    main()
