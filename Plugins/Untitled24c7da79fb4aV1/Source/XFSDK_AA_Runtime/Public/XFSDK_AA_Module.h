// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

class XFSDK_AA_Context;

class XFSDK_AA_RUNTIME_API FXFSDK_AA_RuntimeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	XFSDK_AA_Context* GetContext() const
	{
		return pContext;
	}

private:
	XFSDK_AA_Context* pContext = nullptr;
};
