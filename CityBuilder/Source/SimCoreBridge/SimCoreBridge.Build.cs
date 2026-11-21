using UnrealBuildTool;
using System.IO;

// Compiles the engine-agnostic SimCore library (repo-root/SimCore) into Unreal and exposes a
// plain-C++ facade (FSimBridge). No Unreal headers leak into SimCore's translation units; the
// conversion happens only in the facade. See CLAUDE.md section 3 (architecture).
public class SimCoreBridge : ModuleRules
{
	public SimCoreBridge(ReadOnlyTargetRules Target) : base(Target)
	{
		// SimCore is third-party-style C++: no shared UE PCH, no unity merging (keep each SimCore
		// .cpp its own translation unit), C++20, and exceptions on (std::filesystem / stream I/O).
		PCHUsage = PCHUsageMode.NoSharedPCHs;
		PrivatePCHHeaderFile = "Private/SimCoreBridgePCH.h";
		bUseUnity = false;
		CppStandard = CppStandardVersion.Cpp20;
		bEnableExceptions = true;

		PublicDependencyModuleNames.AddRange(new string[] { "Core" });

		// repo-root/SimCore, reached from .../CityBuilder/Source/SimCoreBridge.
		string SimCore = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "..", "SimCore"));
		PrivateIncludePaths.Add(Path.Combine(SimCore, "include"));
		PrivateIncludePaths.Add(Path.Combine(SimCore, "src"));
	}
}
