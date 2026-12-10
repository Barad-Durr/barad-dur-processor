#pragma once

#include <vector>

struct PresetValue
{
    const char* id;
    float value;
};

struct Preset
{
    const char* name;
    std::vector<PresetValue> values;
};

// Every preset starts from the default values, then these are applied on top.
inline const std::vector<Preset>& presetList()
{
    static const std::vector<Preset> list = {
        { "INIT", {} },
        { "CLEAN VOX", {
            { "gateThr", -55.0f }, { "lowCut", 90.0f }, { "body", -1.0f }, { "pres", 1.0f }, { "air", 3.0f },
            { "compress", 0.45f }, { "dessAmt", 0.35f }, { "verbMix", 0.12f } } },
        { "AIRY POP", {
            { "lowCut", 110.0f }, { "body", -2.0f }, { "air", 6.0f }, { "compress", 0.55f }, { "dessAmt", 0.5f },
            { "chMix", 0.25f }, { "dblAmt", 0.35f }, { "verbMix", 0.2f }, { "dlyMix", 0.12f }, { "ghost", 0.15f } } },
        { "DARK ROOM", {
            { "lowCut", 70.0f }, { "body", 2.0f }, { "air", -4.0f }, { "compress", 0.3f },
            { "verbMix", 0.35f }, { "distortion", 0.1f }, { "ghost", 0.25f } } },
        { "NEON HALL", {
            { "air", 4.0f }, { "compress", 0.35f }, { "verbMix", 0.4f }, { "dlyMix", 0.2f },
            { "chMix", 0.3f }, { "ghost", 0.3f } } },
        { "ROBOT FAN", {
            { "helicopter", 0.9f }, { "speed", 0.6f }, { "flangerMix", 0.5f }, { "distortion", 0.25f }, { "bits", 0.25f } } },
        { "UNDERWATER CHOIR", {
            { "underwater", 0.6f }, { "chMix", 0.5f }, { "dblAmt", 0.6f }, { "verbMix", 0.3f }, { "ghost", 0.4f } } },
        { "METAL PLATE", {
            { "verbMix", 0.5f }, { "flangerMix", 0.45f }, { "air", 3.0f }, { "compress", 0.3f } } },
        { "GHOST CHOIR", {
            { "ghost", 0.8f }, { "verbMix", 0.15f }, { "dblAmt", 0.5f }, { "air", 3.0f } } },
        { "LOFI RADIO", {
            { "lowCut", 300.0f }, { "body", 3.0f }, { "pres", 3.0f }, { "air", -8.0f },
            { "bits", 0.55f }, { "distortion", 0.35f }, { "compress", 0.7f } } },
        { "STUTTER EDIT", {
            { "stutter", 0.7f }, { "speed", 0.7f }, { "dlyMix", 0.3f }, { "distortion", 0.15f }, { "verbMix", 0.15f } } },
        { "WIDE DOUBLE", {
            { "dblAmt", 0.8f }, { "chMix", 0.35f }, { "verbMix", 0.15f }, { "air", 2.0f }, { "compress", 0.35f } } }
    };
    return list;
}
