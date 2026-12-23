// Andriy Kalysh - 2026. All Rights Reserved.

#include "XFSDK_AA_SMAA_1x.h"
#include "XFSDK_AA_Diagnostics.h"
#include "XFSDK_AA_Render_Stats.h"

#include "GlobalShader.h"
#include "ScenePrivate.h"
#include "TextureResource.h"
#include "RenderGraphUtils.h"

#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "RHIGlobals.h"
#include "ShaderCore.h"

IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAAEdgeDetectionCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_1x.usf", "EdgeDetectionCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAABlendingWeightCalculationCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_1x.usf", "BlendWeightingCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAANeighborhoodBlendingCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_1x.usf", "NeighbourhoodBlendingCS", SF_Compute);

#if !UE_BUILD_SHIPPING
IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAADebugEdgesCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_1x.usf", "DebugEdgesCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAADebugBlendWeightsCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_1x.usf", "DebugBlendWeightsCS", SF_Compute);
#endif

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAAEnable(
    TEXT("x_smaa_mode"),
    0,
    TEXT("Anti-aliasing / temporal filtering mode.\n")
        TEXT(" 0 = Disabled\n")
            TEXT(" 1 = SMAA\n")
                TEXT(" 2 = SMAA 2TX\n"),
    ECVF_RenderThreadSafe);

#if !UE_BUILD_SHIPPING
TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAADebug(
    TEXT("x_smaa_debug"),
    0,
    TEXT("0 = No debug, 1 = Show edges, 2 = Show blend weights"),
    ECVF_RenderThreadSafe);
#endif

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAADisableDiag(
    TEXT("x_smaa_disable_diag"),
    0,
    TEXT("0 = Diagonal detection enabled (default), 1 = Disabled (faster, lower quality on slanted edges)"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAACornerRounding(
    TEXT("x_smaa_corner_rounding"),
    0.25f,
    TEXT("Normalized corner rounding factor (0.0 = max sharpness/no rounding, 1.0 = no corners detected)"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAAMaxSearchSteps(
    TEXT("x_smaa_max_search_steps"),
    32.0f,
    TEXT("Max edge search steps (16=low, 32=medium, 64=ultra). Higher = better quality on long edges, more GPU cost."),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAAMaxDiagSearchSteps(
    TEXT("x_smaa_max_diag_search_steps"),
    16.0f,
    TEXT("Max diagonal search steps (8=low, 16=medium, 20=high). Ignored if DiagDetection disabled."),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAAPredicationEnable(
    TEXT("x_smaa_predication"), 1,
    TEXT("0 = Disabled, 1 = Use depth to improve edge detection"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAAPredicationThreshold(
    TEXT("x_smaa_predication_threshold"), 0.01f,
    TEXT("Depth delta threshold for predication"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAAPredicationScale(
    TEXT("x_smaa_predication_scale"), 2.0f,
    TEXT("Global threshold scale when predication active [1,5]"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAAPredicationStrength(
    TEXT("x_smaa_predication_strength"), 0.4f,
    TEXT("Local threshold reduction at depth edges [0,1]"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAAHDREdgeDetection(
    TEXT("x_smaa_hdr_edge_detection"), 1,
    TEXT("0 = Raw HDR deltas, 1 = Tonemap before edge detection"),
    ECVF_RenderThreadSafe);

static TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAAFP16(
    TEXT("x_smaa_fp16"), 1,
    TEXT("16-bit ALU in SMAA edge detection where the GPU supports native 16-bit math. Only used with x_smaa_hdr_edge_detection 1,")
        TEXT("whose tonemapped colours stay below 1. 0 = 32-bit, for A/B comparison."),
    ECVF_RenderThreadSafe);

// XFSDK_AA plugin XFSDK_AA_AntiAliasing.cpp, after TSR FTSRShader::Supports16BitVALU (UE-254365): no 16-bit permutations on Vulkan.
static ERHIFeatureSupport XFSDK_AA_SMAA_GetFP16Support(const EShaderPlatform Platform)
{
	if (IsVulkanPlatform(Platform))
		return ERHIFeatureSupport::Unsupported;

	return FDataDrivenShaderPlatformInfo::GetSupportsRealTypes(Platform);
}

bool XFSDK_AA_SMAA_ShouldCompileFP16Permutation(const EShaderPlatform Platform, const bool bFP16Permutation)
{
	return !bFP16Permutation || XFSDK_AA_SMAA_GetFP16Support(Platform) != ERHIFeatureSupport::Unsupported;
}

static bool XFSDK_AA_SMAA_UseFP16(const EShaderPlatform Platform)
{
	const ERHIFeatureSupport Support = XFSDK_AA_SMAA_GetFP16Support(Platform);

	if (Support == ERHIFeatureSupport::Unsupported || XFSDK_AA_CVarSMAAFP16.GetValueOnRenderThread() == 0)
		return false;

	return Support == ERHIFeatureSupport::RuntimeGuaranteed || GRHIGlobals.SupportsNative16BitOps;
}

XFSDK_AA_SMAA_Outputs XFSDK_AA_SMAA_AddPass(FRDGBuilder& GraphBuilder, const FViewInfo& View, const XFSDK_AA_SMAA_Inputs& Inputs)
{
	if (!XFSDK_AA_VALIDATE(Inputs.SceneColor.IsValid()))
		return XFSDK_AA_SMAA_Outputs();

	const bool bSMAATexturesValid = GEngine != nullptr &&
	                                GEngine->SMAAAreaTexture != nullptr &&
	                                GEngine->SMAASearchTexture != nullptr &&
	                                GEngine->SMAAAreaTexture->GetResource() != nullptr &&
	                                GEngine->SMAASearchTexture->GetResource() != nullptr;
	if (!XFSDK_AA_VALIDATE_STATUS(bSMAATexturesValid, XFSDK_AA_Status_Fail))
	{
		XFSDK_AA_SMAA_Outputs Outputs;
		Outputs.SceneColor = Inputs.SceneColor;
		return Outputs;
	}

	check(Inputs.ViewMetrics.IsValid());

	const FIntPoint ViewOffset = Inputs.ViewMetrics.ViewOffset;
	const FIntPoint ViewSize = Inputs.ViewMetrics.ViewSize;
	const FIntPoint TextureExtent = Inputs.ViewMetrics.TextureExtent;
	const FVector4f RTMetrics = Inputs.ViewMetrics.TextureMetrics;

	FGlobalShaderMap* ShaderMap = View.ShaderMap;

	SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAA);
	TRACE_CPUPROFILER_EVENT_SCOPE(XFSDK_AA_SMAA);
	RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAA, "XFSDK_AA SMAA Spatial %dx%d", ViewSize.X, ViewSize.Y);

	FRDGTextureDesc OutputDesc = Inputs.SceneColor.Texture->Desc;
	OutputDesc.Flags |= TexCreate_UAV;
	OutputDesc.Flags &= ~(TexCreate_RenderTargetable | TexCreate_FastVRAM);
	OutputDesc.ClearValue = FClearValueBinding(FLinearColor::Black);
	FRDGTextureRef OutputTexture = GraphBuilder.CreateTexture(OutputDesc, TEXT("SMAA.Output"));

	XFSDK_AA_SMAA_Outputs Outputs;
	FRDGTextureRef EdgesTexture;
	{
		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAAEdges);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAAEdges, "XFSDK_AA SMAA Edge Detection");

		FRDGTextureDesc EdgeTexDesc = FRDGTextureDesc::Create2D(TextureExtent, PF_R8G8B8A8, FClearValueBinding(FLinearColor::Transparent), TexCreate_ShaderResource | TexCreate_UAV);
		EdgesTexture = GraphBuilder.CreateTexture(EdgeTexDesc, TEXT("SMAA.EdgesTexture"));
		AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(EdgesTexture), FLinearColor(0.f, 0.f, 0.f, 0.f));

		FXFSDK_AA_SMAAEdgeDetectionCS::FParameters* PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAAEdgeDetectionCS::FParameters>();
		PassParameters->InputSceneColor = Inputs.SceneColor.Texture;
		PassParameters->PointTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->BilinearTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->ViewportMetrics = RTMetrics;
		PassParameters->ViewOffset = ViewOffset;
		PassParameters->ViewSize = ViewSize;
		PassParameters->EdgesTexture = GraphBuilder.CreateUAV(EdgesTexture);
		const bool bTemporal = XFSDK_AA_CVarSMAAEnable.GetValueOnRenderThread() == 2;
		const bool bPredication = !bTemporal && XFSDK_AA_CVarSMAAPredicationEnable.GetValueOnRenderThread() != 0 && Inputs.SceneDepth.IsValid();
		PassParameters->PredicationEnabled = bPredication ? 1 : 0;
		PassParameters->SceneDepthTexture = bPredication ? Inputs.SceneDepth.Texture : GraphBuilder.RegisterExternalTexture(GSystemTextures.BlackDummy);
		PassParameters->PredicationThreshold = XFSDK_AA_CVarSMAAPredicationThreshold.GetValueOnRenderThread();
		PassParameters->PredicationScale = XFSDK_AA_CVarSMAAPredicationScale.GetValueOnRenderThread();
		PassParameters->PredicationStrength = XFSDK_AA_CVarSMAAPredicationStrength.GetValueOnRenderThread();
		PassParameters->HDREdgeDetection = XFSDK_AA_CVarSMAAHDREdgeDetection.GetValueOnRenderThread();

		FXFSDK_AA_SMAAEdgeDetectionCS::FPermutationDomain PermutationVector;
		PermutationVector.Set<FXFSDK_AA_SMAAEdgeDetectionCS::FFP16Dim>(PassParameters->HDREdgeDetection != 0 && XFSDK_AA_SMAA_UseFP16(View.GetShaderPlatform()));
		PermutationVector.Set<FXFSDK_AA_SMAAEdgeDetectionCS::FEdgeModeDim>(bTemporal);

		TShaderMapRef<FXFSDK_AA_SMAAEdgeDetectionCS> ComputeShader(ShaderMap, PermutationVector);
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.EdgeDetection"), ComputeShader, PassParameters, FComputeShaderUtils::GetGroupCount(ViewSize, FIntPoint(8, 8)));
	}

#if !UE_BUILD_SHIPPING
	{
		const int32 DebugMode = XFSDK_AA_CVarSMAADebug.GetValueOnRenderThread();
		if (DebugMode == 1)
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAADebug);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAADebug, "XFSDK_AA SMAA Debug Edges");

			FXFSDK_AA_SMAADebugEdgesCS::FParameters* PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAADebugEdgesCS::FParameters>();
			PassParameters->InputEdges = EdgesTexture;
			PassParameters->PointTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			PassParameters->ViewportMetrics = RTMetrics;
			PassParameters->ViewOffset = ViewOffset;
			PassParameters->ViewSize = ViewSize;
			PassParameters->FinalFrame = GraphBuilder.CreateUAV(OutputTexture);

			TShaderMapRef<FXFSDK_AA_SMAADebugEdgesCS> ComputeShader(ShaderMap);
			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.DebugEdges"), ComputeShader, PassParameters, FComputeShaderUtils::GetGroupCount(ViewSize, FIntPoint(8, 8)));

			Outputs.SceneColor = FScreenPassTexture(OutputTexture, Inputs.SceneColor.ViewRect);
			return Outputs;
		}
	}
#endif

	FRDGTextureRef BlendTexture;
	{
		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAAWeights);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAAWeights, "XFSDK_AA SMAA Blend Weights");

		FRDGTextureDesc BlendTexDesc = FRDGTextureDesc::Create2D(TextureExtent, PF_R8G8B8A8, FClearValueBinding(FLinearColor::Transparent), TexCreate_ShaderResource | TexCreate_UAV);
		BlendTexture = GraphBuilder.CreateTexture(BlendTexDesc, TEXT("SMAA.BlendTexture"));
		AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(BlendTexture), FLinearColor(0.f, 0.f, 0.f, 0.f));

		FXFSDK_AA_SMAABlendingWeightCalculationCS::FParameters* PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAABlendingWeightCalculationCS::FParameters>();
		PassParameters->InputEdges = EdgesTexture;
		PassParameters->AreaTexture = GEngine->SMAAAreaTexture->GetResource()->TextureRHI;
		PassParameters->SearchTexture = GEngine->SMAASearchTexture->GetResource()->TextureRHI;
		PassParameters->PointTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->BilinearTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->ViewportMetrics = RTMetrics;
		PassParameters->ViewOffset = ViewOffset;
		PassParameters->ViewSize = ViewSize;
		PassParameters->View = View.ViewUniformBuffer;
		PassParameters->DisableDiag = XFSDK_AA_CVarSMAADisableDiag.GetValueOnRenderThread();
		PassParameters->NormalisedCornerRounding = XFSDK_AA_CVarSMAACornerRounding.GetValueOnRenderThread();
		PassParameters->MaxSearchSteps = XFSDK_AA_CVarSMAAMaxSearchSteps.GetValueOnRenderThread();
		PassParameters->MaxDiagonalSearchSteps = XFSDK_AA_CVarSMAAMaxDiagSearchSteps.GetValueOnRenderThread();
		PassParameters->BlendTexture = GraphBuilder.CreateUAV(BlendTexture);
		PassParameters->SubsampleIndices = Inputs.SubsampleIndices;

		TShaderMapRef<FXFSDK_AA_SMAABlendingWeightCalculationCS> ComputeShader(ShaderMap);
		const FIntVector BlendGroupCount = FComputeShaderUtils::GetGroupCount(ViewSize, FIntPoint(8, 8));
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.BlendingWeightCalculation"), ComputeShader, PassParameters, BlendGroupCount);
	}

#if !UE_BUILD_SHIPPING
	{
		const int32 DebugMode = XFSDK_AA_CVarSMAADebug.GetValueOnRenderThread();
		if (DebugMode == 2)
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAADebug);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAADebug, "XFSDK_AA SMAA Debug Weights");

			FXFSDK_AA_SMAADebugBlendWeightsCS::FParameters* PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAADebugBlendWeightsCS::FParameters>();
			PassParameters->InputBlend = BlendTexture;
			PassParameters->PointTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			PassParameters->ViewportMetrics = RTMetrics;
			PassParameters->ViewOffset = ViewOffset;
			PassParameters->ViewSize = ViewSize;
			PassParameters->FinalFrame = GraphBuilder.CreateUAV(OutputTexture);

			TShaderMapRef<FXFSDK_AA_SMAADebugBlendWeightsCS> ComputeShader(ShaderMap);
			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.DebugBlendWeights"), ComputeShader, PassParameters, FComputeShaderUtils::GetGroupCount(ViewSize, FIntPoint(8, 8)));

			Outputs.SceneColor = FScreenPassTexture(OutputTexture, Inputs.SceneColor.ViewRect);
			return Outputs;
		}
	}
#endif

	{
		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAABlend);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAABlend, "XFSDK_AA SMAA Neighborhood Blend");

		FXFSDK_AA_SMAANeighborhoodBlendingCS::FParameters* PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAANeighborhoodBlendingCS::FParameters>();
		PassParameters->SceneColour = Inputs.SceneColor.Texture;
		PassParameters->InputBlend = BlendTexture;
		PassParameters->BilinearTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->PointTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		PassParameters->ViewportMetrics = RTMetrics;
		PassParameters->ViewOffset = ViewOffset;
		PassParameters->ViewSize = ViewSize;
		PassParameters->FinalFrame = GraphBuilder.CreateUAV(OutputTexture);
		TShaderMapRef<FXFSDK_AA_SMAANeighborhoodBlendingCS> ComputeShader(ShaderMap);
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.NeighborhoodBlending"), ComputeShader, PassParameters, FComputeShaderUtils::GetGroupCount(ViewSize, FIntPoint(8, 8)));
	}

	Outputs.SceneColor = FScreenPassTexture(OutputTexture, Inputs.SceneColor.ViewRect);
	return Outputs;
}
