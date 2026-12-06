@echo off
setlocal
pushd "%~dp0.." || exit /b 2
if not exist build mkdir build
if /i "%~1"=="tests" goto tests
if /i "%~1"=="build" goto build
popd
exit /b 2
:tests
call tools\run_tests.bat > build\v015-tests.log 2>&1
set "NLBINDER_RESULT=%ERRORLEVEL%"
type build\v015-tests.log | findstr /C:"Test exit code:"
goto finish
:build
call tools\build_release.bat > build\v015-build.log 2>&1
set "NLBINDER_RESULT=%ERRORLEVEL%"
>>build\v015-build.log echo V015_RELEASE_BUILD_EXIT_CODE=%NLBINDER_RESULT%
type build\v015-build.log | findstr /C:"NLBinder.asi" /C:"V015_RELEASE_BUILD_EXIT_CODE="
:finish
popd
exit /b %NLBINDER_RESULT%
