using Sharpmake;
using System.Collections.Generic;
using System.IO;

[module: Sharpmake.Include("common/common.sharpmake.cs")]
[module: Sharpmake.Include("core/core.sharpmake.cs")]
[module: Sharpmake.Include("graphics_api/graphics_api.sharpmake.cs")]
[module: Sharpmake.Include("render/render.sharpmake.cs")]
[module: Sharpmake.Include("rhi/rhi.sharpmake.cs")]
[module: Sharpmake.Include("third_party/third_party.sharpmake.cs")]

namespace Vadon.Engine
{
    public static class ConfigurePriorities
    {
        public const int All = -75;
        public const int Platform = -50;
        public const int Optimization = -25;
        /*     SHARPMAKE DEFAULT IS 0     */
        public const int BuildSystem = 50;
    }

    [Fragment, System.Flags]
    public enum Optimization
    {
        Debug = 1 << 0,
        Dev = 1 << 1, // NOTE: equivalent to "Release with Debug Info"
        Profile = 1 << 2,
        Release = 1 << 3
    }

    // FIXME: move these to utility file!
    public enum ShaderTarget
    {
        Vertex,
        Pixel
    }

    public enum ShaderExportType
    {
        ShaderFile,
        CPP
    }

    public class Target : Sharpmake.ITarget
    {
        public DevEnv DevEnvironment;
        public Platform Platform;
        
        public Optimization Optimization;
        public BuildSystem BuildSystem;

        public static Target[] GetDefaultTargets()
        {
            return new Target[]
            {
                new Target{
                        DevEnvironment = DevEnv.vs2022,
                        Platform = Platform.win64,
                        Optimization = Optimization.Debug | Optimization.Dev | Optimization.Profile | Optimization.Release,
                        BuildSystem = BuildSystem.MSBuild | BuildSystem.FastBuild
                }
            };
        }
    }

    public abstract class Project : Sharpmake.Project
    {
        public Project()
            : base(typeof(Target))
        {
            AddTargets(Target.GetDefaultTargets());
        }

        [Sharpmake.ConfigurePriority(ConfigurePriorities.All)]
        [Sharpmake.Configure()]
        virtual public void ConfigureAll(Configuration conf, Target target)
        {
            conf.Name = "[target.Optimization]";
            conf.ProjectFileName = "[project.Name]_[target.DevEnvironment]_[target.Platform]_[target.BuildSystem]";
            conf.SolutionFolder = "Vadon";

            conf.Defines.Add("VADON_DEFAULT_ASSERT_LEVEL=2");
        }

        #region Platforms
        [ConfigurePriority(ConfigurePriorities.Platform)]
        [Configure(Platform.win64)]
        public virtual void ConfigureWin64(Configuration conf, Target target)
        {
            conf.Defines.Add("VADON_PLATFORM_WIN32");
            conf.Options.Add(Options.Vc.General.PlatformToolset.v143);
            conf.Options.Add(Options.Vc.General.WindowsTargetPlatformVersion.v10_0_26100_0);
        }
        #endregion

        #region Optimizations
        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Debug)]
        public virtual void ConfigureDebug(Configuration conf, Target target)
        {
            conf.Options.Add(Sharpmake.Options.Vc.Compiler.RuntimeLibrary.MultiThreadedDebugDLL);
            conf.DefaultOption = Options.DefaultTarget.Debug;
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Dev)]
        public virtual void ConfigureDev(Configuration conf, Target target)
        {
            conf.Options.Add(Sharpmake.Options.Vc.Compiler.RuntimeLibrary.MultiThreadedDLL);
            conf.DefaultOption = Options.DefaultTarget.Release;
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Profile)]
        public virtual void ConfigureProfile(Configuration conf, Target target)
        {
            conf.Options.Add(Sharpmake.Options.Vc.Compiler.RuntimeLibrary.MultiThreadedDLL);
            conf.DefaultOption = Options.DefaultTarget.Release;

            conf.Defines.Add("VADON_ASSERT_LEVEL=1");
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Release)]
        public virtual void ConfigureRelease(Configuration conf, Target target)
        {
            conf.Options.Add(Sharpmake.Options.Vc.Compiler.RuntimeLibrary.MultiThreadedDLL);
            conf.DefaultOption = Options.DefaultTarget.Release;

            conf.Defines.Add("VADON_ASSERT_LEVEL=1");
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Debug | Optimization.Dev | Optimization.Profile)]
        public virtual void ConfigureDeveloperBuild(Configuration conf, Target target)
        {
            conf.Defines.Add("VADON_DEVELOPMENT");
        }
        #endregion

        #region Build system
        [ConfigurePriority(ConfigurePriorities.BuildSystem)]
        [Configure(BuildSystem.FastBuild)]
        virtual public void ConfigureFastBuild(Configuration conf, Target target)
        {
            conf.IsFastBuild = true;
        }
        #endregion

        protected static string EnginePath { get { return Path.Combine(Utilities.ConfigurationParameters.RepositoryPath, "engine"); } }
        protected static string GeneratorPath { get { return Utilities.ConfigurationParameters.GeneratorOutputPath; } }
        protected static string BuildPath { get { return Utilities.ConfigurationParameters.BuildPath; } }
    }

    [Sharpmake.Generate]
    public class Foundation : Project
    {
        public Foundation()
            : base()
        {
            Name = Vadon.Foundation.FoundationBase.Name;
            SourceRootPath = Vadon.Foundation.FoundationBase.RootPath;
        }

        public override void ConfigureAll(Configuration conf, Target target)
        { 
            base.ConfigureAll(conf, target);

            conf.ProjectPath = $"{GeneratorPath}/engine/foundation";
            conf.SolutionFolder += "/Foundation";

            conf.IncludePaths.Add(SourceRootPath);

            conf.Output = Configuration.OutputType.Utility;
        }
    }

    public abstract class EngineProject : Project
    {
        public EngineProject()
            : base()
        {
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);
                        
            conf.ProjectPath = $"{GeneratorPath}/engine";
            conf.SolutionFolder += "/Engine";

            conf.TargetFileName = "vadon[project.Name]";
            conf.TargetPath = $"{BuildPath}/engine/[project.Name]/[target.Platform]/[target.Optimization]/[target.BuildSystem]";
            conf.IntermediatePath = $"{BuildPath}/engine/obj/[project.Name]/[target.Platform]/[target.Optimization]/[target.BuildSystem]";

            conf.IncludePaths.Add(SourceRootPath);

            conf.Options.Add(Sharpmake.Options.Vc.Compiler.CppLanguageStandard.CPP20);
            conf.Options.Add(Sharpmake.Options.Vc.Compiler.Exceptions.Enable); // FIXME: we should probably disable exceptions!
            conf.Options.Add(Sharpmake.Options.Vc.General.TreatWarningsAsErrors.Enable);

            conf.Options.Add(Sharpmake.Options.Vc.General.ExternalWarningLevel.Level1);

            conf.ObjectFileName = ObjectFileName;
        }

        public override void ConfigureFastBuild(Configuration conf, Target target)
        {
            base.ConfigureFastBuild(conf, target);

            conf.FastBuildUnityPath = "[conf.IntermediatePath]/unity";

            // Force writing to pdb from different cl.exe process to go through the pdb server
            // FIXME: only do this with MSVC!
            conf.AdditionalCompilerOptions.Add("/FS");
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Debug | Optimization.Dev | Optimization.Profile)]
        public virtual void ConfigureNonReleaseLinking(Configuration conf, Target target)
        {    
            // Add macro for linking dynamically
            conf.Defines.Add("VADON_LINK_DYNAMIC");

            // When using DLLs, we have to disable this warning, which is created by STL types
            // Not necessary in release
            {
                string[] warningsToDisable =
                {
                    "4251"
                };
                conf.Options.Add(new Sharpmake.Options.Vc.Compiler.DisableSpecificWarnings(warningsToDisable));
            }
        }

        private string ObjectFileName(string input)
        {
            // FIXME: find way to only do this for files that need it!
            return Path.Combine("[conf.IntermediatePath]/", Path.ChangeExtension(input, ".obj"));
        }
 
        public const string GeneratedShaderFileRoot = "[conf.IntermediatePath]/shaders";

        public static Tools.Target GetShaderCompilerTarget(Target target)
        {
            return new Tools.Target { 
                        DevEnvironment = target.DevEnvironment,
                        Platform = target.Platform,
                        Optimization = Tools.Optimization.Release, // Always build in Release
                        BuildSystem = target.BuildSystem
                        };
        }

        // FIXME: this works, but it's not ideal
        // - Duplicates generated files per-config
        // - Uses implicit dependencies instead of explicitly depending on the shader compiler
        protected void AddShaderCompileStep(Configuration conf, Target target, string shaderFile, ShaderTarget shaderTarget, string shaderEntryPoint, string shaderNamespace, ShaderExportType exportType = ShaderExportType.ShaderFile)
        {
            if(conf.HaveDependency<Tools.ShaderCompiler>() == false)
            {
                // Add the Shader Compiler as a dependency
                conf.AddPrivateDependency<Tools.ShaderCompiler>(GetShaderCompilerTarget(target), DependencySetting.OnlyBuildOrder);
            }

            // FIXME: make this platform-agnostic!
            string fileSuffix = "";
            string targetString = ""; // FIXME: replace target string with numeric code?
            switch(shaderTarget)
            {
                case ShaderTarget.Vertex:
                    fileSuffix = "_VS";
                    targetString = "VERTEX";
                    break;
                case ShaderTarget.Pixel:
                    fileSuffix = "_PS";
                    targetString = "PIXEL";
                    break;
            }

            string exportTypeString = "";
            switch(exportType)
            {
                case ShaderExportType.ShaderFile:
                    exportTypeString = "shader";
                    break;
                case ShaderExportType.CPP:
                    exportTypeString = "cpp";
                    break;
            }

            string relativePath = Path.GetDirectoryName(Path.GetRelativePath(SourceRootPath, shaderFile));
            string outputPath = Path.Combine($"{GeneratedShaderFileRoot}/{relativePath}",$"{Path.GetFileNameWithoutExtension(shaderFile)}{fileSuffix}.hpp");
            
            string shaderBuildStepKey = Path.Combine(relativePath, Path.GetFileNameWithoutExtension(shaderFile)).Replace('\\', '_').Replace('/','_') + "_" + shaderTarget.ToString();

            List<string> shaderCompileArgs = new List<string>();
            shaderCompileArgs.Add($"--root-path {SourceRootPath}");
            shaderCompileArgs.Add($"--input-path {shaderFile}");
            shaderCompileArgs.Add($"--target {targetString}");
            shaderCompileArgs.Add($"--entrypoint {shaderEntryPoint}");
            shaderCompileArgs.Add($"--export-type {exportTypeString}");
            shaderCompileArgs.Add($"--namespace {shaderNamespace}");      
                        
            string buildStepKey = $"CompileShader_{shaderBuildStepKey}_[target.Optimization]";
            if(target.Optimization == Optimization.Debug)
            {
                shaderCompileArgs.Add($"--debug");
            }

            // FIXME: exe args resolver uses "config" instead of "conf"
            // Report to devs and fix once patched
            string argsOutputPath = Path.Combine($"[config.IntermediatePath]/shaders/{relativePath}", $"{Path.GetFileNameWithoutExtension(shaderFile)}{fileSuffix}.hpp");
            shaderCompileArgs.Add($"--output-path {argsOutputPath}");
                        
            conf.CustomFileBuildSteps.Add(
                new Configuration.CustomFileBuildStep
                {
                    KeyInput = shaderFile,
                    Output = outputPath,
                    Description = buildStepKey,
                    Executable = "",
                    ExecutableArguments = string.Join(' ', shaderCompileArgs)
                }
            );
        }

        public override void PostLink()
        {
            base.PostLink();

            foreach(var currentConf in Configurations)
            {
                foreach(var preBuildExePair in currentConf.EventPreBuildExecute)
                {
                    if(preBuildExePair.Key.StartsWith("CompileShader_"))
                    {
                        Tools.Target toolsTarget = GetShaderCompilerTarget(currentConf.Target as Target);
                        string shaderCompilerPath = Tools.ShaderCompiler.FindCompilerExePath(toolsTarget);
                        
                        if(string.IsNullOrEmpty(shaderCompilerPath))
                        {
                            throw new Error("Cannot find shader compiler!");
                        }

                        Configuration.BuildStepExecutable preBuildExe = preBuildExePair.Value as Configuration.BuildStepExecutable;
                        preBuildExe.ExecutableFile = shaderCompilerPath;
                    }
                }
                foreach(var customFileBuildStep in currentConf.CustomFileBuildSteps)
                {
                    if(customFileBuildStep.Description.StartsWith("CompileShader_"))
                    {
                        Tools.Target toolsTarget = GetShaderCompilerTarget(currentConf.Target as Target);
                        string shaderCompilerPath = Tools.ShaderCompiler.FindCompilerExePath(toolsTarget);
                        if(string.IsNullOrEmpty(shaderCompilerPath))
                        {
                            throw new Error("Cannot find shader compiler!");
                        }
                        customFileBuildStep.Executable = shaderCompilerPath;
                    }
                }
            }
        }
    }

    public abstract class EngineLibrary : EngineProject
    {
        public EngineLibrary()
            : base()
        {
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);
        }

        public override void ConfigureNonReleaseLinking(Configuration conf, Target target)
        {    
            base.ConfigureNonReleaseLinking(conf, target);

            // In all non-release builds, we create DLLs and link dynamically
            conf.Output = Configuration.OutputType.Dll;
        }

        [ConfigurePriority(ConfigurePriorities.Optimization)]
        [Configure(Optimization.Release)]
        public virtual void ConfigureReleaseLinking(Configuration conf, Target target)
        {
            // In release builds, we link everything statically         
            conf.Output = Configuration.OutputType.Lib;
        }
    }
 
    [Sharpmake.Generate]
    public class Solution : Sharpmake.Solution
    {
        public Solution()
            : base(typeof(Target))
        {
            Name = "Vadon";
 
            AddTargets(Target.GetDefaultTargets());
        }
 
        [Configure()]
        public void ConfigureAll(Configuration conf, Target target)
        {
            conf.Name = "[target.Optimization]";
            conf.SolutionFileName = "[solution.Name]_[target.DevEnvironment]_[target.Platform]_[target.BuildSystem]";
            conf.SolutionPath = $"{Utilities.ConfigurationParameters.GeneratorOutputPath}/engine";

            conf.AddProject<Core>(target);
            
            conf.AddProject<Application.Application>(target);

            conf.AddProject<Demo.Editor>(target);
            conf.AddProject<Demo.Game>(target);
        }
    }
}