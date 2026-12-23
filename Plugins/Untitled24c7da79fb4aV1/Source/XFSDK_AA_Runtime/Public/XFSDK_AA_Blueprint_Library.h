// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "Misc/App.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "XFSDK_AA_Blueprint_Library.generated.h"

UCLASS()
class XFSDK_AA_RUNTIME_API UXFSDK_AA_BlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Set XFSDK_AA Bool"))
	static void SetXFSDK_AA_Bool(const FString& CVarName, bool Value)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		if (CVar)
			CVar->Set(Value ? 1 : 0, ECVF_SetByConsole);
	}

	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Set XFSDK_AA Float"))
	static void SetXFSDK_AA_Float(const FString& CVarName, float Value)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		if (CVar)
			CVar->Set(Value, ECVF_SetByConsole);
	}

	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Set XFSDK_AA Int"))
	static void SetXFSDK_AA_Int(const FString& CVarName, int32 Value)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		if (CVar)
			CVar->Set(Value, ECVF_SetByConsole);
	}

	UFUNCTION(BlueprintPure, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Get XFSDK_AA Bool"))
	static bool GetXFSDK_AA_Bool(const FString& CVarName)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		return CVar ? CVar->GetInt() != 0 : false;
	}

	UFUNCTION(BlueprintPure, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Get XFSDK_AA Float"))
	static float GetXFSDK_AA_Float(const FString& CVarName)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		return CVar ? CVar->GetFloat() : 0.0f;
	}

	UFUNCTION(BlueprintPure, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Get XFSDK_AA Int"))
	static int32 GetXFSDK_AA_Int(const FString& CVarName)
	{
		IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*CVarName);
		return CVar ? CVar->GetInt() : 0;
	}

	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA", meta = (DisplayName = "Reset XFSDK_AA CVars"))
	static void ResetXFSDK_AA_CVars(const FString& CVarPrefix);

	UFUNCTION(BlueprintCallable, Category = "XFSDK EnhancedSMAA|Editor Utilities")
	static void OpenProjectSettingsWindow(FName CategoryName = "Project", FName SectionName = "General");
};
