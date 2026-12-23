using System.IO;
using UnrealBuildTool;
public class ModArena : ModuleRules {
 public ModArena(ReadOnlyTargetRules target) : base(target) {
  PublicIncludePaths.Add(ModuleDirectory);
  PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "Core"));
  PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "UI"));
  PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "Mods"));
  PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "AI"));
  bool useReflex = target.Platform == UnrealTargetPlatform.Win64 && target.Type != TargetType.Server && target.Architecture == UnrealArch.X64;
  PrivateDefinitions.Add("MODARENA_REFLEX=" + (useReflex ? "1" : "0"));
  if (useReflex) PrivateDependencyModuleNames.Add("Reflex");
  PrivateDependencyModuleNames.AddRange(new [] {"OpenSSL","AssetRegistry"});
  if (target.Type == TargetType.Editor)
   PrivateDependencyModuleNames.AddRange(new [] {"UnrealEd","BlueprintGraph"});
  PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
  PrivateDependencyModuleNames.Add("PhysicsControl");
  PublicDependencyModuleNames.AddRange(new [] {"Core","CoreUObject","Engine","InputCore","EnhancedInput","NavigationSystem","AIModule","RenderCore","RHI","Json","HTTP","Sockets","ApplicationCore","PhysicsCore","ProceduralMeshComponent","NetCore","Niagara","Slate","SlateCore","UMG"});
 }
}
