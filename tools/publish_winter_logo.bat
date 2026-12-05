@echo off
setlocal
pushd "%~dp0.." || exit /b 2
if not defined NLBINDER_PYTHON set "NLBINDER_PYTHON=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if /i not "%~1"=="prepare" if /i not "%~1"=="publish" (popd & exit /b 2)
"%NLBINDER_PYTHON%" "%~dp0publish_winter_logo.py" %1
set "NLBINDER_RESULT=%ERRORLEVEL%"
popd
exit /b %NLBINDER_RESULT%
