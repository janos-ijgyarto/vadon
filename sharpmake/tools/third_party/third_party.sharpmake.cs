using Sharpmake;
using System.IO;

namespace Vadon.Tools.ThirdParty
{
    [Sharpmake.Export]
    public abstract class ExportProject : Sharpmake.Project
    {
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
        [Configure(Optimization.Release)]
        public virtual void ConfigureRelease(Configuration conf, Target target)
        {
        }
    }

    [Sharpmake.Export]
    public class D3DCompiler : ExportProject
    {
        public D3DCompiler()
            : base()
        {            
            Name = "d3dcompiler";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Lib;
        }
    }

    [Sharpmake.Export]
    public class DXIL : ExportProject
    {
        public DXIL()
            : base()
        {            
            Name = "dxil";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Dll;
            conf.ExportDllSymbols = false;

            KitsRootEnum kitsRootVersion = KitsRootPaths.GetUseKitsRootForDevEnv(target.DevEnvironment);

            string kitRootPath = Sharpmake.KitsRootPaths.GetRoot(kitsRootVersion);

            conf.TargetPath = Path.Combine(kitRootPath, "bin", Options.Vc.General.WindowsTargetPlatformVersion.v10_0_26100_0.ToVersionString(), "x64");
        }
    }

    [Sharpmake.Export]
    public class DXCompiler : ExportProject
    {
        public DXCompiler()
            : base()
        {            
            Name = "dxcompiler";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            conf.Output = Configuration.OutputType.Dll;

            KitsRootEnum kitsRootVersion = KitsRootPaths.GetUseKitsRootForDevEnv(target.DevEnvironment);

            string kitRootPath = Sharpmake.KitsRootPaths.GetRoot(kitsRootVersion);

            conf.TargetPath = Path.Combine(kitRootPath, "bin", Options.Vc.General.WindowsTargetPlatformVersion.v10_0_26100_0.ToVersionString(), "x64");

            conf.AddPrivateDependency<DXIL>(target);
        }
    }

    [Sharpmake.Export]
    public abstract class QtModule : ExportProject
    {
        protected string ModuleName;

        public QtModule(string moduleName)
            : base()
        {
            ModuleName = moduleName; 
        }

        public static string QtPath { get { return Utilities.ConfigurationParameters.QtPath; } }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);

            conf.Output = Configuration.OutputType.Dll;
                       
            conf.IncludePaths.Add(Path.Combine(QtPath, $"include"));
            conf.IncludePaths.Add(Path.Combine(QtPath, $"include/Qt{ModuleName}"));

            conf.TargetFileName = $"Qt6{ModuleName}";

            conf.TargetPath = Path.Combine(QtPath, "bin");
            conf.TargetLibraryPath = Path.Combine(QtPath, "lib");
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);

            conf.TargetFileName += "d"; // Add suffix to DLL name
        }
    }

    [Sharpmake.Export]
    public class QtCore : QtModule
    {
        public QtCore()
            : base("Core")
        {
        }
    }

    [Sharpmake.Export]
    public class QtGui : QtModule
    {
        public QtGui()
            : base("Gui")
        {
        }
    }

    [Sharpmake.Export]
    public class QtWidgets : QtModule
    {
        public QtWidgets()
            : base("Widgets")
        {
        }
    }

    [Sharpmake.Export]
    public abstract class InstalledProject : ExportProject
    {
        public static string ToolsThirdPartyPath { get { return Path.Combine(Utilities.ConfigurationParameters.RepositoryPath, "tools/third_party"); } }

        public static string ToolsInstallPath { get { return Path.Combine(Utilities.ConfigurationParameters.ThirdPartyInstallPath, "tools"); } }

        public InstalledProject()
            : base()
        {
        }

        public override void ConfigureWin64(Configuration conf, Target target)
        {
            base.ConfigureWin64(conf, target);

            // NOTE: using system paths since this is 3rd party code
            conf.IncludeSystemPaths.Add($"{ToolsInstallPath}/x64-windows/include");
            // NOTE: not adding library paths, need to let dependencies decide which optimization uses which build
        }
    }

    [Sharpmake.Export]
    public class Asio : InstalledProject
    {
        public Asio()
            : base()
        {
            Name = "Asio";
        }
    }

    [Sharpmake.Generate]
    public class AsioLib : ToolsProject
    {
        public AsioLib()
            : base()
        {
            Name = "AsioLib";
            SourceRootPath = $"{InstalledProject.ToolsThirdPartyPath}/asio";
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);

            conf.ProjectPath += "/third_party";
            conf.SolutionFolder += "/ThirdParty";

            // No need to include its own path
            conf.IncludePaths.Clear();

            conf.AddPublicDependency<Asio>(target);
        }

        public override void ConfigureDebug(Configuration conf, Target target)
        {
            base.ConfigureDebug(conf, target);

            conf.Output = Configuration.OutputType.Dll;
                
            conf.Defines.Add("ASIO_DYN_LINK");
            conf.ExportDefines.Add("ASIO_DYN_LINK");
        }

        public override void ConfigureRelease(Configuration conf, Target target)
        {
            base.ConfigureRelease(conf, target);

            // Link statically in release
            conf.Output = Configuration.OutputType.Lib;

            conf.Defines.Add("ASIO_SEPARATE_COMPILATION");
            conf.ExportDefines.Add("ASIO_SEPARATE_COMPILATION");
        }
    }
}