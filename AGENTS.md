# AGENTS.md — xmpp-i18n

Standalone C11 library shared by `XmppConnection`, `xmpp-auth` and
`StanzaGenerator`: PRECIS UsernameCaseMapped/OpaqueString, XMPP localpart
exclusions, IDNA2008/UTS #46 domain processing (canonical U-labels and
A-labels), bare-JID preparation, and public UTF-8 helpers `xi_utf8_valid`
(well-formed UTF-8) and `xi_utf8_next` (decode one scalar value). Uses vendored
utf8proc 2.12.0 and committed Unicode 18.0.0 generated tables/vectors; no
MbedTLS or SQLite dependency. Shared internal code-point plumbing (buffers,
UTF-8 codec, NFC, virama/ContextJ, Bidi) lives in `src/xi_cp.c`. Local-only
repo, no remote.

- **Presets:** `linux-debug`, `linux-release`, `linux-asan`, `linux-tsan` and
  `win-debug`, all with `XI_WARNINGS_AS_ERRORS=ON`. From the repo: `cmake --preset <p>`,
  `cmake --build --preset <p>`, `ctest --preset <p> --output-on-failure`;
  focused adds a regex, e.g. `-R '^xi_idna$'`. Or run
  `../xmpp-build/scripts/run-tests.sh` / `run-tests.ps1`.
- **Tests:** `xi_precis xi_precis_table xi_idna_table xi_punycode xi_idna
  xi_idna_conformance xi_jid xi_utf8`. Regenerate tables/vectors with the
  scripts under `scripts/` and commit outputs; builds never download Unicode
  data. Keep `build/idna-18.0.0` and `build/ucd-18.0.0` (source data used by the
  generators).
- **Boundaries:** `include/xmpp_i18n.h` is the only public header; internals live
  in `src/`. `cmake --install` installs `xmpp_i18n` and `xmpp_i18n.h`.
