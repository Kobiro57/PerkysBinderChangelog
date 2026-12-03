@echo off
setlocal
pushd "%~dp0.." || exit /b 2
if not defined NLBINDER_PYTHON set "NLBINDER_PYTHON=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if /i "%~1"=="prepare" goto run
if /i "%~1"=="publish" goto run
popd
exit /b 2
:run
"%NLBINDER_PYTHON%" "%~dp0publish_voice_release.py" %1
set "NLBINDER_RESULT=%ERRORLEVEL%"
popd
exit /b %NLBINDER_RESULT%
