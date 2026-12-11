#pragma once

#include <array>

namespace mixaura
{
/**
    Factory starting points for vocal pitch correction.

    Artist names are reference labels for broad production approaches only. These
    settings do not model, synthesize, or attempt to reproduce any artist's voice.
    Keep the singer's own timbre and performance; choose the song's key/scale separately.
*/
struct VocalPreset
{
    const char* name;
    const char* styleDescription;
    float speedMs;
    float transitionMs;
    float toleranceCents;
    float toleranceMs;
    float amount;
    float humanize;
    bool vibratoEnabled;
    float vibratoDepth;
    float flexTune;
    float mix;
    float formantShiftSemitones;
    int formantMode; // 0 = Preserved, 1 = Follows Pitch
};

inline constexpr std::array<VocalPreset, 18> vocalPresets {{
    // General-purpose presets
    { "Auto-Tune Equilibrado", "Correção firme e equilibrada para voz principal", 20.0f, 120.0f, 0.0f, 0.0f, 1.00f, 0.20f, true, 1.00f, 0.00f, 1.0f, 0.0f, 0 },
    { "Auto-Tune Suave", "Correção discreta, preservando deslizes e vibrato", 60.0f, 160.0f, 10.0f, 40.0f, 0.80f, 0.50f, true, 1.00f, 0.30f, 1.0f, 0.0f, 0 },
    { "Pop — Auto-Tune Rápido", "Afinação rápida e estável para refrões pop", 12.0f, 60.0f, 0.0f, 0.0f, 1.00f, 0.10f, true, 0.60f, 0.00f, 1.0f, 0.0f, 0 },
    { "Balada — Auto-Tune Suave", "Transições longas e vibrato natural para notas sustentadas", 45.0f, 200.0f, 8.0f, 60.0f, 0.90f, 0.60f, true, 1.00f, 0.20f, 1.0f, 0.0f, 0 },
    { "Rap — Auto-Tune Rápido", "Correção precisa sem eliminar o fraseado", 5.0f, 30.0f, 0.0f, 0.0f, 1.00f, 0.00f, true, 0.40f, 0.00f, 1.0f, 0.0f, 0 },
    { "Auto-Tune Pesado", "Efeito de afinação forte, rápida e estável", 0.0f, 0.0f, 0.0f, 0.0f, 1.00f, 0.00f, false, 0.00f, 0.00f, 1.0f, 0.0f, 0 },

    // Artist references: generalized starting points, not voice replicas.
    { "Matuê — Auto-Tune Pesado", "Trap melódico: correção máxima, ataque imediato e vibrato parcialmente preservado", 0.0f, 8.0f, 0.0f, 0.0f, 1.00f, 0.00f, true, 0.45f, 0.00f, 1.0f, 0.0f, 0 },
    { "Teto — Auto-Tune Pesado", "Trap melódico: correção máxima, ataque imediato e vibrato controlado", 0.0f, 8.0f, 0.0f, 0.0f, 1.00f, 0.00f, true, 0.55f, 0.00f, 1.0f, 0.0f, 0 },
    { "Will — Auto-Tune Médio", "Referência genérica de funk BH: correção média e fraseado flexível", 32.0f, 110.0f, 7.0f, 25.0f, 0.88f, 0.32f, true, 0.90f, 0.28f, 1.0f, 0.0f, 0 },
    { "MC PH — Auto-Tune Pesado", "Funk-trap: correção forte e transição curta", 8.0f, 42.0f, 0.0f, 0.0f, 0.98f, 0.06f, true, 0.50f, 0.05f, 1.0f, 0.0f, 0 },
    { "MC Livinho — Auto-Tune Suave", "Funk melody/R&B: correção suave, vibrato e glide preservados", 52.0f, 180.0f, 9.0f, 35.0f, 0.82f, 0.48f, true, 1.15f, 0.45f, 1.0f, 0.0f, 0 },
    { "Veigh — Auto-Tune Leve", "Trap melódico: correção leve e ataque controlado", 40.0f, 145.0f, 8.0f, 30.0f, 0.84f, 0.42f, true, 0.80f, 0.40f, 1.0f, 0.0f, 0 },
    { "WIU — Auto-Tune Pesado", "Trap: afinação forte e pouca variação residual", 13.0f, 55.0f, 1.0f, 8.0f, 0.97f, 0.12f, false, 0.00f, 0.10f, 1.0f, 0.0f, 0 },
    { "KayBlack — Auto-Tune Suave", "Trap/R&B: transições longas e naturalidade", 45.0f, 165.0f, 9.0f, 38.0f, 0.83f, 0.50f, true, 1.00f, 0.47f, 1.0f, 0.0f, 0 },
    { "L7nnon — Auto-Tune Leve", "Rap cantado: correção discreta e liberdade de fraseado", 65.0f, 220.0f, 12.0f, 60.0f, 0.76f, 0.60f, true, 0.95f, 0.58f, 1.0f, 0.0f, 0 },
    { "MC Cabelinho — Auto-Tune Médio", "Funk/trap: correção média e transição presente", 25.0f, 90.0f, 4.0f, 16.0f, 0.91f, 0.25f, true, 0.70f, 0.24f, 1.0f, 0.0f, 0 },
    { "Orochi — Auto-Tune Pesado", "Rap/trap: ataque rápido e correção evidente", 10.0f, 45.0f, 0.0f, 0.0f, 0.97f, 0.10f, false, 0.00f, 0.08f, 1.0f, 0.0f, 0 },
    { "Sidoka — Auto-Tune Médio", "Trap melódico: movimento vocal com correção controlada", 24.0f, 95.0f, 4.0f, 16.0f, 0.92f, 0.28f, true, 0.85f, 0.26f, 1.0f, 0.0f, 0 },
}};
} // namespace mixaura
