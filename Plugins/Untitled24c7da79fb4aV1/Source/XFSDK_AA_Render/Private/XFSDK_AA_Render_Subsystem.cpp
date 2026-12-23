// Andriy Kalysh - 2025. All Rights Reserved.

#include "XFSDK_AA_Render_Subsystem.h"
#include "XFSDK_AA_Diagnostics.h"
#include "XFSDK_AA_Scene_View_Extension.h"

#include "SceneViewExtension.h"

#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(XFSDK_AA_Render_Subsystem)

void UXFSDK_AA_RenderSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!XFSDK_AA_VALIDATE_STATUS(GEngine != nullptr, XFSDK_AA_Status_Fail))
	{
		bSMAATexturesLoaded = false;
		OnSMAATexturesLoaded.Broadcast(false);
		return;
	}

	LoadSMAATextures();

	SceneViewExtension = FSceneViewExtensions::NewExtension<FXFSDK_AA_SceneViewExtension>();
	if (!XFSDK_AA_VALIDATE_STATUS(SceneViewExtension.IsValid(), XFSDK_AA_Status_Fail))
		return;

	SceneViewExtension->bSMAATexturesLoaded = bSMAATexturesLoaded;
}

void UXFSDK_AA_RenderSubsystem::Deinitialize()
{
	static const FName OverrideTag(TEXT("XFSDK_AA.SMAA.T2X"));

	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TemporalAA.Upscaler")))
		CVar->Unset(ECVF_SetByCode, OverrideTag);

	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TemporalAASamples")))
		CVar->Unset(ECVF_SetByCode, OverrideTag);

	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		CVar->Unset(ECVF_SetByCode, OverrideTag);

	if (SceneViewExtension.IsValid())
	{
		SceneViewExtension->IsActiveThisFrameFunctions.Empty();
		FSceneViewExtensionIsActiveFunctor IsActiveFunctor;

		IsActiveFunctor.IsActiveFunction = [](const ISceneViewExtension* SceneViewExtension, const FSceneViewExtensionContext& Context)
		{
			return TOptional<bool>(false);
		};

		SceneViewExtension->IsActiveThisFrameFunctions.Add(IsActiveFunctor);
		SceneViewExtension.Reset();
	}

	Super::Deinitialize();
}

void UXFSDK_AA_RenderSubsystem::LoadSMAATextures()
{
	if (!XFSDK_AA_VALIDATE_STATUS(GEngine != nullptr, XFSDK_AA_Status_Fail))
	{
		bSMAATexturesLoaded = false;
		OnSMAATexturesLoaded.Broadcast(false);
		return;
	}

	GEngine->LoadSMAATextures();

	const bool bAreaTexValid = GEngine->SMAAAreaTexture && GEngine->SMAAAreaTexture->GetResource() != nullptr;
	const bool bSearchTexValid = GEngine->SMAASearchTexture && GEngine->SMAASearchTexture->GetResource() != nullptr;

	bSMAATexturesLoaded = bAreaTexValid && bSearchTexValid;
	OnSMAATexturesLoaded.Broadcast(bSMAATexturesLoaded);
	if (SceneViewExtension.IsValid())
	{
		SceneViewExtension->bSMAATexturesLoaded = bSMAATexturesLoaded;
	}
}
