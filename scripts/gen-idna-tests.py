#!/usr/bin/env python3
"""Generate tests/idna_vectors.inc from Unicode IdnaTestV2.txt.

Only the nontransitional toUnicode and toAsciiN columns are emitted. This is
a maintenance tool; generated vectors are committed and builds never download
Unicode data.
"""

import argparse
import os
import sys
import urllib.request

UNICODE_VERSION = "18.0.0"


class InvalidVector(Exception):
    pass


def download(path, version):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    url = f"https://www.unicode.org/Public/{version}/idna/IdnaTestV2.txt"
    print(f"fetching {url}", file=sys.stderr)
    urllib.request.urlretrieve(url, path)


def decode_field(text, lineno):
    if text == '""':
        return b""
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch != "\\":
            out.append(ch.encode("utf-8"))
            i += 1
            continue
        i += 1
        if i >= len(text):
            raise SystemExit(f"line {lineno}: trailing backslash")
        esc = text[i]
        if esc == "u":
            if i + 5 > len(text):
                raise SystemExit(f"line {lineno}: short \\u escape")
            try:
                cp = int(text[i + 1:i + 5], 16)
            except ValueError:
                raise SystemExit(f"line {lineno}: bad \\u escape")
            i += 5
        elif esc == "U":
            if i + 9 > len(text):
                raise SystemExit(f"line {lineno}: short \\U escape")
            try:
                cp = int(text[i + 1:i + 9], 16)
            except ValueError:
                raise SystemExit(f"line {lineno}: bad \\U escape")
            i += 9
        elif esc == "x" and i + 1 < len(text) and text[i + 1] == "{":
            end = text.find("}", i + 2)
            if end < 0:
                raise SystemExit(f"line {lineno}: unterminated \\x{{...}}")
            try:
                cp = int(text[i + 2:end], 16)
            except ValueError:
                raise SystemExit(f"line {lineno}: bad \\x{{...}} escape")
            i = end + 1
        elif esc == "\\":
            out.append(b"\\")
            i += 1
            continue
        elif esc == "n":
            cp = 0x0A
            i += 1
        elif esc == "r":
            cp = 0x0D
            i += 1
        elif esc == "t":
            cp = 0x09
            i += 1
        else:
            raise SystemExit(f"line {lineno}: unknown escape \\{esc}")
        if cp < 0 or cp > 0x10FFFF or 0xD800 <= cp <= 0xDFFF:
            raise InvalidVector()
        out.append(chr(cp).encode("utf-8"))
    return b"".join(out)


def c_string(data):
    parts = ['"']
    for idx, byte in enumerate(data):
        if 0x20 <= byte <= 0x7E and byte not in (ord('"'), ord("\\")):
            piece = chr(byte)
        elif byte == ord('"'):
            piece = '\\"'
        elif byte == ord("\\"):
            piece = "\\\\"
        else:
            piece = f"\\{byte:03o}"
        parts.append(piece)
        # MSVC C4125: an octal escape followed directly by a decimal digit
        # warns even though the three-digit escape is unambiguous. Split the
        # literal between the escape and the digit.
        if (len(piece) == 4 and piece[0] == "\\" and piece[1:].isdigit()
                and idx + 1 < len(data)
                and ord("0") <= data[idx + 1] <= ord("9")):
            parts.append('" "')
    parts.append('"')
    return "".join(parts)


def main():
    global UNICODE_VERSION

    parser = argparse.ArgumentParser()
    parser.add_argument("--idna", default="build/idna-" + UNICODE_VERSION,
                        help="directory holding IdnaTestV2.txt")
    parser.add_argument("--unicode-version", default=UNICODE_VERSION)
    parser.add_argument("--out", default="tests/idna_vectors.inc")
    args = parser.parse_args()

    UNICODE_VERSION = args.unicode_version
    path = os.path.join(args.idna, "IdnaTestV2.txt")
    if not os.path.exists(path):
        download(path, UNICODE_VERSION)

    rows = []
    skipped_nul = 0
    skipped_invalid = 0
    with open(path, encoding="utf-8") as handle:
        for lineno, line in enumerate(handle, 1):
            body = line.split("#", 1)[0].strip()
            if not body:
                continue
            fields = [field.strip() for field in body.split(";")]
            if len(fields) < 7:
                fields.extend([""] * (7 - len(fields)))
            try:
                src = decode_field(fields[0], lineno)
                if fields[1] == "":
                    uni = src
                else:
                    uni = decode_field(fields[1], lineno)
                if fields[3] == "":
                    asc = uni
                else:
                    asc = decode_field(fields[3], lineno)
            except InvalidVector:
                skipped_invalid += 1
                continue
            uni_status = fields[2].strip()
            uni_ok = uni_status in ("", "[]")
            asc_status = fields[4].strip()
            asc_ok = uni_ok if asc_status == "" else asc_status == "[]"
            if b"\x00" in src or b"\x00" in uni or b"\x00" in asc:
                skipped_nul += 1
                continue
            rows.append((src, uni, uni_ok, asc, asc_ok))

    with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("/* Generated by scripts/gen-idna-tests.py from Unicode "
                     f"{UNICODE_VERSION} IdnaTestV2.txt. Do not edit. */\n")
        handle.write("static const xi_idna_vector xi_idna_vectors[] = {\n")
        for src, uni, uni_ok, asc, asc_ok in rows:
            handle.write(
                f"    {{{c_string(src)}, {c_string(uni)}, {1 if uni_ok else 0}, "
                f"{c_string(asc)}, {1 if asc_ok else 0}}},\n"
            )
        handle.write("};\n")
    print(f"wrote {args.out}: {len(rows)} vectors, {skipped_nul} skipped (NUL), "
          f"{skipped_invalid} skipped (surrogate/out-of-range)")


if __name__ == "__main__":
    main()
