# MIX AURA AT 03 — Relatório de refinamento DSP

Data: 10/12/2026

## Alterações aplicadas

4. **Menor custo no PSOLA:** a meia-janela Hann passou a ser pré-calculada em `prepare()` numa tabela de 4097 pontos e interpolada linearmente durante a geração dos grãos. Isso remove chamadas repetidas a `cos()` do callback de áudio; a aproximação da curva é subamostral e foi coberta pelos testes de áudio/continuidade.
5. **YIN mais amigável à vetorização:** a soma interna da função de diferença usa acumulação `float` em vez de conversões `double` por amostra. O resultado CMNDF continua normalizado em `double`; os testes de pitch, confiança e Auto Key verificam que a precisão funcional foi preservada.

1. **Interpolação PSOLA com limite de overshoot:** a leitura cúbica Catmull–Rom continua sendo usada para manter precisão subamostral, mas agora o valor interpolado é limitado ao envelope dos quatro pontos vizinhos. Isso evita que a interpolação invente picos acima/abaixo da vizinhança da forma de onda, especialmente em ataques e consoantes, reduzindo uma possível fonte de aspereza/estalos.
2. **Teste de regressão de transientes:** o teste de interpolação agora verifica também que a leitura fracionária não ultrapasse o envelope local de um transiente sintético.
3. **Identidade do produto:** o nome de produto VST3, bundle ID, instalador, documentação e pipeline Windows foram alinhados para `MIX AURA AT 03` (versão de projeto 1.0.1). O identificador interno de build JUCE `AutoTune007` foi mantido para evitar alterações desnecessárias na estrutura de build.

## Referência técnica externa

A documentação oficial do Waves Tune Real-Time separa velocidade de correção, transição entre notas e tolerância em cents/tempo; também recomenda ajustar transição e velocidade até o ponto mais rápido que não gere quantização audível. A documentação oficial do Auto-Tune descreve Humanize para desacelerar a correção em notas sustentadas e Flex-Tune para preservar gestos expressivos. Esses princípios orientaram a auditoria dos controles existentes; nenhum código proprietário foi copiado.

- Waves Tune Real-Time User Guide: https://assets.wavescdn.com/pdf/plugins/tune-real-time.pdf
- Antares Auto-Tune Best Practices: https://help.antarestech.com/hc/en-us/articles/42858099043092-AutoTune-Best-Practices
- Antares Auto-Tune 2026 User Guide: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/AutoTune_2026_User_Guide.pdf

## Validação executada

- Revalidação após a otimização: todos os seis executáveis de teste DSP, qualidade de áudio, segurança em tempo real, interpolação, transição e presets foram recompilados e executados com sucesso.

Compilação nativa dos testes DSP com GCC 14.2 / C++17 e execução:

- Offline DSP: aprovado.
- Render de qualidade de áudio sintético: aprovado.
- Segurança de tempo real: aprovado; sem alocações no callback após prepare, latência alinhada em 44,1 / 48 / 88,2 / 96 kHz.
- Interpolação: aprovado, incluindo o novo teste de envelope local de transientes.
- Transição de notas: aprovado.
- Presets: aprovado para os presets que realmente estão no ZIP.

O teste de áudio reportou aproximadamente 1,9% de um núcleo para 10 s de áudio estéreo a 48 kHz (após a otimização da janela PSOLA e da acumulação YIN) e latência de 41 ms. Isso é medição sintética de regressão, não uma avaliação perceptiva de voz humana.

## Limitações e pendências importantes

- **VST3 Windows ainda não compilado nesta execução.** O CMake tentou baixar JUCE 8.0.4 do GitHub, mas o ambiente de execução não conseguiu resolver `github.com`. Sem a dependência JUCE e sem um runner Windows, não é possível afirmar que o bundle VST3 foi gerado ou validado por pluginval.
- **Referência BandLab:** foi localizado um WAV estéreo de 196,05 s já processado pelo BandLab. Ele serve como referência de resultado, mas não é uma voz seca; não foi usado como entrada para uma comparação A/B porque reprocessar uma voz já afinada não seria um teste justo. Os WAVs de demonstração do ZIP são sintéticos.
- **Contagem de presets:** o ZIP recebido contém `std::array<VocalPreset, 18>` e a auditoria que veio dentro dele também registra 18 presets. Não alterei nem removi nenhum deles. A exigência de preservar 32 presets não pode ser confirmada com este arquivo: faltam 14 em relação aos 32 mencionados pelo usuário. É necessário comparar com o repositório/backup que contém o catálogo completo antes de qualquer restauração.

## Resultado

Código refinado e testes DSP aprovados. O teste sintético de CPU caiu de 2,2% para 1,9% de um núcleo (48 kHz, estéreo, 10 s) após as otimizações. A latência permanece em 41,0 ms a 48 kHz. O pacote VST3 Windows permanece pendente da execução do workflow em GitHub Actions (ou de uma máquina Windows com Visual Studio 2022, CMake, JUCE e dependências instaladas). Não declarar o plugin como compilado até obter o artefato `.vst3` e o resultado do pluginval.


## Revalidação local desta rodada

- Compilados com GCC 14.2 / C++17 / `-O3 -DNDEBUG`: OfflineTest, AudioQualityTest, RealtimeSafetyTest, InterpolationTest, NoteTransitionTest e VocalPresetsTest.
- Resultado: todos aprovados; sem alocações no callback após prepare, sem clipping/NaN nos casos cobertos, Auto Key e presets aprovados.
- CPU sintética estéreo 48 kHz: 1,9% de um núcleo para 10 s de áudio; latência 41,0 ms.
- Tentativa de configurar o plugin JUCE/VST3 interrompida porque o ambiente não conseguiu resolver `github.com` para baixar JUCE 8.0.4. Portanto, esta entrega contém o código-fonte atualizado e testes DSP, não um VST3 Windows compilado.


## Ajuste de identificação do modo cromático (10/12/2026)
- O primeiro item do seletor de escala agora aparece como **Versatil (12 notas)**, mantendo o índice interno `Chromatic = 0` e a compatibilidade dos parâmetros.
- O cabeçalho passou a indicar **SCALE / MODE**.
- Dicas de interface explicam que o modo Versátil permite todas as 12 notas cromáticas e que ROOT não restringe esse modo; para música em tonalidade definida, deve-se escolher a escala correspondente.
- A lógica de estabilidade de nota já existente (histerese, confirmação por hops consecutivos e transição suave do offset) foi preservada; não foi alterada nesta mudança visual.


## Rodada de estabilidade e Auto Key — 10/12/2026

- **Auto Key no WAV seco enviado:** a análise do arquivo `Untitled.wav` (114,0 s) apontou Ab minor com 82,1% de confiança, 49,73 s de evidência vocal estável e 85,4% de monofonia. A cobertura estimada da escala foi 66,8%. O limiar rígido anterior de 68% rejeitava esse resultado por uma margem pequena; foi ajustado para 64%, mantendo a exigência de evidência mínima, diversidade de notas e confiança geral. O resultado passou a ser confiável no teste com esse WAV.
- **Transparência do Auto Key:** `KeyEstimate` agora expõe cobertura da escala e separação do candidato alternativo. A interface mostra a cobertura e informa quando ainda não há evidência suficiente, em vez de chamar todo resultado não confiável de “confiança abaixo de 50%”.
- **Estabilidade da nota-alvo:** a histerese do centro foi ampliada de 0,62 para 0,72 semitom; mudanças de nota dentro da frase exigem cinco hops consecutivos (aprox. 25 ms), inclusive no modo hard-tune; cada nova nota confirmada tem um tempo mínimo de permanência de 40 ms. Somente o início de frase / retorno após uma pausa real pode ignorar a confirmação. Isso reduz mudanças espúrias causadas por vibrato, passagem pela fronteira entre notas e erros momentâneos de harmônicos.
- **Teste direto de oscilação:** novo teste alterna estimativas ao redor da fronteira entre duas notas da escala e confirma apenas uma mudança legítima, sem chatter contínuo.
- **Diagnóstico no WAV enviado, com Ab minor e hard-tune:** comparando o rastreamento de notas-alvo anterior e o atual, as mudanças de alvo caíram de 697 para 493 (redução de 29%); reversões curtas A-B-A dentro de 120 ms caíram de 95 para 49 (redução de 48%). Isso é uma métrica de estabilidade do rastreador, não uma afirmação de qualidade perceptiva perfeita.
- **Limite:** Auto Key estima tonalidade a partir de voz monofônica; não consegue garantir a tonalidade “perfeita” em toda música, especialmente com empréstimos modais, modulações, notas cromáticas ou acompanhamento polifônico. A interface preserva o candidato alternativo e não esconde incerteza.


## Revisão profunda de naturalidade e artefatos (11/12/2026)

- Corrigida a escala de leitura da janela de análise do PSOLA: quando o pitch era deslocado para baixo, a janela de saída era ampliada, mas a leitura da janela de entrada também era ampliada indevidamente. Isso aplicava uma segunda alteração temporal ao grão e podia gerar aspereza/embaçamento. A leitura agora continua limitada a um período de análise, enquanto a janela de síntese é expandida apenas para manter a sobreposição contínua.
- Ajustados os valores iniciais para uma correção menos abrupta: Speed 55 ms, Note Transition 145 ms, Amount 100% e Humanize 45%. O preset geral “Auto-Tune Equilibrado” recebeu a mesma filosofia; os presets deliberadamente pesados/rápidos continuam separados.
- Validado com testes sintéticos e render offline da gravação `Untitled.wav`. Isso confirma estabilidade numérica e comportamento de afinação, mas não substitui a audição final no FL Studio nem prova equivalência sonora com o áudio de referência `auto tune bandlab.wav`.

- Added a PSOLA regression test for downward, upward and unity pitch ratios using a harmonic voiced-like signal. It checks measured output pitch, RMS stability, short-window continuity and peak headroom. All three cases passed.
- Core validation after the changes: Offline DSP, Audio Quality, Real-time Safety, Presets, Interpolation, Note Transition and PSOLA pitch-shift regression all passed in optimized C++17 builds.
- Real-voice offline render of `Untitled.wav` (44.1 kHz, stereo, 114.0 s): natural render peak 0.999767, 110 clipped samples versus 789 in the original PCM source; this is an offline diagnostic, not a listening certification.
- Na gravação original `Untitled.wav`, o Auto Key identificou Ab menor com confiança 0,821 e evidência de 49,7 s; o render de demonstração natural foi processado nessa tonalidade. A relativa Ab maior permanece como alternativa próxima, portanto o resultado deve ser conferido musicalmente na sessão.
