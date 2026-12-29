# ADR 0030 — Group-run effect rendering

Status: candidate / partial HOST_EXECUTION EV-HOST-072. Parent 45ac6f1536ad1168853f0709eff4b200b5650f26. No effect ID, algorithm version, schema, product scope, gate, or target capacity change.

## Decision

StripMapping exposes synchronous bounded for_each_run(offset,length,logical_index). Physical-local offset increases in exact group-sized runs except the final partial run; length is always positive and at most the remaining admitted count. The same private fold applies reverse then mirror for both scalar logical_at and run traversal. Group-one fast path avoids an inner fill branch where the compiler can specialize the callback. The sink is noexcept, synchronous, non-reentrant, and must not mutate the mapping. No retained reference, new allocation, resident field, extra pixel buffer or task.

PreparedBasicEffect's actual Gradient and Noise renderer evaluates the existing exact palette/noise formula once per physical group and emits its result to every physical pixel in order. It keeps full physical count, exact per-pixel output and independently prepared second segment, black gaps, invalid-size no-write behavior and elapsed-time semantics. Solid and Pulse paths unchanged. No change to color quantization, final power admission, OFF, capture or TX ownership. No authorization or native frame eligibility implied.

## Evidence and tradeoffs

Five pinned original domain/effects headers and four direct original test files recovered and verified by Git blob SHA. Both GCC14.2/Clang17 strict C++20 ASan/UBSan final five positives each, new six exact runtime mutants each. 5,010,740 pixel comparisons and 39,616 run checks per compiler; previous scalar code and new code match hash 1591a768ec5085c8. Actual ScenePresetCodec/PresetCatalog path feeds independent two-segment prepared scene. Widened mapping oracle and existing independent color/noise regression oracles. Maximum uint32 mapping tested in two runs and uint64 elapsed included. No root/native or optical evidence.

300-pixel host -Os microbenchmark, 4000 frames per sample, five alternating pairs, checksum sink, old/new hashes identical. Group8 GCC gradient 6258->2485 ns/frame, noise9247->2529; Clang gradient4920->753, noise5922->647. Initial GCC group1 noise ~3% regression prompted specialized one-pixel path; final GCC group1 changes within measurement noise (7356->7341 gradient,9285->9144 noise). Host results not target timing, FPS or WLED superiority. Mapping20 B and PreparedBasicEffect224 B unchanged, GCC benchmark frame576 B unchanged; new individual outlined callbacks up to96 B, full-chain stack and isolated production code size not measured. Branch/specialization code-size tradeoff requires target map check. Full original mutant suites, transitive RuntimeRoot/control/effect/consent, native firmware build and HIL remain open. Revert candidate to scalar traversal if target measurements/compatibility fail; never change outputs or gates to achieve speed.
