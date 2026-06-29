@echo off
setlocal

set PROJECT_DIR=D:\tencent_HW\tencent_HW_new
set UE_ROOT=D:\UE_5.7
set ANDROID_HOME=D:\UE_Android_Tools\AndroidSdk
set ANDROID_SDK_ROOT=D:\UE_Android_Tools\AndroidSdk
set JAVA_HOME=D:\UE_Android_Tools\JDK\jdk-17.0.19+10
set NDKROOT=D:\UE_Android_Tools\AndroidSdk\ndk\27.2.12479018
set NDK_ROOT=%NDKROOT%
set GRADLE_USER_HOME=D:\UE_Android_Tools\GradleCache
set ARCHIVE_DIR=%PROJECT_DIR%\Packaged\Android_ASTC

if not exist "%ARCHIVE_DIR%" mkdir "%ARCHIVE_DIR%"

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
 -SkipTurnkey ^
 -project="%PROJECT_DIR%\tencent_HW_new.uproject" ^
 -noP4 ^
 -platform=Android ^
 -cookflavor=ASTC ^
 -clientconfig=Development ^
 -build ^
 -cook ^
 -allmaps ^
 -stage ^
 -pak ^
 -package ^
 -archive ^
 -archivedirectory="%ARCHIVE_DIR%" ^
 -utf8output

pause
