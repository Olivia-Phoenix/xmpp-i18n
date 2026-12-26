# xmpp-i18n

Standalone C11 library for XMPP identity string preparation and
canonicalization: PRECIS profiles, IDNA2008/UTS #46 domain processing, and
bare-JID preparation. It is shared by `XmppConnection` and `xmpp-auth`;
`StanzaGenerator` also links `xmpp_i18n` (alongside `XmppConnection`) for UTF-8
validation and decoding (`xi_utf8_valid`, `xi_utf8_next`).

## Versions and dependencies

- Unicode **18.0.0** for generated PRECIS/IDNA tables and conformance vectors.
- Vendored `utf8proc` **2.12.0** under `third_party/utf8proc/` (MIT).
- No dependency on MbedTLS, SQLite, Expat or any protocol library.
- Generated files are committed; builds never download Unicode data.

## Public API

Include `xmpp_i18n.h` and link `xmpp_i18n`.

- `xi_username_prepare` — RFC 8265 UsernameCaseMapped.
- `xi_opaque_prepare` — RFC 8265 OpaqueString (passwords and resourceparts).
- `xi_localpart_prepare` — UsernameCaseMapped plus RFC 7622 section 3.3.1
  exclusions (`" & ' / : < > @`). `xi_localpart_valid` checks that an input is
  already canonical for an XMPP localpart.
- `xi_domain_prepare` — RFC 7622 native domain form: canonical **U-labels**
  (never `xn--`). Accepts an A-label input and converts it to its U-label.
- `xi_domain_to_ascii` — same processing and validation, returning canonical
  lowercase **A-labels** for DNS and TLS certificate matching.
- `xi_domain_equal` — compares two inputs by their canonical A-label form, so
  `bücher.example` and `xn--bcher-kva.example` are equal.
- `xi_jid_prepare` — prepares a bare `localpart@domain` JID; any output pointer
  may be NULL.
- `xi_utf8_valid` — returns 1 when `s[0..n)` is well-formed UTF-8 (shortest
  form, no surrogates, at most U+10FFFF), 0 otherwise; `n == 0` is valid
  (including `s == NULL`), `s == NULL` with `n > 0` is invalid.
- `xi_utf8_next` — decodes one Unicode scalar value from `s[0..n)`; returns 1
  and writes the byte count (1..4) to `*used` and the value to `*cp` when
  non-NULL (U+0000 is accepted), or returns 0 for `s == NULL`, `n == 0`,
  malformed or truncated input. Both return 0/1, not `xi_status`.

Errors are `XI_OK`, `XI_EINVAL` (NULL/empty/invalid UTF-8 or disallowed
input), `XI_ENOSPC`, or `XI_ENOMEM`. `xi_version()` returns `"0.1.0"`;
`xi_unicode_version()` returns `"18.0.0"`. Recommended buffers are
`XI_PRECIS_MAX`, `XI_DOMAIN_BUF` and `XI_JID_BUF`.

## Domain rules

Both domain functions apply UTS #46 Nontransitional Processing with
`UseSTD3ASCIIRules=true`, `CheckHyphens=true`, `CheckBidi=true`,
`CheckJoiners=true`, `VerifyDnsLength=true`:

- NFC normalization, case/width/separator mapping, and RFC 5892-derived
  validity (ContextJ joiners included; the Bidi rule is applied to every label
  when any code point in the domain has bidi class R, AL or AN).
- `xn--` labels must decode through Punycode, contain non-ASCII after decoding,
  re-encode to the exact input A-label, and pass U-label validation.
- Every A-label is 1..63 octets, the A-label domain is 1..253 octets, and the
  U-label output is at most 1023 octets.
- The public functions strip at most one final ASCII `.` (the RFC 7622 root
  dot). `.`, `example.com..`, and empty labels are rejected.

Non-goals: IP-literal domainparts, display normalization, confusable/spoof
checks (UTS #39), locale collation, nickname profiles, IDNA2003/stringprep,
and full-JID resource parsing (prepare a resourcepart with
`xi_opaque_prepare`).

## Generators

The three maintenance scripts download source data into `build/` only when
missing; generated outputs are committed.

```sh
python scripts/gen-precis-table.py --ucd build/ucd-18.0.0 --out src/xi_precis_table.h
python scripts/gen-idna-table.py --idna build/idna-18.0.0 --out src/xi_idna_table.h
python scripts/gen-idna-tests.py --idna build/idna-18.0.0 --out tests/idna_vectors.inc
```

`tests/test_idna_conformance.c` runs the Unicode `IdnaTestV2` nontransitional
vectors. Because the RFC 7622 domain API applies DNS-length limits to both
output forms, the ToASCII (`toAsciiN`) result is authoritative for every
vector; `toUnicode` strings are compared for ToASCII-valid vectors and both
calls must fail otherwise. Two vectors containing unpaired surrogates are
skipped because valid UTF-8 C strings cannot encode them.

## Build and test

The build uses committed CMake presets (`CMakePresets.json`): Clang 18 + Ninja on WSL/Linux and
Visual Studio 2022 MSVC ARM64 on Windows, with warnings treated as errors. Both platforms expect
the pinned dependency prefix provisioned by the sibling `xmpp-build` repository: run
`../xmpp-build/scripts/provision-deps.sh` in WSL/Linux (`$HOME/.local/xmpp-deps`) or
`../xmpp-build/scripts/provision-deps.ps1` on Windows
(`C:\Users\Olivi\Dev\deps\msvc-arm64`). `xmpp-i18n` itself has no external dependencies.

WSL/Linux (from WSL bash):

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug --output-on-failure
```

The other Linux presets are `linux-release` (asserts kept on), `linux-asan` (ASan+UBSan) and
`linux-tsan` (TSan); substitute the preset name in all three commands.
Focused test: `ctest --preset linux-debug -R '^xi_idna$'`.

Windows ARM64 with Visual Studio 2022 (from PowerShell):

```powershell
cmake --preset win-debug
cmake --build --preset win-debug
ctest --preset win-debug --output-on-failure
```

## Install

`cmake --install` installs the static archive `xmpp_i18n` and
`include/xmpp_i18n.h` beside the sibling libraries (`xmppconnection`,
`stanzaparser`, `stanzagenerator`). Consumers link `xmpp_i18n` together with
Expat and MbedTLS when they use `xmppconnection`.
