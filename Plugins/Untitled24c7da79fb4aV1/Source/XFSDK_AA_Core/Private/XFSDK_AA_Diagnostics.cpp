// Andriy Kalysh - 2026. All Rights Reserved.

#include "XFSDK_AA_Diagnostics.h"

#include "Containers/StringConv.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogXFSDK_AA_Diagnostics, Log, All);

bool XFSDK_AA_CheckImpl(bool bCondition, XFSDK_AA_Status FailureStatus, const ANSICHAR* pExpression, const ANSICHAR* pFile, int32 Line)
{
	if (bCondition)
		return true;

	UE_LOG(LogXFSDK_AA_Diagnostics, Error, TEXT("XFSDK EnhancedSMAA status %d | Check failed: %s | %s:%d"), static_cast<int32>(FailureStatus),
	       ANSI_TO_TCHAR(pExpression), ANSI_TO_TCHAR(pFile), Line);

	return false;
}