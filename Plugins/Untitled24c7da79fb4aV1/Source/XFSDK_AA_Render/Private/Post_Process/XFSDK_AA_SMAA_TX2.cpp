// Andriy Kalysh - 2026. All Rights Reserved.

#include "Post_Process/XFSDK_AA_SMAA_TX2.h"
#include "Post_Process/XFSDK_AA_SMAA_1x.h"
#include "XFSDK_AA_Diagnostics.h"
#include "XFSDK_AA_Render_Stats.h"

#include "ScreenPass.h"
#include "GlobalShader.h"
#include "ScenePrivate.h"
#include "TemporalUpscaler.h"
#include "RenderGraphUtils.h"
#include "RenderGraphBuilder.h"
#include "SystemTextures.h"

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAATX2VelocityDilation(
    TEXT("x_smaa_tx2_velocity_dilation"),
    1,
    TEXT("Select motion from the closest surface in a 3x3 depth neighborhood.\n")
        TEXT(" 0 = Center sample, 1 = Foreground dilation (helps thin moving foliage)\n"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAATX2HistoryWeight(
    TEXT("x_smaa_tx2_history_weight"),
    1,
    TEXT("How the previous frame is weighted. The two jitter phases only cancel at an exact 50/50 blend.\n")
        TEXT(" 0 = CE3: fades out with absolute motion (thin foliage flickers while the camera or wind moves)\n")
            TEXT(" 1 = SMAA reprojection: 50/50 unless the history surface moved differently (default)"),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAATX2VelocityRejection(
    TEXT("x_smaa_tx2_velocity_rejection"),
    1.0f,
    TEXT("History weight 1: object motion difference, in pixels, at which the history is fully rejected.\n")
        TEXT("Camera motion is excluded, so static geometry always keeps the 50/50 blend."),
    ECVF_RenderThreadSafe);

TAutoConsoleVariable<float> XFSDK_AA_CVarSMAATX2RCASIntensity(
    TEXT("x_smaa_tx2_rcas_intensity"),
    0.0f,
    TEXT("Optional RCAS after the SMAA TX2 resolve.\n")
        TEXT(" 0 = Off\n")
            TEXT(" (0,1] = FidelityFX RCAS range, 1 is the strongest non-clipping sharpening\n")
                TEXT(" (1,2] = Overshoots the non-clipping bound by this factor"),
    ECVF_RenderThreadSafe);

#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
TAutoConsoleVariable<int32> XFSDK_AA_CVarSMAATX2Debug(
    TEXT("x_smaa_tx2_debug"),
    0,
    TEXT("SMAA TX2 debug mode, skips RCAS.\n")
        TEXT(" 0 = Off\n")
            TEXT(" 1 = History weight (0.5 = full 50/50 blend)\n")
                TEXT(" 2 = Reprojection classification: yellow no history, magenta invalid, red outside history, blue object\n")
                    TEXT("     velocity, white camera reprojection\n")
                        TEXT(" 3 = Current / previous difference (x8)\n"),
    ECVF_RenderThreadSafe);
#endif

namespace XFSDK_AA_TEMPORAL_UPSCALER
{
const TCHAR* GetSMAAT2xDebugName()
{
	return TEXT("XFSDK_AA.SMAA.TX2");
}

class FXFSDK_AA_SMAATX2History : public UE::Renderer::Private::ITemporalUpscaler::IHistory, public FRefCountedObject
{

public:
	const TCHAR* GetDebugName() const override
	{
		return GetSMAAT2xDebugName();
	}

	uint64 GetGPUSizeBytes() const override
	{
		uint64 Size = 0;

		if (SpatialColor.IsValid())
			Size += SpatialColor->ComputeMemorySize();

		if (ObjectMotion.IsValid())
			Size += ObjectMotion->ComputeMemorySize();

		return Size;
	}

	void AddRef() const override
	{
		FRefCountedObject::AddRef();
	}
	FReturnedRefCountValue Release() const override
	{
		return FRefCountedObject::Release();
	}
	FReturnedRefCountValue GetRefCount() const override
	{
		return FRefCountedObject::GetRefCount();
	}

	TRefCountPtr<IPooledRenderTarget> SpatialColor;
	TRefCountPtr<IPooledRenderTarget> ObjectMotion;
	FIntRect ViewRect;
	FIntPoint ReferenceBufferSize = FIntPoint::ZeroValue;
	FVector2f TemporalJitterPixels = FVector2f::ZeroVector;
	float PreExposure = 1.0f;
};

class FXFSDK_AA_SMAATX2ResolveCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAATX2ResolveCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAATX2ResolveCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentVelocity)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, PreviousColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentDepth)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float2>, PreviousObjectMotion)
	SHADER_PARAMETER_SAMPLER(SamplerState, BilinearClampSampler)
	SHADER_PARAMETER(FVector4f, ScreenPosToHistoryUV)
	SHADER_PARAMETER(FVector4f, HistoryUVMinMax)
	SHADER_PARAMETER(FVector2f, CurrentJitterPixels)
	SHADER_PARAMETER(FVector2f, PreviousJitterPixels)
	SHADER_PARAMETER(FVector2f, CurrentTextureInvSize)
	SHADER_PARAMETER(FVector2f, HistoryTextureInvSize)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(float, CurrentPreExposure)
	SHADER_PARAMETER(float, PreviousPreExposure)
	SHADER_PARAMETER(uint32, ValidHistory)
	SHADER_PARAMETER(uint32, VelocityDilation)
	SHADER_PARAMETER(uint32, HistoryWeightMode)
	SHADER_PARAMETER(float, InvVelocityRejectionPixels)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputColor)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float2>, OutputObjectMotion)
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAATX2ResolveCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_TX2.usf", "SMAATX2ResolveCS", SF_Compute);

class FXFSDK_AA_SMAATX2RCASCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAATX2RCASCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAATX2RCASCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, InputSceneColor)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(float, Sharpness)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputTexture)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAATX2RCASCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_RCAS.usf", "RCASCS", SF_Compute);

#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)

class FXFSDK_AA_SMAATX2DebugCS : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FXFSDK_AA_SMAATX2DebugCS);
	SHADER_USE_PARAMETER_STRUCT(FXFSDK_AA_SMAATX2DebugCS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentVelocity)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, PreviousColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurrentDepth)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float2>, PreviousObjectMotion)
	SHADER_PARAMETER_SAMPLER(SamplerState, BilinearClampSampler)
	SHADER_PARAMETER(FVector4f, ScreenPosToHistoryUV)
	SHADER_PARAMETER(FVector4f, HistoryUVMinMax)
	SHADER_PARAMETER(FVector2f, CurrentJitterPixels)
	SHADER_PARAMETER(FVector2f, PreviousJitterPixels)
	SHADER_PARAMETER(FVector2f, CurrentTextureInvSize)
	SHADER_PARAMETER(FVector2f, HistoryTextureInvSize)
	SHADER_PARAMETER(FIntPoint, ViewOffset)
	SHADER_PARAMETER(FIntPoint, ViewSize)
	SHADER_PARAMETER(float, CurrentPreExposure)
	SHADER_PARAMETER(float, PreviousPreExposure)
	SHADER_PARAMETER(uint32, ValidHistory)
	SHADER_PARAMETER(uint32, VelocityDilation)
	SHADER_PARAMETER(uint32, HistoryWeightMode)
	SHADER_PARAMETER(float, InvVelocityRejectionPixels)
	SHADER_PARAMETER(uint32, DebugMode)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputColor)
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FXFSDK_AA_SMAATX2DebugCS, "/Plugin/XFSDK_AA_Post_Process/XFSDK_AA_SMAA_TX2.usf", "SMAATX2DebugCS", SF_Compute);

#endif

class FXFSDK_AA_SMAATemporalUpscaler : public UE::Renderer::Private::ITemporalUpscaler
{
public:
	const TCHAR* GetDebugName() const override
	{
		return GetSMAAT2xDebugName();
	}

	FOutputs AddPasses(FRDGBuilder& GraphBuilder, const FSceneView& View, const FInputs& Inputs) const override
	{
		FOutputs FallbackOutputs;

		if (!XFSDK_AA_VALIDATE(View.bIsViewInfo))
			return FallbackOutputs;

		if (!XFSDK_AA_VALIDATE(Inputs.SceneColor.IsValid()))
			return FallbackOutputs;

		FallbackOutputs.FullRes = Inputs.SceneColor;

		if (!XFSDK_AA_VALIDATE(Inputs.SceneDepth.IsValid()) || !XFSDK_AA_VALIDATE(Inputs.SceneVelocity.IsValid()))
			return FallbackOutputs;

		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_PostProcess);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_PostProcess, "XFSDK_AA PostProcess");

		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAATX2);
		TRACE_CPUPROFILER_EVENT_SCOPE(XFSDK_AA_SMAATX2);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAATX2, "XFSDK_AA SMAA TX2");

		const FViewInfo& ViewInfo = static_cast<const FViewInfo&>(View);
		const FIntRect ViewRect = Inputs.SceneColor.ViewRect;
		const FIntPoint BufferSize = Inputs.SceneColor.Texture->Desc.Extent;

		XFSDK_AA_SMAA_Inputs SMAAInputs;

		SMAAInputs.SceneColor = Inputs.SceneColor;
		SMAAInputs.SceneDepth = Inputs.SceneDepth;
		SMAAInputs.ViewMetrics = XFSDK_AA_Screen_Pass_Metrics_Make_View_Metrics_Checked(ViewRect, BufferSize);
		SMAAInputs.SubsampleIndices = FVector4f::Zero();

		const FVector2f Jitter = Inputs.TemporalJitterPixels;

		if (FMath::IsNearlyEqual(FMath::Abs(Jitter.X), 0.25f, 1.e-4f) && FMath::IsNearlyEqual(Jitter.X, Jitter.Y, 1.e-4f))
		{
			const float Subsample = Jitter.X > 0.0f ? 1.0f : 2.0f;
			SMAAInputs.SubsampleIndices = FVector4f(Subsample, Subsample, Subsample, 0.0f);
		}

		const FScreenPassTexture SpatialColor = XFSDK_AA_SMAA_AddPass(GraphBuilder, ViewInfo, SMAAInputs).SceneColor;

		if (!XFSDK_AA_VALIDATE(SpatialColor.IsValid()))
			return FallbackOutputs;

		const FXFSDK_AA_SMAATX2History* PreviousHistory = nullptr;

		if (Inputs.PrevHistory.IsValid() && FCString::Strcmp(Inputs.PrevHistory->GetDebugName(), GetDebugName()) == 0)
			PreviousHistory = static_cast<const FXFSDK_AA_SMAATX2History*>(Inputs.PrevHistory.GetReference());

		const bool bValidHistory = PreviousHistory &&
		                           !ViewInfo.bCameraCut &&
		                           !ViewInfo.bPrevTransformsReset &&
		                           PreviousHistory->SpatialColor.IsValid() &&
		                           PreviousHistory->ObjectMotion.IsValid() &&
		                           PreviousHistory->ViewRect == ViewRect &&
		                           PreviousHistory->ReferenceBufferSize == BufferSize;

		const FIntRect HistoryRect = bValidHistory ? PreviousHistory->ViewRect : ViewRect;
		const FIntPoint HistorySize = bValidHistory ? PreviousHistory->ReferenceBufferSize : BufferSize;

		const float InvWidth = 1.0f / HistorySize.X;
		const float InvHeight = 1.0f / HistorySize.Y;

		const FVector4f ScreenPosToHistoryUV(HistoryRect.Width() * 0.5f * InvWidth, -HistoryRect.Height() * 0.5f * InvHeight,
		                                     (HistoryRect.Width() * 0.5f + HistoryRect.Min.X) * InvWidth, (HistoryRect.Height() * 0.5f + HistoryRect.Min.Y) * InvHeight);

		const FVector4f HistoryUVMinMax((HistoryRect.Min.X + 0.5f) * InvWidth, (HistoryRect.Min.Y + 0.5f) * InvHeight,
		                                (HistoryRect.Max.X - 0.5f) * InvWidth, (HistoryRect.Max.Y - 0.5f) * InvHeight);

		const FRDGTextureRef PreviousColor = bValidHistory ? GraphBuilder.RegisterExternalTexture(PreviousHistory->SpatialColor) : SpatialColor.Texture;

		FRDGTextureDesc OutputDesc = SpatialColor.Texture->Desc;

		OutputDesc.Flags |= TexCreate_UAV | TexCreate_ShaderResource;
		OutputDesc.Flags &= ~(TexCreate_RenderTargetable | TexCreate_FastVRAM);

		FRDGTextureRef OutputTexture = GraphBuilder.CreateTexture(OutputDesc, TEXT("SMAA.TX2.Output"));

		const FRDGTextureDesc ObjectMotionDesc = FRDGTextureDesc::Create2D(BufferSize, PF_G16R16F, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV);
		const FRDGTextureRef ObjectMotionTexture = GraphBuilder.CreateTexture(ObjectMotionDesc, TEXT("SMAA.TX2.ObjectMotion"));
		const FRDGTextureRef PreviousObjectMotion = bValidHistory ? GraphBuilder.RegisterExternalTexture(PreviousHistory->ObjectMotion) : GraphBuilder.RegisterExternalTexture(GSystemTextures.BlackDummy);

		const uint32 HistoryWeightMode = XFSDK_AA_CVarSMAATX2HistoryWeight.GetValueOnRenderThread() != 0 ? 1u : 0u;
		const float InvVelocityRejectionPixels = 1.0f / FMath::Max(XFSDK_AA_CVarSMAATX2VelocityRejection.GetValueOnRenderThread(), 0.01f);

		FXFSDK_AA_SMAATX2ResolveCS::FParameters* PassParameters;
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAATX2Resolve);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAATX2Resolve, "XFSDK_AA SMAA TX2 Resolve");

			PassParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAATX2ResolveCS::FParameters>();

			PassParameters->CurrentColor = SpatialColor.Texture;
			PassParameters->CurrentVelocity = Inputs.SceneVelocity.Texture;
			PassParameters->PreviousColor = PreviousColor;
			PassParameters->CurrentDepth = Inputs.SceneDepth.Texture;
			PassParameters->PreviousObjectMotion = PreviousObjectMotion;
			PassParameters->BilinearClampSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			PassParameters->ScreenPosToHistoryUV = ScreenPosToHistoryUV;
			PassParameters->HistoryUVMinMax = HistoryUVMinMax;
			PassParameters->CurrentJitterPixels = Inputs.TemporalJitterPixels;
			PassParameters->PreviousJitterPixels = bValidHistory ? PreviousHistory->TemporalJitterPixels : Inputs.TemporalJitterPixels;
			PassParameters->CurrentTextureInvSize = FVector2f(1.0f / static_cast<float>(BufferSize.X), 1.0f / static_cast<float>(BufferSize.Y));
			PassParameters->HistoryTextureInvSize = FVector2f(1.0f / static_cast<float>(HistorySize.X), 1.0f / static_cast<float>(HistorySize.Y));
			PassParameters->ViewOffset = ViewRect.Min;
			PassParameters->ViewSize = ViewRect.Size();
			PassParameters->CurrentPreExposure = Inputs.PreExposure;
			PassParameters->PreviousPreExposure = bValidHistory ? PreviousHistory->PreExposure : Inputs.PreExposure;
			PassParameters->ValidHistory = bValidHistory ? 1u : 0u;
			PassParameters->VelocityDilation = XFSDK_AA_CVarSMAATX2VelocityDilation.GetValueOnRenderThread() != 0 ? 1u : 0u;
			PassParameters->HistoryWeightMode = HistoryWeightMode;
			PassParameters->InvVelocityRejectionPixels = InvVelocityRejectionPixels;
			PassParameters->OutputColor = GraphBuilder.CreateUAV(OutputTexture);
			PassParameters->OutputObjectMotion = GraphBuilder.CreateUAV(ObjectMotionTexture);
			PassParameters->View = ViewInfo.ViewUniformBuffer;

			const TShaderMapRef<FXFSDK_AA_SMAATX2ResolveCS> ComputeShader(ViewInfo.ShaderMap);

			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.TX2.Resolve"), ComputeShader, PassParameters, FComputeShaderUtils::GetGroupCount(ViewRect.Size(), FIntPoint(8, 8)));
		}

		FRDGTextureRef FinalTexture = OutputTexture;

#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
		const int32 SMAATX2DebugMode = XFSDK_AA_CVarSMAATX2Debug.GetValueOnRenderThread();
#else
		const int32 SMAATX2DebugMode = 0;
#endif

		const float RCASIntensity = FMath::Clamp(XFSDK_AA_CVarSMAATX2RCASIntensity.GetValueOnRenderThread(), 0.0f, 2.0f);

		if (RCASIntensity > 0.0f && SMAATX2DebugMode == 0)
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAATX2RCAS);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAATX2RCAS, "XFSDK_AA SMAA TX2 RCAS");

			const FRDGTextureRef SharpenedTexture = GraphBuilder.CreateTexture(OutputDesc, TEXT("SMAA.TX2.RCAS"));

			FXFSDK_AA_SMAATX2RCASCS::FParameters* RCASParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAATX2RCASCS::FParameters>();

			RCASParameters->InputSceneColor = OutputTexture;
			RCASParameters->ViewOffset = ViewRect.Min;
			RCASParameters->ViewSize = ViewRect.Size();
			// (0,1] follows FidelityFX's stop mapping (4 stops down to 0); above 1 the factor scales the lobe directly.
			RCASParameters->Sharpness = RCASIntensity <= 1.0f ? FMath::Exp2(4.0f * (RCASIntensity - 1.0f)) : RCASIntensity;
			RCASParameters->OutputTexture = GraphBuilder.CreateUAV(SharpenedTexture);

			const TShaderMapRef<FXFSDK_AA_SMAATX2RCASCS> RCASShader(ViewInfo.ShaderMap);

			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.TX2.RCAS"), RCASShader, RCASParameters, FComputeShaderUtils::GetGroupCount(ViewRect.Size(), FIntPoint(8, 8)));

			FinalTexture = SharpenedTexture;
		}

#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)

		if (SMAATX2DebugMode != 0)
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_SMAATX2Debug);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_SMAATX2Debug, "XFSDK_AA SMAA TX2 Debug");

			FRDGTextureDesc DebugDesc = OutputDesc;
			FRDGTextureRef DebugTexture = GraphBuilder.CreateTexture(DebugDesc, TEXT("SMAA.TX2.Debug"));

			FXFSDK_AA_SMAATX2DebugCS::FParameters* DebugParameters = GraphBuilder.AllocParameters<FXFSDK_AA_SMAATX2DebugCS::FParameters>();

			DebugParameters->CurrentColor = SpatialColor.Texture;
			DebugParameters->CurrentVelocity = Inputs.SceneVelocity.Texture;
			DebugParameters->PreviousColor = PreviousColor;
			DebugParameters->CurrentDepth = Inputs.SceneDepth.Texture;
			DebugParameters->PreviousObjectMotion = PreviousObjectMotion;
			DebugParameters->BilinearClampSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			DebugParameters->ScreenPosToHistoryUV = ScreenPosToHistoryUV;
			DebugParameters->HistoryUVMinMax = HistoryUVMinMax;
			DebugParameters->CurrentJitterPixels = Inputs.TemporalJitterPixels;
			DebugParameters->PreviousJitterPixels = bValidHistory ? PreviousHistory->TemporalJitterPixels : Inputs.TemporalJitterPixels;
			DebugParameters->CurrentTextureInvSize = FVector2f(1.0f / static_cast<float>(BufferSize.X), 1.0f / static_cast<float>(BufferSize.Y));
			DebugParameters->HistoryTextureInvSize = FVector2f(1.0f / static_cast<float>(HistorySize.X), 1.0f / static_cast<float>(HistorySize.Y));
			DebugParameters->ViewOffset = ViewRect.Min;
			DebugParameters->ViewSize = ViewRect.Size();
			DebugParameters->CurrentPreExposure = Inputs.PreExposure;
			DebugParameters->PreviousPreExposure = bValidHistory ? PreviousHistory->PreExposure : Inputs.PreExposure;
			DebugParameters->ValidHistory = bValidHistory ? 1u : 0u;
			DebugParameters->VelocityDilation = PassParameters->VelocityDilation;
			DebugParameters->HistoryWeightMode = HistoryWeightMode;
			DebugParameters->InvVelocityRejectionPixels = InvVelocityRejectionPixels;
			DebugParameters->DebugMode = static_cast<uint32>(SMAATX2DebugMode);
			DebugParameters->OutputColor = GraphBuilder.CreateUAV(DebugTexture);
			DebugParameters->View = ViewInfo.ViewUniformBuffer;

			const TShaderMapRef<FXFSDK_AA_SMAATX2DebugCS> DebugShader(ViewInfo.ShaderMap);

			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SMAA.TX2.Debug"), DebugShader, DebugParameters, FComputeShaderUtils::GetGroupCount(ViewRect.Size(), FIntPoint(8, 8)));

			FinalTexture = DebugTexture;
		}

#endif

		const FScreenPassTexture ResolvedColor(FinalTexture, ViewRect);

		FRDGTextureDesc FinalDesc = OutputDesc;

		FinalDesc.Extent = Inputs.OutputViewRect.Size();
		FinalDesc.Flags |= TexCreate_RenderTargetable | TexCreate_ShaderResource;
		FinalDesc.Flags &= ~(TexCreate_UAV | TexCreate_FastVRAM);

		const FScreenPassRenderTarget FinalOutput(GraphBuilder.CreateTexture(FinalDesc, TEXT("SMAA.TX2.Output")), Inputs.OutputViewRect, ERenderTargetLoadAction::ENoAction);

		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_PostProcessCopies);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_PostProcessCopies, "XFSDK_AA PostProcess Output Copy");
			AddDrawTexturePass(GraphBuilder, View, ResolvedColor, FinalOutput);
		}

		TRefCountPtr<FXFSDK_AA_SMAATX2History> NewHistory = new FXFSDK_AA_SMAATX2History();

		GraphBuilder.QueueTextureExtraction(SpatialColor.Texture, &NewHistory->SpatialColor);
		GraphBuilder.QueueTextureExtraction(ObjectMotionTexture, &NewHistory->ObjectMotion);

		NewHistory->ViewRect = ViewRect;
		NewHistory->ReferenceBufferSize = BufferSize;
		NewHistory->TemporalJitterPixels = Inputs.TemporalJitterPixels;
		NewHistory->PreExposure = Inputs.PreExposure;

		FOutputs Outputs;

		Outputs.FullRes = FScreenPassTexture(FinalOutput.Texture, FinalOutput.ViewRect);
		Outputs.NewHistory = NewHistory;

		return Outputs;
	}

	ITemporalUpscaler* Fork_GameThread(const FSceneViewFamily& ViewFamily) const override
	{
		return new FXFSDK_AA_SMAATemporalUpscaler();
	}

	float GetMinUpsampleResolutionFraction() const override
	{
		return 1.0f;
	}
	float GetMaxUpsampleResolutionFraction() const override
	{
		return 1.0f;
	}
};
} // namespace XFSDK_AA_TEMPORAL_UPSCALER

UE::Renderer::Private::ITemporalUpscaler* XFSDK_AA_CreateSMAATemporalUpscaler()
{
	return new XFSDK_AA_TEMPORAL_UPSCALER::FXFSDK_AA_SMAATemporalUpscaler();
}
