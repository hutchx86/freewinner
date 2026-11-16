# AGENTS.md

Guidance for coding agents working in this repository. Read `README.md` first for what
the project is; this file covers how to change it.

## Build and verify

    make -C isp check      # ISP unit tests
    make -C codec check    # codec host tests

Run the real command before claiming a change works, and report the exact command and
result. Tests that need private vectors report `SKIP` without them; say so rather than
implying they ran.

## Layout

- `isp/`: the clean-room 3A core, register/framework tiers, tuning-table locator and
  the SDK-boundary shim.
- `codec/`: the clean-room H.264/H.265 encoder device, VE driver, encoder support
  library and the AAC-LC wrapper over FAAC.
- `mw_headers/`: the vendor ABI headers the shim presents.
- `spec/`: behaviour specifications and black-box vectors.
- `docs/`: provenance and per-tier notes.
- `build*/`: generated; do not edit.

## Code

- Smallest correct change. Match the surrounding style; leave unrelated lines alone.
- Comments explain why, not what. No commented-out code or banner art.
- Handle errors at boundaries and fail loudly. Never swallow an error.
- Add a regression test for every fix.

## Clean-room boundary

- No vendor code, decompilation, disassembly or byte dumps may enter this repository.
  Reverse-engineered behaviour is described in `spec/` and proved with black-box
  vectors; the implementation reads only those.
- Tuning tables and captured register vectors from the private workspace are never
  published.
- The licence is AGPL-3.0-only with the section 7 encoder-linking permission in
  `LICENSE-EXCEPTION`. Record third-party references in `CREDITS.md` and
  `docs/provenance.md`.

## Boundaries

- Do not push, force-push or rewrite published history unless the maintainer asks.

## AI assistance

AI-assisted changes are allowed. The author is responsible for reviewing and testing
them. Disclose material AI assistance; do not add generated-by trailers.
