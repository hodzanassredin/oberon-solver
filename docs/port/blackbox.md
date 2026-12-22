# Port plan: oberon_verifier (Python) -> BlackBox / Component Pascal

Status: plan only. Nothing has been installed or built for this document.
Marks: **[doc]** = quoted from upstream docs; **[local]** = seen in the local
checkout `~/sources/bbcp` (not run); **[unverified]** = my assumption, to be
checked in milestone M0.

## 1. Runtime options on Linux

### 1a. BlackBox 1.7.x / 2.0 (Windows build) under Wine
- Upstream CI does exactly this: "The BlackBox build engine ... running under
  Linux Debian 7 and uses wine ... uses the scripting tool `bbscript.exe` ...
  interprets the /PAR command line option as the file name of a BlackBox
  script ... for headless operation it needs Xvfb" **[doc]**
  (wiki.blackboxframework.org, "The BlackBox Build Engine").
- Documented command: `bbscript.exe /PAR Dev/Docu/Build-Tool.odc` (resource
  files via startup dir or `/USE <dir>`) **[doc]** (github.com/BlackBoxCenter/blackbox).
- CI form: `xvfb-run wine bbscript.exe /USE <proj> /PAR <script.odc>` **[unverified]**.
- Spawning z3 then means WinApi `CreateProcessW` + anonymous pipes
  (`WinApi.CreatePipe`, `ReadFile`/`WriteFile`), and z3 must be a Windows
  `z3.exe` or reached via Wine's `start /unix` **[unverified]**. 32-bit only.
- `wine` is already present on this machine (`/usr/bin/wine`).

### 1b. Native Linux builds
- **bbcb2 2.0-a1 (OberonCore, blackbox.oberon.org)**: i386 `.deb`/tar.gz,
  `sudo apt-get install bbcb2` from `deb.oberon.org` **[doc]**. 32-bit,
  needs `dpkg --add-architecture i386`.
- **bbcb/bbcp (BlackBox Cross-Platform)**: `./build-linux`, GUI
  `./run-BlackBox`, CLI interpreter `./run-BlackBoxInterp`
  (current dir becomes the secondary directory) **[doc]** (github.com/bbcb/bbcp).
- **Local 64-bit fork `~/sources/bbcp`** **[local]**: `tools64/mkworld64.sh`,
  `tools64/test64.sh System Lin Std Text Form Cons Obx`, then
  `echo 'Mod.Cmd' | ./run-bb64 --console`. Sources are `*.odc.txt` (UTF-8),
  synced to `.odc` by `tools64/sync-odc.sh`. Has `Lin/Mod/Libc` with
  `fork`, `execv(p)`, `waitpid`, `popen`/`pclose`, `read`/`write`/`close`;
  **no `pipe`/`dup2` declared** - must be added (a 2-line `[ccall]` binding).
- aixp/BlackBox (older OpenBSD/Linux port, `./switch-target $(uname -s) CLI; ./build`) **[doc]**.

### 1c. Headless / scripted compile-and-run for CI
Recommended: the console 64-bit bbcp: a shell wrapper
`obv` = `printf 'ObvCli.Run("%s")' "$*" | run-bb64 --console` **[unverified
argument passing; may need an env var or args file, see risk R3]**. Compilation in CI:
`DevCompiler.CompileThis Obv...` fed the same way, or `tools64/go64.sh <Mod>` **[local]**.
Exit code must be set via `Kernel.Quit(code)` / libc `exit` **[unverified]**.

**Recommendation:** native 64-bit bbcp console (1b/1c); Wine only as a
fallback for Windows-compat testing.

## 2. CP facilities needed

| Need | Facility |
|---|---|
| Spawn z3 (persistent `-in` session) | Linux: `LinLibc.fork/execvp/waitpid` + new `pipe`,`dup2`,`kill` bindings in an `ObvProc` module; one-shot fallback `popen("z3 -smt2 file")` + temp file. Windows: `WinApi.CreateProcessW` + `CreatePipe`. Hide both behind `ObvProc` (interface: Start, Send, ReadLine, Stop, timeout). |
| OBNC confirmation, cvc5/carcara (`--certify`) | same `ObvProc`. |
| File I/O | `Files.dir.Old/New`, `Files.Reader/Writer` (bytes); read `.obn` as UTF-8/ASCII bytes. Paths: `Files.dir.This(path)`; absolute Linux paths on bbcp **[unverified]**. |
| JSON (lemma cache, proof JSON, handoff packets) | No JSON in BlackBox or bbcp (grep found none). Write `ObvJson` (~500 LOC): tree of records, recursive-descent reader, writer, stable key order to keep cache byte-identical with Python. |
| Text handling | `Strings` (Find, Replace, IntToString), dynamic `POINTER TO ARRAY OF CHAR` builders (own `ObvBuf`), `TextModels`/`TextMappers` only for GUI output. CHAR is 16-bit in CP - write SMT-LIB as Latin-1/UTF-8 bytes explicitly. |
| Hash maps / sets | none in stdlib: own string hash table (`ObvMap`). Python dicts/sets are used everywhere, esp. verifier.py/semantics.py. |
| Big integers | Python ints are unbounded; SMT constants and `--bitvec` need >64-bit. CP has `LONGINT` 64-bit only -> small `ObvBigInt` or keep constants as decimal strings. |
| CP source parser | Reuse `DevCPS` (scanner) / `DevCPP` (parser) / `DevCPT` (symbol table) / `DevCPB` (tree builder). They produce `DevCPT.Node` trees already typed; walk them to build `ObvAst`. Caveats: DevCPP folds constants and lowers some constructs; comments (`(*@ ... *)`) are dropped by DevCPS -> need a side scan for annotations keyed by source position; DevCP* globals are not reentrant (one module at a time). |
| Oberon-07 input | Keep a port of `lexer.py`+`parser.py` (`ObvO7Scan`, `ObvO7Parse`) producing the same `ObvAst`. Do not try to make DevCPP accept O7 (differences: no `LOOP`/`EXIT` vs `WHILE..ELSIF`, `BYTE`, single-arg ASSERT, RETURN position, string/array rules). Both front ends feed one AST. |

## 3. Module mapping (LOC from `wc -l`, total 20 777)

| Python | LOC | CP module(s) |
|---|---|---|
| verifier.py | 6528 | ObvVc (core VC gen) split into ObvVcStmt, ObvVcExpr, ObvVcProc, ObvVcHeap (CP module size practicality) |
| semantics.py | 2623 | ObvSema, ObvSemaTypes |
| parser.py | 1087 | ObvO7Parse |
| instrument.py | 1032 | ObvInstrument |
| safety.py | 960 | ObvSafety |
| smt.py | 927 | ObvSmt (SMT-LIB printer, session) + ObvProc |
| proof_engine.py | 777 | ObvProofEngine |
| fol.py | 776 | ObvFol |
| pure.py | 662 | ObvPure |
| proof_kernel.py | 488 | ObvKernel (TCB) |
| oberon_ast.py | 460 | ObvAst |
| proof_oracle.py | 438 | ObvOracle |
| cli.py | 434 | ObvCli |
| proof_agent.py | 393 | ObvAgent (spawns external agent via ObvProc) |
| helpers.py | 389 | ObvHelpers |
| typesys.py | 340 | ObvTypes |
| printer.py | 321 | ObvPrinter |
| scopes.py | 288 | ObvScopes |
| roles.py | 270 | ObvRoles (+ ObvRolesCP) |
| smt_fol.py | 261 | ObvSmtFol |
| lexer.py | 243 | ObvO7Scan |
| stubs.py | 240 | ObvStubs |
| certify.py | 227 | ObvCertify |
| spec_fol.py | 208 | ObvSpecFol |
| proof_json.py | 150 | ObvProofJson (on ObvJson) |
| proof_cli.py | 116 | ObvProofCli |
| instrument_cli.py | 49 | ObvInstrumentCli |
| errors.py | 49 | ObvErrors |
| `__init__`, `__main__`, version | 41 | ObvVersion |
| (new) | - | ObvProc, ObvJson, ObvMap, ObvBuf, ObvBigInt, ObvCPFront (DevCP* adapter) |

Expect CP to be ~1.5-2x the Python LOC (no comprehensions, dicts, f-strings): ~30-40k LOC.

## 4. Port order and milestones

Golden harness first: a Python script (kept until retirement) runs every
example in `examples/`, `tests/` fixtures and `corpus_layer`, records
`file -> per-goal verdict + SMT query hash`, and diffs against the CP run.
"Identical" = same verdict per goal (VALID/FAILED/UNKNOWN), same line numbers;
SMT text equality is a stronger optional check.

| M | Content | Acceptance |
|---|---|---|
| M0 | Pick runtime, build bbcp world, hello-world console command with argv + exit code; ObvProc round-trip `(check-sat)` with z3 | scripted CI job compiles and runs; z3 answers `sat` |
| M1 | ObvBuf/ObvMap/ObvJson/ObvBigInt + unit tests | JSON round-trips the existing lemma cache byte-identically |
| M2 | ObvO7Scan, ObvO7Parse, ObvAst, ObvPrinter | printed AST equals Python printer output on all examples |
| M3 | ObvTypes, ObvScopes, ObvSema, ObvRoles | same diagnostics/errors text on all examples incl. bad_*.obn |
| M4 | ObvSmt + ObvVc (no heap/SYSTEM), ObvCli | Phase 0-1 examples: identical verdicts and counterexample lines |
| M5 | rest of verifier (records, invariants, dispatch, SYSTEM, heap, --bitvec), ObvStubs, ObvHelpers | all examples identical verdicts |
| M6 | ObvSafety, ObvPure, ObvInstrument(+Cli), OBNC confirmation | `--safety`, `--pure`, corpus census numbers identical (82.1% coverage) |
| M7 | Fol, SmtFol, SpecFol, Kernel, Oracle, Engine, Agent, ProofJson, ProofCli, Certify | binary-search goal 114 proven by kernel; cache files interchangeable; `--certify` identical |
| M8 | ObvRolesCP + ObvCPFront (CP input) | new CP examples with trap-code roles verify; O7 results unchanged |
| M9 | Retire Python: delete `oberon_verifier/`, keep golden data; update README/TCB | full suite green in CP only for 2 consecutive runs |

Python stays the reference through M8; no Python file is removed before M9.

## 5. CP role source (trap codes)

Today `roles.py` defines `Role` and the `RoleSource` interface; only
`Oberon07RoleSource` exists (position + `(*@ tag *)`), and it rejects
`ASSERT(c, n)` (`stmt.trap is not None`). The docstring already reserves the
seam: "a Component Pascal / BlackBox role source would read roles from ASSERT
trap codes ... (preconditions 20..59, postconditions 60..99, invariants
100..120) ... reading `Assert.trap`".

`ObvRolesCP` mapping:
- 20-59 -> PRECONDITION; 60-99 -> POSTCONDITION; 100-120 -> invariant
  (TYPE_INVARIANT inside an invariant procedure / module invariant, otherwise
  LOOP_INVARIANT when leading in a loop body, else error); no code / other
  codes (0-19, 121+) -> CHECK.
- `(*@ tag *)` may still be accepted as an override, but a conflicting tag
  vs. trap code is an error (same as O7 positional errors).
- Position checks remain: a 20-59 ASSERT after the first non-ASSERT
  statement is an error (BlackBox convention is "preconditions at entry").
- Since DevCPS drops comments, tags come from the side-scan (section 2).
Keep it as a second implementation of the same interface (`ObvRoles.Source`
abstract record, `ASSERT`-role methods); `ObvVc` must not test codes itself.
`HALT(n)` codes are not roles.

## 6. Risks and effort

| # | Risk | Mitigation |
|---|---|---|
| R1 | No pipe/dup2 in LinLibc; fork in a GC runtime | add bindings; use `posix_spawn` or popen+tmp files fallback; test in M0 |
| R2 | 64-bit bbcp is a fork-in-progress (local `tasks/task-64bits.md`) | pin a commit; fallback to 32-bit bbcb2 |
| R3 | argv / exit code / stdout in console mode undocumented | M0 spike; env var or args file |
| R4 | Unbounded ints, dicts, recursion depth in big VCs | ObvBigInt, ObvMap; raise stack size |
| R5 | Output drift (term order, hash iteration order) breaks "identical" | make Python ordering deterministic first; compare verdicts, not text |
| R6 | DevCP* front end lowers/folds and loses comments | side-scan; acceptable for M8 only |
| R7 | Proof kernel is TCB: a port is a new TCB | port kernel verbatim, cross-check on all cached proofs |
| R8 | `.odc` binary sources vs git review | keep `.odc.txt` as source of truth (bbcp convention) |

Effort (one experienced CP developer, or agent-assisted with review):
M0 1 wk, M1 1-2 wk, M2 1-2 wk, M3 2-3 wk, M4 2 wk, M5 4-6 wk, M6 2-3 wk,
M7 3-4 wk, M8 2 wk, M9 0.5 wk -> **~19-26 weeks**. Uncertainty is highest in
M0 (process I/O) and M5 (verifier.py, 6.5k LOC).

## Decisions required
1. Runtime: native 64-bit bbcp (recommended) vs bbcb2 32-bit vs Wine.
2. Approval to install: i386 libc / GTK2, bbcp world build, z3 Linux binary
   on PATH (already used), optionally Xvfb if Wine.
3. Whether Windows must stay supported (needs WinApi ObvProc branch).
4. "Identical" definition: verdicts+lines only, or SMT text too.
5. Whether CP input (M8) is in scope before retiring Python.
6. Whether to keep the external proof agent as an external process.
