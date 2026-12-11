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
            { "compress", 0.8f }, { "makeup", -0.5f }, { "dessAmt", 0.3f }, { "distortion", 0.45f }, { "bits", 0.22f },
            { "dblAmt", 0.3f }, { "verbMix", 0.12f }, { "dlyMix", 0.1f }, { "pingpong", 1.0f }, { "limGain", -4.0f },
            { "tuneAmt", 0.6f }, { "tuneRetune", 0.7f }, { "tuneScale", 0.0f } } },
        { "DESTROY LONELY", {
            { "lowCut", 100.0f }, { "body", -1.0f }, { "pres", 2.0f }, { "air", 4.0f }, { "compress", 0.75f },
            { "makeup", -1.5f }, { "distortion", 0.3f }, { "chMix", 0.2f }, { "dblAmt", 0.4f }, { "verbMix", 0.28f },
            { "ghost", 0.2f }, { "dlyMix", 0.12f }, { "pingpong", 1.0f }, { "limGain", -3.0f },
            { "tuneAmt", 0.85f }, { "tuneRetune", 0.9f }, { "tuneScale", 0.0f } } },
        { "KEN CARSON", {
            { "lowCut", 130.0f }, { "body", -1.0f }, { "pres", 4.0f }, { "air", 6.0f }, { "compress", 0.85f },
            { "makeup", 0.0f }, { "dessAmt", 0.35f }, { "distortion", 0.5f }, { "dblAmt", 0.55f }, { "dlyMix", 0.18f }, { "pingpong", 1.0f },
            { "verbMix", 0.2f }, { "limGain", -4.0f },
            { "tuneAmt", 0.7f }, { "tuneRetune", 0.8f }, { "tuneScale", 0.0f } } },
        { "YEAT", {
            { "lowCut", 110.0f }, { "pres", 3.0f }, { "air", 3.0f }, { "compress", 0.8f }, { "makeup", -0.5f }, { "bits", 0.3f },
            { "chMix", 0.45f }, { "chRate", 1.4f }, { "distortion", 0.2f }, { "dblAmt", 0.4f }, { "verbMix", 0.2f },
            { "dlyMix", 0.15f }, { "pingpong", 1.0f },
            { "tuneAmt", 0.9f }, { "tuneRetune", 1.0f }, { "tuneScale", 0.0f } } },
        { "LIL UZI", {
            { "lowCut", 100.0f }, { "body", -1.0f }, { "pres", 3.0f }, { "air", 5.0f }, { "compress", 0.65f }, { "makeup", -2.5f },
            { "dessAmt", 0.4f }, { "chMix", 0.25f }, { "dlyMix", 0.25f }, { "pingpong", 1.0f }, { "verbMix", 0.25f }, { "dblAmt", 0.25f },
            { "tuneAmt", 0.5f }, { "tuneRetune", 0.6f }, { "tuneScale", 0.0f } } },
        { "TRAVIS SCOTT", {
            { "lowCut", 90.0f }, { "body", -2.0f }, { "pres", 2.0f }, { "air", 3.0f }, { "compress", 0.7f }, { "makeup", -2.0f }, { "distortion", 0.15f },
            { "chMix", 0.5f }, { "chRate", 0.6f }, { "dblAmt", 0.55f }, { "dlyMix", 0.3f }, { "pingpong", 1.0f }, { "verbMix", 0.35f },
            { "ghost", 0.25f }, { "underwater", 0.1f },
            { "tuneAmt", 1.0f }, { "tuneRetune", 1.0f }, { "tuneScale", 0.0f } } },
        { "JUICE WRLD", {
            { "lowCut", 80.0f }, { "body", -1.0f }, { "pres", 1.0f }, { "air", 4.0f }, { "compress", 0.55f }, { "makeup", -4.0f },
            { "dessAmt", 0.45f }, { "verbMix", 0.45f }, { "dlyMix", 0.3f }, { "pingpong", 1.0f }, { "dblAmt", 0.2f }, { "ghost", 0.2f },
            { "tuneAmt", 0.4f }, { "tuneRetune", 0.5f }, { "tuneScale", 0.0f } } },
        { "FUTURE", {
            { "lowCut", 90.0f }, { "body", -1.0f }, { "pres", 2.0f }, { "air", 1.0f }, { "compress", 0.7f },
            { "makeup", -2.0f }, { "distortion", 0.12f }, { "verbMix", 0.2f }, { "dlyMix", 0.2f }, { "pingpong", 1.0f }, { "dblAmt", 0.25f },
            { "limGain", -2.0f },
            { "tuneAmt", 0.8f }, { "tuneRetune", 0.9f }, { "tuneScale", 0.0f } } },
        { "THE KID LAROI", {
            { "lowCut", 100.0f }, { "body", -1.0f }, { "pres", 2.0f }, { "air", 4.0f }, { "compress", 0.6f },
            { "makeup", -3.5f }, { "dessAmt", 0.4f }, { "saturate", 0.25f }, { "dblAmt", 0.3f }, { "verbMix", 0.2f },
            { "dlyMix", 0.12f }, { "pingpong", 1.0f }, { "limGain", -2.0f },
            { "tuneAmt", 0.55f }, { "tuneRetune", 0.6f }, { "tuneScale", 0.0f } } },
        { "DON TOLIVER", {
            { "lowCut", 90.0f }, { "body", -1.0f }, { "air", 4.0f }, { "compress", 0.6f }, { "makeup", -3.5f },
            { "saturate", 0.2f }, { "chMix", 0.3f }, { "dblAmt", 0.5f }, { "verbMix", 0.35f }, { "dlyMix", 0.22f }, { "pingpong", 1.0f },
            { "ghost", 0.2f },
            { "tuneAmt", 0.8f }, { "tuneRetune", 0.85f }, { "tuneScale", 0.0f } } },
        { "POST MALONE", {
            { "lowCut", 80.0f }, { "pres", 2.0f }, { "air", 2.0f }, { "compress", 0.6f }, { "makeup", -3.0f },
            { "saturate", 0.45f }, { "distortion", 0.08f }, { "dblAmt", 0.25f }, { "verbMix", 0.22f }, { "dlyMix", 0.15f }, { "pingpong", 1.0f },
            { "tuneAmt", 0.65f }, { "tuneRetune", 0.7f }, { "tuneScale", 0.0f } } },
        { "THE WEEKND", {
            { "lowCut", 90.0f }, { "pres", 1.0f }, { "air", 6.0f }, { "compress", 0.55f }, { "makeup", -4.0f },
            { "dessAmt", 0.45f }, { "saturate", 0.2f }, { "dblAmt", 0.35f }, { "verbMix", 0.5f }, { "dlyMix", 0.3f }, { "pingpong", 1.0f },
            { "ghost", 0.2f },
            { "tuneAmt", 0.35f }, { "tuneRetune", 0.5f }, { "tuneScale", 0.0f } } },
        { "LIL TECCA", {
            { "lowCut", 110.0f }, { "pres", 3.0f }, { "air", 5.0f }, { "compress", 0.7f }, { "makeup", -2.5f },
            { "saturate", 0.3f }, { "chMix", 0.15f }, { "dblAmt", 0.35f }, { "verbMix", 0.15f }, { "dlyMix", 0.15f }, { "pingpong", 1.0f },
            { "tuneAmt", 0.9f }, { "tuneRetune", 0.95f }, { "tuneScale", 0.0f } } },
        { "21 SAVAGE", {
            { "lowCut", 80.0f }, { "pres", 2.0f }, { "air", -2.0f }, { "compress", 0.75f }, { "makeup", -2.0f },
            { "saturate", 0.35f }, { "verbMix", 0.1f }, { "dlyMix", 0.06f }, { "limGain", -2.0f } } }
    };
    return list;
}
