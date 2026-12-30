#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
${CC:-cc} -std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
    "-DAAP_DIR=\"$work\"" -Iaa/src/common -Ishared -Icpl/src -Icpl/src/radio_service \
    aa/tests/test_phone_manage.c aa/src/libcicaa/aa_phone_manage.c \
    cpl/src/radio_service/bt_pair_store.c -o "$work/manage"
"$work/manage"
${CXX:-c++} -std=c++98 -Wall -Wextra -Werror -pedantic aa/tests/test_phone_delete_confirm.cpp -o "$work/confirm"
"$work/confirm"
CICAA_PHONE_MANAGER_TEST=1 python3 aa/tests/test_pair_ui.py
python3 - <<'PY'
import xml.etree.ElementTree as ET
root=ET.parse("aa/src/plugin/AAPlugin.phone-manager.xml").getroot().find("pluginApp")
actions={a.get("id") for a in root.find("actions")}
models={m.get("id") for m in root.find("models")}
pages={p.get("id") for p in root.find("hmiStates")}
assert len(actions)==len(root.find("actions")) and len(models)==len(root.find("models"))
for action in root.findall("actions/hmiAction"):
    assert action.get("target") in pages
for page in root.findall("hmiStates/hmiState"):
    buttons=page.findall("components/button")
    assert len(buttons)==(3 if page.get("id")=="280" else 6)
    for component in page.find("components"):
        assert component.get("model") in models
        if component.tag=="button": assert component.get("action") in actions
assert root.find("hmiStates/hmiState[@id='260']/components/button[@action='193']") is not None
delete=root.find("hmiStates/hmiState[@id='280']")
assert delete.find("components/button[@action='200']") is not None
assert root.find("actions/hmiAction[@id='199']").get("target")=="280"
assert root.find("actions/hmiAction[@id='201']").get("target")=="260"
assert root.find("hmiStates/hmiState[@id='260']/components/button[@action='199']") is not None
print("Phone HMI XML: model/action references, six-row main pages and explicit deletion submenu PASS")
PY
