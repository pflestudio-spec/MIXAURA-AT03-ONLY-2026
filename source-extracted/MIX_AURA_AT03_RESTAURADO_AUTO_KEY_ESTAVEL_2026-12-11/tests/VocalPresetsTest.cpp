#include "../Source/VocalPresets.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <set>

int main()
{
    int failures = 0;
    const auto check = [&] (bool ok, const char* label)
    {
        std::printf ("[%s] %s\n", ok ? "PASS" : "FAIL", label);
        if (! ok) ++failures;
    };

    check (mixaura::vocalPresets.size() >= 18, "Factory preset catalog contains the expected number of presets");
    bool allNamesPresent = true;
    bool allDescriptionsPresent = true;
    bool allValuesInRange = true;
    std::set<std::string> uniqueNames;
    for (const auto& p : mixaura::vocalPresets)
    {
        allNamesPresent = allNamesPresent && p.name != nullptr && p.name[0] != '\0';
        if (p.name != nullptr) uniqueNames.insert (p.name);
        allDescriptionsPresent = allDescriptionsPresent && p.styleDescription != nullptr && p.styleDescription[0] != '\0';
        const bool valid = p.speedMs >= 0.0f && p.speedMs <= 400.0f
            && p.transitionMs >= 0.0f && p.transitionMs <= 500.0f
            && p.toleranceCents >= 0.0f && p.toleranceCents <= 50.0f
            && p.toleranceMs >= 0.0f && p.toleranceMs <= 300.0f
            && p.amount >= 0.0f && p.amount <= 1.0f
            && p.humanize >= 0.0f && p.humanize <= 1.0f
            && p.vibratoDepth >= 0.0f && p.vibratoDepth <= 2.0f
            && p.flexTune >= 0.0f && p.flexTune <= 1.0f
            && p.mix >= 0.0f && p.mix <= 1.0f
            && p.formantShiftSemitones >= -6.0f && p.formantShiftSemitones <= 6.0f
            && (p.formantMode == 0 || p.formantMode == 1);
        allValuesInRange = allValuesInRange && valid;
    }
    check (allNamesPresent, "Every preset has a display name");
    check (uniqueNames.size() == mixaura::vocalPresets.size(), "Preset display names are unique");
    check (allDescriptionsPresent, "Every preset documents its broad production approach");
    check (allValuesInRange, "All preset values remain inside the plugin parameter ranges");

    const auto hasName = [] (const char* fragment)
    {
        for (const auto& p : mixaura::vocalPresets)
            if (std::string (p.name).find (fragment) != std::string::npos) return true;
        return false;
    };
    check (hasName ("Matuê") && hasName ("Auto-Tune Pesado"), "Matuê heavy Auto-Tune preset is clearly named");
    check (hasName ("Teto") && hasName ("Auto-Tune Pesado"), "Teto heavy Auto-Tune preset is clearly named");
    check (hasName ("Will"), "Will reference preset is present");
    check (hasName ("MC PH"), "MC PH reference preset is present");
    check (hasName ("MC Livinho"), "MC Livinho reference preset is present");
    check (hasName ("Veigh") && hasName ("WIU") && hasName ("KayBlack"), "Additional trap/R&B references are present");
    check (hasName ("L7nnon") && hasName ("MC Cabelinho") && hasName ("Orochi") && hasName ("Sidoka"), "Additional rap/funk references are present");

    const auto find = [] (const char* fragment) -> const mixaura::VocalPreset*
    {
        for (const auto& p : mixaura::vocalPresets)
            if (std::string (p.name).find (fragment) != std::string::npos) return &p;
        return nullptr;
    };
    const auto* matue = find ("Matuê");
    const auto* teto = find ("Teto");
    const auto isHeavy = [] (const mixaura::VocalPreset* p)
    {
        return p != nullptr && p->speedMs <= 0.5f && p->transitionMs <= 10.0f
            && p->amount >= 0.99f && p->humanize <= 0.01f
            && p->toleranceCents <= 0.01f && p->toleranceMs <= 0.01f;
    };
    check (isHeavy (matue), "Matuê preset parameters actually implement heavy tuning");
    check (isHeavy (teto), "Teto preset parameters actually implement heavy tuning");

    bool heavyLabelsMatch = true, lightLabelsMatch = true, mediumLabelsMatch = true;
    for (const auto& p : mixaura::vocalPresets)
    {
        const std::string name (p.name);
        if (name.find ("Auto-Tune Pesado") != std::string::npos)
            heavyLabelsMatch = heavyLabelsMatch && p.amount >= 0.95f && p.speedMs <= 13.0f
                && p.humanize <= 0.12f && p.flexTune <= 0.10f;
        if (name.find ("Auto-Tune Leve") != std::string::npos)
            lightLabelsMatch = lightLabelsMatch && p.amount <= 0.85f && p.speedMs >= 35.0f
                && p.humanize >= 0.35f && p.flexTune >= 0.30f;
        if (name.find ("Auto-Tune Médio") != std::string::npos)
            mediumLabelsMatch = mediumLabelsMatch && p.amount >= 0.85f && p.amount <= 0.95f
                && p.speedMs >= 20.0f && p.speedMs <= 35.0f;
    }
    check (heavyLabelsMatch, "All presets labelled heavy have strong, fast correction settings");
    check (lightLabelsMatch, "All presets labelled light have slower, more flexible settings");
    check (mediumLabelsMatch, "All presets labelled medium use intermediate correction settings");

    std::printf ("\n%d preset validation failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
