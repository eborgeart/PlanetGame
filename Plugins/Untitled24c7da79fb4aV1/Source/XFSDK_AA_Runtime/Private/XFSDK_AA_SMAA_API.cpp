// Andriy Kalysh - 2026. All Rights Reserved.

#include "XFSDK_AA_SMAA_API.h"

#include "HAL/IConsoleManager.h"

namespace XFSDK_AA_SMAA_API
{
static constexpr TCHAR ModeCVarName[] = TEXT("x_smaa_mode");
static constexpr TCHAR EngineAACVarName[] = TEXT("r.AntiAliasingMethod");
} // namespace XFSDK_AA_SMAA_API

bool UXFSDK_AA_SMAA_API::XFSDK_EnableSMAA1X()
{
	return SetSMAAMode(EXFSDK_AA_SMAA_Mode::SMAA1X);
}

bool UXFSDK_AA_SMAA_API::XFSDK_EnableSMAATX2()
{
	return SetSMAAMode(EXFSDK_AA_SMAA_Mode::SMAATX2);
}

bool UXFSDK_AA_SMAA_API::XFSDK_DisableSMAA()
{
	IConsoleVariable* ModeCVar = IConsoleManager::Get().FindConsoleVariable(XFSDK_AA_SMAA_API::ModeCVarName);

	if (ModeCVar == nullptr)
		return false;

	ModeCVar->Set(static_cast<int32>(EXFSDK_AA_SMAA_Mode::Disabled), ECVF_SetByConsole);
	return true;
}

EXFSDK_AA_SMAA_Mode UXFSDK_AA_SMAA_API::XFSDK_GetSMAAMode()
{
	const IConsoleVariable* ModeCVar = IConsoleManager::Get().FindConsoleVariable(XFSDK_AA_SMAA_API::ModeCVarName);
	const int32 Mode = ModeCVar != nullptr ? FMath::Clamp(ModeCVar->GetInt(), 0, 2) : 0;
	return static_cast<EXFSDK_AA_SMAA_Mode>(Mode);
}

bool UXFSDK_AA_SMAA_API::SetSMAAMode(const EXFSDK_AA_SMAA_Mode Mode)
{
	IConsoleVariable* ModeCVar = IConsoleManager::Get().FindConsoleVariable(XFSDK_AA_SMAA_API::ModeCVarName);
	IConsoleVariable* EngineAACVar = IConsoleManager::Get().FindConsoleVariable(XFSDK_AA_SMAA_API::EngineAACVarName);

	if (ModeCVar == nullptr || EngineAACVar == nullptr)
		return false;

	// The plugin owns AA for these modes. T2x changes each supported view to AAM_TemporalAA
	// inside SVE so Unreal invokes the third-party temporal-upscaler slot without enabling TAA globally.
	EngineAACVar->Set(0, ECVF_SetByConsole);
	ModeCVar->Set(static_cast<int32>(Mode), ECVF_SetByConsole);
	return true;
}
