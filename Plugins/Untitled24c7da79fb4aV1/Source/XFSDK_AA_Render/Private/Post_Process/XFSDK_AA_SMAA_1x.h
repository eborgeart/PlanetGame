// Andriy Kalysh - 2025. All Rights Reserved.
// SMAA - https://github.com/iryoku/smaa

#pragma once

#include "CoreMinimal.h"
#include "RendererInterface.h"
#include "ShaderCompilerCore.h"
#include "RenderGraphBuilder.h"
#include "PostProcess/PostProcessMaterial.h"
#include "GlobalShader.h"
#include "ShaderPermutation.h"

#include "XFSDK_AA_Screen_Pass_Metrics.h"

class FViewInfo;

bool XFSDK_AA_SMAA_ShouldCompileFP16Permutation(EShaderPlatform Platform, bool bFP16Permutation);

extern TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAAEnable;

class FXFSDK_AA_SMAAEdgeDetectionCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAAEdgeDetectionCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAAEdgeDetectionCS, FGlobalShader);

	class FFP16Dim : SHADER_PERMUTATION_BOOL("XFSDK_AA_FP16");
	class FEdgeModeDim : SHADER_PERMUTATION_BOOL("SMAA_EDGE_MODE");
	using FPermutationDomain = TShaderPermutationDomain<FFP16Dim, FEdgeModeDim>;

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputSceneColor)
	SHADER_PARAMETER_SAMPLER(SamplerState, PointTextureSampler)
	SHADER_PARAMETER_SAMPLER(SamplerState, BilinearTextureSampler)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepthTexture)
	SHADER_PARAMETER(FVector4f, ViewportMetrics)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(float, PredicationThreshold)
	SHADER_PARAMETER(float, PredicationScale)
	SHADER_PARAMETER(float, PredicationStrength)
	SHADER_PARAMETER(int32, PredicationEnabled)
	SHADER_PARAMETER(int32, HDREdgeDetection)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, EdgesTexture)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		const FPermutationDomain PermutationVector(Parameters.PermutationId);

		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5) &&
		       XFSDK_AA_SMAA_ShouldCompileFP16Permutation(Parameters.Platform, PermutationVector.Get<FFP16Dim>());
	}

	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& OutEnvironment)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, OutEnvironment);

		if (FPermutationDomain(Parameters.PermutationId).Get<FFP16Dim>())
			OutEnvironment.CompilerFlags.Add(CFLAG_AllowRealTypes);
	}
};

class FXFSDK_AA_SMAABlendingWeightCalculationCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAABlendingWeightCalculationCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAABlendingWeightCalculationCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputEdges)
	SHADER_PARAMETER_TEXTURE(Texture2D, AreaTexture)
	SHADER_PARAMETER_TEXTURE(Texture2D, SearchTexture)
	SHADER_PARAMETER_SAMPLER(SamplerState, PointTextureSampler)
	SHADER_PARAMETER_SAMPLER(SamplerState, BilinearTextureSampler)
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, BlendTexture)
	SHADER_PARAMETER(FVector4f, ViewportMetrics)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(float, MaxSearchSteps)
	SHADER_PARAMETER(FVector4f, SubsampleIndices)
	SHADER_PARAMETER(float, MaxDiagonalSearchSteps)
	SHADER_PARAMETER(float, NormalisedCornerRounding)
	SHADER_PARAMETER(int32, DisableDiag)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

class FXFSDK_AA_SMAANeighborhoodBlendingCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAANeighborhoodBlendingCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAANeighborhoodBlendingCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneColour)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputBlend)
	SHADER_PARAMETER_SAMPLER(SamplerState, BilinearTextureSampler)
	SHADER_PARAMETER_SAMPLER(SamplerState, PointTextureSampler)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(FVector4f, ViewportMetrics)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, FinalFrame)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

#if !UE_BUILD_SHIPPING

class FXFSDK_AA_SMAADebugEdgesCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAADebugEdgesCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAADebugEdgesCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputEdges)
	SHADER_PARAMETER_SAMPLER(SamplerState, PointTextureSampler)
	SHADER_PARAMETER(FVector4f, ViewportMetrics)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, FinalFrame)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

class FXFSDK_AA_SMAADebugBlendWeightsCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAADebugBlendWeightsCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAADebugBlendWeightsCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputBlend)
	SHADER_PARAMETER_SAMPLER(SamplerState, PointTextureSampler)
	SHADER_PARAMETER(FVector4f, ViewportMetrics)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, FinalFrame)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

#endif

struct XFSDK_AA_SMAA_Outputs
{
	FScreenPassTexture SceneColor;
};

struct XFSDK_AA_SMAA_Inputs
{
	FScreenPassRenderTarget OverrideOutput;
	FScreenPassTexture SceneColor;
	XFSDK_AA_Screen_Pass_Metrics_View_Metrics ViewMetrics;
	FScreenPassTexture SceneDepth;
	FVector4f SubsampleIndices = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);
};

XFSDK_AA_SMAA_Outputs XFSDK_AA_SMAA_AddPass(FRDGBuilder& GraphBuilder, const FViewInfo& View, const XFSDK_AA_SMAA_Inputs& Inputs);
