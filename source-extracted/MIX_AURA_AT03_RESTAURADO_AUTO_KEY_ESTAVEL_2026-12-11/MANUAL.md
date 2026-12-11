# MIX AURA AUTO TUNE - Manual, arquitetura e limitacoes (v3)

## Instalacao (Windows)
1. Instale Visual Studio 2022 (workload "Desktop development with C++"), CMake e Git.
2. Execute `COMPILAR_E_INSTALAR.bat` como Administrador. Na 1a vez o JUCE 8.0.4 e baixado automaticamente.
3. FL Studio: Options > Manage plugins > Find installed plugins. Abra "MIX AURA AT 03" em um insert da voz.
   Alternativa: GitHub Actions (`.github/workflows/build-windows.yml`) compila, roda testes DSP/real-time/presets/licença com timeout contra stalls, valida com pluginval, gera sugestões de correção em `AUTO_FIX_SUGGESTIONS.md` e publica artifact ZIP.

## Controles
| Controle | Funcao |
|---|---|
| Correção de Voz ON/OFF | Pré-correção: detecta a nota cantada, quantiza para uma nota permitida na escala e calcula o ajuste antes da etapa de deslocamento de pitch (PSOLA). Deixe ON para corrigir notas fora da escala; OFF deixa a voz sem correção de afinação. Ganhos, formant e mix continuam ativos. |
| Correction Amount | 0-100 % da correcao aplicada |
| Speed | Tempo de correcao (0 ms = hard tune) |
| Note Transition | Glide entre notas consecutivas |
| Tolerance Cents | Notas mais proximas do alvo que este valor nao sao corrigidas |
| Tolerance Time | Notas mais curtas que este tempo passam sem correcao (passagens rapidas, ornamentos) |
| Vibrato ON/OFF + Depth | OFF achata o vibrato; ON mantem (100 %) ou escala (0-200 %) o vibrato natural |
| Humanize | Notas longas sao corrigidas mais devagar (mais natural) |
| Flex-Tune | Desvios grandes e intencionais passam; pequenos erros sao corrigidos |
| Formant (Preserved / Follows Pitch) + Formant Shift | Preserva o timbre (padrao) ou deixa os formantes seguirem a afinacao; shift de -6 a +6 semitons |
| Mix | Dry/Wet com fase alinhada |
| Input / Output Gain | -24 a +24 dB |
| Vocal Range | Bass, Baritone, Tenor, Alto, Mezzo Soprano, Soprano, Generic - limita a busca do detector (menos erros de oitava, menos CPU) |
| Reference (A4) | 420-460 Hz |
| Root + Scale | 12 tonicas (C ... B, com enarmonicos) e 15 escalas (Maior, Menor natural, Cromatica, Custom, modos, pentatonicas, blues ...) |
| Teclado | C1-B6. Roxo = nota da escala; branco = nota cantada; roxo claro com anel = nota corrigida; clique liga/desliga a nota em todas as oitavas |
| MIDI NOTES | Notas MIDI tocadas (no FL: roteie um canal MIDI para o plugin) viram as notas-alvo |
| Reset Scale | Volta para escala Maior na tonica atual |
| Monitor | Corrigido / Original / Delta (ouvir so a correcao) |
| Presets | 18 presets: gerais + referências de estilo para Matuê, Teto, Will, MC PH, MC Livinho, Veigh, WIU, KayBlack, L7nnon, MC Cabelinho, Orochi e Sidoka. Catálogo e parâmetros: `PRESETS_VOCAIS.md`. |
| Auto Key | Analisa a voz original (sem ouvir o sinal corrigido), calcula a tonalidade a partir de várias notas e, ao atingir confiança mínima, aplica Root+Scale automaticamente e retoma o autotune. Não tenta alterar o timbre nem os formantes da voz. |

## Arquitetura de processamento
- Deteccao F0: YIN proprio (diferenca cumulativa normalizada + interpolacao parabolica), sinal decimado para ~22 kHz, hop de 5 ms,
  limiar 0.2 com fallback para voz soprosa, gate em -60 dB, busca limitada pela extensao vocal, mediana de 3 pontos contra saltos de oitava.
- Centro da nota separado do vibrato (media lenta de 100 ms com re-ancoragem rapida em mudancas reais de nota).
- Alvo com histerese; correcao = deslocamento ate o alvo + (1 - vibrato) x desvio; suavizacao por Speed/Note Transition/Humanize.
- Continuidade: quando o detector não encontra F0, o PSOLA cruza em 5 ms para o sinal seco com a mesma latência, preservando consoantes e respirações; o retorno ao sinal corrigido também é gradual.
- Pitch shift: TD-PSOLA proprio, sincronizado ao periodo, graos Hann de 2 periodos -> formantes preservados por construcao.
- Sem alocacao de memoria dinamica ou mutexes no caminho DSP do callback; YIN/PSOLA/ring buffers sao dimensionados em `prepareToPlay`. A tabela de escalas usa dados `constexpr` (sem inicializacao/alocacao tardia). A verificacao da licença no callback lê apenas `std::atomic<bool>`; o SDK servidor Mix Aura é consultado fora da thread de audio.
- O callback aceita blocos variaveis (1 a 2048 amostras nos testes novos); nao redimensiona buffers conforme `numSamples`. A prioridade de audio pertence ao host/DAW e o plugin nao altera a prioridade da thread do FL Studio.
- SIMD explicito nao esta ativado: o detector YIN tem estado recursivo por amostra e PSOLA usa overlap-add com dependencias temporais; o caminho escalar evita reordenacao que poderia alterar pitch/timbre. O teste de CPU atual mede cerca de 3,0–3,2% de um nucleo em stereo/48 kHz neste ambiente.
- Formantes: o TD-PSOLA mantém o envelope espectral dos graos; o modo `Follows Pitch` desloca o fator de formante. Nao ha atualmente um filtro LPC/formant-tracking separado, portanto isso nao deve ser anunciado como filtro formantico dedicado.

## Testes realizados (offline, ver tests/)
- `OfflineTest` e `AudioQualityTest`: frases masculina (C3-A3) e feminina (Eb4-Bb5) com notas levemente e muito desafinadas,
  corridas rapidas de 120 ms, respiracao, silencio, notas sustentadas com vibrato; graves (E2) e agudos (A5); as 12 notas;
  44.1/48/96 kHz; buffers de 64/512/2048, mais teste de alocacao em blocos variaveis 1/17/32/64/127/256/512/1024/2048; tolerancias, vibrato, mix, MIDI, formant, CPU e Auto Key.
- Resultado: todos passam. Erro de afinacao tipico < 15 cents ja na nota de 120 ms; sem quedas de nivel nem saltos de amostra
  maiores que os do sinal de entrada; CPU ~3,0–3,2 % de um nucleo (medicoes recentes, estereo, 48 kHz).
- `test_audio/*.wav`: antes/depois para ouvir.

## Limitacoes conhecidas (honestas)
- As vozes de teste sao sinteticas. Nao foi possivel testar com gravacoes reais nem dentro do FL Studio neste ambiente.
- O VST3 para Windows nao foi compilado aqui (ambiente Linux sem MSVC/SDK do Windows). Use o .bat ou o GitHub Actions.
- Latencia fixa de ~41 ms (amostrada pela formula de lookahead/grain e reportada em amostras ao host; o FL compensa na reproducao, mas e perceptivel ao cantar ao vivo).
- Auto Key funciona melhor com voz isolada/melodia. Em mix completo (acordes, varias vozes) a precisao cai e o plugin avisa.
- "Follows Pitch" limita o fator de formante a +-6,4 semitons; acima disso o efeito satura.
- Mix < 100 % mistura duas afinacoes diferentes (efeito de dobra/chorus) - comportamento esperado.
- Presets de fabrica apenas (sem salvar presets do usuario ainda; o estado e salvo no projeto do FL normalmente).


## Presets por referência de estilo
Consulte `PRESETS_VOCAIS.md` para a lista completa, faixas de Speed/Transition e os parâmetros de Humanize, Flex-Tune e Vibrato. Os nomes de artistas indicam referências amplas de gênero e tratamento de afinação; não são emulações de voz ou presets oficiais dos artistas. A tonalidade e a escala devem ser ajustadas para cada música.
