#Requires -Version 5.1
<#
.SYNOPSIS
Checks the external prerequisites for the Harlinn.Windows solution.
.DESCRIPTION
Checks the current process environment without modifying it. By default, offers
interactive installation or the vendor download page for missing components.
Oracle and Julia are checked only when explicitly requested. After installing a
component or changing environment variables, open a new shell and run again.
.PARAMETER NoInstall
Do not prompt to install or open download pages. Useful for automated checks.
.PARAMETER IncludeOracle
Also check the Oracle OCI SDK needed by OCI and Oracle-enabled projects.
.PARAMETER IncludeJulia
Also check the Julia installation needed by Julia projects.
.EXAMPLE
.\sripts\local_setup.ps1 -NoInstall -IncludeOracle
#>
[CmdletBinding()]
param(
    [switch]$NoInstall,
    [switch]$IncludeOracle,
    [switch]$IncludeJulia
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$issues = [System.Collections.Generic.List[object]]::new()
$missing = [System.Collections.Generic.List[object]]::new()
$pathEntries = @($env:PATH -split ';' | Where-Object { $_ } | ForEach-Object {
    [Environment]::ExpandEnvironmentVariables($_.Trim().Trim('"')).TrimEnd('\')
})

function Add-EnvironmentIssue {
    param([string]$Name, [string]$Required, [string]$Current)
    if ([string]::IsNullOrWhiteSpace($Current)) { $Current = '<not set>' }
    $issues.Add([pscustomobject]@{ Name = $Name; Current = $Current; Required = $Required })
}

function Get-Setting {
    param([string]$Name)
    return [Environment]::GetEnvironmentVariable($Name, 'Process')
}

function Test-PathValue {
    param([string]$Name, [string]$Required, [string[]]$Children = @(), [string]$Exact = '')
    $value = Get-Setting $Name
    $valid = -not [string]::IsNullOrWhiteSpace($value)
    if ($valid) {
        try {
            $expanded = [Environment]::ExpandEnvironmentVariables($value)
            $valid = [IO.Path]::IsPathRooted($expanded) -and (Test-Path -LiteralPath $expanded -PathType Container)
            if ($valid -and $Exact) {
                $valid = [string]::Equals([IO.Path]::GetFullPath($expanded).TrimEnd('\'),
                    [IO.Path]::GetFullPath($Exact).TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase)
            }
            foreach ($child in $Children) {
                if ($valid -and -not (Test-Path -LiteralPath (Join-Path $expanded $child))) { $valid = $false }
            }
        } catch { $valid = $false }
    }
    if (-not $valid) { Add-EnvironmentIssue $Name $Required $value }
    return $valid
}

function Test-PathEntry {
    param([string]$Name, [string]$Directory)
    if (-not $Directory) { return }
    $expected = [Environment]::ExpandEnvironmentVariables($Directory).TrimEnd('\')
    if (-not ($pathEntries | Where-Object { [string]::Equals($_, $expected, [StringComparison]::OrdinalIgnoreCase) })) {
        Add-EnvironmentIssue 'PATH' "Include $expected ($Name)" $env:PATH
    }
}

function Add-Missing {
    param([string]$Name, [string]$Detail, [string]$Url, [string]$Package = '')
    $missing.Add([pscustomobject]@{ Name = $Name; Detail = $Detail; Url = $Url; Package = $Package })
}

function Test-Tool {
    param([string]$Name, [string]$Url, [string]$Package = '')
    if (-not (Get-Command "$Name.exe" -CommandType Application -ErrorAction SilentlyContinue)) {
        Add-Missing $Name "$Name.exe must be available on PATH." $Url $Package
        Add-EnvironmentIssue 'PATH' "Include the directory containing $Name.exe" $env:PATH
    }
}

if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitOperatingSystem) {
    Write-Error 'A 64-bit Windows installation is required.' -ErrorAction Continue
    exit 1
}

$boost = Test-PathValue 'BOOST_ROOT' 'Root of Boost, containing boost\version.hpp and stage\lib' @('boost\version.hpp')
$testData = Test-PathValue 'HCC_TEST_DATA_ROOT' 'Existing writable test-data directory with approximately 40 GB free'
$hcc = Test-PathValue 'HCC_HOME' $root @('Harlinn.Windows.sln') $root
$proj = Test-PathValue 'PROJ_LIB' (Join-Path $root 'Share\proj') @() (Join-Path $root 'Share\proj')
$gdal = Test-PathValue 'GDAL_DATA' (Join-Path $root 'Share\gdal') @() (Join-Path $root 'Share\gdal')
$icu = Test-PathValue 'ICU4C_HOME' 'ICU root containing include\unicode\utypes.h, lib64 and bin64' @('include\unicode\utypes.h', 'lib64', 'bin64')
$openssl = Test-PathValue 'OPENSSL_HOME' 'OpenSSL 3.x root containing bin, include\openssl\opensslv.h, and lib' @('bin', 'include\openssl\opensslv.h', 'lib')
$mklInclude = Test-PathValue 'INTEL_MKL_INCLUDE' 'Intel oneMKL include directory containing mkl.h' @('mkl.h')
$mklLib = Test-PathValue 'INTEL_MKL_LIB' 'Intel oneMKL x64 library directory containing mkl_core.lib' @('mkl_core.lib')
$oneapi = Test-PathValue 'ONEAPI_ROOT' 'oneAPI root with trailing backslash, containing mkl\latest\include\mkl.h' @('mkl\latest\include\mkl.h')
if ($oneapi -and -not (Get-Setting 'ONEAPI_ROOT').EndsWith('\')) {
    Add-EnvironmentIssue 'ONEAPI_ROOT' 'oneAPI root with a trailing backslash (used directly by project files)' (Get-Setting 'ONEAPI_ROOT')
}
$python = Test-PathValue 'PYTHON_HOME' '64-bit Python root containing python.exe, include\Python.h and libs' @('python.exe', 'include\Python.h', 'libs')
$cuda = Test-PathValue 'CUDA_PATH' 'CUDA toolkit root containing bin\nvcc.exe, include\cuda.h and lib\x64' @('bin\nvcc.exe', 'include\cuda.h', 'lib\x64')
$java = Test-PathValue 'JAVA_HOME' '64-bit JDK root containing include\jni.h, include\win32\jni_md.h and lib' @('include\jni.h', 'include\win32\jni_md.h', 'lib')
$optix = Test-PathValue 'OPTIX_HOME' 'OptiX SDK include directory containing optix.h' @('optix.h')
$optixLib = Test-PathValue 'OPTIX_LIB_DIR' 'Directory containing Debug\optixDenoiser.lib and Release\optixDenoiser.lib' @('Debug\optixDenoiser.lib', 'Release\optixDenoiser.lib')

if ($boost) {
    $lib = Join-Path (Get-Setting 'BOOST_ROOT') 'stage\lib'
    Test-PathEntry 'Boost runtime' $lib
    $debugLib = @(Get-ChildItem -Path (Join-Path $lib 'boost_system*-gd-x64-*.lib') -ErrorAction SilentlyContinue)
    $releaseLib = @(Get-ChildItem -Path (Join-Path $lib 'boost_system*-mt-x64-*.lib') -ErrorAction SilentlyContinue)
    $debugDll = @(Get-ChildItem -Path (Join-Path $lib 'boost_system*-gd-x64-*.dll') -ErrorAction SilentlyContinue)
    $releaseDll = @(Get-ChildItem -Path (Join-Path $lib 'boost_system*-mt-x64-*.dll') -ErrorAction SilentlyContinue)
    if (-not $debugLib.Count -or -not $releaseLib.Count -or -not $debugDll.Count -or -not $releaseDll.Count) {
        Add-Missing 'Boost libraries' 'Build both x64 shared Debug (with ASan) and Release libraries as described in Readme\Build.md.' 'https://www.boost.org/'
    }
} else { Add-Missing 'Boost' 'Boost headers could not be verified using BOOST_ROOT.' 'https://www.boost.org/' }
if ($icu) {
    Test-PathEntry 'ICU runtime' (Join-Path (Get-Setting 'ICU4C_HOME') 'bin64')
    if (-not (Test-Path -LiteralPath (Join-Path (Get-Setting 'ICU4C_HOME') 'lib64\icuuc.lib'))) {
        Add-Missing 'ICU libraries' 'ICU lib64\icuuc.lib is missing.' 'https://github.com/unicode-org/icu/releases'
    }
} else { Add-Missing 'ICU' 'ICU development headers and x64 directories could not be verified.' 'https://github.com/unicode-org/icu/releases' }
if ($openssl) {
    $v = Get-Content -LiteralPath (Join-Path (Get-Setting 'OPENSSL_HOME') 'include\openssl\opensslv.h') -Raw
    if ($v -notmatch '(?m)^\s*#\s*define\s+OPENSSL_VERSION_MAJOR\s+3\b' -or
        -not (Test-Path -LiteralPath (Join-Path (Get-Setting 'OPENSSL_HOME') 'lib\libssl.lib')) -or
        -not (Test-Path -LiteralPath (Join-Path (Get-Setting 'OPENSSL_HOME') 'lib\libcrypto.lib'))) {
        Add-EnvironmentIssue 'OPENSSL_HOME' 'OpenSSL 3.x root with x64 lib\libssl.lib and lib\libcrypto.lib' (Get-Setting 'OPENSSL_HOME')
        Add-Missing 'OpenSSL' 'OpenSSL 3.x headers and x64 libssl.lib and libcrypto.lib are required.' 'https://www.openssl.org/'
    }
} else { Add-Missing 'OpenSSL' 'OpenSSL development files could not be verified using OPENSSL_HOME.' 'https://www.openssl.org/' }
if (-not $mklInclude -or -not $mklLib -or -not $oneapi) {
    Add-Missing 'Intel oneAPI / oneMKL' 'oneMKL headers, libraries, or ONEAPI_ROOT could not be verified.' 'https://www.intel.com/content/www/us/en/developer/tools/oneapi/base-toolkit-download.html' 'Intel.OneAPI.BaseToolkit'
}
if ($mklLib) {
    $mklDllFound = $false
    foreach ($entry in $pathEntries) {
        if (Test-Path -LiteralPath (Join-Path $entry 'mkl_rt.2.dll') -PathType Leaf) { $mklDllFound = $true; break }
    }
    if (-not $mklDllFound) { Add-EnvironmentIssue 'PATH' 'Include the directory containing the oneMKL redistributable mkl_rt.2.dll' $env:PATH }
}
if ($python) {
    try {
        $bits = & (Join-Path (Get-Setting 'PYTHON_HOME') 'python.exe') -c 'import struct; print(struct.calcsize("P") * 8)' 2>&1
        if ($LASTEXITCODE -ne 0 -or "$bits".Trim() -ne '64') { $python = $false }
    } catch { $python = $false }
    if (-not $python) { Add-EnvironmentIssue 'PYTHON_HOME' 'Root of a working 64-bit Python installation with development files' (Get-Setting 'PYTHON_HOME') }
}
if (-not $python) { Add-Missing 'Python' '64-bit Python development headers and libraries could not be verified using PYTHON_HOME.' 'https://www.python.org/downloads/windows/' 'Python.Python.3.13' }
if (-not $cuda) { Add-Missing 'CUDA toolkit' 'CUDA toolkit headers, libraries, and nvcc could not be verified using CUDA_PATH.' 'https://developer.nvidia.com/cuda-downloads' 'Nvidia.CUDA' }
if (-not $java) { Add-Missing 'JDK' 'JDK headers and libraries could not be verified using JAVA_HOME.' 'https://adoptium.net/temurin/releases/' 'EclipseAdoptium.Temurin.21.JDK' }
if (-not $optix -or -not $optixLib) { Add-Missing 'OptiX SDK' 'OptiX headers and Debug/Release optixDenoiser.lib are required for the pbrto and imgtool projects.' 'https://developer.nvidia.com/optix' }

if ($IncludeOracle) {
    $oracle = Test-PathValue 'ORACLE_HOME' 'Oracle x64 installation with oci\include\oci.h, oci\lib\msvc\oci.lib and bin' @('oci\include\oci.h', 'oci\lib\msvc\oci.lib', 'bin')
    if ($oracle) { Test-PathEntry 'Oracle runtime' (Join-Path (Get-Setting 'ORACLE_HOME') 'bin') }
    else { Add-Missing 'Oracle OCI' 'The Oracle x64 OCI SDK could not be verified using ORACLE_HOME.' 'https://www.oracle.com/database/technologies/oracle-database-software-downloads.html' }
}
if ($IncludeJulia) {
    $julia = Test-PathValue 'JULIA_HOME' 'Julia 1.13 root containing bin\julia.exe and include\julia\julia.h' @('bin\julia.exe', 'include\julia\julia.h', 'lib')
    if ($julia) {
        Test-PathEntry 'Julia runtime' (Join-Path (Get-Setting 'JULIA_HOME') 'bin')
        try {
            $juliaVersion = & (Join-Path (Get-Setting 'JULIA_HOME') 'bin\julia.exe') --version 2>&1
            if ($LASTEXITCODE -ne 0 -or "$juliaVersion" -notmatch 'julia version 1\.13\.') { $julia = $false }
        } catch { $julia = $false }
        if (-not $julia) {
            Add-EnvironmentIssue 'JULIA_HOME' 'Root of a working Julia 1.13 installation' (Get-Setting 'JULIA_HOME')
            Add-Missing 'Julia 1.13' 'JULIA_HOME must contain Julia 1.13.' 'https://julialang.org/downloads/'
        }
    } else { Add-Missing 'Julia' 'Julia development files could not be verified using JULIA_HOME.' 'https://julialang.org/downloads/' }
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = @()
if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
    $vs = @(& $vswhere -products '*' -version '[18.12.2,)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.Component.MSBuild -property installationPath)
}
if (-not $vs.Count) { Add-Missing 'Visual Studio' 'Visual Studio 18.12.2 or newer with MSBuild and x64 C++ tools is required.' 'https://visualstudio.microsoft.com/downloads/' }
$kits = Get-ItemProperty -Path 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' -Name KitsRoot10 -ErrorAction SilentlyContinue
$kitsRoot = if ($kits) { $kits.KitsRoot10 } else { $null }
if (-not $kitsRoot -or -not @(Get-ChildItem -Path (Join-Path $kitsRoot 'Include\*\um\Windows.h') -ErrorAction SilentlyContinue).Count) {
    Add-Missing 'Windows SDK' 'Install a Windows 10/11 SDK using Visual Studio Installer.' 'https://developer.microsoft.com/windows/downloads/windows-sdk/'
}
$dotnet = Get-Command dotnet.exe -CommandType Application -ErrorAction SilentlyContinue
$dotnetOk = $false
if ($dotnet) {
    $sdks = @(& $dotnet.Source --list-sdks 2>&1)
    if ($LASTEXITCODE -eq 0) {
        foreach ($sdk in $sdks) { if ("$sdk" -match '^(\d+)\.\d+\.\d+\s' -and [int]$Matches[1] -ge 10) { $dotnetOk = $true } }
    }
}
if (-not $dotnetOk) { Add-Missing '.NET SDK' 'Install the .NET 10 SDK or newer and make dotnet.exe available on PATH.' 'https://dotnet.microsoft.com/download/dotnet/10.0' 'Microsoft.DotNet.SDK.10' }
Test-Tool 'nasm' 'https://www.nasm.us/' 'NASM.NASM'
Test-Tool 'yasm' 'https://yasm.tortall.net/'
Test-Tool 'flex' 'https://github.com/lexxmark/winflexbison'
Test-Tool 'bison' 'https://github.com/lexxmark/winflexbison'
Test-Tool 'swig' 'https://www.swig.org/' 'SWIG.SWIG'
Test-Tool 'perl' 'https://strawberryperl.com/' 'StrawberryPerl.StrawberryPerl'

if ($testData) {
    $probePath = Join-Path (Get-Setting 'HCC_TEST_DATA_ROOT') ('.hcc-setup-' + [guid]::NewGuid().ToString('N') + '.tmp')
    $probeCreated = $false
    try {
        $probe = [IO.File]::Open($probePath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
        $probeCreated = $true
        $probe.Dispose()
    } catch {
        Add-EnvironmentIssue 'HCC_TEST_DATA_ROOT' 'Existing writable test-data directory with approximately 40 GB free' (Get-Setting 'HCC_TEST_DATA_ROOT')
    } finally {
        if ($probeCreated) {
            try { Remove-Item -LiteralPath $probePath -Force -ErrorAction Stop }
            catch {
                Write-Warning "Could not remove test file ${probePath}: $_"
                Add-EnvironmentIssue 'HCC_TEST_DATA_ROOT' 'Directory where test files can be created and removed' (Get-Setting 'HCC_TEST_DATA_ROOT')
            }
        }
    }
    try {
        $drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot((Get-Setting 'HCC_TEST_DATA_ROOT')))
        if ($drive.AvailableFreeSpace -lt 40GB) { Write-Warning 'HCC_TEST_DATA_ROOT has less than the recommended 40 GB free.' }
    } catch { Write-Warning "Could not determine free space for HCC_TEST_DATA_ROOT: $_" }
}

if ($issues.Count) {
    Write-Host "`nMissing or incorrect environment variables (current process):"
    foreach ($issue in $issues) {
        Write-Host "- $($issue.Name)`n  Current: $($issue.Current)`n  Required: $($issue.Required)"
    }
}
if ($missing.Count) {
    Write-Host "`nMissing or unverifiable dependencies:"
    foreach ($item in $missing) { Write-Host "- $($item.Name): $($item.Detail)" }
    if (-not $NoInstall) {
        $winget = Get-Command winget.exe -CommandType Application -ErrorAction SilentlyContinue
        foreach ($item in $missing) {
            if ($item.Package -and $winget) {
                $answer = Read-Host "Install $($item.Name) using winget ($($item.Package))? [y/N]"
                if ($answer -match '^[yY]([eE][sS])?$') {
                    & $winget.Source install --id $item.Package --exact --source winget --accept-source-agreements --accept-package-agreements
                    if ($LASTEXITCODE -ne 0) { Write-Warning "Installation of $($item.Name) failed with exit code $LASTEXITCODE." }
                }
            } else {
                $answer = Read-Host "Open the official download page for $($item.Name) ($($item.Url))? [y/N]"
                if ($answer -match '^[yY]([eE][sS])?$') { Start-Process $item.Url }
            }
        }
        Write-Host 'After installing, open a new shell, set the required variables, and run this script again.'
    }
}
if ($missing.Count -or $issues.Count) { exit 1 }
Write-Host 'All checked prerequisites and environment variables are present.'
exit 0
