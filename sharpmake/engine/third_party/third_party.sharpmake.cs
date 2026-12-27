using Sharpmake;
using System;
using System.IO;

namespace Vadon.Engine.ThirdParty
{
    public abstract class ExportProject : Sharpmake.Project
    {
        public static string EngineThirdPartyPath { get { return Path.Combine(Utilities.ConfigurationParameters.RepositoryPath, "engine/third_party"); } }

        public ExportProject()
            : base(typeof(Target))
        {            
            AddTargets(Target.GetDefaultTargets());
        }

        [ConfigurePriority(ConfigurePriorities.All)]
        [Sharpmake.Configure()]
        virtual public void ConfigureAll(Configuration conf, Target target)
        {
            conf.Name = "[target.Optimization]";
        }

        [ConfigurePriority(ConfigurePriorities.Platform)]
        [Configure(Platform.win64)]
        public virtual void ConfigureWin64(Configuration conf, Target target)
        {
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Debug)]
        public virtual void ConfigureDebug(Configuration conf, Target target)
        {
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Dev | Optimization.Profile | Optimization.Release)]
        public virtual void ConfigureNonDebug(Configuration conf, Target target)
        {
        }
    }

    [Sharpmake.Export]
    public class D3D11 : ExportProject
    {
        public D3D11()
            : base()
        {            
            Name = "d3d11";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Lib;
        }
    }

    [Sharpmake.Export]
    public class D3D12 : ExportProject
    {
        public D3D12()
            : base()
        {            
            Name = "d3d12";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Lib;
        }
    }

    [Sharpmake.Export]
    public class DXGI : ExportProject
    {
        public DXGI()
            : base()
        {            
            Name = "dxgi";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Lib;
        }
    }

    [Sharpmake.Export]
    public class DXGUID : ExportProject
    {
        public DXGUID()
            : base()
        {            
            Name = "dxguid";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Lib;
        }
    }

    [Sharpmake.Export]
    public abstract class InstalledProject : ExportProject
    {
        public static string EngineInstallPath { get { return Path.Combine(Utilities.ConfigurationParameters.ThirdPartyInstallPath, "engine"); } }
        
        public InstalledProject()
            : base()
        {
        }

        public override void ConfigureWin64(Configuration conf, Target target)
        {
            base.ConfigureWin64(conf, target);

            // NOTE: using system paths since this is 3rd party code
            conf.IncludeSystemPaths.Add($"{EngineInstallPath}/x64-windows/include");
            // NOTE: not adding library paths, need to let dependencies decide which optimization uses which build
        }
    }

    [Sharpmake.Export]
    public class ConcurrentQueue : InstalledProject
    {
        public ConcurrentQueue()
        {
            Name = "ConcurrentQueue";
        }
    }

    [Sharpmake.Export]
    public class GLM : InstalledProject
    {
        public GLM()
        {
            Name = "GLM";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.ExportDefines.Add("GLM_ENABLE_EXPERIMENTAL");     
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);
                        
            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/debug/lib/glm.lib");
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/lib/glm.lib");
        }
    }

    [Sharpmake.Export]
    public class FreeType : InstalledProject
    {
        public FreeType()
        {
            Name = "FreeType";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Dll;

            conf.TargetFileName = "freetype";
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);

            conf.TargetPath = $"{EngineInstallPath}/x64-windows/debug/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/debug/lib";

            conf.TargetFileName += "d";
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);
                                    
            conf.TargetPath = $"{EngineInstallPath}/x64-windows/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/lib";
        }
    }

    [Sharpmake.Export]
    public class MSDFGen : InstalledProject
    {
        public MSDFGen()
        {
            Name = "msdfgen";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Dll;

            conf.TargetFileName = "msdfgen-core";
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);

            conf.TargetPath = $"{EngineInstallPath}/x64-windows/debug/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/debug/lib";
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.TargetPath = $"{EngineInstallPath}/x64-windows/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/lib";
        }
    }

    [Sharpmake.Export]
    public class NlohmannJson : InstalledProject
    {
        public NlohmannJson()
        {
            Name = "NlohmannJson";
        }
    }

    [Sharpmake.Export]
    public class NRI : InstalledProject
    {
        public NRI()
        {
            Name = "NRI";
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);
                        
            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/debug/lib/NRI.lib");
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/lib/NRI.lib");
        }
    }

    [Sharpmake.Export]
    public class NRI_Shared : InstalledProject
    {
        public NRI_Shared()
        {
            Name = "NRI_Shared";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);

            conf.AddPublicDependency<NRI>(target);
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);
                        
            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/debug/lib/NRI_Shared.lib");
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/lib/NRI_Shared.lib");
        }
    }

    [Sharpmake.Export]
    public class AgilitySDK : InstalledProject
    {
        public AgilitySDK()
        {
            Name = "AgilitySDK";
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);

            conf.TargetCopyFilesToSubDirectory.Add(new System.Collections.Generic.KeyValuePair<string, string>(
                $"{EngineInstallPath}/x64-windows/debug/bin/{Name}/D3D12Core.dll", Name
            ));

            conf.TargetCopyFilesToSubDirectory.Add(new System.Collections.Generic.KeyValuePair<string, string>(
                $"{EngineInstallPath}/x64-windows/debug/bin/{Name}/d3d12SDKLayers.dll", Name
            ));
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.TargetCopyFilesToSubDirectory.Add(new System.Collections.Generic.KeyValuePair<string, string>(
                $"{EngineInstallPath}/x64-windows/bin/{Name}/D3D12Core.dll", Name
            ));

            conf.TargetCopyFilesToSubDirectory.Add(new System.Collections.Generic.KeyValuePair<string, string>(
                $"{EngineInstallPath}/x64-windows/bin/{Name}/d3d12SDKLayers.dll", Name
            ));
        }
    }

    [Sharpmake.Export]
    public class NRI_D3D12 : InstalledProject
    {
        public NRI_D3D12()
        {
            Name = "NRI_D3D12";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);

            conf.AddPublicDependency<NRI_Shared>(target);

            conf.AddPrivateDependency<AgilitySDK>(target);

            conf.AddPrivateDependency<D3D12>(target);
            conf.AddPrivateDependency<DXGI>(target);
            conf.AddPrivateDependency<DXGUID>(target);
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);
                        
            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/debug/lib/NRI_D3D12.lib");
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);

            conf.LibraryFiles.Add($"{EngineInstallPath}/x64-windows/lib/NRI_D3D12.lib");
        }
    }

    [Sharpmake.Export]
    public class SIMDJson : InstalledProject
    {
        public SIMDJson()
        {
            Name = "simdjson";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Dll;

            conf.ExportDefines.Add("SIMDJSON_USING_WINDOWS_DYNAMIC_LIBRARY");

            conf.TargetFileName = "simdjson";
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);
                        
            conf.TargetPath = $"{EngineInstallPath}/x64-windows/debug/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/debug/lib";
        }

        public override void ConfigureNonDebug(Configuration conf, Target target)
        {
            base.ConfigureNonDebug(conf, target);
            
            conf.TargetPath = $"{EngineInstallPath}/x64-windows/bin";
            conf.TargetLibraryPath = $"{EngineInstallPath}/x64-windows/lib";
        }
    }

    public static class whereami
    {
        public static void AddToProject(Sharpmake.Project project)
        {
            project.AdditionalSourceRootPaths.Add($"{ExportProject.EngineThirdPartyPath}/whereami");
        }

        public static void AddToConfig(Sharpmake.Project.Configuration conf)
        {
            conf.IncludePrivatePaths.Add($"{ExportProject.EngineThirdPartyPath}/whereami");
        }
    }
}