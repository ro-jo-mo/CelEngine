#language slang 2026

module common;

// Constants
public const static float PI = 3.1415926535897;

public struct SceneData
{
    public Vertex* vertexBuffer;
    public MaterialData* materialBuffer;
    public PerEntityData* entityDataBuffer;
    public LightData* lightBuffer;
    public Camera camera;
}

public struct Camera
{
    public float3 position;
    public float4x4 view;
    public float4x4 projection;
    public float4x4 viewProj;
}

public struct Vertex
{
    public float3 position;
    public float uvx;
    public float3 normal;
    public float uvy;
    public float4 tangent;
}

public struct MaterialData
{
    public float4 colorFactors;
    public float4 metalRoughFactors;
    public uint colorTextureIndex;
    public uint metalRoughnessTextureIndex;
    public uint normalTextureIndex;
    public uint colorSamplerIndex;
    public uint metalRoughnessSamplerIndex;
    public uint normalSamplerIndex;
}

public struct PerEntityData
{
    public float4x4 transform;
    public float4x4 normalTransform;
    public uint32_t materialIndex;
}

public struct LightData
{
    public uint32_t directionalLightCount;
    public uint32_t pointLightCount;
    public uint32_t directionalLightOffset;
    public uint32_t pointLightOffset;
}

public struct PointLight
{
    public float3 colour;
    public float intensity;
    public float3 position;
}

public struct DirectionalLight
{
    public float3 direction;
    public float3 colour;
    public float intensity;
}

public struct GeometryOut
{
    public float4 clipSpaceCoord : SV_Position;
    public float3 position;
    public float3 normal;
    public float4 tangent;
    public float2 uv;
    public nointerpolation uint32_t matIndex;
}

// Base descriptor always bound
[vk::binding(0, 0)]
public ConstantBuffer<SceneData> scene;

#ifndef MAX_SAMPLERS
#error "MAX_SAMPLERS value must be defined!"
#endif

[vk::binding(1, 0)]
public SamplerState allSamplers[MAX_SAMPLERS];

[vk::binding(2, 0)]
public Texture2D allTextures[];

// You can do this ?!
[vk::binding(2, 0)]
public TextureCube allCubeTextures[];

// Normal mapped world space normal
public float3
get_normal(GeometryOut in, MaterialData material)
{
    // http://www.mikktspace.com/
    let tangent = in.tangent.xyz;
    let bitangent = in.tangent.w * cross(in.normal, tangent);

    // Sampled from normal map
    float3 tangentSpaceNormal =
        allTextures[material.normalTextureIndex]
            .Sample(allSamplers[material.normalSamplerIndex], in.uv)
            .xyz;

    tangentSpaceNormal = (2.0 * tangentSpaceNormal) - 1;

    return normalize(tangentSpaceNormal.x * tangent +
                     tangentSpaceNormal.y * bitangent +
                     tangentSpaceNormal.z * in.normal);
}

