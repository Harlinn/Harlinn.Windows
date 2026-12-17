Texture2D imageTexture : register(t0);
SamplerState imageSampler : register(s0);

struct PixelShaderInput
{
    float4 position : SV_POSITION;
    float2 textureCoordinate : TEXCOORD0;
};

PixelShaderInput VSMain(uint vertexId : SV_VertexID)
{
    static const float2 positions[3] =
    {
        float2(-1.0f, 1.0f),
        float2(3.0f, 1.0f),
        float2(-1.0f, -3.0f)
    };
    static const float2 textureCoordinates[3] =
    {
        float2(0.0f, 0.0f),
        float2(2.0f, 0.0f),
        float2(0.0f, 2.0f)
    };

    PixelShaderInput result;
    result.position = float4(positions[vertexId], 0.0f, 1.0f);
    result.textureCoordinate = textureCoordinates[vertexId];
    return result;
}

float4 PSMain(PixelShaderInput input) : SV_TARGET
{
    return imageTexture.Sample(imageSampler, input.textureCoordinate);
}
