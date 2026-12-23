// Andriy Kalysh - 2025. All Rights Reserved.

#include "XFSDK_AA_Scene_View_Extension.h"
#include "XFSDK_AA_Diagnostics.h"
#include "XFSDK_AA_Render_Stats.h"

#include "ScreenPass.h"
#include "RenderGraphUtils.h"
#include "TemporalUpscaler.h"
#include "ShaderParameterUtils.h"

#include "HAL/IConsoleManager.h"
#include "PostProcess/PostProcessMaterialInputs.h"

#include "Post_Process/XFSDK_AA_SMAA_1x.h"
#include "Post_Process/XFSDK_AA_SMAA_TX2.h"

FXFSDK_AA_SceneViewExtension::FXFSDK_AA_SceneViewExtension(const FAutoRegister& AutoRegister) : FSceneViewExtensionBase(AutoRegister)
{
}

void FXFSDK_AA_SceneViewExtension::SetupViewFamily(FSceneViewFamily& InViewFamily)
{
	const bool bEnableTemporal = bSMAATexturesLoaded && XFSDK_AA_CVarSMAAEnable.GetValueOnGameThread() == 2;

	if (bEnableTemporal == bTemporalOverrideActive)
		return;

	static IConsoleVariable* CVarTemporalAAUpscaler = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TemporalAA.Upscaler"));
	static IConsoleVariable* CVarTemporalAASamples = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TemporalAASamples"));
	static IConsoleVariable* CVarScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
	if (!XFSDK_AA_VALIDATE_STATUS(CVarTemporalAAUpscaler != nullptr, XFSDK_AA_Status_Fail) ||
	    !XFSDK_AA_VALIDATE_STATUS(CVarTemporalAASamples != nullptr, XFSDK_AA_Status_Fail) ||
	    !XFSDK_AA_VALIDATE_STATUS(CVarScreenPercentage != nullptr, XFSDK_AA_Status_Fail))
	{
		return;
	}

	static const FName OverrideTag(TEXT("XFSDK_AA.SMAA.T2X"));

	CVarTemporalAAUpscaler->Unset(ECVF_SetByCode, OverrideTag);
	CVarTemporalAASamples->Unset(ECVF_SetByCode, OverrideTag);
	CVarScreenPercentage->Unset(ECVF_SetByCode, OverrideTag);

	if (bEnableTemporal)
	{
		CVarTemporalAAUpscaler->Set(1, ECVF_SetByCode, OverrideTag);
		CVarTemporalAASamples->Set(2, ECVF_SetByCode, OverrideTag);
		CVarScreenPercentage->Set(100.0f, ECVF_SetByCode, OverrideTag);
	}

	bTemporalOverrideActive = bEnableTemporal;
}

void FXFSDK_AA_SceneViewExtension::SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView)
{
	if (!bSMAATexturesLoaded)
		return;

	const int32 SMAAMode = XFSDK_AA_CVarSMAAEnable.GetValueOnGameThread();

	if (SMAAMode == 2)
	{
		if (InView.State == nullptr || InView.bIsSceneCapture || InView.bIsReflectionCapture)
			return;

		InView.AntiAliasingMethod = AAM_TemporalAA;
		InView.PrimaryScreenPercentageMethod = EPrimaryScreenPercentageMethod::SpatialUpscale;
	}
	else if (SMAAMode == 1)
	{
		InView.AntiAliasingMethod = AAM_None;
		InView.PrimaryScreenPercentageMethod = EPrimaryScreenPercentageMethod::SpatialUpscale;
	}
}

void FXFSDK_AA_SceneViewExtension::BeginRenderViewFamily(FSceneViewFamily& InViewFamily)
{
	if (!bSMAATexturesLoaded || XFSDK_AA_CVarSMAAEnable.GetValueOnGameThread() != 2)
		return;

	bool bHasSupportedView = false;

	for (const FSceneView* View : InViewFamily.Views)
	{
		if (View && View->State != nullptr && !View->bIsSceneCapture && !View->bIsReflectionCapture)
		{
			bHasSupportedView = true;
			break;
		}
	}

	if (!bHasSupportedView)
		return;

	if (const UE::Renderer::Private::ITemporalUpscaler* ExistingUpscaler = InViewFamily.GetTemporalUpscalerInterface())
	{
		ensureAlwaysMsgf(false, TEXT("SMAA T2X cannot install because '%s' already owns the temporal upscaler."), ExistingUpscaler->GetDebugName());
		return;
	}

	InViewFamily.SetTemporalUpscalerInterface(XFSDK_AA_CreateSMAATemporalUpscaler());
}

void FXFSDK_AA_SceneViewExtension::SubscribeToPostProcessingPass(EPostProcessingPass PassId, const FSceneView& View, FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
	const XFSDK_AA_Render_Frame_Requirements Requirements = GetFrameRequirements();

	if (PassId == EPostProcessingPass::SSRInput && Requirements.bSMAA1X)
	{
		InOutPassCallbacks.Add(FAfterPassCallbackDelegate::CreateRaw(this, &FXFSDK_AA_SceneViewExtension::AddPostProcessPasses_AfterSSR));
	}
}

bool FXFSDK_AA_SceneViewExtension::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
{
	const XFSDK_AA_Render_Frame_Requirements Requirements = GetFrameRequirements();

	return Requirements.bSMAA1X || Requirements.bSMAAT2X || bTemporalOverrideActive;
}

FScreenPassTexture FXFSDK_AA_SceneViewExtension::AddPostProcessPasses_AfterSSR(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
	SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_PostProcess);
	TRACE_CPUPROFILER_EVENT_SCOPE(XFSDK_AA_PostProcess);
	RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_PostProcess, "XFSDK_AA PostProcess");

	const FScreenPassTextureSlice SceneColorSlice = Inputs.GetInput(EPostProcessMaterialInput::SceneColor);
	if (!XFSDK_AA_VALIDATE(SceneColorSlice.IsValid() && SceneColorSlice.TextureSRV != nullptr))
		return FScreenPassTexture();

	FRDGTextureRef SceneColorTexture = SceneColorSlice.TextureSRV->Desc.Texture;
	const FScreenPassTexture SceneDepth = GetSceneDepthTexture(Inputs, SceneColorSlice.ViewRect);

	if (!XFSDK_AA_VALIDATE(SceneDepth.IsValid() && View.bIsViewInfo))
		return FScreenPassTexture(SceneColorTexture, SceneColorSlice.ViewRect);

	FRDGTextureDesc WorkingDesc = SceneColorTexture->Desc;

	WorkingDesc.Dimension = ETextureDimension::Texture2D;
	WorkingDesc.ArraySize = 1;
	WorkingDesc.Flags |= TexCreate_RenderTargetable;

	FRDGTextureRef WorkingTexture = GraphBuilder.CreateTexture(WorkingDesc, TEXT("XFSDK_AA.PostProcess.SceneColor"));
	FRHICopyTextureInfo InputCopyInfo;

	InputCopyInfo.SourcePosition = FIntVector(SceneColorSlice.ViewRect.Min.X, SceneColorSlice.ViewRect.Min.Y, 0);
	InputCopyInfo.DestPosition = InputCopyInfo.SourcePosition;
	InputCopyInfo.Size = FIntVector(SceneColorSlice.ViewRect.Width(), SceneColorSlice.ViewRect.Height(), 1);
	InputCopyInfo.SourceSliceIndex = SceneColorSlice.TextureSRV->Desc.FirstArraySlice;

	FScreenPassTexture Output(WorkingTexture, SceneColorSlice.ViewRect);

	{
		SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_PostProcessCopies);
		RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_PostProcessCopies, "XFSDK_AA PostProcess Scene Color Copy");
		AddCopyTexturePass(GraphBuilder, SceneColorTexture, WorkingTexture, InputCopyInfo);
	}

	if (!XFSDK_AA_VALIDATE_STATUS(Output.IsValid(), XFSDK_AA_Status_Fail))
		return FScreenPassTexture(SceneColorTexture, SceneColorSlice.ViewRect);

	const FViewInfo& ViewInfo = static_cast<const FViewInfo&>(View);

	Output = AddDeferredPasses(GraphBuilder, ViewInfo, Output, SceneDepth);

	if (Output.IsValid())
	{
		FRHICopyTextureInfo CopyInfo;
		CopyInfo.SourcePosition = FIntVector(SceneColorSlice.ViewRect.Min.X, SceneColorSlice.ViewRect.Min.Y, 0);
		CopyInfo.DestPosition = CopyInfo.SourcePosition;
		CopyInfo.Size = FIntVector(SceneColorSlice.ViewRect.Width(), SceneColorSlice.ViewRect.Height(), 1);
		CopyInfo.DestSliceIndex = SceneColorSlice.TextureSRV->Desc.FirstArraySlice;
		{
			SCOPE_CYCLE_COUNTER(STAT_XFSDK_AA_PostProcessCopies);
			RDG_EVENT_SCOPE_STAT(GraphBuilder, XFSDK_AA_PostProcessCopies, "XFSDK_AA PostProcess Scene Color Copy");
			AddCopyTexturePass(GraphBuilder, Output.Texture, SceneColorTexture, CopyInfo);
		}
	}

	return FScreenPassTexture(SceneColorTexture, SceneColorSlice.ViewRect);
}

FScreenPassTexture FXFSDK_AA_SceneViewExtension::AddDeferredPasses(FRDGBuilder& GraphBuilder, const FViewInfo& View, FScreenPassTexture Output, FScreenPassTexture SceneDepth)
{
	const XFSDK_AA_Render_Frame_Requirements Requirements = GetFrameRequirements();

	if (Requirements.bSMAA1X)
	{
		XFSDK_AA_SMAA_Inputs SMAAInputs;
		SMAAInputs.SceneColor = Output;
		SMAAInputs.SceneDepth = SceneDepth;

		SMAAInputs.ViewMetrics = RequestViewMetrics(View, Output.ViewRect, Output.Texture->Desc.Extent);

		const XFSDK_AA_SMAA_Outputs SMAAOutputs = XFSDK_AA_SMAA_AddPass(GraphBuilder, View, SMAAInputs);
		Output = SMAAOutputs.SceneColor;
	}

	return Output;
}

FScreenPassTexture FXFSDK_AA_SceneViewExtension::GetSceneDepthTexture(const FPostProcessMaterialInputs& Inputs, const FIntRect& ViewRect)
{
	FRDGTextureRef DepthTexture = nullptr;

	if (Inputs.SceneTextures.SceneTextures)
	{
		DepthTexture = Inputs.SceneTextures.SceneTextures->GetContents()->SceneDepthTexture;
	}
	else if (Inputs.SceneTextures.MobileSceneTextures)
	{
		DepthTexture = Inputs.SceneTextures.MobileSceneTextures->GetContents()->SceneDepthTexture;
	}

	return FScreenPassTexture(DepthTexture, ViewRect);
}

XFSDK_AA_Render_Frame_Requirements FXFSDK_AA_SceneViewExtension::GetFrameRequirements() const
{
	const int32 SMAAMode = XFSDK_AA_CVarSMAAEnable.GetValueOnAnyThread();

	XFSDK_AA_Render_Frame_Requirements Requirements;
	Requirements.bSMAA1X = bSMAATexturesLoaded && SMAAMode == 1;
	Requirements.bSMAAT2X = bSMAATexturesLoaded && SMAAMode == 2;

	return Requirements;
}

XFSDK_AA_Screen_Pass_Metrics_View_Metrics FXFSDK_AA_SceneViewExtension::RequestViewMetrics(const FSceneView& View, const FIntRect& ViewRect, const FIntPoint& TextureExtent)
{
	check(View.Family != nullptr);

	if (ViewMetricsFrameCounter != View.Family->FrameCounter)
	{
		ViewMetricsFrameCounter = View.Family->FrameCounter;
		ViewMetricsMap.Reset();
	}

	TArray<XFSDK_AA_Screen_Pass_Metrics_View_Metrics>& ViewMetrics = ViewMetricsMap.FindOrAdd(&View);

	for (const XFSDK_AA_Screen_Pass_Metrics_View_Metrics& Metrics : ViewMetrics)
	{
		if (Metrics.OriginalViewRect == ViewRect && Metrics.TextureExtent == TextureExtent)
			return Metrics;
	}

	ViewMetrics.Add(XFSDK_AA_Screen_Pass_Metrics_Make_View_Metrics_Checked(ViewRect, TextureExtent));

	return ViewMetrics.Last();
}
