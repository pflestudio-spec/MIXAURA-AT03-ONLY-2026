# GitHub Copilot instructions — MIX AURA AT 03

- Preserve the existing JUCE 8 / CMake VST3 project; do not generate a parallel plugin or remove existing DSP/licensing modules to make a build pass.
- When CI fails, read `AUTO_FIX_SUGGESTIONS.md`, then inspect the first/root error in the raw logs before proposing a patch.
- For DSP changes, add or update offline/audio-quality/realtime regression tests. Do not weaken click, continuity, pitch-error, latency or timeout thresholds without measured justification.
- `processBlock()` and every function it calls must remain real-time safe: no dynamic allocation, locks, blocking waits, filesystem/network access or license HTTP calls.
- License activation uses Faaze's documented signed-lease API. Keep the public signing key, product License Code, and store slug aligned with the product dashboard. Never embed or commit an App Key, signing seed, private key, administrative credential, access token or buyer license key.
- Presets are broad tuning starting points, not voice clones. Do not claim the plugin reproduces any artist's voice. Keep formants preserved unless the user intentionally changes the formant controls.
- Do not automatically commit or push generated fixes. Present the patch and test evidence for review.
