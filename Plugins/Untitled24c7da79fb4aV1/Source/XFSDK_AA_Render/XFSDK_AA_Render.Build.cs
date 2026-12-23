// Andriy Kalysh - 2026. All Rights Reserved.
using System.IO;
using UnrealBuildTool;
public class XFSDK_AA_Render : ModuleRules
{
    public XFSDK_AA_Render(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "Renderer", "RHI", "Projects", "XFSDK_AA_Core" });
        PrivateIncludePaths.AddRange(new string[] {
            Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Private"),
            Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Internal")
        });
    }
}
