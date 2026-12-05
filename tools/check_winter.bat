@echo off
setlocal
pushd "%~dp0.." || exit /b 2
if not exist build mkdir build
if /i "%~1"=="tests" goto tests
if /i "%~1"=="build" goto build
popd
exit /b 2
:tests
call tools\run_tests.bat > build\winter-tests.log 2>&1
set "NLBINDER_RESULT=%ERRORLEVEL%"
type build\winter-tests.log | findstr /C:"Test exit code:"
goto finish
:build
call tools\build_release.bat > build\winter-build.log 2>&1
set "NLBINDER_RESULT=%ERRORLEVEL%"
>>build\winter-build.log echo WINTER_RELEASE_BUILD_EXIT_CODE=%NLBINDER_RESULT%
type build\winter-build.log | findstr /C:"NLBinder.asi" /C:"WINTER_RELEASE_BUILD_EXIT_CODE="
:finish
popd
exit /b %NLBINDER_RESULT%
