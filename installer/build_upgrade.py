#!/usr/bin/env python3
"""Build a check-only CIC MMI upgrade package from two complete release sets."""
import argparse
import hashlib
import json
from pathlib import Path

import struct
import tempfile

COMPONENTS = {
    "AAP": (("AAPlugin.so", "AAPlugin.xml", "AAPlugin.manifest", "libcicaa.so",
             "cicaalive", "dspload"), ("AAPlugin.so",)),
    "CPL": (("CPPlugin.so", "CPPlugin.xml", "CPPlugin.manifest", "libcicplay.so",
             "cicaalive", "dspload", "auxsrc"), ("CPPlugin.so", "libcicplay.so")),
}


def read_file(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size == 0:
        raise ValueError(f"Missing, empty or symlinked file: {path}")
    return path.read_bytes()


def check_so(data, path):
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH", data, 16) != (3, 42):
        raise ValueError(f"Not an ELF32 little-endian SuperH shared object: {path}")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def build(out, choices):
    if out.name != "CICMMI" or out.exists() or out.is_symlink():
        raise ValueError("Output must be a new directory named CICMMI")
    if not choices:
        raise ValueError("Select AA and/or CarPlay with a base and a next directory")
    manifest = {"format": 1, "deploy_approved": False,
                "mode": "existing-installation-only", "files": {}, "components": []}
    payload = {}
    for component, (base, nxt) in choices.items():
        required, mutable = COMPONENTS[component]
        manifest["components"].append(component)
        for name in required:
            old, new = read_file(base / name), read_file(nxt / name)
            if name.endswith(".so"):
                check_so(old, base / name)
                check_so(new, nxt / name)
            if name not in mutable and old != new:
                raise ValueError(f"{component}/{name} changed outside v1 upgrade scope")
            payload[f"base/{component}/{name}"] = old
            if name in mutable:
                payload[f"next/{component}/{name}"] = new
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".cicmmi-", dir=out.parent) as temp:
        stage = Path(temp) / "CICMMI"
        stage.mkdir()
        for path, data in payload.items():
            dest = stage / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
            manifest["files"][path] = digest(data)
        script = read_file(Path(__file__).with_name("upgrade.sh"))
        (stage / "upgrade.sh").write_bytes(script)
        manifest["files"]["upgrade.sh"] = digest(script)
        (stage / "manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        # No ALLOW_APPLY marker, no encoded auto-run hook, no credentials.
        stage.rename(out)
    return manifest


def verify(package):
    manifest = json.loads(read_file(package / "manifest.json"))
    expected = {"upgrade.sh"}
    components = manifest["components"]
    if not components or len(set(components)) != len(components) or any(c not in COMPONENTS for c in components):
        raise ValueError("Invalid components in manifest")
    for comp in components:
        required, mutable = COMPONENTS[comp]
        expected.update(f"base/{comp}/{name}" for name in required)
        expected.update(f"next/{comp}/{name}" for name in mutable)
    if manifest["format"] != 1 or manifest["deploy_approved"] is not False or set(manifest["files"]) != expected:
        raise ValueError("Invalid package manifest")
    actual = {"upgrade.sh"}
    for kind in ("base", "next"):
        folder = package / kind
        if folder.is_symlink() or not folder.is_dir():
            raise ValueError(f"Invalid payload directory: {kind}")
        for path in folder.rglob("*"):
            if path.is_symlink():
                raise ValueError(f"Symlink in package: {path}")
            if path.is_file():
                actual.add(path.relative_to(package).as_posix())
    if actual != expected:
        raise ValueError("Unexpected or missing payload files")
    for name in expected:
        if digest(read_file(package / name)) != manifest["files"][name]:
            raise ValueError(f"Hash mismatch: {name}")
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--aa-base", type=Path)
    parser.add_argument("--aa-next", type=Path)
    parser.add_argument("--cpl-base", type=Path)
    parser.add_argument("--cpl-next", type=Path)
    parser.add_argument("--verify", type=Path, help="Recheck package integrity on host")
    args = parser.parse_args()
    try:
        if args.verify:
            if args.out or any((args.aa_base, args.aa_next, args.cpl_base, args.cpl_next)):
                raise ValueError("--verify is a separate operation")
            verify(args.verify)
            print("Host integrity check passed (not runtime approval).")
            return
        if not args.out:
            raise ValueError("--out is required")
        choices = {}
        for component, base, nxt in (("AAP", args.aa_base, args.aa_next),
                                     ("CPL", args.cpl_base, args.cpl_next)):
            if (base is None) != (nxt is None):
                raise ValueError(f"{component}: both base and next are required")
            if base is not None:
                choices[component] = (base, nxt)
        build(args.out, choices)
        verify(args.out)
        print("Check-only package built; no device approval or auto-run marker.")
    except (ValueError, OSError, KeyError, TypeError) as err:
        parser.exit(1, f"Upgrade package error: {err}\n")


if __name__ == "__main__":
    main()
