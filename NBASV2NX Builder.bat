@echo off
rem SPDX-License-Identifier: GPL-3.0-only
rem NBASV2NX Builder: double-click to set up the tools, build NBASV2NX.nro from
rem your own NBA Street Vol. 2 (PAL Xbox) game and copy it to the SD card (docs/windows-guide.md).
start "" powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0tools\windows\builder.ps1"
