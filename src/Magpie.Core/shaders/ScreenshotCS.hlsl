#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	uint texWidth;
	float2 inputPt;
#ifdef MP_TONEMAPPING
	float sdrWhiteLevel;
#endif
};

#ifdef MP_TONEMAPPING
cbuffer TonemappingConstants : register(b1) {
	uint maxLuminace;
};
#endif

Texture2D<float4> inputTex : register(t0);
RWBuffer<unorm float> outputBuffer : register(u0);

SamplerState sam : register(s0);

float3 Tonemapping(float3 color, float maxL) {
	return color / maxL;
}

// BT.2020 的光电转换函数比较混乱，有标准使用和 sRGB 类似的分段函数，也有标准使用伽马 2.4。
// 目前看来，伽马 2.4 将会成为主流，见 https://github.com/w3c/csswg-drafts/issues/12574。
// 我们在图片中嵌入的 icc (BT2020_G24.icc) 也使用伽马 2.4。
float3 BT2020FromLinear(float3 color) {
	return pow(color, 1.0f / 2.4f);
}

// 来自 https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/8f7498a4b42d06d1daf64b3961ddcaedc07ccaf0/Kits/FidelityFX/api/internal/gpu/ffx_core_gpu_common.h#L2536-L2548
float3 PQFromLinear(float3 value) {
	float3 p = pow(value, 0.159302f);
	return pow((0.835938f + 18.8516f * p) / (1.0f + 18.6875f * p), 78.8438f);
}

float3 ProcessTexel(float3 color) {
#ifdef MP_TONEMAPPING
	float maxL = asfloat(maxLuminace);
	// 不会产生分歧
	[branch]
	if (maxL > sdrWhiteLevel) {
		color = Tonemapping(color, maxL);
	} else {
		color /= sdrWhiteLevel;
	}
#endif
	
#if defined(MP_WCG) || defined(MP_HDR)
	// 来自 https://www.itu.int/rec/R-REC-BT.2087-0-201510-I
	static const float3x3 mat709to2020 = float3x3(
		0.6274f, 0.3293f, 0.0433f,
		0.0691f, 0.9195f, 0.0114f,
		0.0164f, 0.0880f, 0.8956f
	);
	color = mul(mat709to2020, color);
	
#ifdef MP_WCG
	return BT2020FromLinear(saturate(color));
#else
	// scRGB 的 1.0 表示 80 尼特；max 用于防止将负值传入 pow
	return PQFromLinear(max(color * (80.0f / 10000.0f), 0.0f));
#endif
	
#else
	return EncodeSrgb(saturate(color));
#endif
}

[numthreads(8, 8, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
	uint2 gxy = (gid.xy << 4) + (tid.xy << 1);
	
	// 如果宽度越界会把数据写入到错误的位置，高度越界则无关紧要
    if (gxy.x >= texWidth) {
		return;
	}
	
	float2 tpos = (gxy + 1) * inputPt;
	// w z
	// x y
	float4 sr = inputTex.GatherRed(sam, tpos);
	float4 sg = inputTex.GatherGreen(sam, tpos);
	float4 sb = inputTex.GatherBlue(sam, tpos);
	
    uint offset1 = (gxy.y * texWidth + gxy.x) * 3;
    uint offset2 = offset1 + texWidth * 3;
	
	float3 c = ProcessTexel(float3(sr.w, sg.w, sb.w));
	outputBuffer[offset1++] = c.r;
	outputBuffer[offset1++] = c.g;
	outputBuffer[offset1++] = c.b;
    c = ProcessTexel(float3(sr.x, sg.x, sb.x));
    outputBuffer[offset2++] = c.r;
    outputBuffer[offset2++] = c.g;
    outputBuffer[offset2++] = c.b;
	
    if (gxy.x + 1 >= texWidth) {
        return;
    }
	
	c = ProcessTexel(float3(sr.z, sg.z, sb.z));
	outputBuffer[offset1++] = c.r;
	outputBuffer[offset1++] = c.g;
	outputBuffer[offset1] = c.b;
	c = ProcessTexel(float3(sr.y, sg.y, sb.y));
	outputBuffer[offset2++] = c.r;
	outputBuffer[offset2++] = c.g;
	outputBuffer[offset2] = c.b;
}
