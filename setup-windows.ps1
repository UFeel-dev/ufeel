$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$llvmBin = Join-Path $env:ProgramFiles 'LLVM\bin'
$cmakeBin = Join-Path $env:ProgramFiles 'CMake\bin'
$vsInstaller = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer'
$wingetAlreadyInstalled = -1978335189
$promptDeclined = -2147023673

$tools = @(
    @{ Name = 'Git'; Id = 'Git.Git'; Version = ''; Command = 'git'; Arguments = @('--version'); Pattern = '(\d+\.\d+\.\d+)'; Minimum = '2.0' }
    @{ Name = 'CMake'; Id = 'Kitware.CMake'; Version = '3.31.6'; Command = 'cmake'; Arguments = @('--version'); Pattern = 'version (\d+\.\d+\.\d+)'; Minimum = '3.24' }
    @{ Name = 'LLVM'; Id = 'LLVM.LLVM'; Version = '22.1.8'; Command = 'clang-cl'; Arguments = @('--version'); Pattern = 'clang version (\d+\.\d+\.\d+)'; Minimum = '22.0' }
    @{ Name = 'Ninja'; Id = 'Ninja-build.Ninja'; Version = '1.13.2'; Command = 'ninja'; Arguments = @('--version'); Pattern = '(\d+\.\d+\.\d+)'; Minimum = '1.10' }
    @{ Name = '.NET SDK 10'; Id = 'Microsoft.DotNet.SDK.10'; Version = ''; Command = 'dotnet'; Arguments = @('--list-sdks'); Pattern = '(?m)^(10\.\d+\.\d+)'; Minimum = '10.0' }
)

function Update-SessionPath {
    $env:Path = @(
        [Environment]::GetEnvironmentVariable('Path', 'Machine')
        [Environment]::GetEnvironmentVariable('Path', 'User')
        $llvmBin
        $cmakeBin
    ) -join ';'
}

function Get-ToolVersion($Tool) {
    $command = Get-Command $Tool.Command -ErrorAction SilentlyContinue
    if (-not $command) {
        return $null
    }
    $output = & $command.Source @($Tool.Arguments) 2>$null | Out-String
    if ($output -match $Tool.Pattern) {
        return [version]$Matches[1]
    }
    return $null
}

function Install-Package([string]$Id, [string]$Version) {
    $arguments = @('install', '--exact', '--id', $Id, '--accept-package-agreements', '--accept-source-agreements', '--disable-interactivity')
    if ($Version) {
        $arguments += @('--version', $Version)
    }
    & winget @arguments
    if ($LASTEXITCODE -eq $promptDeclined) {
        throw "The administrator prompt for $Id was declined: run this script again and accept it"
    }
    if ($LASTEXITCODE -notin 0, $wingetAlreadyInstalled) {
        throw "winget could not install $Id (exit code $LASTEXITCODE)"
    }
}

function Get-BuildToolsPath {
    $vswhere = Join-Path $vsInstaller 'vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        return $null
    }
    return & $vswhere -products Microsoft.VisualStudio.Product.BuildTools -property installationPath | Select-Object -First 1
}

function Add-UserPath([string[]]$Directories) {
    $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Environment', $true)
    $path = $key.GetValue('Path', '', [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
    $entries = @($path -split ';' | Where-Object { $_ })
    $missing = @($Directories | Where-Object { $entries -notcontains $_ })
    if ($missing.Count -gt 0) {
        $key.SetValue('Path', (($entries + $missing) -join ';'), [Microsoft.Win32.RegistryValueKind]::ExpandString)
        [Environment]::SetEnvironmentVariable('UFEEL_SETUP', '1', 'User')
        [Environment]::SetEnvironmentVariable('UFEEL_SETUP', $null, 'User')
        Write-Host "Added to your PATH: $($missing -join ', ')"
    }
    $key.Close()
}

function Test-Compiler {
    $directory = Join-Path ([IO.Path]::GetTempPath()) "ufeel-setup-$([guid]::NewGuid())"
    New-Item -ItemType Directory $directory | Out-Null
    try {
        Set-Content (Join-Path $directory 'check.cpp') "#include <cstdio>`nint main() { std::puts(`"ok`"); }"
        Push-Location $directory
        $output = & clang-cl -nologo -EHsc check.cpp 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0 -or (& .\check.exe) -ne 'ok') {
            throw "clang-cl cannot build a program:`n$output"
        }
    }
    finally {
        Pop-Location
        Remove-Item -Recurse -Force $directory -ErrorAction SilentlyContinue
    }
}

if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    throw 'winget is missing: install App Installer from the Microsoft Store, then run this script again'
}

Update-SessionPath
foreach ($tool in $tools) {
    $version = Get-ToolVersion $tool
    if ($version -and $version -ge [version]$tool.Minimum) {
        Write-Host "$($tool.Name) $version is installed"
        continue
    }
    Write-Host "Installing $($tool.Name)"
    Install-Package $tool.Id $tool.Version
    Update-SessionPath
}

$buildTools = Get-BuildToolsPath
if (-not $buildTools) {
    Write-Host 'Installing Visual Studio 2022 Build Tools'
    Install-Package 'Microsoft.VisualStudio.2022.BuildTools' ''
    $buildTools = Get-BuildToolsPath
}
Write-Host 'Adding the C++ build tools and the Windows SDK to Visual Studio Build Tools, this takes several minutes'
$installer = Start-Process (Join-Path $vsInstaller 'setup.exe') -Verb RunAs -Wait -PassThru -ArgumentList @(
    'modify', '--installPath', "`"$buildTools`"", '--add', 'Microsoft.VisualStudio.Workload.VCTools',
    '--includeRecommended', '--quiet', '--norestart'
)
if ($installer.ExitCode -notin 0, 3010) {
    throw "The Visual Studio installer failed (exit code $($installer.ExitCode)): open Visual Studio Installer, modify Build Tools 2022 and check Desktop development with C++"
}

Add-UserPath @($llvmBin, $cmakeBin)

Update-SessionPath
foreach ($tool in $tools) {
    $version = Get-ToolVersion $tool
    if (-not $version -or $version -lt [version]$tool.Minimum) {
        throw "$($tool.Name) $($tool.Minimum) or later is not available, found: $(if ($version) { $version } else { 'nothing' })"
    }
}
Test-Compiler

if ($installer.ExitCode -eq 3010) {
    Write-Host "`nThe build tools are installed. Restart Windows, then open Git Bash, go to $PSScriptRoot and run ./build.sh all"
}
else {
    Write-Host "`nThe build tools are ready. Open a new Git Bash, go to $PSScriptRoot and run ./build.sh all"
}
