using Sharpmake;

namespace Vadon.Engine
{
    [Sharpmake.Generate]
    public class Core : EngineLibrary
    {
        public Core()
            : base()
        {
            Name = "Core";
            SourceRootPath = $"{EnginePath}/core";

            ThirdParty.whereami.AddToProject(this);
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);

            conf.ProjectPath += "/core";

            conf.Defines.Add("VADONCORE_EXPORTS");
            
            conf.AddPublicDependency<RHI>(target);

            ThirdParty.whereami.AddToConfig(conf);
        }
    }
}