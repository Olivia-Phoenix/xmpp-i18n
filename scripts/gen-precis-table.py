#!/usr/bin/env python3
"""Generate src/xi_precis_table.h from a pinned Unicode Character Database.

The derived property follows RFC 8264 section 8 in the published order, with
the RFC 5892 exceptions list.  This is a maintenance tool: the generated header
is committed and the build never downloads Unicode data.
"""

import argparse
import os
import sys
import urllib.request

UNICODE_VERSION = "18.0.0"
UCD_BASE = f"https://www.unicode.org/Public/{UNICODE_VERSION}/ucd"
FILES = (
    "UnicodeData.txt",
    "DerivedCoreProperties.txt",
    "PropList.txt",
    "HangulSyllableType.txt",
    "DerivedNormalizationProps.txt",
    "Scripts.txt",
    "ArabicShaping.txt",
    "SpecialCasing.txt",
)

MAX_CP = 0x110000

# Derived property values.
DISALLOWED = 0
PVALID = 1
CONTEXTJ = 2
CONTEXTO = 3

# RFC 5892 section 2.6.  Everything not listed here is computed.
EXCEPTIONS = {}
for cp in (0x00DF, 0x03C2, 0x06FD, 0x06FE, 0x0F0B, 0x3007):
    EXCEPTIONS[cp] = PVALID
for cp in (0x00B7, 0x0375, 0x05F3, 0x05F4, 0x30FB):
    EXCEPTIONS[cp] = CONTEXTO
for cp in range(0x0660, 0x066A):
    EXCEPTIONS[cp] = CONTEXTO
for cp in range(0x06F0, 0x06FA):
    EXCEPTIONS[cp] = CONTEXTO
for cp in (0x0640, 0x07FA, 0x302E, 0x302F, 0x3031, 0x3032, 0x3033,
           0x3034, 0x3035, 0x303B):
    EXCEPTIONS[cp] = DISALLOWED

CATEGORIES = {
    "Ll": 1, "Lu": 2, "Lo": 3, "Nd": 4, "Lm": 5, "Mn": 6, "Mc": 7,
    "Lt": 8, "Nl": 9, "No": 10, "Me": 11,
    "Zs": 12,
    "Sm": 13, "Sc": 14, "Sk": 15, "So": 16,
    "Pc": 17, "Pd": 18, "Ps": 19, "Pe": 20, "Pi": 21, "Pf": 22, "Po": 23,
    "Cc": 24, "Cf": 25, "Co": 26, "Cs": 27, "Zl": 28, "Zp": 29,
}
LETTERDIGITS = {1, 2, 3, 4, 5, 6, 7}
OTHERLETTERDIGITS = {8, 9, 10, 11}
SPACES = {12}
SYMBOLS = {13, 14, 15, 16}
PUNCTUATION = {17, 18, 19, 20, 21, 22, 23}
CONTROLS = {24}

SCRIPTS = {"Greek": 1, "Hebrew": 2, "Hiragana": 3, "Katakana": 4, "Han": 5}
JOININGS = {"L": 1, "D": 2, "R": 3, "T": 4}


def parse_range(text):
    text = text.strip()
    if ".." in text:
        first, last = text.split("..", 1)
        return int(first, 16), int(last, 16)
    cp = int(text, 16)
    return cp, cp


def read_ucd(ucd_dir):
    for name in FILES:
        path = os.path.join(ucd_dir, name)
        if not os.path.exists(path):
            os.makedirs(ucd_dir, exist_ok=True)
            url = f"{UCD_BASE}/{name}"
            print(f"fetching {url}", file=sys.stderr)
            urllib.request.urlretrieve(url, path)


def load_categories(path):
    cat = bytearray(MAX_CP)
    pending = None
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            fields = line.rstrip("\n").split(";")
            if len(fields) < 15:
                continue
            cp = int(fields[0], 16)
            name = fields[1]
            value = CATEGORIES.get(fields[2], 0)
            if name.endswith(", First>"):
                pending = (cp, value)
                continue
            if name.endswith(", Last>"):
                if pending is not None:
                    start, value = pending
                    for item in range(start, cp + 1):
                        cat[item] = value
                    pending = None
                continue
            cat[cp] = value
    return cat


def load_property(path, wanted, table):
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 2 or fields[1] != wanted:
                continue
            first, last = parse_range(fields[0])
            for cp in range(first, last + 1):
                table[cp] = 1


def load_hangul(path, table):
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 2 or fields[1] not in ("L", "V", "T"):
                continue
            first, last = parse_range(fields[0])
            for cp in range(first, last + 1):
                table[cp] = 1


def load_nfkc_no(path, table):
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 3 or fields[1] != "NFKC_QC" or fields[2] != "N":
                continue
            first, last = parse_range(fields[0])
            for cp in range(first, last + 1):
                table[cp] = 1


def load_scripts(path, table):
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 2 or fields[1] not in SCRIPTS:
                continue
            value = SCRIPTS[fields[1]]
            first, last = parse_range(fields[0])
            for cp in range(first, last + 1):
                table[cp] = value


def load_joining(path, table, listed):
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 3:
                continue
            cp = int(fields[0], 16)
            listed[cp] = 1
            if fields[2] in JOININGS:
                table[cp] = JOININGS[fields[2]]


def load_special_lower(path):
    entries = []
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [part.strip() for part in line.split(";")]
            if len(fields) < 5 or fields[4]:
                continue
            cp = int(fields[0], 16)
            lower = [int(item, 16) for item in fields[1].split()]
            if not lower or lower == [cp] or len(lower) > 3:
                continue
            entries.append((cp, lower))
    entries.sort()
    return entries


def compress(ident, free):
    ident_ranges = []
    free_ranges = []
    for cp in range(MAX_CP):
        value = ident[cp]
        if value != DISALLOWED:
            if ident_ranges and ident_ranges[-1][1] == cp - 1 and \
                    ident_ranges[-1][2] == value:
                ident_ranges[-1] = (ident_ranges[-1][0], cp, value)
            else:
                ident_ranges.append((cp, cp, value))
        if free[cp]:
            if free_ranges and free_ranges[-1][1] == cp - 1:
                free_ranges[-1] = (free_ranges[-1][0], cp)
            else:
                free_ranges.append((cp, cp))
    return ident_ranges, free_ranges


def compress_value(table):
    ranges = []
    for cp in range(MAX_CP):
        value = table[cp]
        if value:
            if ranges and ranges[-1][1] == cp - 1 and ranges[-1][2] == value:
                ranges[-1] = (ranges[-1][0], cp, value)
            else:
                ranges.append((cp, cp, value))
    return ranges


def emit_ranges(handle, name, ranges):
    handle.write(f"static const xi_precis_range {name}[] = {{\n")
    for first, last, value in ranges:
        handle.write(f"    {{0x{first:06X}, 0x{last:06X}, {value}}},\n")
    handle.write("};\n\n")


def emit(handle, ident_ranges, free_ranges, lower, scripts, joining):
    handle.write("/* Generated by scripts/gen-precis-table.py from Unicode "
                 f"{UNICODE_VERSION}. Do not edit. */\n")
    handle.write("#ifndef XI_PRECIS_TABLE_H\n#define XI_PRECIS_TABLE_H\n\n")
    handle.write(f'#define XI_PRECIS_UNICODE_VERSION "{UNICODE_VERSION}"\n\n')
    handle.write("#include <stddef.h>\n#include <stdint.h>\n\n")
    handle.write("enum {\n"
                 "    XI_PRECIS_DISALLOWED = 0,\n"
                 "    XI_PRECIS_PVALID = 1,\n"
                 "    XI_PRECIS_CONTEXTJ = 2,\n"
                 "    XI_PRECIS_CONTEXTO = 3\n};\n\n")
    handle.write("enum {\n"
                 "    XI_SCRIPT_OTHER = 0,\n"
                 "    XI_SCRIPT_GREEK = 1,\n"
                 "    XI_SCRIPT_HEBREW = 2,\n"
                 "    XI_SCRIPT_HIRAGANA = 3,\n"
                 "    XI_SCRIPT_KATAKANA = 4,\n"
                 "    XI_SCRIPT_HAN = 5\n};\n\n")
    handle.write("enum {\n"
                 "    XI_JOIN_OTHER = 0,\n"
                 "    XI_JOIN_L = 1,\n"
                 "    XI_JOIN_D = 2,\n"
                 "    XI_JOIN_R = 3,\n"
                 "    XI_JOIN_T = 4\n};\n\n")
    handle.write("typedef struct {\n"
                 "    uint32_t first;\n"
                 "    uint32_t last;\n"
                 "    uint8_t value;\n"
                 "} xi_precis_range;\n\n")
    handle.write("typedef struct {\n"
                 "    uint32_t cp;\n"
                 "    uint8_t len;\n"
                 "    uint32_t map[3];\n"
                 "} xi_precis_lower_entry;\n\n")
    emit_ranges(handle, "xi_precis_identifier", ident_ranges)
    emit_ranges(handle, "xi_precis_freeform_ranges",
                [(a, b, 1) for a, b in free_ranges])
    emit_ranges(handle, "xi_precis_script", scripts)
    emit_ranges(handle, "xi_precis_joining", joining)
    handle.write("static const xi_precis_lower_entry xi_precis_lower_table[] = {\n")
    for cp, lower_map in lower:
        values = ", ".join(f"0x{item:06X}" for item in lower_map)
        handle.write(f"    {{0x{cp:06X}, {len(lower_map)}, {{{values}}}}},\n")
    handle.write("};\n\n")
    handle.write("static inline uint8_t xi_precis_lookup(const xi_precis_range *r,\n"
                 "                                            size_t n, uint32_t cp)\n"
                 "{\n"
                 "    size_t lo = 0, hi = n;\n\n"
                 "    while (lo < hi) {\n"
                 "        size_t mid = lo + (hi - lo) / 2;\n\n"
                 "        if (cp < r[mid].first) {\n"
                 "            hi = mid;\n"
                 "        } else if (cp > r[mid].last) {\n"
                 "            lo = mid + 1;\n"
                 "        } else {\n"
                 "            return r[mid].value;\n"
                 "        }\n"
                 "    }\n"
                 "    return 0;\n"
                 "}\n\n")
    handle.write("static inline uint8_t xi_precis_class(uint32_t cp)\n"
                 "{\n"
                 "    return xi_precis_lookup(xi_precis_identifier,\n"
                 "                            sizeof(xi_precis_identifier) /\n"
                 "                                sizeof(xi_precis_identifier[0]), cp);\n"
                 "}\n\n")
    handle.write("static inline int xi_precis_freeform(uint32_t cp)\n"
                 "{\n"
                 "    return xi_precis_lookup(xi_precis_freeform_ranges,\n"
                 "                            sizeof(xi_precis_freeform_ranges) /\n"
                 "                                sizeof(xi_precis_freeform_ranges[0]),\n"
                 "                            cp) != 0;\n"
                 "}\n\n")
    handle.write("static inline uint8_t xi_precis_script_of(uint32_t cp)\n"
                 "{\n"
                 "    return xi_precis_lookup(xi_precis_script,\n"
                 "                            sizeof(xi_precis_script) /\n"
                 "                                sizeof(xi_precis_script[0]), cp);\n"
                 "}\n\n")
    handle.write("static inline uint8_t xi_precis_joining_of(uint32_t cp)\n"
                 "{\n"
                 "    return xi_precis_lookup(xi_precis_joining,\n"
                 "                            sizeof(xi_precis_joining) /\n"
                 "                                sizeof(xi_precis_joining[0]), cp);\n"
                 "}\n\n")
    handle.write("/* Returns 1 and fills out when a multi-code-point lowercase\n"
                 " * mapping exists, 0 otherwise. */\n"
                 "static inline int xi_precis_lower_override(uint32_t cp, uint32_t out[3])\n"
                 "{\n"
                 "    size_t lo = 0, hi = sizeof(xi_precis_lower_table) /\n"
                 "                       sizeof(xi_precis_lower_table[0]);\n\n"
                 "    while (lo < hi) {\n"
                 "        size_t mid = lo + (hi - lo) / 2;\n\n"
                 "        if (cp < xi_precis_lower_table[mid].cp) {\n"
                 "            hi = mid;\n"
                 "        } else if (cp > xi_precis_lower_table[mid].cp) {\n"
                 "            lo = mid + 1;\n"
                 "        } else {\n"
                 "            size_t i;\n\n"
                 "            for (i = 0; i < xi_precis_lower_table[mid].len; i++) {\n"
                 "                out[i] = xi_precis_lower_table[mid].map[i];\n"
                 "            }\n"
                 "            return (int)xi_precis_lower_table[mid].len;\n"
                 "        }\n"
                 "    }\n"
                 "    return 0;\n"
                 "}\n\n")
    handle.write("#endif\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ucd", default="build/ucd-" + UNICODE_VERSION,
                        help="directory holding the UCD files")
    parser.add_argument("--out", default="src/xi_precis_table.h")
    args = parser.parse_args()

    read_ucd(args.ucd)
    cat = load_categories(os.path.join(args.ucd, "UnicodeData.txt"))
    ignorable = bytearray(MAX_CP)
    noncharacter = bytearray(MAX_CP)
    joincontrol = bytearray(MAX_CP)
    oldjamo = bytearray(MAX_CP)
    nfkc_no = bytearray(MAX_CP)
    scripts = bytearray(MAX_CP)
    joining = bytearray(MAX_CP)
    joining_listed = bytearray(MAX_CP)
    load_property(os.path.join(args.ucd, "DerivedCoreProperties.txt"),
                  "Default_Ignorable_Code_Point", ignorable)
    load_property(os.path.join(args.ucd, "PropList.txt"),
                  "Noncharacter_Code_Point", noncharacter)
    load_property(os.path.join(args.ucd, "PropList.txt"),
                  "Join_Control", joincontrol)
    load_hangul(os.path.join(args.ucd, "HangulSyllableType.txt"), oldjamo)
    load_nfkc_no(os.path.join(args.ucd, "DerivedNormalizationProps.txt"),
                 nfkc_no)
    load_scripts(os.path.join(args.ucd, "Scripts.txt"), scripts)
    load_joining(os.path.join(args.ucd, "ArabicShaping.txt"), joining,
                 joining_listed)
    transparent = {CATEGORIES["Mn"], CATEGORIES["Me"], CATEGORIES["Cf"]}
    for cp in range(MAX_CP):
        if not joining_listed[cp] and cat[cp] in transparent:
            joining[cp] = JOININGS["T"]
    lower = load_special_lower(os.path.join(args.ucd, "SpecialCasing.txt"))

    ident = bytearray(MAX_CP)
    free = bytearray(MAX_CP)
    for cp in range(MAX_CP):
        if cp in EXCEPTIONS:
            value = EXCEPTIONS[cp]
            ident[cp] = value
            free[cp] = 1 if value != DISALLOWED else 0
            continue
        category = cat[cp]
        if category == 0:  # Cn and not a noncharacter
            continue
        if 0x21 <= cp <= 0x7E:
            ident[cp] = PVALID
            free[cp] = 1
        elif joincontrol[cp]:
            ident[cp] = CONTEXTJ
            free[cp] = 1
        elif oldjamo[cp]:
            continue
        elif ignorable[cp] or noncharacter[cp]:
            continue
        elif category in CONTROLS:
            continue
        elif nfkc_no[cp]:
            free[cp] = 1
        elif category in LETTERDIGITS:
            ident[cp] = PVALID
            free[cp] = 1
        elif category in OTHERLETTERDIGITS or category in SPACES or \
                category in SYMBOLS or category in PUNCTUATION:
            free[cp] = 1

    ident_ranges, free_ranges = compress(ident, free)
    script_ranges = compress_value(scripts)
    joining_ranges = compress_value(joining)

    with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
        emit(handle, ident_ranges, free_ranges, lower, script_ranges,
             joining_ranges)
    print(f"wrote {args.out}: {len(ident_ranges)} identifier ranges, "
          f"{len(free_ranges)} freeform ranges, {len(lower)} lowercase overrides")


if __name__ == "__main__":
    main()
