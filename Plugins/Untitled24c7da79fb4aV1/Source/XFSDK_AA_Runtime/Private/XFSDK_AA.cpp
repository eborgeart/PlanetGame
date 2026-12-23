// Andriy Kalysh - 2025. All Rights Reserved.

#include "XFSDK_AA.h"
#include "XFSDK_AA_Diagnostics.h"
#include "XFSDK_AA_Module.h"

#include "Modules/ModuleManager.h"

namespace XFSDK_AA_INTERNAL
{
constexpr XFSDK_AA_Version CURRENT_VERSION = {1u, 0u};
}

const XFSDK_AA_Version* XFSDK_AA_GetVersion()
{
	return &XFSDK_AA_INTERNAL::CURRENT_VERSION;
}

XFSDK_AA_Status XFSDK_AA_Create(const XFSDK_AA_Version* pVersion, XFSDK_AA_Context** ppContext)
{
	if (!XFSDK_AA_VALIDATE(ppContext != nullptr))
		return XFSDK_AA_Status_Invalid_Parameter;
	*ppContext = nullptr;
	if (!XFSDK_AA_VALIDATE(pVersion != nullptr))
		return XFSDK_AA_Status_Invalid_Parameter;

	if (!XFSDK_AA_VALIDATE_STATUS(
	        pVersion->uMajor == XFSDK_AA_INTERNAL::CURRENT_VERSION.uMajor &&
	            pVersion->uMinor <= XFSDK_AA_INTERNAL::CURRENT_VERSION.uMinor,
	        XFSDK_AA_Status_Invalid_Version))
	{
		return XFSDK_AA_Status_Invalid_Version;
	}

	*ppContext = new XFSDK_AA_Context();
	return XFSDK_AA_Status_Ok;
}

void XFSDK_AA_Context::Destroy()
{
	delete this;
}

void FXFSDK_AA_RuntimeModule::StartupModule()
{
	const XFSDK_AA_Status CreateStatus = XFSDK_AA_Create(XFSDK_AA_GetVersion(), &pContext);
	if (CreateStatus != XFSDK_AA_Status_Ok)
		UE_LOG(LogTemp, Error, TEXT("XFSDK EnhancedSMAA failed to initialize. Status: %d"), static_cast<int32>(CreateStatus));
}

void FXFSDK_AA_RuntimeModule::ShutdownModule()
{
	if (pContext != nullptr)
	{
		pContext->Destroy();
		pContext = nullptr;
	}
}

IMPLEMENT_MODULE(FXFSDK_AA_RuntimeModule, XFSDK_AA_Runtime)
