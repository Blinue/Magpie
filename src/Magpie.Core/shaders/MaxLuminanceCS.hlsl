#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	float2 inputPt;
};

Texture2D<float4> inputTex : register(t0);
RWByteAddressBuffer outputBuffer : register(u0);

SamplerState linearSampler : register(s0);

groupshared uint groupMaxLuminance;

uint FloatToUint(float v) {
    // 正的单精度浮点数的大小顺序与 uint 一致，见
    // https://www.jeremyong.com/graphics/2023/09/05/f32-interlocked-min-max-hlsl/
    return asuint(max(v, 0.0f));
}

[numthreads(64, 1, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
	// 初始化 groupMaxLuminance
    if (tid.x == 0) {
        groupMaxLuminance = 0;
    }
	
    GroupMemoryBarrierWithGroupSync();

    uint2 gxy = (gid.xy << 5) + (Rmp8x8(tid.x) << 1);
	
    float2 pos = (gxy + 1) * inputPt;
    float2 step = 16 * inputPt;
    // 采样四个像素的平均值，即大幅提高性能又可消除亮点
    float luminance = GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb);
    pos.x += step.x;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
    pos.y += step.y;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
    pos.x -= step.x;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
	
    // 统计组内最大值
    InterlockedMax(groupMaxLuminance, FloatToUint(luminance));
	
    GroupMemoryBarrierWithGroupSync();
	
    if (tid.x == 0) {
        uint unused;
        outputBuffer.InterlockedMax(0u, groupMaxLuminance, unused);
    }
}
