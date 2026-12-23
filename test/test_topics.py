#!/usr/bin/env python3
"""Consistency guard for the generated topic registry.

Runs idl/gen_topics.py into a temp dir and asserts that the C, C++ and Python
outputs all carry the *same* (topic, qos) pairs, and that every qos name exists
as a profile in config/mbus_qos.xml. Plain stdlib so CI can run it with just
python3 (no compiler, no pytest):

    python3 test/test_topics.py
"""

import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(REPO, "idl", "gen_topics.py")
QOS_XML = os.path.join(REPO, "config", "mbus_qos.xml")

PAIR_RE = re.compile(r'"((?:webrtc/|mc/|fault/|imu/)?[A-Za-z0-9_/]+)",\s*"(mbus::[A-Za-z0-9_]+)"')
C_RE = re.compile(r'"([^"]+)"')


def fail(msg):
    sys.stderr.write("test_topics: FAIL: " + msg + "\n")
    sys.exit(1)


def pairs_from_cpp_or_py(text):
    # Both cpp ({"topic", "mbus::Qos"}) and py (Channel("topic", "mbus::Qos"))
    # put the two strings adjacent on one line.
    return {m for m in PAIR_RE.findall(text)}


def pairs_from_c(text):
    pairs = {}
    for line in text.splitlines():
        m = re.match(r'#define MBUS_TOPIC_(\w+)\s+"([^"]+)"', line)
        if m:
            pairs.setdefault(m.group(1), {})["topic"] = m.group(2)
        m = re.match(r'#define MBUS_QOS_(\w+)\s+"([^"]+)"', line)
        if m:
            pairs.setdefault(m.group(1), {})["qos"] = m.group(2)
    return {(v["topic"], v["qos"]) for v in pairs.values()}


def qos_profiles():
    root = ET.parse(QOS_XML).getroot()
    names = set()
    for el in root.iter():
        if el.tag.rsplit("}", 1)[-1] == "qos_profile" and el.get("name"):
            names.add("mbus::" + el.get("name"))
    return names


def main():
    tmp = tempfile.mkdtemp()
    out_c = os.path.join(tmp, "mbus_topics.h")
    out_cpp = os.path.join(tmp, "mbus_topics.hpp")
    out_py = os.path.join(tmp, "topics.py")
    rc = subprocess.call([sys.executable, GEN,
                          "--out-c", out_c, "--out-cpp", out_cpp, "--out-py", out_py])
    if rc != 0:
        fail("gen_topics.py exited %d" % rc)

    with open(out_c, encoding="utf-8") as h:
        c_pairs = pairs_from_c(h.read())
    with open(out_cpp, encoding="utf-8") as h:
        cpp_pairs = pairs_from_cpp_or_py(h.read())
    with open(out_py, encoding="utf-8") as h:
        py_pairs = pairs_from_cpp_or_py(h.read())

    if not c_pairs:
        fail("no pairs parsed from C header")
    if c_pairs != cpp_pairs:
        fail("C vs C++ mismatch:\n  C-only:   %s\n  C++-only: %s"
             % (c_pairs - cpp_pairs, cpp_pairs - c_pairs))
    if c_pairs != py_pairs:
        fail("C vs Python mismatch:\n  C-only:  %s\n  py-only: %s"
             % (c_pairs - py_pairs, py_pairs - c_pairs))

    profiles = qos_profiles()
    for topic, qos in c_pairs:
        if qos not in profiles:
            fail("qos '%s' (topic '%s') not defined in mbus_qos.xml" % (qos, topic))

    print("test_topics: OK - %d channels, C/C++/Python agree, all QoS in mbus_qos.xml"
          % len(c_pairs))


if __name__ == "__main__":
    main()
