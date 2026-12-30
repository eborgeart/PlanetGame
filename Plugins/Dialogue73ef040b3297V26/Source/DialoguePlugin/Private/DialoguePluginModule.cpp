#include "DialoguePluginModule.h"
#include "DialoguePluginPrivatePCH.h"
#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "DialoguePlugin"

class FDialoguePluginModule : public IDialoguePluginModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};

IMPLEMENT_MODULE(FDialoguePluginModule, DialoguePlugin)

void FDialoguePluginModule::StartupModule()
{

}

void FDialoguePluginModule::ShutdownModule()
{

}

#undef LOCTEXT_NAMESPACE
