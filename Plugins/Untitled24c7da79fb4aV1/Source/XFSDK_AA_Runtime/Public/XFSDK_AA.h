// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreTypes.h"
#include "XFSDK_AA_Types.h"

class XFSDK_AA_Context;

XFSDK_AA_RUNTIME_API const XFSDK_AA_Version* XFSDK_AA_GetVersion();
XFSDK_AA_RUNTIME_API XFSDK_AA_Status XFSDK_AA_Create(const XFSDK_AA_Version* pVersion, XFSDK_AA_Context** ppContext);

class XFSDK_AA_RUNTIME_API XFSDK_AA_Context
{
public:
	void Destroy();

private:
	XFSDK_AA_Context() = default;
	~XFSDK_AA_Context() = default;

	friend XFSDK_AA_Status XFSDK_AA_Create(const XFSDK_AA_Version* pVersion, XFSDK_AA_Context** ppContext);
};
