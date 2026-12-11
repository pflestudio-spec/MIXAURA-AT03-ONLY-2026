# MIX AURA AT 03

Real-time vocal pitch correction plugin (VST3, Windows x64) — C++17, JUCE 8, CMake. Pitch correction only: no effects. License activation is integrated with the MixAura License API and binds each buyer Gmail to one device.

## Controls
- **Correção de Voz (pré-correção)**: detecta a frequência fundamental, quantiza a nota para a escala selecionada e calcula o ajuste antes do deslocamento de pitch (PSOLA). É a etapa de correção de afinação do próprio Auto-Tune, não um segundo plugin em cascata.
- **Retune Speed** (0–400 ms): how fast notes snap to the target.
- **Humanize**: keeps natural vibrato/expression around each note.
- Default vocal correction: Speed 35 ms, Note Transition 85 ms, Correction Amount 100%, Humanize 10%, with vibrato and formants preserved. Auto Key applies a reliable key automatically and returns to autotune. The dedicated heavy presets remain faster by design.
- **Flex-Tune**: the further a note is from the target, the less it is corrected (lets intentional bends through).
- **A4 Reference** (420–460 Hz): tuning reference (e.g. 432 / 440 / 442).
- **Key / Scale**: define allowed notes. **Auto Key**: listens to the unprocessed vocal, then automatically applies the first reliable key/scale result and returns to autotune.
- **Allowed notes keyboard**: click keys to enable/disable notes (switches scale to Custom).
- **Bypass**: latency-aligned A/B against the original voice (also exposed as the host bypass). Before license activation, output is also a latency-aligned dry bypass.
- IN/OUT meters, central meter showing sung note, corrected note, cents and Hz.

## DSP
`Source/PitchDetection` (YIN) → `Source/PitchCorrection` (scale quantizer, corrector, TD-PSOLA shifter that preserves timbre) → `Source/DSP/TuneEngine`.
Latency ≈ 41 ms (sample-rate independent in time), reported exactly in samples to the host. Offline DSP, audio-quality and real-time safety tests: `tests/OfflineTest.cpp`, `tests/AudioQualityTest.cpp` and `tests/RealtimeSafetyTest.cpp`.

## Build (Windows 10/11)
Requires Visual Studio 2022 (Desktop C++), CMake ≥ 3.22, Git, vcpkg, OpenSSL and internet access during CMake configure to fetch JUCE. The Windows workflow installs OpenSSL with vcpkg. For a local x64 configure, install `openssl:x64-windows-static` and pass the vcpkg toolchain:
```
vcpkg install openssl:x64-windows-static
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release
ctest --test-dir build -C Release
```
Output: `build/AutoTune007_artefacts/Release/VST3/MIX AURA AT 03.vst3` and `.../Standalone/MIX AURA AT 03.exe` (test app). CI also runs pluginval and builds `MIX-AURA-AT-03-Win64.zip`.

## Install in FL Studio
Copy the `.vst3` to `C:\Program Files\Common Files\VST3\`, then Options → Manage plugins → Find plugins. Insert on the vocal track's mixer slot.

## GitHub Actions
Push this folder as a repo root; `.github/workflows/build-windows.yml` builds x64 VST3 + Standalone, runs DSP/audio-click/dropout/realtime/preset/remote-license-security tests with timeouts, validates with pluginval, uploads diagnostic suggestions on failure and stores the Windows ZIP artifact. On `v*` tags, it publishes a GitHub Release. See `PRESETS_VOCAIS.md` for the 18 factory presets.

## Updating
Edit sources, bump `VERSION` in CMakeLists.txt, rebuild, run tests, replace the `.vst3` (FL Studio closed).

## Versao 2.0 - Atualizacao profissional
- Correcao natural: sem cortes entre silabas (correcao mantida em pausas curtas, retorno suave), filtro mediano contra erros de oitava, detector YIN com fallback para voz soprosa e gate em -60 dB.
- Controles: Key, Scale, Auto Key, Speed, Note Transition, Correction Amount, Humanize, Formant, Vibrato, Flex-Tune, Range, Reference Tuning, Input Gain, Output Gain, Bypass, Monitor (Corrigido / Original / Delta) e Scale Notes.
- 12 tonalidades (C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B) e 15 escalas: Chromatic, Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonicas, Blues, Whole Tone e Custom.
- Auto Key com indice de confianca, tom alternativo e aviso de sinal com acompanhamento/acordes.
- Nova interface: medidor de afinacao, grafico de pitch original x corrigido, teclado de notas, medidores IN/OUT.

## Licenciamento MixAura
O plugin inclui `LicenseManager` e `LicenseOverlay`, chama `https://jnsz5sed4b.zite.so/api/license.json` e envia explicitamente `productId=mixaura-autotune` nas operações de solicitação, validação e ativação. O código de ativação e o Gmail são vinculados a um dispositivo; no Windows, o token local é protegido pelo DPAPI. A validação online ocorre fora da thread de áudio. O painel MixAura Admin pode revogar as licenças de um Gmail específico; a revogação é aplicada na próxima validação online. A licença em cache permite até 24 horas de tolerância temporária sem conexão.

## Revisao (08/12/2026)
- YIN: limiar de fallback subiu de 0.35 para 0.45, o detector segura melhor vozes reais soprosas ou com ruido (mais quadros detectados em gravacoes de celular).
- Testes offline (37 checks) e de qualidade de audio compilados com g++ e aprovados.
- O VST3 para Windows precisa ser compilado no Visual Studio 2022 ou pelo GitHub Actions (.github/workflows/build-windows.yml).

## Auditoria de audio em tempo real (08/12/2026)
- `setSettings()` nao faz alocacao tardia: a tabela de escalas agora e `constexpr`.
- O callback lê somente `std::atomic<bool>` atualizado pelo cliente HTTPS fora da thread de áudio; nenhuma operação de rede ou disco ocorre no callback.
- Sem licença, o plugin usa caminho seco com o mesmo atraso fixo reportado ao host; transicoes de licença reinicializam o estado PSOLA para evitar graos antigos.
- Teste novo `AutoTune007RealtimeTests`: zero `new/new[]` no processamento apos `prepareToPlay`, blocos variaveis de 1 a 2048 amostras e medicao de latencia por impulso.
- Ver detalhes, ressalvas de formantes, SIMD, prioridade da DAW e resultados em `AUDITORIA_AUDIO_TEMPO_REAL.md`.

## Presets vocais por referência
O projeto inclui 18 presets de afinação. Os nomes Matuê, Teto, Will, MC PH, MC Livinho, Veigh, WIU, KayBlack, L7nnon, MC Cabelinho, Orochi e Sidoka são referências de abordagens gerais de trap, funk, rap melódico e R&B — não imitações de voz. Consulte `PRESETS_VOCAIS.md`.


## Refinamento DSP (10/12/2026)
- `CircularBuffer::readInterpolated()` agora usa interpolação cúbica Catmull-Rom de quatro pontos nos grãos PSOLA, em vez de interpolação linear.
- Adicionado `AutoTune007InterpolationTests` ao CMake para verificar precisão fracionária e wrap do buffer.
- Ver relatório `REFINAMENTO_E_VALIDACAO_2026-12-10.md` para resultados dos testes e limites da validação com áudio real.
