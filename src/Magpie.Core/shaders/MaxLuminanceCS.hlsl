#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	float2 inputPt;
};

Texture2D<float4> inputTex : register(t0);
RWByteAddressBuffer outputBuffer : register(u0);

SamplerState linearSampler : register(s0);

#ifdef MP_SM5
groupshared uint groupMaxLuminance;
#endif

uint FloatToUint(float v) {
    return uint(max(v, 0.0f) * 1e6);
}

[numthreads(8, 8, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
#ifdef MP_SM5
    bool isFirstThread = all(tid.xy == 0);
	
	// 初始化 groupMaxLuminance
    if (isFirstThread) {
        groupMaxLuminance = 0;
    }
	
    GroupMemoryBarrierWithGroupSync();
#endif
    
	uint2 gxy = (gid.xy << 5) + (tid.xy << 2);
	
    float2 pos = (gxy + 1) * inputPt;
    float2 step = 2 * inputPt;
    // 采样四个像素的平均值，即大幅提高性能又可消除亮点
    float luminance = GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb);
    pos.x += step.x;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
    pos.y += step.y;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
    pos.x -= step.x;
    luminance = max(luminance, GetLuminance(inputTex.SampleLevel(linearSampler, pos, 0).rgb));
	
#ifdef MP_SM5
    // 统计组内最大值
    InterlockedMax(groupMaxLuminance, FloatToUint(luminance));
	
    GroupMemoryBarrierWithGroupSync();
	
    if (isFirstThread) {
        uint unused;
        outputBuffer.InterlockedMax(0u, groupMaxLuminance, unused);
    }
#else
    // 统计波内最大值
	float waveMaxLuminance = WaveActiveMax(luminance);
	
	if (WaveIsFirstLane()) {
        uint unused;
        outputBuffer.InterlockedMax(0u, FloatToUint(waveMaxLuminance), unused);
	}
#endif
}
