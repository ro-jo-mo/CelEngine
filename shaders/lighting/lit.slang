#language slang 2026

import common;
import debug.debug_view;
import brdf;

// To save me passing the same info over and over, store shared stuff here
struct SharedLightData
{
    float3 normal;
    float3 viewDir;
    float3 diffuseColour;
    float3 f0;
    float roughness;
    float metallic;

    float3 evaluate_light(float3 lightDir, float3 lightColour, float intensity)
    {
        let lighting = BRDF(
            viewDir, lightDir, normal, diffuseColour, f0, roughness, metallic);

        return lighting * lightColour * intensity;
    }
}

float3
evaluate_light(SharedLightData data, DirectionalLight light)
{
    return data.evaluate_light(-light.direction, light.colour, light.intensity);
}

float3
evaluate_light(SharedLightData data, GeometryOut in, PointLight light)
{
    float3 lightDir = light.position - in.position;

    float distance = length(lightDir);

    // Normalize vector
    lightDir /= distance;

    // Inverse square law
    distance *= distance;

    let intensity = light.intensity / distance;

    return data.evaluate_light(lightDir, light.colour, intensity);
}

SharedLightData
get_shared_data(GeometryOut in)
{
    let material = scene.materialBuffer[in.matIndex];

    let normal = get_normal(in, material);

    let viewDir = normalize(scene.camera.position - in.position);

    let baseColour = allTextures[material.colorTextureIndex]
                         .Sample(allSamplers[material.colorSamplerIndex], in.uv)
                         .rgb;

    let roughnessMetallic =
        allTextures[material.metalRoughnessTextureIndex].Sample(
            allSamplers[material.metalRoughnessSamplerIndex], in.uv);

    let roughness = calculate_linear_roughness(roughnessMetallic.g) *
                    material.metalRoughFactors.g;
    let metallic = roughnessMetallic.b * material.metalRoughFactors.b;

    let diffuseColour = calculate_diffuse_colour(
        baseColour * material.colorFactors.rgb, metallic);

    let f0 = calculate_f0(baseColour, metallic);

    return SharedLightData(
        normal, viewDir, diffuseColour, f0, roughness, metallic);
}

[shader("fragment")]
float4
fragment_shader(GeometryOut in, uniform uint debugPush)
{
    float3 out = float3(0.0);

    let sharedData = get_shared_data(in);

    for (uint i = 0; i < scene.lightBuffer.directionalLightCount; i++) {
        let light =
            (DirectionalLight*)(uint64_t(scene.lightBuffer) +
                                scene.lightBuffer.directionalLightOffset +
                                i * sizeof(DirectionalLight));

        out += evaluate_light(sharedData, *light);
    }

    for (uint i = 0; i < scene.lightBuffer.pointLightCount; i++) {
        let light = (PointLight*)(uint64_t(scene.lightBuffer) +
                                  scene.lightBuffer.pointLightOffset +
                                  i * sizeof(PointLight));

        out += evaluate_light(sharedData, in, *light);
    }

    return debug_view_output(debugPush, float4(out.xyz, 1.0), in);
}
