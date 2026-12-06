# escape=`

FROM mcr.microsoft.com/windows/servercore:ltsc2022

SHELL ["powershell", "-NoLogo", "-NoProfile", "-Command", "$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue';"]

RUN Invoke-WebRequest -OutFile C:\vs_buildtools.exe https://aka.ms/vs/17/release/vs_buildtools.exe; `
    $process = Start-Process -FilePath C:\vs_buildtools.exe -Wait -PassThru -ArgumentList `
        '--quiet', '--wait', '--norestart', '--nocache', '--installPath', 'C:\BuildTools', `
        '--add', 'Microsoft.VisualStudio.Workload.VCTools', '--includeRecommended'; `
    if ($process.ExitCode -notin 0, 3010) { throw ('Build Tools installer exit code {0}' -f $process.ExitCode) }; `
    Remove-Item C:\vs_buildtools.exe

ARG LLVM_VERSION=22.1.8
ARG LLVM_SHA256=16e5709785fef73c854646241c4a92c5cd574318d1b33c63330dd7721903e55c
ARG CMAKE_VERSION=3.31.6
ARG CMAKE_SHA256=d163cd3ab4959b0a53fa8988f2ddbd2e6c501658201e6a154386bad9dbe4f836
ARG NINJA_VERSION=1.13.2
ARG NINJA_SHA256=07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65
ARG GIT_VERSION=2.56.1
ARG GIT_SHA256=c330c72e10b408cc39994bfefdb63542b0d93d21699325c3e0bd874af8a5a559

RUN function Get-Verified($Url, $Sha256, $Path) { `
        Invoke-WebRequest -OutFile $Path $Url; `
        if ((Get-FileHash -Algorithm SHA256 $Path).Hash -ne $Sha256) { throw ('SHA-256 mismatch for {0}' -f $Url) } `
    }; `
    function Install($Path, $Arguments) { `
        $process = Start-Process -FilePath $Path -ArgumentList $Arguments -Wait -PassThru; `
        if ($process.ExitCode -ne 0) { throw ('{0} exit code {1}' -f $Path, $process.ExitCode) }; `
        Remove-Item $Path `
    }; `
    Get-Verified ('https://github.com/llvm/llvm-project/releases/download/llvmorg-{0}/LLVM-{0}-win64.exe' -f $env:LLVM_VERSION) $env:LLVM_SHA256 C:\llvm.exe; `
    Install C:\llvm.exe '/S', '/D=C:\LLVM'; `
    Get-Verified ('https://github.com/git-for-windows/git/releases/download/v{0}.windows.1/Git-{0}-64-bit.exe' -f $env:GIT_VERSION) $env:GIT_SHA256 C:\git.exe; `
    Install C:\git.exe '/VERYSILENT', '/NORESTART', '/NOCANCEL', '/SP-', '/DIR=C:\Git'; `
    Get-Verified ('https://github.com/Kitware/CMake/releases/download/v{0}/cmake-{0}-windows-x86_64.zip' -f $env:CMAKE_VERSION) $env:CMAKE_SHA256 C:\cmake.zip; `
    Expand-Archive C:\cmake.zip -DestinationPath C:\; `
    Rename-Item ('C:\cmake-{0}-windows-x86_64' -f $env:CMAKE_VERSION) C:\CMake; `
    Remove-Item C:\cmake.zip; `
    Get-Verified ('https://github.com/ninja-build/ninja/releases/download/v{0}/ninja-win.zip' -f $env:NINJA_VERSION) $env:NINJA_SHA256 C:\ninja.zip; `
    Expand-Archive C:\ninja.zip -DestinationPath C:\Ninja; `
    Remove-Item C:\ninja.zip

ENV DOTNET_CLI_TELEMETRY_OPTOUT=1 `
    DOTNET_NOLOGO=1

RUN Invoke-WebRequest -OutFile C:\dotnet-install.ps1 https://dot.net/v1/dotnet-install.ps1; `
    C:\dotnet-install.ps1 -Channel 10.0 -InstallDir C:\dotnet; `
    Remove-Item C:\dotnet-install.ps1

RUN $path = 'C:\LLVM\bin;C:\CMake\bin;C:\Ninja;C:\dotnet;C:\Git\bin;C:\Git\cmd;' + [Environment]::GetEnvironmentVariable('Path', 'Machine'); `
    [Environment]::SetEnvironmentVariable('Path', $path, 'Machine'); `
    C:\Git\cmd\git.exe config --system --add safe.directory '*'

CMD ["bash"]
