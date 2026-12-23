param(
    [parameter(Mandatory=$true)][string]$sharpmakeCommand
)

$scriptRootPath = (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location -Path $scriptRootPath

function Parse-Sharpmake-Config {
    param (
        [parameter(Mandatory=$true)][string]$scriptRootPath
    )
    $configPath = (Join-Path $scriptRootPath "sharpmake_config.json")

    $configJson = Get-Content $configPath -Raw | ConvertFrom-Json
    return $configJson
}

function Create-Debug-Solution {
    param (
        [parameter(Mandatory=$true)][PSCustomObject]$sharpmakeConfig
    )

    Write-Host "Generating Vadon debug solution"

    $userConfigPath = (Join-Path $scriptRootPath "vadon_user_config.json")

    # NOTE: have to use \u0027 literal to put single quotes into the debug solution start arguments,
    # because double quotes do not get parsed correctly
    $sharpmakeArgs = @(
        "/sources(@'vadon_main.sharpmake.cs')",
        "/verbose",
        "/generateDebugSolution",
        "/debugSolutionPath(@'generated/debugsolution')",
        "/debugSolutionDevEnv('vs2022')",
        "/generateDebugSolutionOnly",
        "/debugSolutionStartArguments('/logAllGeneratedSolutions/vadonUserConfigPath(@\u0027'+@'$userConfigPath'+'\u0027)')"
    )

    & $sharpmakeConfig.sharpmakeExe $sharpmakeArgs
}

function Vcpkg-Install-Manifest {
    param(
        [parameter(Mandatory=$true)][PSCustomObject]$sharpmakeConfig,
        [parameter(Mandatory=$true)][string]$manifestRoot,
        [parameter(Mandatory=$true)][string]$installRoot
    )

    $vcpkgArgs = @(
        "install",
        "--x-manifest-root=$manifestRoot",
        "--x-install-root=$installRoot"
    )

    & $sharpmakeConfig.vcpkgExe $vcpkgArgs

    if($LASTEXITCODE -ne 0) {
        throw "Error while installing via vcpkg!"
    }
}

function Setup-ThirdParty {
    param (
        [parameter(Mandatory=$true)][PSCustomObject]$sharpmakeConfig,
        [parameter(Mandatory=$true)][string]$scriptRootPath
    )

    # TODO: check user config and see if we should include/omit any dependencies?

    $repositoryPath = (Split-Path -Parent $scriptRootPath)

    $installPath = (Join-Path $repositoryPath "output/third_party")

    $engineThirdPartyPath = (Join-Path $repositoryPath "engine/third_party")
    $engineInstallPath = (Join-Path $installPath "engine")
    Vcpkg-Install-Manifest -sharpmakeConfig $sharpmakeConfig -manifestRoot $engineThirdPartyPath -installRoot $engineInstallPath

    $applicationThirdPartyPath = (Join-Path $repositoryPath "application/third_party")
    $applicationInstallPath = (Join-Path $installPath "application")
    Vcpkg-Install-Manifest -sharpmakeConfig $sharpmakeConfig -manifestRoot $applicationThirdPartyPath -installRoot $applicationInstallPath

    $toolsThirdPartyPath = (Join-Path $repositoryPath "tools/third_party")
    $toolsInstallPath = (Join-Path $installPath "tools")
    Vcpkg-Install-Manifest -sharpmakeConfig $sharpmakeConfig -manifestRoot $toolsThirdPartyPath -installRoot $toolsInstallPath
}

function Setup-Project {
    param (
        [parameter(Mandatory=$true)][PSCustomObject]$sharpmakeConfig,
        [parameter(Mandatory=$true)][string]$scriptRootPath
    )

    Write-Host "Installing third-party dependencies"

    Setup-ThirdParty -sharpmakeConfig $sharpmakeConfig -scriptRootPath $scriptRootPath

    Write-Host "Generating Vadon projects"

    $userConfigPath = (Join-Path $scriptRootPath "vadon_user_config.json")

    $sharpmakeArgs = @(
        "/sources(@'vadon_main.sharpmake.cs')",
        "/vadonUserConfigPath(@'$userConfigPath')",
        "/logAllGeneratedSolutions"
    )

    & $sharpmakeConfig.sharpmakeExe $sharpmakeArgs
}

$sharpmakeConfig = Parse-Sharpmake-Config -scriptRootPath $scriptRootPath

if($sharpmakeCommand -eq "generateDebugSolution") {
    Create-Debug-Solution -sharpmakeConfig $sharpmakeConfig 
} elseif($sharpmakeCommand -eq "setup") {
    Setup-Project -sharpmakeConfig $sharpmakeConfig -scriptRootPath $scriptRootPath 
} else {
    Write-Host "Invalid command: $sharpmakeCommand"
    exit 1
}

exit 0