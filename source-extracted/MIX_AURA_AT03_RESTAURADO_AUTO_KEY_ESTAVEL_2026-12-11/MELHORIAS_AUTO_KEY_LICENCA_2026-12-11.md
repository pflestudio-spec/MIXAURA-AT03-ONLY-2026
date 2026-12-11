# Melhorias — MIX AURA AT 03 — 11/12/2026

## Fluxo de afinação
- O Auto Key analisa o sinal vocal original com o caminho de áudio corrigido em bypass durante a escuta.
- O Auto-Key só aplica Root + Scale após pelo menos 6 segundos de evidência, confiança mínima de 62% e estimativa confiável; depois fixa essa tonalidade e retoma o autotune.
- Os padrões Speed 30 ms, Note Transition 120 ms e Humanize 20% foram restaurados aos valores anteriores. Correction Amount 100%, Mix 100%, Formant Shift 0 e Formant Mode Preserved permanecem.
- O preset Auto-Tune Equilibrado também voltou aos valores anteriores. Foi revertida a alteração que escalava a leitura do grão-fonte no PSOLA ao expandir a janela de síntese; essa alteração podia mudar o envelope/formantes da voz durante a correção.

## Licenciamento no VST3
- `LicenseManager.cpp` e `LicenseOverlay.cpp` fazem parte do alvo CMake do plugin.
- O plugin chama `https://jnsz5sed4b.zite.so/api/license.json` e envia `productId=mixaura-autotune` para solicitar, conferir, ativar e validar a licença.
- O token local é protegido com Windows DPAPI.
- O cache local permite até 24 horas de uso offline desde a última validação bem-sucedida; uma revogação remota é aplicada quando a próxima validação online ocorre.

## Validação
- OfflineTest: aprovado.
- AudioQualityTest: aprovado.
- RealtimeSafetyTest: aprovado.
- VocalPresetsTest: aprovado.
- InterpolationTest: aprovado.
- PsolaPitchShiftTest: aprovado.
- NoteTransitionTest: aprovado.
- KeyAudioFileTest: voz original e render Auto-Key identificaram Ab menor com confiabilidade (82,2% e 82,4%, respectivamente). Ab maior permanece como alternativa relativa possível.
- Render real de 114,0 s produzido em 44,1 kHz estéreo. A validação numérica não substitui a audição humana nem o teste dentro do FL Studio.

## Painel MixAura Admin
- A lista agora agrupa licenças pelo Gmail do comprador.
- O botão `Bloquear <Gmail>` fica ao lado do endereço e revoga apenas as licenças daquele Gmail no produto selecionado.
- O desbloqueio também é individual por Gmail.
- A API de licença recusa novas solicitações de um Gmail revogado até o proprietário restaurar esse Gmail.
- O painel e a API passaram no typecheck/build e foram publicados em 11/12/2026.

## Limite desta entrega
O código-fonte e os testes offline foram atualizados. Os sete conjuntos DSP passaram. O WAV de referência foi inspecionado tecnicamente, mas não houve audição direta dentro do FL Studio; por isso, este pacote não é apresentado como aprovado auditivamente. Não contém novo binário VST3 Windows.
