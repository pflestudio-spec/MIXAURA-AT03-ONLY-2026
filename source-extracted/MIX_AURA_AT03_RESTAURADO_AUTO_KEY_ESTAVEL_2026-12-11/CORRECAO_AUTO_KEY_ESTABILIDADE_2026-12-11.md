# MIX AURA AT 03 — correção de estabilidade do Auto-Key e do rastreamento de pitch

## Causa corrigida

O detector YIN podia executar as primeiras análises antes de preencher todo o histórico de áudio. Nessas primeiras janelas, o sinal válido era misturado com posições ainda zeradas do buffer. Isso podia produzir uma estimativa inicial de frequência incorreta; como essa estimativa alimenta o período usado pelo PSOLA, o erro podia aparecer como mudança brusca de oitava, voz duplicada/afinada e distorção.

## Alterações

- O YIN agora espera o preenchimento completo da janela antes de publicar a primeira estimativa de pitch.
- O rastreador adiciona uma confirmação temporal para saltos de oitava: uma mudança de oitava precisa persistir por 8 quadros (aprox. 40 ms), a menos que exista uma alternativa de período compatível com o sinal e com a estimativa anterior.
- Foi adicionado teste de regressão para verificar o tempo de inicialização e para alternância do balanço harmônico sem alternância de oitava.
- Os testes de voz harmônica dominante verificam 110, 150, 220 e 350 Hz em 44,1, 48 e 96 kHz.

## Verificações executadas

- DSP / Offline: aprovado.
- Qualidade de áudio: aprovado.
- Segurança de tempo real: aprovado.
- Transição entre notas: aprovado.
- PSOLA pitch shift: aprovado.
- Presets: aprovado.
- Interpolação: aprovado.
- Render de voz real: concluído com Auto-Key em Ab menor, confiança 82,2%; Ab maior permanece como alternativa relativa.
- Testes do WAV renderizado: 4 aprovados, 1 ignorado (varredura de presets não foi gerada nesta validação).

## Limite da validação

A validação foi feita no DSP offline e no render WAV. O VST3 ainda precisa ser compilado em Windows e ouvido dentro do FL Studio; não afirmar que foi testado na DAW.
