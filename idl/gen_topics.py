#!/usr/bin/env python3
"""Generate C/C++/Python topic + QoS-profile constants from idl/topics.json.

This is the single generator for the mbus topic registry. It reads the
declarative registry (topics.json), validates every QoS name against the
profiles actually defined in config/mbus_qos.xml, then emits matching
constants for each language binding so publishers and subscribers can never
drift apart.

Run with no arguments to use the in-repo default paths (this is what
idl/build.sh and the CMake build do), or pass explicit paths to override.

Exit code is non-zero on any validation failure, which fails the build.
"""

import argparse
import json
import os
import re
import sys
import xml.etree.ElementTree as ET

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_DIR = os.path.dirname(SCRIPT_DIR)

DEFAULTS = {
    "registry": os.path.join(SCRIPT_DIR, "topics.json"),
    "qos_xml": os.path.join(REPO_DIR, "config", "mbus_qos.xml"),
    "out_c": os.path.join(REPO_DIR, "c", "mbus_topics.h"),
    "out_cpp": os.path.join(REPO_DIR, "cpp", "mbus_topics.hpp"),
    "out_py": os.path.join(REPO_DIR, "python", "mbus", "topics.py"),
}

AUTOGEN_NOTE = "AUTO-GENERATED from idl/topics.json by idl/gen_topics.py. DO NOT EDIT."


def die(msg):
    sys.stderr.write("gen_topics: error: " + msg + "\n")
    sys.exit(1)


def local(tag):
    """Strip an XML namespace, e.g. '{ns}qos_profile' -> 'qos_profile'."""
    return tag.rsplit("}", 1)[-1]


def load_qos_profiles(qos_xml_path):
    """Return (library_name, set_of_profile_names) from mbus_qos.xml."""
    if not os.path.exists(qos_xml_path):
        die("QoS XML not found: " + qos_xml_path)
    try:
        root = ET.parse(qos_xml_path).getroot()
    except ET.ParseError as exc:
        die("failed to parse %s: %s" % (qos_xml_path, exc))

    library_name = None
    profiles = set()
    for lib in root.iter():
        if local(lib.tag) != "qos_library":
            continue
        library_name = lib.get("name")
        for prof in lib:
            if local(prof.tag) == "qos_profile" and prof.get("name"):
                profiles.add(prof.get("name"))
        break
    if library_name is None:
        die("no <qos_library> found in " + qos_xml_path)
    return library_name, profiles


def load_registry(registry_path):
    if not os.path.exists(registry_path):
        die("registry not found: " + registry_path)
    with open(registry_path, "r", encoding="utf-8") as handle:
        try:
            data = json.load(handle)
        except json.JSONDecodeError as exc:
            die("failed to parse %s: %s" % (registry_path, exc))
    if "channels" not in data or not isinstance(data["channels"], list):
        die("registry must contain a 'channels' array")
    return data


def validate(registry, lib_name, profiles):
    reg_lib = registry.get("qos_library")
    if reg_lib and reg_lib != lib_name:
        die("registry qos_library '%s' != mbus_qos.xml qos_library '%s'"
            % (reg_lib, lib_name))

    key_re = re.compile(r"^[a-z][a-z0-9_]*$")
    seen_keys = {}
    seen_topics = {}
    errors = []
    for idx, ch in enumerate(registry["channels"]):
        where = "channel[%d]" % idx
        for field in ("key", "topic", "qos", "type"):
            if not ch.get(field):
                errors.append("%s: missing required field '%s'" % (where, field))
        key = ch.get("key", "")
        topic = ch.get("topic", "")
        qos = ch.get("qos", "")
        if key and not key_re.match(key):
            errors.append("%s: key '%s' must be snake_case [a-z][a-z0-9_]*" % (where, key))
        if key in seen_keys:
            errors.append("duplicate key '%s' (channel[%d] and %s)" % (key, seen_keys[key], where))
        elif key:
            seen_keys[key] = idx
        if topic in seen_topics:
            errors.append("duplicate topic '%s' (channel[%d] and %s)"
                          % (topic, seen_topics[topic], where))
        elif topic:
            seen_topics[topic] = idx
        if qos and qos not in profiles:
            errors.append("%s (key '%s'): qos profile '%s' is not defined in mbus_qos.xml. "
                          "Available: %s" % (where, key, qos, ", ".join(sorted(profiles))))
    if errors:
        die("registry validation failed:\n  - " + "\n  - ".join(errors))


def pascal(key):
    return "".join(part.capitalize() for part in key.split("_"))


def write_if_changed(path, content):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8") as handle:
            if handle.read() == content:
                return False
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(content)
    return True


def gen_c(channels, lib):
    lines = [
        "/* " + AUTOGEN_NOTE + " */",
        "#ifndef MBUS_TOPICS_H",
        "#define MBUS_TOPICS_H",
        "",
        "/* Topic and QoS-profile names shared by all mbus participants. */",
        "",
    ]
    for ch in channels:
        up = ch["key"].upper()
        qos_full = lib + "::" + ch["qos"]
        lines.append("/* %s (%s) */" % (ch["type"], ch.get("note", "")))
        lines.append('#define MBUS_TOPIC_%s "%s"' % (up, ch["topic"]))
        lines.append('#define MBUS_QOS_%s "%s"' % (up, qos_full))
        lines.append("")
    lines.append("#endif /* MBUS_TOPICS_H */")
    return "\n".join(lines) + "\n"


def gen_cpp(channels, lib):
    lines = [
        "// " + AUTOGEN_NOTE,
        "#ifndef MBUS_TOPICS_HPP",
        "#define MBUS_TOPICS_HPP",
        "",
        "namespace mbus",
        "{",
        "namespace topics",
        "{",
        "    // A logical channel binds a topic name to its QoS profile so the two",
        "    // can never be paired incorrectly by a caller.",
        "    struct Channel",
        "    {",
        "        const char *topic;",
        "        const char *qos;",
        "    };",
        "",
    ]
    for ch in channels:
        qos_full = lib + "::" + ch["qos"]
        lines.append("    // %s (%s)" % (ch["type"], ch.get("note", "")))
        lines.append('    inline constexpr Channel %s{"%s", "%s"};'
                     % (pascal(ch["key"]), ch["topic"], qos_full))
    lines += [
        "",
        "} // namespace topics",
        "} // namespace mbus",
        "",
        "#endif // MBUS_TOPICS_HPP",
    ]
    return "\n".join(lines) + "\n"


def gen_py(channels, lib):
    lines = [
        '"""' + AUTOGEN_NOTE + '"""',
        "",
        "from collections import namedtuple",
        "",
        '# A logical channel binds a topic name to its QoS profile name.',
        'Channel = namedtuple("Channel", ["topic", "qos"])',
        "",
    ]
    names = []
    for ch in channels:
        const = ch["key"].upper()
        names.append(const)
        qos_full = lib + "::" + ch["qos"]
        lines.append("# %s (%s)" % (ch["type"], ch.get("note", "")))
        lines.append('%s = Channel("%s", "%s")' % (const, ch["topic"], qos_full))
    lines.append("")
    lines.append("__all__ = [\"Channel\"] + [")
    for const in names:
        lines.append('    "%s",' % const)
    lines.append("]")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name, default in DEFAULTS.items():
        parser.add_argument("--" + name.replace("_", "-"), default=default, dest=name)
    args = parser.parse_args()

    lib_name, profiles = load_qos_profiles(args.qos_xml)
    registry = load_registry(args.registry)
    validate(registry, lib_name, profiles)

    channels = registry["channels"]
    outputs = {
        args.out_c: gen_c(channels, lib_name),
        args.out_cpp: gen_cpp(channels, lib_name),
        args.out_py: gen_py(channels, lib_name),
    }
    for path, content in outputs.items():
        changed = write_if_changed(path, content)
        print("gen_topics: %s %s" % ("wrote" if changed else "unchanged", path))
    print("gen_topics: %d channel(s), QoS library '%s'" % (len(channels), lib_name))


if __name__ == "__main__":
    main()
