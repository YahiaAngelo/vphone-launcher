@if exist "%~dp0python\python.exe" ("%~dp0python\python.exe" -X utf8 "%~dp0ios" %*) else (python -X utf8 "%~dp0ios" %*)
