// ShellShock AI - Cook-Torrance / GGX direct-lighting pixel shader.
// Shader source is staged here for the future GPU backend; CI currently
// validates the matching CPU reference implementation in SSRenderer.

Texture2D BaseColorTexture : register(t0);
SamplerState MaterialSampler : register(s0);

cbuffer MaterialConstants : register(b0)
{
    float4 BaseColorFactor;
    float Metallic;
    float Roughness;
    float AmbientOcclusion;
    float MaterialPadding;
};

cbuffer LightingConstants : register(b1)
{
    float3 CameraPosition;
    float DirectionalLightPadding;
    float3 DirectionToLight;
    float LightPadding;
    float3 LightRadiance;
    float LightRadiancePadding;
    float3 AmbientRadiance;
    float AmbientPadding;
};

cbuffer EnvironmentConstants : register(b2)
{
    // Diffuse irradiance SH coefficients, pre-convolved with the Lambertian
    // cosine lobe. Each float4 stores RGB plus padding.
    float4 DiffuseIrradianceSH[9];
};

struct PixelInput
{
    float4 Position : SV_POSITION;
    float3 WorldPosition : TEXCOORD0;
    float3 WorldNormal : TEXCOORD1;
    float2 UV : TEXCOORD2;
};

float3 FresnelSchlick(float cosine, float3 f0)
{
    float factor = pow(1.0 - saturate(cosine), 5.0);
    return f0 + (1.0 - f0) * factor;
}

float DistributionGGX(float nDotH, float roughness)
{
    float alpha = roughness * roughness;
    float alphaSquared = alpha * alpha;
    float denominator = nDotH * nDotH * (alphaSquared - 1.0) + 1.0;
    return alphaSquared / max(3.14159265 * denominator * denominator, 1.0e-6);
}

float GeometrySchlickGGX(float nDotDirection, float roughness)
{
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    return nDotDirection / max(nDotDirection * (1.0 - k) + k, 1.0e-6);
}

float3 EvaluateDiffuseIrradianceSH(float3 normal)
{
    float x = normal.x;
    float y = normal.y;
    float z = normal.z;

    float basis[9];
    basis[0] = 0.282095;
    basis[1] = 0.488603 * y;
    basis[2] = 0.488603 * z;
    basis[3] = 0.488603 * x;
    basis[4] = 1.092548 * x * y;
    basis[5] = 1.092548 * y * z;
    basis[6] = 0.315392 * (3.0 * z * z - 1.0);
    basis[7] = 1.092548 * x * z;
    basis[8] = 0.546274 * (x * x - y * y);

    float3 irradiance = float3(0.0, 0.0, 0.0);
    [unroll]
    for (int index = 0; index < 9; ++index)
    {
        irradiance += DiffuseIrradianceSH[index].rgb * basis[index];
    }
    return max(irradiance, float3(0.0, 0.0, 0.0));
}

float3 ToneMapACES(float3 color)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return saturate((color * (a * color + b)) /
                    (color * (c * color + d) + e));
}

float3 LinearToSRGB(float3 color)
{
    float3 low = 12.92 * color;
    float3 high = 1.055 * pow(max(color, 0.0), 1.0 / 2.4) - 0.055;
    float3 cutoff = step(float3(0.0031308, 0.0031308, 0.0031308), color);
    return lerp(low, high, cutoff);
}

float4 PbrPixelMain(PixelInput input) : SV_TARGET
{
    float4 baseSample = BaseColorTexture.Sample(MaterialSampler, input.UV);
    float3 albedo = saturate(baseSample.rgb * BaseColorFactor.rgb);
    float metallic = saturate(Metallic);
    float roughness = clamp(Roughness, 0.045, 1.0);
    float ao = saturate(AmbientOcclusion);

    float3 n = normalize(input.WorldNormal);
    float3 v = normalize(CameraPosition - input.WorldPosition);
    float3 l = normalize(DirectionToLight);
    float3 h = normalize(v + l);

    float nDotV = max(dot(n, v), 0.0);
    float nDotL = max(dot(n, l), 0.0);
    float nDotH = max(dot(n, h), 0.0);
    float vDotH = max(dot(v, h), 0.0);

    float3 f0 = lerp(0.04.xxx, albedo, metallic);
    float3 fresnel = FresnelSchlick(vDotH, f0);

    float distribution = DistributionGGX(nDotH, roughness);
    float geometry = GeometrySchlickGGX(nDotV, roughness) *
                     GeometrySchlickGGX(nDotL, roughness);

    float3 specular = distribution * geometry * fresnel /
                      max(4.0 * nDotV * nDotL, 1.0e-6);

    float3 diffuseWeight = (1.0 - fresnel) * (1.0 - metallic);
    float3 diffuse = diffuseWeight * albedo / 3.14159265;
    float3 direct = (diffuse + specular) * LightRadiance * nDotL;

    float3 diffuseIrradiance = EvaluateDiffuseIrradianceSH(n);
    float3 ambient = diffuseIrradiance * albedo *
                     (1.0 - metallic) * ao / 3.14159265;
    float3 displayLinear = ToneMapACES(max(direct + ambient, 0.0));
    float3 displaySRGB = LinearToSRGB(displayLinear);
    return float4(displaySRGB, baseSample.a * BaseColorFactor.a);
}
