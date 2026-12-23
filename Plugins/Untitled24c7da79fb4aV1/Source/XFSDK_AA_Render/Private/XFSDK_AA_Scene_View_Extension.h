// Andriy Kalysh - 2025. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"
#include "ScenePrivate.h"

#include "XFSDK_AA_Screen_Pass_Metrics.h"

struct XFSDK_AA_Render_Frame_Requirements
{
	bool bSMAA1X = false;
	bool bSMAAT2X = false;
};

class XFSDK_AA_RENDER_API FXFSDK_AA_SceneViewExtension : public FSceneViewExtensionBase
{
public:
	FXFSDK_AA_SceneViewExtension(const FAutoRegister& AutoRegister);

	virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override;
	virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;
	virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override;
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass PassId, const FSceneView& View, FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;
	virtual bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;

	bool bSMAATexturesLoaded = false; // SMAA Loading textures

private:
	XFSDK_AA_Render_Frame_Requirements GetFrameRequirements() const;
	XFSDK_AA_Screen_Pass_Metrics_View_Metrics RequestViewMetrics(const FSceneView& View, const FIntRect& ViewRect, const FIntPoint& TextureExtent);

	static FScreenPassTexture GetSceneDepthTexture(const FPostProcessMaterialInputs& Inputs, const FIntRect& ViewRect);

	FScreenPassTexture AddPostProcessPasses_AfterSSR(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);

	FScreenPassTexture AddDeferredPasses(FRDGBuilder& GraphBuilder, const FViewInfo& View, FScreenPassTexture Output, FScreenPassTexture SceneDepth);

	TMap<const FSceneView*, TArray<XFSDK_AA_Screen_Pass_Metrics_View_Metrics>> ViewMetricsMap;

	bool bTemporalOverrideActive = false;

	uint64 ViewMetricsFrameCounter = 0;
};
