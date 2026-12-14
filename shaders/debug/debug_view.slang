#language slang 2026

module debug_view;

import common;

// Must be an exact match to DebugView in render settings
public enum DebugView
    : uint
{
    Off = 0,
    Albedo = 1,
    Normals = 2,
    RoughnessMetallic = 3,
    Depth = 4,
}

public float4
debug_view_output(uint push, float4 lit, GeometryOut in)
{
    let material = scene.materialBuffer[in.matIndex];

    switch (push) {
        case DebugView.Albedo:
            return float4(
                allTextures[material.colorTextureIndex]
                    .Sample(allSamplers[material.colorSamplerIndex], in.uv)
                    .rgb,
                1.0);

        case DebugView.Normals:
            // Remap world space normal from [-1, 1] to [0, 1]
            return float4(get_normal(in, material) * 0.5 + 0.5, 1.0);

        case DebugView.RoughnessMetallic: {
            // gltf packs roughness -> g metallic -> b
            let metalRough =
                allTextures[material.metalRoughnessTextureIndex].Sample(
                    allSamplers[material.metalRoughnessSamplerIndex], in.uv);
            return float4(0.0, metalRough.g, metalRough.b, 1.0);
        }

        default:
            // Default to lit for unimplemented
            return lit;
    }
}
