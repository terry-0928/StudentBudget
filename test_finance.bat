@echo off
rem Run finance tests (build Project1 x64 first)
setlocal
set "EXE=%~dp0Project1\x64\Debug\Project1.exe"
if not exist "%EXE%" set "EXE=%~dp0Project1\x64\Release\Project1.exe"
if not exist "%EXE%" (
    echo Project1.exe was not found.
    echo Open Project1\Project1.sln in Visual Studio, choose Debug and x64,
    echo then use Build ^> Build Solution, and run this file again.
    echo.
    pause
    exit /b 2
)
for %%F in ("%EXE%") do echo Program: %%~fF
for %%F in ("%EXE%") do echo Built:   %%~tF
echo.
pushd "%TEMP%"
"%EXE%" --test-finance
set "RESULT=%ERRORLEVEL%"
popd
echo.
if "%RESULT%"=="0" (echo All finance tests passed.) else (echo Some finance tests failed. Exit code: %RESULT%)
echo.
pause
exit /b %RESULT%
