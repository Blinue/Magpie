#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	float2 inputPt;
};

Texture2D<float4> inputTex : register(t0);
RWByteAddressBuffer outputBuffer : register(u0);

SamplerState linearSampler : register(s0);

groupshared uint groupMaxC;
#ifndef MP_NO_LUMINANCE
groupshared uint groupMaxL;
#endif

uint FloatToUint(float v) {
	// 正的单精度浮点数的大小顺序与 uint 一致，见
	// https://www.jeremyong.com/graphics/2023/09/05/f32-interlocked-min-max-hlsl/
	return asuint(max(v, 0.0f));
}

[numthreads(64, 1, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
	// 初始化组内共享变量
	if (tid.x == 0) {
		groupMaxC = 0;
#ifndef MP_NO_LUMINANCE
		groupMaxL = 0;
#endif
	}
	
	GroupMemoryBarrierWithGroupSync();

	uint2 gxy = (gid.xy << 5) + (Rmp8x8(tid.x) << 1);
	
	// 采样四个像素的平均值，既大幅提高性能又可消除亮点。每个线程处理 16 个像素，每个
	// 线程组处理 1024 个像素。
	float2 pos = (gxy + 1) * inputPt;
	float2 step = 16 * inputPt;
	
	float3 c1 = inputTex.SampleLevel(linearSampler, pos, 0).rgb;
	pos.x += step.x;
	float3 c2 = inputTex.SampleLevel(linearSampler, pos, 0).rgb;
	pos.y += step.y;
	float3 c3 = inputTex.SampleLevel(linearSampler, pos, 0).rgb;
	pos.x -= step.x;
	float3 c4 = inputTex.SampleLevel(linearSampler, pos, 0).rgb;
	
	float localMaxC = max(
		max(GetChromaDist(c1), GetChromaDist(c2)),
		max(GetChromaDist(c3), GetChromaDist(c4))
	);
	// 避免无效值，BT.2020 原色也只有 1.5 左右
	localMaxC = clamp(localMaxC, 0.0, 2.0);
	
#ifndef MP_NO_LUMINANCE
	float localMaxL = max(
		max(GetLuminance(c1), GetLuminance(c2)),
		max(GetLuminance(c3), GetLuminance(c4))
	);
	// 避免无效值。最多 10000 尼特，scRGB 的 1.0 表示 80 尼特
	localMaxL = clamp(localMaxL, 0.0, 10000.0 / 80.0);
#endif
	
	// 统计组内最大值
	InterlockedMax(groupMaxC, FloatToUint(localMaxC));
#ifndef MP_NO_LUMINANCE
	InterlockedMax(groupMaxL, FloatToUint(localMaxL));
#endif
	
	GroupMemoryBarrierWithGroupSync();
	
	if (tid.x == 0) {
		uint unused;
		outputBuffer.InterlockedMax(0u, groupMaxC, unused);
#ifndef MP_NO_LUMINANCE
		outputBuffer.InterlockedMax(1u, groupMaxL, unused);
#endif
	}
}
