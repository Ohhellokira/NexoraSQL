$ErrorActionPreference = "Stop"

$repo = "Ohhellokira/NexoraSQL"
$installDir = "$env:LOCALAPPDATA\NexoraSQL"
$exePath = "$installDir\nexorasql.exe"

if (-not (Test-Path $installDir)) {
    New-Item -ItemType Directory -Path $installDir | Out-Null
}

$url = "https://github.com/$repo/releases/latest/download/nexorasql-windows-x64.exe"
Write-Host "Downloading NexoraSQL..."
Invoke-WebRequest -Uri $url -OutFile $exePath

$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$installDir*") {
    [Environment]::SetEnvironmentVariable("Path", "$userPath;$installDir", "User")
    Write-Host "Added $installDir to your PATH (open a new terminal for it to take effect)."
}

$startMenuDir = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs"
$shortcutPath = "$startMenuDir\NexoraSQL.lnk"
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut($shortcutPath)
$shortcut.TargetPath = $exePath
$shortcut.IconLocation = $exePath
$shortcut.Save()

Write-Host "Installed to $exePath"
Write-Host "Added to your Start Menu as NexoraSQL (searchable right away)."
Write-Host "Run it with: nexorasql (in a new terminal), from the Start Menu, or launch the exe directly for now."
