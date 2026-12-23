#include "Common.hlsli"

cbuffer RootConstants : register(b0) {
	uint texWidth;
	uint rowPitch;
	float2 inputPt;
#ifdef MP_TONEMAPPING
	float sdrWhiteLevel;
#endif
};

#ifdef MP_TONEMAPPING
cbuffer StatisticsConstants : register(b1) {
	uint maxChromaDist;
	uint maxLuminace;
};
#endif

Texture2D<float4> inputTex : register(t0);
RWByteAddressBuffer outputBuffer : register(u0);

SamplerState sam : register(s0);

#ifdef MP_TONEMAPPING

static const float CHROMA_DIST_THRESHOLD = 0.8;
static const float3 ACES_RGC_THR = float3(0.815, 0.803, 0.880);
static const float ACES_RGC_PWR = 1.2;
static const float3 ACES_RGC_SCL = float3(0.32730242, 0.28593797, 0.14682106);

float3 Tonemapping(float3 color) {
	float maxC = asfloat(maxChromaDist);
	// 存在 sRGB 外的颜色时才执行色调映射
	if (maxC > 1.0 + 1e-3) {
		float maxChannel = max(color.r, max(color.g, color.b));
		float3 distance = maxChannel - color;
		float3 distanceRatio = distance / max(maxChannel, 1e-6);
		
        float3 distanceRatioDelta = distanceRatio - ACES_RGC_THR;
        float3 maxC3 = maxC - ACES_RGC_THR;
		//float3 newRatio = ACES_RGC_THR + distanceRatioDelta * (1 - ACES_RGC_THR + distanceRatioDelta * (1 - ACES_RGC_THR) * (1 - ACES_RGC_THR) / (maxC3 * maxC3)) / (distanceRatioDelta + 1 - ACES_RGC_THR);
        float3 newRatio = ACES_RGC_THR + distanceRatioDelta / pow(1.0 + pow(max(distanceRatioDelta / ACES_RGC_SCL, 1e-7), ACES_RGC_PWR), 1.0 / ACES_RGC_PWR);
        newRatio = lerp(distanceRatio, newRatio, step(ACES_RGC_THR, distanceRatio));
		color = maxChannel * (1 - newRatio);
	}
	
#ifdef MP_TONEMAPPING_HDR
	float maxL = asfloat(maxLuminace);
	if (maxL > sdrWhiteLevel) {
		// reinhard
		color *= (1 + color * sdrWhiteLevel / (maxL * maxL)) / (color + sdrWhiteLevel);
	} else {
		color /= sdrWhiteLevel;
	}
#endif
	
	return color;
}
#endif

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

float3 ProcessPixel(float3 color) {
#ifdef MP_TONEMAPPING
	color = Tonemapping(color);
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

void Store2Pixels(uint address, float3 c1, float3 c2) {
	uint3 u1 = uint3(c1 * 65535 + 0.5);
	uint3 u2 = uint3(c2 * 65535 + 0.5);
	
	// 把两个像素打包成 uint3
	outputBuffer.Store3(address, uint3(
		u1.r | (u1.g << 16),
		u1.b | (u2.r << 16),
		u2.g | (u2.b << 16)
	));
}

[numthreads(32, 2, 1)]
void main(uint3 tid : SV_GroupThreadID, uint3 gid : SV_GroupID) {
	// 每组写入 64x4 以提高缓存利用率，此时可以连续写入 64 * 6 = 384 个字节，
	// 刚好三个缓存行。
	uint2 gxy = (gid.xy << uint2(6, 2)) + (tid.xy << 1);
	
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
	
	float3 c1 = ProcessPixel(float3(sr.w, sg.w, sb.w));
	float3 c2 = ProcessPixel(float3(sr.z, sg.z, sb.z));
	float3 c3 = ProcessPixel(float3(sr.x, sg.x, sb.x));
	float3 c4 = ProcessPixel(float3(sr.y, sg.y, sb.y));
	
	// 每像素 6 个字节
	uint offset = gxy.y * rowPitch + gxy.x * 6;
	Store2Pixels(offset, c1, c2);
	Store2Pixels(offset + rowPitch, c3, c4);
}
