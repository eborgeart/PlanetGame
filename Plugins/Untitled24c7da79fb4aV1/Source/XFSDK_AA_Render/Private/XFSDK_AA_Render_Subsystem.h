// Andriy Kalysh - 2025. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"

#include "XFSDK_AA_Render_Subsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSMAATexturesLoaded, bool /* bSuccess */);

UCLASS(MinimalAPI)
class UXFSDK_AA_RenderSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	FOnSMAATexturesLoaded OnSMAATexturesLoaded;

private:
	TSharedPtr<class FXFSDK_AA_SceneViewExtension, ESPMode::ThreadSafe> SceneViewExtension;
	bool bSMAATexturesLoaded = false;
	void LoadSMAATextures();
};
