@echo off
rem Builds Mesen2 Release x64 with VS 2026 Build Tools
setlocal
set "MSB=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
set "DEV=%~dp0.."
set "SLN=%DEV%\mesen2\"
python "%DEV%\tools\check-connector.py" || exit /b 1
set "NATIVE=/m /nologo /v:m /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /p:WindowsTargetPlatformVersion=10.0.26100.0 /p:SolutionDir=%SLN%"
"%MSB%" "%SLN%InteropDLL\InteropDLL.vcxproj" %NATIVE% || exit /b 1
"%MSB%" "%SLN%Windows\Windows.vcxproj" %NATIVE% || exit /b 1
dotnet build "%SLN%UI\UI.csproj" -c Release -p:Platform=x64 -p:SolutionDir=%SLN% -nologo -v:m || exit /b 1
