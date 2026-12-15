@echo off
cd /d "%~dp0"
if /i "%1"=="clean" (
    if exist _build rmdir /s /q _build
    exit /b
)
doxygen Doxyfile || exit /b 1
python tools\check_platform_api.py || exit /b 1
sphinx-build -E -W -b html . _build/html
