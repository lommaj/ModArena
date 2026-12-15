using UnrealBuildTool;
public class ModArena : ModuleRules {
 public ModArena(ReadOnlyTargetRules target) : base(target) {
  PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
  PublicDependencyModuleNames.AddRange(new [] {"Core","CoreUObject","Engine","InputCore","RenderCore","RHI","Json","PhysicsCore","ProceduralMeshComponent"});
 }
}
