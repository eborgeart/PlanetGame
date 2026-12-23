// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "XFSDK_AA_Types.h"

//XFSDK_AA macro should be used where failure is expected to be recoverable

XFSDK_AA_CORE_API bool XFSDK_AA_CheckImpl(bool bCondition, XFSDK_AA_Status FailureStatus, const ANSICHAR* pExpression, const ANSICHAR* pFile, int32 Line);

#define XFSDK_AA_VALIDATE(Expression) \
	XFSDK_AA_CheckImpl(!!(Expression), XFSDK_AA_Status_Invalid_Parameter, #Expression, __FILE__, __LINE__)

#define XFSDK_AA_VALIDATE_STATUS(Expression, Status) \
	XFSDK_AA_CheckImpl(!!(Expression), Status, #Expression, __FILE__, __LINE__)