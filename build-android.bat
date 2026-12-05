@echo off
setlocal
for /d %%D in ("C:\Program Files\Microsoft\jdk-17*") do set "JAVA_HOME=%%D"
set "ANDROID_HOME=%LOCALAPPDATA%\Android\Sdk"
set "ANDROID_SDK_ROOT=%ANDROID_HOME%"
set "PATH=%JAVA_HOME%\bin;%ANDROID_HOME%\platform-tools;%PATH%"

set "TASK=%~1"
if "%TASK%"=="" set "TASK=:TMessagesProj_AppStandalone:assembleAfatStandalone"

cd /d "%~dp0"
"%JAVA_HOME%\bin\java.exe" -Xmx64m -Dorg.gradle.appname=gradlew -classpath "gradle\wrapper\gradle-wrapper.jar" org.gradle.wrapper.GradleWrapperMain %TASK% --stacktrace
endlocal
