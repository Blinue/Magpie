#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	float2 inputPt;
};

Texture2D<float4> inputTex : register(t0);
RWByteAddressBuffer outputBuffer : register(u0);

SamplerState linearSampler : register(s0);

groupshared uint groupMaxRRatio;
groupshared uint groupMaxGRatio;
groupshared uint groupMaxBRatio;
#ifndef MP_NO_LUMINANCE
groupshared uint groupMaxL;
#endif

// 计算颜色各通道距基准的归一化距离，值越大说明颜色越饱和，大于 1 表示超出 sRGB 范围
float3 GetChromaDist(float3 c) {
	float a = max(c.r, max(c.g, c.b));
	float absA = abs(a);
	return absA < 1e-6 ? 0 : (a - c) / absA;
}

uint3 FloatToUint(float3 v) {
	// 正的单精度浮点数的大小顺序与 uint 一致，见
	// https://www.jeremyong.com/graphics/2023/09/05/f32-interlocked-min-max-hlsl/
	return asuint(max(v, 0.0f));
}

[numthreads(64, 1, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
	// 初始化组内共享变量
	if (tid.x == 0) {
		groupMaxRRatio = 0;
		groupMaxGRatio = 0;
		groupMaxBRatio = 0;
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
	
	float3 localMaxC = max(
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
	InterlockedMax(groupMaxRRatio, asuint(localMaxC.r));
	InterlockedMax(groupMaxGRatio, asuint(localMaxC.g));
	InterlockedMax(groupMaxBRatio, asuint(localMaxC.b));
#ifndef MP_NO_LUMINANCE
	InterlockedMax(groupMaxL, asuint(localMaxL));
#endif
	
	GroupMemoryBarrierWithGroupSync();
	
	if (tid.x == 0) {
		uint unused;
        outputBuffer.InterlockedMax(0u, groupMaxRRatio, unused);
        outputBuffer.InterlockedMax(4u, groupMaxGRatio, unused);
		outputBuffer.InterlockedMax(8u, groupMaxBRatio, unused);
#ifndef MP_NO_LUMINANCE
		outputBuffer.InterlockedMax(12u, groupMaxL, unused);
#endif
	}
}
