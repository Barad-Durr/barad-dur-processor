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
        { "PLAYBOI CARTI", {
            { "gateThr", -60.0f }, { "lowCut", 120.0f }, { "body", -2.0f }, { "pres", 3.0f }, { "air", 5.0f },
            { "compress", 0.8f }, { "makeup", 3.0f }, { "dessAmt", 0.3f }, { "distortion", 0.45f }, { "bits", 0.22f },
            { "dblAmt", 0.3f }, { "verbMix", 0.12f }, { "dlyMix", 0.1f }, { "limGain", -4.0f },
            { "tuneAmt", 0.6f }, { "tuneRetune", 0.7f }, { "tuneScale", 0.0f }, { "tuneTrans", 2.0f }, { "tuneFormant", 2.0f } } },
        { "DESTROY LONELY", {
            { "lowCut", 100.0f }, { "body", 1.0f }, { "pres", 2.0f }, { "air", 4.0f }, { "compress", 0.75f },
            { "makeup", 2.0f }, { "distortion", 0.3f }, { "chMix", 0.2f }, { "dblAmt", 0.4f }, { "verbMix", 0.28f },
            { "ghost", 0.2f }, { "dlyMix", 0.12f }, { "limGain", -3.0f },
            { "tuneAmt", 0.85f }, { "tuneRetune", 0.9f }, { "tuneScale", 0.0f } } },
        { "KEN CARSON", {
            { "lowCut", 130.0f }, { "body", -1.0f }, { "pres", 4.0f }, { "air", 6.0f }, { "compress", 0.85f },
            { "makeup", 3.0f }, { "dessAmt", 0.35f }, { "distortion", 0.5f }, { "dblAmt", 0.55f }, { "dlyMix", 0.18f },
            { "verbMix", 0.2f }, { "limGain", -4.0f },
            { "tuneAmt", 0.7f }, { "tuneRetune", 0.8f }, { "tuneScale", 0.0f } } },
        { "YEAT", {
            { "lowCut", 110.0f }, { "pres", 3.0f }, { "air", 3.0f }, { "compress", 0.8f }, { "bits", 0.3f },
            { "chMix", 0.45f }, { "chRate", 1.4f }, { "distortion", 0.2f }, { "dblAmt", 0.4f }, { "verbMix", 0.2f },
            { "dlyMix", 0.15f },
            { "tuneAmt", 0.9f }, { "tuneRetune", 1.0f }, { "tuneScale", 0.0f }, { "tuneFormant", 3.0f } } },
        { "LIL UZI", {
            { "lowCut", 100.0f }, { "body", -1.0f }, { "pres", 3.0f }, { "air", 5.0f }, { "compress", 0.65f },
            { "dessAmt", 0.4f }, { "chMix", 0.25f }, { "dlyMix", 0.25f }, { "verbMix", 0.25f }, { "dblAmt", 0.25f },
            { "tuneAmt", 0.5f }, { "tuneRetune", 0.6f }, { "tuneScale", 0.0f } } },
        { "TRAVIS SCOTT", {
            { "lowCut", 90.0f }, { "body", 1.0f }, { "air", 3.0f }, { "compress", 0.7f }, { "distortion", 0.15f },
            { "chMix", 0.5f }, { "chRate", 0.6f }, { "dblAmt", 0.55f }, { "dlyMix", 0.3f }, { "verbMix", 0.35f },
            { "ghost", 0.25f }, { "underwater", 0.1f },
            { "tuneAmt", 1.0f }, { "tuneRetune", 1.0f }, { "tuneScale", 0.0f } } },
        { "JUICE WRLD", {
            { "lowCut", 80.0f }, { "body", 1.0f }, { "pres", 1.0f }, { "air", 4.0f }, { "compress", 0.55f },
            { "dessAmt", 0.45f }, { "verbMix", 0.45f }, { "dlyMix", 0.3f }, { "dblAmt", 0.2f }, { "ghost", 0.2f },
            { "tuneAmt", 0.4f }, { "tuneRetune", 0.5f }, { "tuneHuman", 0.3f }, { "tuneScale", 0.0f } } },
        { "FUTURE", {
            { "lowCut", 90.0f }, { "body", 2.0f }, { "pres", 2.0f }, { "air", 1.0f }, { "compress", 0.7f },
            { "makeup", 2.0f }, { "distortion", 0.12f }, { "verbMix", 0.2f }, { "dlyMix", 0.2f }, { "dblAmt", 0.25f },
            { "limGain", -2.0f },
            { "tuneAmt", 0.8f }, { "tuneRetune", 0.9f }, { "tuneHuman", 0.2f }, { "tuneScale", 0.0f } } },
        { "HARD TUNE", {
            { "compress", 0.5f }, { "verbMix", 0.15f }, { "tuneAmt", 1.0f }, { "tuneRetune", 1.0f }, { "tuneScale", 0.0f } } },
        { "SOFT TUNE", {
            { "compress", 0.4f }, { "verbMix", 0.1f }, { "tuneAmt", 1.0f }, { "tuneRetune", 0.4f }, { "tuneScale", 1.0f },
            { "tuneHuman", 0.4f } } },
        { "BABY VOICE", {
            { "air", 3.0f }, { "compress", 0.5f }, { "tuneAmt", 0.5f }, { "tuneRetune", 0.8f }, { "tuneScale", 0.0f },
            { "tuneTrans", 5.0f }, { "tuneFormant", 4.0f } } },
        { "DEEP VOICE", {
            { "body", 2.0f }, { "air", -2.0f }, { "compress", 0.5f }, { "tuneAmt", 0.3f }, { "tuneRetune", 0.6f },
            { "tuneScale", 0.0f }, { "tuneTrans", -5.0f }, { "tuneFormant", -4.0f } } },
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
        { "TAPE ECHO", {
            { "speed", 0.5f }, { "dlyMix", 0.35f }, { "distortion", 0.15f }, { "verbMix", 0.15f }, { "compress", 0.3f } } },
        { "WIDE DOUBLE", {
            { "dblAmt", 0.8f }, { "chMix", 0.35f }, { "verbMix", 0.15f }, { "air", 2.0f }, { "compress", 0.35f } } }
    };
    return list;
}
