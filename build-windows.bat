@echo off
setlocal
cmake -B build -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release --target LOWEND_VST3 -j
if errorlevel 1 exit /b 1
echo.
echo Done! Copy build\LOWEND_artefacts\Release\VST3\LOWEND.vst3 to C:\Program Files\Common Files\VST3\
pause
