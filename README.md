# DownHill

Clean-room static recompilation project for **Downhill Domination** (PS2,
USA, SCUS-97177) targeting native Android ARM64.

The project does **not** contain or link an emulator, recompiler, decompiler,
or existing PS2 port. Game machine code is translated ahead of time into C,
then compiled for the host/Android. No BIOS is used and no disc protection is
bypassed; the game runs only from the user's own disc image.

## Status

- Stage 0: audit and architecture plan — see `docs/audit.md` and
  `docs/architecture.md`.
- Stage 1: ELF loader, R5900 decoder subset, function analysis, C emitter,
  EE runtime skeleton, host harness, Android shell, and CI workflows.
  Hosted CI is green, including an arm64 generated-code preflight with
  synthetic data. The self-hosted game-ELF job awaits the owner's runner.
- Stage 2 and later: not started. See the gate table in
  `docs/architecture.md`.

## Repository layout

| Directory | Purpose |
| --- | --- |
| `recomp/` | ELF loader, MIPS R5900 decoder, function analyzer, C emitter |
| `runtime/` | EE CPU context, memory, dispatch, fallback interpreter, syscalls |
| `hle/` | Hardware HLE contracts and stubs (DMA/VIF/GIF/GS/CDVD/IOP/pad/SPU2/IPU) |
| `host/` | Host harness used by the stage-1 integration test |
| `platform/android/` | Gradle + CMake + NDK Android shell |
| `tools/` | Synthetic ELF fixture generator and stage-1 test runner |
| `docs/` | Architecture, memory map, and numbered findings |
| `.github/workflows/` | Hosted CI and self-hosted APK build |

## Build policy

- **No APK is built in the agent environment.** Android builds run in GitHub
  Actions on the exact commit being tested.
- `ci.yml` (hosted) builds the recompiler, runtime, HLE, and Android shell, runs
  unit/integration tests, and checks formatting. It never touches game data.
- `build-apk.yml` (self-hosted) reads a local ELF path, runs the recompiler,
  builds and signs the APK, and uploads the APK, `SHA256SUMS`, and sanitized
  logs as artifacts. The ELF and generated C source are never uploaded.
- No release is published without explicit approval.

## Local host tests (no game data)

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The integration test generates a synthetic MIPS ELF at test time, recompiles
it, compiles the generated C with the runtime, and runs the entry point in the
host harness. It does not use any game data.

## Legal and data rules

- No ISO, ELF, IRX, BIOS, save, asset, or generated source code derived from
  the game is committed, uploaded, cached, or logged. The APK is the only
  artifact containing compiled game code, and only because it is the requested
  deliverable.
- No third-party emulator/port code is used.
- Signing keys stay out of the repository. Release signing uses GitHub Secrets.
- The user supplies their own disc image at runtime.