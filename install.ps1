$ErrorActionPreference = "Stop"

$RootDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$BinDir = Join-Path $env:LOCALAPPDATA "Gravion\bin"
$VSCodeExt = Join-Path $env:USERPROFILE ".vscode\extensions\toyirov.gravion-lang-1.1.0"
$CursorExt = Join-Path $env:USERPROFILE ".cursor\extensions\toyirov.gravion-lang-1.1.0"

Write-Host "==> Building Gravion (.grv)..."
cmake -S $RootDir -B (Join-Path $RootDir "build") -DCMAKE_BUILD_TYPE=Release
cmake --build (Join-Path $RootDir "build") --config Release

New-Item -ItemType Directory -Force -Path $BinDir | Out-Null
$ReleaseExe = Join-Path $RootDir "build\Release\gravion.exe"
$DirectExe = Join-Path $RootDir "build\gravion.exe"

if (Test-Path $ReleaseExe) {
  Copy-Item $ReleaseExe (Join-Path $BinDir "gravion.exe") -Force
} elseif (Test-Path $DirectExe) {
  Copy-Item $DirectExe (Join-Path $BinDir "gravion.exe") -Force
} else {
  throw "Could not find built gravion.exe"
}

$UserPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($UserPath -notlike "*$BinDir*") {
  [Environment]::SetEnvironmentVariable("Path", "$UserPath;$BinDir", "User")
  Write-Host "==> Added $BinDir to User PATH"
}

if (Test-Path (Join-Path $env:USERPROFILE ".vscode")) {
  if (Test-Path $VSCodeExt) { Remove-Item $VSCodeExt -Recurse -Force }
  Copy-Item (Join-Path $RootDir "vscode-gravion") $VSCodeExt -Recurse -Force
  Write-Host "==> Installed VS Code extension to $VSCodeExt"
}

if (Test-Path (Join-Path $env:USERPROFILE ".cursor")) {
  if (Test-Path $CursorExt) { Remove-Item $CursorExt -Recurse -Force }
  Copy-Item (Join-Path $RootDir "vscode-gravion") $CursorExt -Recurse -Force
  Write-Host "==> Installed Cursor extension to $CursorExt"
}

Write-Host ""
Write-Host "Done! Open a new terminal and run: gravion examples\newtons_cradle.grv"
