// Andriy Kalysh - 2026. All Rights Reserved.
#include "Modules/ModuleManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"
#include "XFSDK_AA_Diagnostics.h"
class FXFSDK_AA_RenderModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("XFSDK_AA"));
		if (!XFSDK_AA_VALIDATE_STATUS(Plugin.IsValid(), XFSDK_AA_Status_Fail))
			return;
		AddShaderSourceDirectoryMapping(TEXT("/Plugin/XFSDK_AA_Post_Process"), FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders/Post_Process")));
	}
};
IMPLEMENT_MODULE(FXFSDK_AA_RenderModule, XFSDK_AA_Render)
