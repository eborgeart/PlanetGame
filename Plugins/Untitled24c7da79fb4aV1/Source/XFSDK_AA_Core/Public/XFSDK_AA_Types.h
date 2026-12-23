// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreTypes.h"

struct XFSDK_AA_Version
{
	uint32 uMajor;
	uint32 uMinor;
};

enum XFSDK_AA_Status
{
	XFSDK_AA_Status_Ok = 0,
	XFSDK_AA_Status_Fail = -1,
	XFSDK_AA_Status_Invalid_Version = -2,
	XFSDK_AA_Status_Invalid_Parameter = -3
};
