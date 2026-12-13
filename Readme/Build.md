# Build instructions
Please note: This solution is for 64-bit builds only.

The provided code has been tried and tested on Windows 11 and Windows 2022 server.
 
## Requirements
To build the solution you need:
- [Visual Studio 18.12.2](https://visualstudio.microsoft.com/vs/) Ensure that you have installed support for .Net 10, 64-bit C++ development and 64-bit python development. 
- [boost c++ libraries](https://www.boost.org/)
- [nasm](https://www.nasm.us/) 
- [yasm](https://yasm.tortall.net/)
- [julia](https://julialang.org/) version 1.13 - Only needed to build `Harlinn.Julia` and related projects.
- [Oracle OCI](https://www.oracle.com/downloads/) - Only needed to build `Harlinn.OCI` and related projects.
- [Intel® oneAPI Base Toolkit](https://software.intel.com/content/www/us/en/develop/tools/oneapi/base-toolkit/download.html)
- [WinFlexBison - Flex and Bison for Microsoft Windows](https://github.com/lexxmark/winflexbison)
- [swig](http://www.swig.org/)
- [perl](https://www.perl.org/)
- [OpenSSL](https://www.openssl.org/)
- [nVidia CUDA toolkit](https://developer.nvidia.com/cuda-toolkit)
- [International Components for Unicode](https://github.com/unicode-org/icu)

Make sure you install 64-bit binaries, libraries and headers. The pbrto and imgtool projects also require the [NVIDIA OptiX SDK](https://developer.nvidia.com/optix); Java-related projects require a 64-bit JDK.

### Local prerequisite check

From the repository root, run `.\sripts\local_setup.ps1` in PowerShell. The script checks the current process environment, reports missing or incorrect settings, and offers installation using Windows Package Manager where supported or opens the official download page. It does not change environment variables. Installers and libraries that need manual configuration, including Boost's Debug and Release builds, must be completed separately. Open a new shell after installation or environment changes, then run the check again.

Use `-NoInstall` for a non-interactive check; the script exits with code 1 if checks fail. Add `-IncludeOracle` and/or `-IncludeJulia` when building the Oracle- or Julia-dependent projects (including Oracle-enabled GDAL). The check is not a substitute for building the solution. The build rules require commands named `flex.exe` and `bison.exe` on `PATH`; verify those names when installing WinFlexBison.

Before building you need to set a few environment variables:
- **BOOST_ROOT** must point to the root of your boost C++ installation
- **HCC_TEST_DATA_ROOT** must point to a folder where the 
  test programs can create sub folders used by the test 
  and example programs for the LMDB and ESE databases. 
  Make sure you have about 40GB of available free space 
  for the databases. 
- **JULIA_HOME** must point to the root of your Julia installation.
- **ORACLE_HOME** must point to the root of your Oracle installation.
- **HCC_HOME** must point to the directory containing Harlinn.Windows.sln.
- **PROJ_LIB** must point to ***%HCC_HOME%**\\Share\\proj*
- **GDAL_DATA** must point to ***%HCC_HOME%**\\Share\\gdal*
- **ICU4C_HOME** must point to the root directory of your ICU installation
- **OPENSSL_HOME** must point to the root of your openssl 3.x installation, which is the directory containing the bin, include and lib directories.
- **INTEL_MKL_INCLUDE** must point to the directory containing the Intel Math Kernel Library include files
- **INTEL_MKL_LIB** must point to the directory containing the Intel Math Kernel Library *.lib files
- **ONEAPI_ROOT** must point to the oneAPI root, with a trailing backslash; `mkl\latest\include` must exist beneath it.
- **PYTHON_HOME** must point to the root folder of your python installation.
- **CUDA_PATH** must point to the CUDA toolkit root.
- **JAVA_HOME** must point to the 64-bit JDK root for Java-related projects.
- **OPTIX_HOME** must point to the OptiX SDK include directory for pbrto and imgtool.
- **OPTIX_LIB_DIR** must point to the directory containing the `Debug` and `Release` builds of `optixDenoiser.lib` for pbrto and imgtool.

The PATH environment variable must be updated to reference:
- **%BOOST_ROOT%**\stage\lib
- **%ICU4C_HOME%**\bin64 
- **%JULIA_HOME%**\bin
- **%ORACLE_HOME%**\bin
- The directory containing yasm.exe
- The directory containing nasm.exe
- The directory containing perl.exe
- The directory containing flex.exe
- The directory containing bison.exe
- The directory containing swig.exe
- The directory containing the MKL redistributable dlls

## Visual Studio sometimes hangs while building 
Visual Studio sometimes hangs while building the entire solution. The work-around is to split the build, 
and this can be done by first building 3rdParty\Harlinn.skia and then 3rdParty\Harlinn.gdal separately,
before building the rest of the solution.

It looks like this is caused by a race inside Visual Studio. When it hangs, Visual Studio uses 100% of one core, 
and the devenv.exe process must be killed and restarted before continuing the build.

## Command line for building the boost libraries
After downloading the boost libraries, you need to build boost using the following commands:
```
bootstrap

b2 -j8 address-model=64 threading=multi variant=debug link=shared --build-type=complete cxxstd=latest cflags=/arch:AVX2 cflags=/fsanitize=address cflags=/sdl stage

b2 -j8 address-model=64 threading=multi variant=release link=shared --build-type=complete cxxstd=latest cflags=/arch:AVX2 stage
```
The first invocation of b2 performs a debug build of the boost libraries as dlls with the 
address sanitizer and sdl enabled, while the second performs a dll release build.   

## Make sure x64 is selected in the *Solution Platforms* drop-down in Visual Studio
Make sure you compile for x64 by selecting x64 from the solution platforms drop-down 
in Visual Studio, and do a release build first. Harlinn.GeographicLib.Net needs a 
release build of Harlinn.GeographicLib to be available before it can be built.

If you plan to test the code on a system that does not support AVX2, you need to change 
the **Enable Enhanced Instruction Set** setting under **C/C++ ⇒ Code Generation** 
to a value suitable for your system.
 
## .Net 10.0 support
The [.Net 10.0](https://dotnet.microsoft.com/download/dotnet/10.0) SDK, or newer, is 
required to build the C# code.

## Julia support
If you want to build the Harlinn.Julia library you need to have a 64-bit version of
[Julia](https://julialang.org/) installed on your computer. The **JULIA_HOME** environment
variable must point to the root of your Julia installation.

## Oracle 
### Oracle authentication
You need to manually copy *$(SolutionDir)Tests\Harlinn.OCI.Tests\Harlinn.OCI.Tests.xml** 
into both the *$(SolutionDir)x64\Debug* folder and the *$(SolutionDir)x64\Release* folder.
You also need to edit this file before copying to provide Oracle login information for 
the Harlinn.OCI.Tests project.

### Oracle Call Interface (OCI) support
If you want to build Harlinn.OCI, Harlinn.OCI.Tests and related the examples you need
a 64-bit [Oracle](https://www.oracle.com/database/technologies/oracle19c-windows-downloads.html) 
installation that includes the oracle C based OCI API. The build expects the **ORACLE_HOME** 
environment variable to point to the root of your oracle installation.

Before running the unit tests in Harlinn.OCI.Tests you need to create the tables
defined in *$(SolutionDir)Tests\Harlinn.OCI.Tests\SQL\TestTables.sql* 

 



