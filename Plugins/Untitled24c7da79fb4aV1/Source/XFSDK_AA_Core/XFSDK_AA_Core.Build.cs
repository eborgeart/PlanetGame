// Andriy Kalysh - 2026. All Rights Reserved.
using System.IO;
using UnrealBuildTool;
public class XFSDK_AA_Core : ModuleRules
{
    public XFSDK_AA_Core(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core" });
        PrivateDependencyModuleNames.AddRange(new string[] {  });
    }
}
