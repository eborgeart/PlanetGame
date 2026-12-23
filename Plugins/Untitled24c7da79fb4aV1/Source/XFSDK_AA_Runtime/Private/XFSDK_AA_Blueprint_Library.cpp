// Andriy Kalysh - 2026. All Rights Reserved.

#include "XFSDK_AA_Blueprint_Library.h"

#include "RHI.h"
#include "HAL/IConsoleManager.h"

#if WITH_EDITOR
#include "ISettingsModule.h"
#include "Modules/ModuleManager.h"
#endif

void UXFSDK_AA_BlueprintLibrary::ResetXFSDK_AA_CVars(const FString& CVarPrefix)
{
	IConsoleManager::Get().ForEachConsoleObjectThatStartsWith(FConsoleObjectVisitor::CreateLambda([](const TCHAR*, IConsoleObject* ConsoleObject)
	                                                                                              {
				if (IConsoleVariable* CVar = ConsoleObject->AsVariable())
					CVar->Set(*CVar->GetDefaultValue(), ECVF_SetByConsole); }),
	                                                          *CVarPrefix);
}

void UXFSDK_AA_BlueprintLibrary::OpenProjectSettingsWindow(FName CategoryName, FName SectionName)
{
#if WITH_EDITOR
	if (ISettingsModule* SettingsModule = FModuleManager::GetModulePtr<ISettingsModule>("Settings"))
	{
		SettingsModule->ShowViewer("Project", CategoryName, SectionName);
	}
#endif
}
