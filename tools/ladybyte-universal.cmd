@echo off
setlocal
rem Use the x64 host CLI while leaving target selection to the consumer's CMake.
if not defined Ladybyte_DIR set "Ladybyte_DIR=%~dp0..\lib\cmake\Ladybyte"
python "%~dp0..\x64\bin\ladybyte" %*
