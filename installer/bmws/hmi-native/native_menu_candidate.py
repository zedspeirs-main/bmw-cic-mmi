#!/usr/bin/env python3
"""Build a source-only native-lifecycle CP candidate from upstream pr2.

Do NOT deploy this candidate automatically. It needs a target build and
a bench/vehicle dual-menu check. The input checkout must be pristine pr2.
This tool touches only the supplied staging tree, never the CIC.
"""
import argparse
import hashlib
from pathlib import Path
import xml.etree.ElementTree as ET

CP_SHA = "1ac395678fde9017dd6d22f6929e8f9c78e50f8c"
MANIFEST_SHA = "d6d5c96748980515482381bb936d582718d376b9"
XML_SHA = "50cf9f82ddbf8a30cfff35323339f9fbd692ee3f"
FLASH_XML = "/usr/Hmi/data/ro/Plugins/CPL/CPPlugin.xml"
HDD_XML = "/mnt/hbdebug/cpl/CPPlugin.xml"

def git_blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()

def once(source, old, new):
    if source.count(old) != 1:
        raise ValueError("unexpected upstream source; refuse to patch")
    return source.replace(old, new, 1)

def candidate(source):
    # Keep the existing per-object hook, but do not defer or repeat start.
    # Return the native results; never infer a visible menu from them.
    source = once(source, """static bool sh_plugin_start(bmw::PluginApp*) {
    if (!sh_logs && sh_file_exists(CPL_LOGS_ON)) sh_logs = 1;
    sh_clog("[cpl.menu.defer] plugin start deferred until HMI ready");
    return true;
}

static bool sh_plugin_activate(bmw::PluginApp* app) {
    sh_hmi_ready = 1;
    if (!sh_menu_load(app) && sh_logs) sh_clog("[cpl.menu.wait_hdd] XML not ready at HMI start, waiting for HDD");
    return true;
}""", """/* BMWS native lifecycle candidate: DescFile is available in flash. */
static bool sh_native_started = false;
static bool sh_plugin_start(bmw::PluginApp* app) {
    if (!sh_logs && sh_file_exists(CPL_LOGS_ON)) sh_logs = 1;
    sh_native_started = sh_real_start && sh_real_start(app);
    sh_clog(sh_native_started ? "[bmws.menu.native_start.ok]" : "[bmws.menu.native_start.fail]");
    return sh_native_started;
}

static bool sh_plugin_activate(bmw::PluginApp* app) {
    if (!sh_native_started || !sh_real_activate) return false;
    bool result = sh_real_activate(app);
    sh_clog(result ? "[bmws.menu.native_activate.true]" : "[bmws.menu.native_activate.false]");
    /* Some HmiMain builds return false even when integration succeeds.
     * This is a lifecycle checkpoint, not a proof of menu visibility. */
    sh_hmi_ready = 1;
    sh_menu_loaded = 1;
    return result;
}""")
    # No late fallback registration on a failed native start.
    source = once(source, "            sh_menu_try_deferred();",
                  "            /* Native candidate: no second registration attempt. */")
    source = once(source, "    if (!sh_vt_install(app)) sh_menu_loaded = 1;",
                  """    sh_native_started = false;
    if (!sh_vt_install(app)) {
        sh_clog("[bmws.menu.native_hook.unavailable]");
        /* Do not claim menu readiness or start the backend automatically. */
    }""")
    return source

def manifest_candidate(data):
    root = ET.fromstring(data)
    if root.findtext("config/dependencies/pluginAppConnector/id") != "137":
        raise ValueError("unexpected CP connector")
    if root.findtext("config/parameters/DescFile") != HDD_XML:
        raise ValueError("unexpected CP descriptor")
    return once(data, HDD_XML, FLASH_XML)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    base = args.upstream / "cpl/src/plugin"
    src = (base / "CPPlugin.cpp").read_bytes()
    manifest = (base / "CPPlugin.manifest").read_bytes()
    if git_blob(src) != CP_SHA or git_blob(manifest) != MANIFEST_SHA:
        raise SystemExit("REFUSED: expected exact upstream 2026.12.19-pr2 source and manifest")
    xml = (base / "CPPlugin.xml").read_bytes()
    if git_blob(xml) != XML_SHA or ET.fromstring(xml).find("pluginApp") is None:
        raise SystemExit("REFUSED: invalid CP XML")
    patched = candidate(src.decode())
    patched_manifest = manifest_candidate(manifest.decode())
    args.out.mkdir(parents=True, exist_ok=False)
    (args.out / "CPPlugin.cpp").write_text(patched)
    (args.out / "CPPlugin.manifest").write_text(patched_manifest)
    (args.out / "CPPlugin.xml").write_bytes(xml)
    print("SOURCE_CANDIDATE_ONLY; NOT A CIC INSTALLER")

if __name__ == "__main__":
    main()

