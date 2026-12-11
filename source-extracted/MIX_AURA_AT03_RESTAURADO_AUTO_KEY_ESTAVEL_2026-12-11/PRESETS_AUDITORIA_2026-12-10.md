# Auditoria e revisão dos presets — 10/12/2026

## Resultado
- Catálogo encontrado no código: **18 presets** (não 32).
- Todos os 18 são exibidos diretamente a partir de `VocalPresets.h` no seletor da interface.
- `PluginEditor.cpp::loadPreset()` aplica Speed, Note Transition, Tolerance Cents/Time, Correction Amount, Humanize, Vibrato On/Depth, Flex-Tune, Mix e Formant Mode/Shift.
- A tonalidade/escala não é alterada ao selecionar um preset; isso é intencional para não impor uma tonalidade errada à música.
- Os 18 presets foram renderizados individualmente com o mesmo trecho de voz de referência (8 segundos, 44,1 kHz, estéreo). Todos produziram diferença mensurável em relação ao sinal original e nenhum apresentou clipping no trecho testado.
- Os testes de nomes únicos, faixas válidas, coerência das categorias Pesado/Leve/Médio e parâmetros efetivos de Matuê/Teto passaram.

## Mudanças feitas
- Rótulos genéricos simplificados: Auto-Tune Equilibrado, Auto-Tune Suave, Auto-Tune Pesado, Pop — Auto-Tune Rápido, Balada — Auto-Tune Suave e Rap — Auto-Tune Rápido.
- Nomes de artistas mantidos, com rótulo curto de comportamento.
- Matuê e Teto ajustados para correção pesada real: Speed 0 ms, Transition 8 ms, Amount 100%, Humanize 0%, Flex-Tune 0%, tolerâncias zeradas. Vibrato natural é mantido parcialmente (45% e 55% respectivamente).
- `Will` continua como nome de referência genérica de funk BH; o nome isolado é ambíguo e não foi inventada uma identidade artística completa.
- Os 18 presets originais foram mantidos; nenhum preset foi removido.

## Limites da validação
O render de 8 segundos confirma que cada configuração é carregada e altera o áudio, e os testes confirmam coerência paramétrica. Isso não prova que os presets reproduzem a cadeia real de nenhum artista, nem substitui escuta humana em diferentes vozes e tonalidades. Os nomes dos artistas indicam apenas referências amplas de estilo. O VST3 completo não foi compilado nesta rodada; foi atualizado o código-fonte e compilado/testado o renderizador offline.
