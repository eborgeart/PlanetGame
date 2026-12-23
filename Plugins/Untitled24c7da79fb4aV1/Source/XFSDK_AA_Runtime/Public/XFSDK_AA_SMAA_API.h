// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "XFSDK_AA_SMAA_API.generated.h"

UENUM(BlueprintType)
enum class EXFSDK_AA_SMAA_Mode : uint8
{
	Disabled UMETA(DisplayName = "Disabled"),
	SMAA1X UMETA(DisplayName = "SMAA 1x"),
	SMAATX2 UMETA(DisplayName = "SMAA TX2")
};

/** Runtime C++ and Blueprint entry points for selecting standalone XFSDK EnhancedSMAA. */
UCLASS()
class XFSDK_AA_RUNTIME_API UXFSDK_AA_SMAA_API : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Enables spatial SMAA using the current SMAA tuning CVars. */
	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA|Anti-Aliasing", meta = (DisplayName = "Enable SMAA 1x"))
	static bool XFSDK_EnableSMAA1X();

	/** Enables SMAA TX2. The scene-view extension applies its temporal overrides per view. */
	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA|Anti-Aliasing", meta = (DisplayName = "Enable SMAA TX2"))
	static bool XFSDK_EnableSMAATX2();

	/** Disables XFSDK SMAA without selecting a replacement engine AA method. */
	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA|Anti-Aliasing", meta = (DisplayName = "Disable SMAA"))
	static bool XFSDK_DisableSMAA();

	UFUNCTION(BlueprintPure, Category = "XFSDK EnhancedSMAA|Anti-Aliasing", meta = (DisplayName = "Get SMAA Mode"))
	static EXFSDK_AA_SMAA_Mode XFSDK_GetSMAAMode();

private:
	static bool SetSMAAMode(EXFSDK_AA_SMAA_Mode Mode);
};
