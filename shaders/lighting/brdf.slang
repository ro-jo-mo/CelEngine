#language slang 2026

import common;

// https://google.github.io/filament/Filament.md.html

// Mostly a copy paste of Google's Filament base model.
// Some adaptation to slang

// ggx distribution function
#define MEDIUMP_FLT_MAX 65504.0
#define saturateMediump(x) min(x, MEDIUMP_FLT_MAX)

float
D_GGX(float roughness, float NoH, const float3 n, const float3 h)
{
    let NxH = cross(n, h);
    let a = NoH * roughness;
    let k = roughness / (dot(NxH, NxH) + a * a);
    let d = k * k * (1.0 / PI);

    return saturateMediump(d);
}

float3
F_Schlick(float u, float3 f0)
{
    return f0 + (float3(1.0) - f0) * pow(1.0 - u, 5.0);
}

float
V_SmithGGXCorrelated(float NoV, float NoL, float a)
{
    let a2 = a * a;
    let GGXL = NoV * sqrt((-NoL * a2 + NoL) * NoL + a2);
    let GGXV = NoL * sqrt((-NoV * a2 + NoV) * NoV + a2);
    return 0.5 / (GGXV + GGXL);
}

float
Fd_Lambert()
{
    return 1.0 / PI;
}

float3
BRDF(float3 viewDir,
     float3 lightDir,
     float3 normal,
     float3 diffuseColour,
     float roughness,
     float metallic)
{
    let half = normalize(viewDir + l);

    let f0 = 1.0 - metallic;

    let NoV = abs(dot(normal, viewDir)) + 1e-5;
    let NoL = clamp(dot(normal, lightDir), 0.0, 1.0);
    let NoH = clamp(dot(normal, half), 0.0, 1.0);
    let LoH = clamp(dot(lightDir, half), 0.0, 1.0);

    let D = D_GGX(roughness, NoH, normal, half);
    let F = F_Schlick(LoH, f0);
    let V = V_SmithGGXCorrelated(NoV, NoL, roughness);

    // specular BRDF
    let Fr = (D * V) * F;

    // diffuse BRDF
    let Fd = diffuseColour * Fd_Lambert();
}
// How is f0 calculated
// diffuse colour based on metallic in docs
// Where is light luminance used