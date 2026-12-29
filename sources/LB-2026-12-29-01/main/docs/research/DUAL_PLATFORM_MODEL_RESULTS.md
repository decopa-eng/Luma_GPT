# Dual-platform reference model results

Input commit e3919c19410512bd36c46628a38f047f77ffa17a. Executed in isolated JavaScript V8 in this research session; exact model [source](../../tests/reference/dual_platform_models.js). Not ESP-DSP, not C/C++ target implementation, not timing benchmark. Tolerances predefined in code (normalized complex abs≤0.0015; selected band raw power abs≤0.001). Hann window then Q15 quantization; stage scaling 1/2, wide intermediates, saturating rounded operations. Test includes silence, DC, impulse, Nyquist, tones, small signal, multi-tone, synthetic noise and alternating near full-scale at N=256/512. Float DFT of same windowed inputs is oracle; selected bins 1..39 only for aggregate power. No true music/noise corpus, no complete PSD or AGC/perceptual validation. No algorithm/backend certification. 

```json
{
  "cases": 18,
  "binChecks": 3474,
  "maxError": 0.00003821597622381292,
  "maxBandPowerError": 0.000007324442267482578,
  "fftIntermediateSaturationCount": 0,
  "signedCases": 1792,
  "partitionEntries": 7,
  "cpuScenarios": 6,
  "wireCases": 16,
  "affinityCases": 8,
  "slotBytes": 1835008,
  "artifactTarget": 1559756
}
```

Partition, affinity, timing and CPU checks are static formulas/policy models, not SDK generator/boot/task execution. No actual HIL, firmware compile or flash. Reproduce with Node; compare numerical tolerances rather than exact float bit representations across engines.
