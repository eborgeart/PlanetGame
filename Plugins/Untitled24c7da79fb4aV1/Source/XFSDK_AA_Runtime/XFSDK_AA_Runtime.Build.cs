// Andriy Kalysh - 2026. All Rights Reserved.
using System.IO;
using UnrealBuildTool;
public class XFSDK_AA_Runtime : ModuleRules
{
    public XFSDK_AA_Runtime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "XFSDK_AA_Core" });
        PrivateDependencyModuleNames.AddRange(new string[] { "RHI" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("Settings");
    }
}
