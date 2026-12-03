#language slang 2026

import common;

// https://google.github.io/filament/Filament.md.html

// ggx distribution function
float
D_GGX(float NoH, float roughness)
{
    let a = NoH * roughness;
    let k = roughness / (1.0 - NoH * NoH + a * a);
    return k * k * (1.0 / PI);
}

float4
ggx(uint materialIndex, float2 uv)
{
}
