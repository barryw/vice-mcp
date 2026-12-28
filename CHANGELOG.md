# Changelog
All notable changes to this project will be documented in this file. See [conventional commits](https://www.conventionalcommits.org/) for commit guidelines.

- - -
## [v4.1.1](https://github.com/barryw/vice-mcp/compare/76294adee8e98951b64c751b28696803fa380c90..v4.1.1) - 2026-12-28
#### Bug Fixes
- stop x128 crashing when code runs past $FFFF - ([6d30aed](https://github.com/barryw/vice-mcp/commit/6d30aed7b89ee4865f1ad72b6c987f91726d80b6)) - Barry Walker, Claude Opus 5.6
#### Documentation
- describe the project as an independent fork - ([76294ad](https://github.com/barryw/vice-mcp/commit/76294adee8e98951b64c751b28696803fa380c90)) - Barry Walker, Claude Opus 5.6
#### Tests
- (**mcp**) isolate the live protocol tests from each other - ([ee5d8b9](https://github.com/barryw/vice-mcp/commit/ee5d8b9e68ff432525de91d8f11cd8fe17f38cde)) - Barry Walker, Claude Opus 5.6

- - -

## [v4.1.0](https://github.com/barryw/vice-mcp/compare/452d4dae7f6fc63772a9823e08815e2c5f78e482..v4.1.0) - 2026-12-28
#### Features
- update the emulator core to VICE 3.11 - ([6bb41eb](https://github.com/barryw/vice-mcp/commit/6bb41ebb90c3bed17e4e5b23fdcd94527c699a1b)) - Barry Walker, Claude Opus 5.6
#### Bug Fixes
- (**mcp**) read the test server's port from its socket - ([dd16f55](https://github.com/barryw/vice-mcp/commit/dd16f5524a427c438f810a9f490a858340770986)) - Barry Walker, Claude Opus 5.6
- complete the opcode fetch tables from VICE 3.11 - ([85ac985](https://github.com/barryw/vice-mcp/commit/85ac9855ae76ea12383bdde7f4aaac02a22f3260)) - Barry Walker, Claude Opus 5.6
#### Build
- regenerate autotools output for VICE 3.11 - ([8a7d457](https://github.com/barryw/vice-mcp/commit/8a7d45714d19beeb8db6f1353971e32f2b30787f)) - Barry Walker, Claude Opus 5.6

- - -

## [v4.0.3](https://github.com/barryw/vice-mcp/compare/daf6508412666da7111472a058575aa8dabe7c2a..v4.0.3) - 2026-12-28
#### Bug Fixes
- (**mcp**) count holds on every completed video frame - ([a6bc1f4](https://github.com/barryw/vice-mcp/commit/a6bc1f4072b1f9efe68968a4126f919605ed9b9b)) - smartyhall
- (**mcp**) count input hold frames once per vsync - ([daf6508](https://github.com/barryw/vice-mcp/commit/daf6508412666da7111472a058575aa8dabe7c2a)) - smartyhall

- - -

## [v4.0.2](https://github.com/barryw/vice-mcp/compare/91212198289db99e0f009cf1a2cd1e48e2f1df45..v4.0.2) - 2026-12-28
#### Bug Fixes
- (**mainlock**) let more than one thread obtain the mainlock - ([9121219](https://github.com/barryw/vice-mcp/commit/91212198289db99e0f009cf1a2cd1e48e2f1df45)) - Anne Jan Brouwer, Claude Opus 5.5

- - -

## [v4.0.1](https://github.com/barryw/vice-mcp/compare/60d7d61324e336a20eba89629b293d77bf74cc6d..v4.0.1) - 2026-12-28
#### Bug Fixes
- (**mcp**) accept F2, F4, F6 and F8 as matrix key names - ([60d7d61](https://github.com/barryw/vice-mcp/commit/60d7d61324e336a20eba89629b293d77bf74cc6d)) - smartyhall

- - -

## [v4.0.0](https://github.com/barryw/vice-mcp/compare/e2b7883b5e1fa2c798ae506c0d5a4f3720e38422..v4.0.0) - 2026-11-14
#### Features
- ![BREAKING](https://img.shields.io/badge/BREAKING-red) (**mcp**) add execution coverage and fix the reverse-engineering pain points - ([e2b7883](https://github.com/barryw/vice-mcp/commit/e2b7883b5e1fa2c798ae506c0d5a4f3720e38422)) - Barry Walker, Claude Opus 5.5
#### Bug Fixes
- (**mcp**) refuse resources that attach host devices in config.set - ([b1d893d](https://github.com/barryw/vice-mcp/commit/b1d893d6fe43322fabb0b46640437d67158dd7f8)) - Barry Walker, Claude Opus 5.5

- - -

## [v3.15.0](https://github.com/barryw/vice-mcp/compare/b417600119d2554e7f43d2a8956e4c62cebe47a3..v3.15.0) - 2026-11-14
#### Features
- (**mcp**) select the x128 display and add the run_until cycle limit - ([04d63b4](https://github.com/barryw/vice-mcp/commit/04d63b42daac5a9eedea1a01be75e002fe2e562b)) - Barry Walker, Claude Opus 5.5
#### Bug Fixes
- (**client**) match the Python client to the server's tools - ([4d176b6](https://github.com/barryw/vice-mcp/commit/4d176b676385b6869e0976b856969265d38aff2b)) - Barry Walker, Claude Opus 5.5
- (**mcp**) make chip, input and protocol tools do what they report - ([815e75a](https://github.com/barryw/vice-mcp/commit/815e75a6cc9b5e7b897da789e0572830126e9ba7)) - Barry Walker, Claude Opus 5.5
#### Documentation
- (**readme**) update protocol suite test count - ([a0aef16](https://github.com/barryw/vice-mcp/commit/a0aef162d5c4c69055c841ec5e6f5aa71723f7ce)) - Barry Walker, Claude Opus 5.5
- the committed build files are current again - ([72e1297](https://github.com/barryw/vice-mcp/commit/72e12974e7edfdd0739fcb464439358a885de5a2)) - Barry Walker, Claude Opus 5.5
- correct documentation to match the code - ([8f5e5b3](https://github.com/barryw/vice-mcp/commit/8f5e5b38817e63a1a768b5ca9ca319c8cfdcc12d)) - Barry Walker, Claude Opus 5.5
#### Build
- regenerate the committed autotools, bison and flex outputs - ([b607a44](https://github.com/barryw/vice-mcp/commit/b607a44c1ba6f2c438cc140c5517f687e0f82c4a)) - Barry Walker, Claude Opus 5.5
#### CI/CD
- publish only the release a push created and gate it on tests - ([4566b06](https://github.com/barryw/vice-mcp/commit/4566b0652d8cfcdb5beb5630ef8973400fcc5f02)) - Barry Walker, Claude Opus 5.5
- configure identity required by cog verify - ([b417600](https://github.com/barryw/vice-mcp/commit/b417600119d2554e7f43d2a8956e4c62cebe47a3)) - Barry Walker

- - -

## [v3.14.1](https://github.com/barryw/vice-mcp/compare/eb723e0f2780b62f9fca1e305eb4134bda2a4ba0..v3.14.1) - 2026-11-14
#### Bug Fixes
- (**ci**) release upstream integration without rejecting vendor history - ([dd84183](https://github.com/barryw/vice-mcp/commit/dd841832baa88de231ab2ec41e9825f929023419)) - Barry Walker

- - -

## [v3.14.0](https://github.com/barryw/vice-mcp/compare/998b5a743decae0d689db988162f83dab50e134a..v3.14.0) - 2026-10-29
#### Features
- (**mcp**) add paddle position control for both C64 ports - ([998b5a7](https://github.com/barryw/vice-mcp/commit/998b5a743decae0d689db988162f83dab50e134a)) - Barry Walker

- - -

## [v3.13.4](https://github.com/barryw/vice-mcp/compare/75308e9568c1e141bfcc2d833a7af4d30a3815c2..v3.13.4) - 2026-10-29
#### Bug Fixes
- (**mcp**) read chip state from I/O bank - ([75308e9](https://github.com/barryw/vice-mcp/commit/75308e9568c1e141bfcc2d833a7af4d30a3815c2)) - Barry Walker

- - -

## [v3.13.3](https://github.com/barryw/vice-mcp/compare/eaf4b8d5fd30893ff5f394fe14d78ea924c0f6c9..v3.13.3) - 2026-10-29
#### Bug Fixes
- (**mcp**) read A, X, Y and SP conditions from the computer's CPU - ([eaf4b8d](https://github.com/barryw/vice-mcp/commit/eaf4b8d5fd30893ff5f394fe14d78ea924c0f6c9)) - Aaron Bell, Claude Opus 5.5

- - -

## [v3.13.2](https://github.com/barryw/vice-mcp/compare/fbb23fd0733ac6f7fa0d3e643e8ca0d7cdced01c..v3.13.2) - 2026-10-02
#### Bug Fixes
- (**mcp**) stop a pause between two instructions, not inside the vsync - ([dbbeced](https://github.com/barryw/vice-mcp/commit/dbbeced826fc9897f67d99ad9292aba264198092)) - Aaron Bell, Claude Opus 5.5

- - -

## [v3.13.1](https://github.com/barryw/vice-mcp/compare/692c319f5679cb6f1f8aec65e289c39e81f153be..v3.13.1) - 2026-09-24
#### Bug Fixes
- (**mcp**) answer ping and pause while a step or frame advance waits - ([692c319](https://github.com/barryw/vice-mcp/commit/692c319f5679cb6f1f8aec65e289c39e81f153be)) - Barry Walker, Claude Opus 5.5 (1M context)

- - -

## [v3.13.0](https://github.com/barryw/vice-mcp/compare/962d86c0e5fe9ca0baaf928602d20080537fbb88..v3.13.0) - 2026-09-24
#### Features
- (**mcp**) add vice.frame.advance, run N frames from a stopped machine - ([962d86c](https://github.com/barryw/vice-mcp/commit/962d86c0e5fe9ca0baaf928602d20080537fbb88)) - Aaron Bell
#### Bug Fixes
- (**mcp**) bound the step wait by the clock, not a count of polls - ([cdc1aec](https://github.com/barryw/vice-mcp/commit/cdc1aec1a9adbba9081b014fc03f2d44c9c057ca)) - Aaron Bell, Claude Opus 5.5
- (**mcp**) stop a step that runs long, drop one a checkpoint cuts short - ([79c7204](https://github.com/barryw/vice-mcp/commit/79c7204a326746b168d2d6b3fbff12d3fcce49e4)) - Aaron Bell, Claude Opus 5.5
- (**mcp**) end vice.frame.advance at a checkpoint and disarm stale frames - ([849f661](https://github.com/barryw/vice-mcp/commit/849f6611a1a7590b4b3cf35d56daeeab7ba59c34)) - Aaron Bell, Claude Opus 5.5
- (**mcp**) make vice.execution.step run on a held machine and reply after it - ([ab6f88d](https://github.com/barryw/vice-mcp/commit/ab6f88d19194006b802b3890025edd6d0d4a9790)) - Aaron Bell, Claude Fable 5.1
#### CI/CD
- build and run MCP unit tests on pull requests - ([bd11bd0](https://github.com/barryw/vice-mcp/commit/bd11bd0a28401e8b635fc577d322072633ac592f)) - Barry Walker, Claude Opus 5.5 (1M context)

- - -

## [v3.12.1](https://github.com/barryw/vice-mcp/compare/6b433ec0a5b34f50d9a519ca2ba54ff640e73df6..v3.12.1) - 2026-09-24
#### Bug Fixes
- (**charset**) stop PETSCII->UTF-8 conversion writing past its buffer - ([df646f2](https://github.com/barryw/vice-mcp/commit/df646f2a0216e58d76f4a86c0f9d5f4cfa402e8e)) - Barry Walker, Claude Opus 5.5 (1M context)
#### Documentation
- (**readme**) fix remaining tool count in reference summary - ([8ac000c](https://github.com/barryw/vice-mcp/commit/8ac000c5e6097713ae1a9f1d5c9fd586b7a8205d)) - Barry Walker, Claude Opus 5.5 (1M context)
- (**readme**) drop unregistered tools, complete Debian deps - ([ed02d7f](https://github.com/barryw/vice-mcp/commit/ed02d7f453d76bfc1860fc94e3e203d5b78615e9)) - Barry Walker, Claude Opus 5.5 (1M context)

- - -

## [v3.12.0](https://github.com/barryw/vice-mcp/compare/dd8ce547e266ad6afb060f63ea0de56c4d9996f4..v3.12.0) - 2026-09-23
#### Features
- (**mcp**) let vice.watch.add take stop, load and store like checkpoint.add - ([90e5ee4](https://github.com/barryw/vice-mcp/commit/90e5ee45c27fe91ae965370f24d29afbf067175c)) - Aaron Bell
#### Bug Fixes
- (**ci**) use gh api for draft-release cleanup (WAL-44) - ([dd8ce54](https://github.com/barryw/vice-mcp/commit/dd8ce547e266ad6afb060f63ea0de56c4d9996f4)) - Forge, [@barryw](https://github.com/barryw)
- (**mcp**) dispatch directly when the machine stops before a queued trap runs - ([755a7f6](https://github.com/barryw/vice-mcp/commit/755a7f696d6d7e56f5804368466caa39106bff40)) - Aaron Bell, Claude Fable 5.1
- (**mcp**) latch joystick input from the MCP tools immediately - ([bca55c4](https://github.com/barryw/vice-mcp/commit/bca55c461abe7fb3c1fc0c45b3ec89d872569a68)) - Aaron Bell, Claude Fable 5.1
- (**mcp**) make vice.run_until resume a machine that is in UI pause - ([6483786](https://github.com/barryw/vice-mcp/commit/6483786f4096e8a3dd49975ad8baaca290dc9564)) - Aaron Bell
- (**mcp**) report "running" from vice.ping until something stops the CPU - ([082e596](https://github.com/barryw/vice-mcp/commit/082e596e9c055950a9941748160fe9304f7af5b8)) - Aaron Bell
- (**mcp**) pause on a stopping watchpoint instead of opening the monitor - ([24f303f](https://github.com/barryw/vice-mcp/commit/24f303f9c1ddc4f8abb71d50190e295e75601f02)) - Aaron Bell
- (**mcp**) stop the CPU where a checkpoint, step or pause says it stops - ([fff8e94](https://github.com/barryw/vice-mcp/commit/fff8e94e4580581bde1aa9a1249ebb916a733d56)) - Aaron Bell
- (**mcp**) guard the CPU trap queue against the HTTP thread - ([9753bc5](https://github.com/barryw/vice-mcp/commit/9753bc58abf62f0ab672efbbaa44b56352cbb707)) - Marcel Rockenschuh, Claude Fable 5
- (**mcp**) correct joystick port off-by-one in input tools - ([7fb1352](https://github.com/barryw/vice-mcp/commit/7fb1352c72959b172617f9bf38051c27e80f08b6)) - Timothy Tacker
- (**monitor**) keep checkpoints alive across a snapshot load - ([827c9cc](https://github.com/barryw/vice-mcp/commit/827c9cc8c917f39f513673be4a8b2bce1bb8b59e)) - Aaron Bell, Claude Fable 5.1
- (**tests**) include stdint.h and stddef.h so the unit suite builds - ([1a7d8fc](https://github.com/barryw/vice-mcp/commit/1a7d8fc5dbe2373b01434ddab078994d7a306d7c)) - Aaron Bell
#### Documentation
- add vice.joystick.tap to README.md - ([05ead64](https://github.com/barryw/vice-mcp/commit/05ead641f87246cffed8fe56489b9d1b4edc851e)) - TWT

- - -

## [v3.11.0](https://github.com/barryw/vice-mcp/compare/91b379aaed8353b3c5310f625ca7c69e60fa299c..v3.11.0) - 2026-07-01
#### Branding
- (**WAL-40**) WHI endorsement + suite cross-link block (#3) - ([367c6ea](https://github.com/barryw/vice-mcp/commit/367c6ea11afb3bbbebc208e5a770304571a4d2a3)) - Barry Walker, Forge, [@barryw](https://github.com/barryw)
#### Features
- (**ci**) adopt cog-based versioning and published Releases (WAL-44) (#1) - ([74e3661](https://github.com/barryw/vice-mcp/commit/74e3661ee7af19c570ab68e0170514838efda0f2)) - Barry Walker, Forge, [@barryw](https://github.com/barryw)
#### Bug Fixes
- (**ci**) push bump commit+tag via HEAD:main --tags (WAL-44) - ([96de04e](https://github.com/barryw/vice-mcp/commit/96de04e037906e0cd062e1373197079392776adb)) - Forge, Claude Opus 4.8
- (**ci**) gitignore minted .ci-token so cog bump sees a clean tree (WAL-44) - ([c37a158](https://github.com/barryw/vice-mcp/commit/c37a158c6407e02f06b0f77f865829e1151eb34d)) - Forge, Claude Opus 4.8
#### CI/CD
- (**macos**) mint GitHub App token for release upload, drop shared PAT (WAL-74) - ([ee00066](https://github.com/barryw/vice-mcp/commit/ee00066c959f277518ea9f46f88029b4508426c0)) - Keel CI, Claude Opus 4.8
- mint GitHub App token for release steps, drop shared PAT (WAL-72) - ([91b379a](https://github.com/barryw/vice-mcp/commit/91b379aaed8353b3c5310f625ca7c69e60fa299c)) - Keel CI, Claude Opus 4.8

- - -

Changelog generated by [cocogitto](https://github.com/cocogitto/cocogitto).