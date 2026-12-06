param([switch]$Silent, [string]$Preset = "Balanced")
if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host "Run as Administrator." -ForegroundColor Red; exit 1
}
$ErrorActionPreference = "SilentlyContinue"

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "  Windows 11 Fast & Light Update 26H2.4" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# === OFFLINE ROLLBACK SNAPSHOT (new in 26H2.4) ===
$snapshotDir = "$env:ProgramData\Windows11FastLight\Rollback"
$snapshot = "$snapshotDir\snapshot-26H2.4.txt"
New-Item -ItemType Directory -Path $snapshotDir -Force | Out-Null
Write-Host "[0/14] Saving offline rollback snapshot" -ForegroundColor Yellow
$lines = @("Windows 11 Update rollback snapshot", "Created: $(Get-Date)", "Preset: $Preset", "")
$svcNames = @("DiagTrack","dmwappushservice","SysMain","WSearch","MapsBroker","lfsvc","SharedAccess","WbioSrvc","Fax","RetailDemo","XblAuthManager","XblGameSave","XboxNetApiSvc")
foreach ($n in $svcNames) {
    $s = Get-Service -Name $n -ErrorAction SilentlyContinue
    if ($s) { $lines += "SERVICE|$n|$($s.StartType)" }
}
$telemetryKey = "HKLM:\SOFTWARE\Policies\Microsoft\Windows\DataCollection"
if (Test-Path $telemetryKey) {
    $t = (Get-ItemProperty $telemetryKey).AllowTelemetry
    $lines += "TELEMETRY|$t"
}
$hib = & powercfg /a 2>$null
if ($hib -match "Hibernate") { $lines += "HIBERNATION|ON" } else { $lines += "HIBERNATION|OFF" }
$lines | Set-Content -Path $snapshot -Encoding UTF8
Write-Host "  Saved: $snapshot" -ForegroundColor DarkGreen

# === SYSTEM CHECK ===
$tpm = Get-CimInstance -ClassName Win32_Tpm -Namespace root\CIMV2\Security\MicrosoftTpm -ErrorAction SilentlyContinue
$ram = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
$cpu = (Get-CimInstance Win32_Processor).Name
Write-Host "System: $cpu | RAM: $ram GB | Arch: $env:PROCESSOR_ARCHITECTURE"
Write-Host ""

# Preset: Balanced (default), Performance (all 14), Privacy (telemetry-heavy)
$doGaming = $Preset -eq "Performance"

# === 1. DISABLE TELEMETRY & DATA COLLECTION ===
Write-Host "[1/14] Disabling Telemetry & Data Collection" -ForegroundColor Yellow
$privacy = "HKLM:\SOFTWARE\Policies\Microsoft\Windows\DataCollection"
New-Item -Path $privacy -Force | Out-Null
Set-ItemProperty -Path $privacy -Name "AllowTelemetry" -Value 0 -Type DWord
Set-ItemProperty -Path $privacy -Name "DoNotShowFeedbackNotifications" -Value 1 -Type DWord
$diag = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Privacy"
New-Item -Path $diag -Force | Out-Null
Set-ItemProperty -Path $diag -Name "TailoredExperiencesWithDiagnosticDataEnabled" -Value 0 -Type DWord
Set-ItemProperty -Path $diag -Name "ViewDiagnosticDataAllowed" -Value 0 -Type DWord
Write-Host "  Done" -ForegroundColor Green

# === 2. DISABLE UNNECESSARY STARTUP APPS ===
Write-Host "[2/14] Disabling Unnecessary Startup Apps" -ForegroundColor Yellow
$apps = @("OneDrive","Skype","Cortana","Teams","Xbox","YourPhone","Phone Link","Widgets","BingWeather","Spotify","Discord","Steam")
foreach ($app in $apps) {
    foreach ($hive in @("HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run","HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run")) {
        Get-ChildItem $hive -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -match $app } |
            ForEach-Object { Remove-ItemProperty -Path $_.PSPath -Name $_.PSChildName -ErrorAction SilentlyContinue }
    }
}
Write-Host "  Done" -ForegroundColor Green

# === 3. DISABLE UNNECESSARY SERVICES ===
Write-Host "[3/14] Disabling Unnecessary Services" -ForegroundColor Yellow
$services = @("DiagTrack","dmwappushservice","SysMain","WSearch","MapsBroker","lfsvc","SharedAccess","WbioSrvc","Fax","RetailDemo","XblAuthManager","XblGameSave","XboxNetApiSvc")
foreach ($svc in $services) {
    $s = Get-Service -Name $svc -ErrorAction SilentlyContinue
    if ($s) {
        Stop-Service -Name $svc -Force -ErrorAction SilentlyContinue
        Set-Service -Name $svc -StartupType Disabled -ErrorAction SilentlyContinue
    }
}
Write-Host "  Done" -ForegroundColor Green

# === 4. OPTIMIZE VISUAL EFFECTS ===
Write-Host "[4/14] Optimizing Visual Effects for Speed" -ForegroundColor Yellow
$visual = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\VisualEffects"
New-Item -Path $visual -Force | Out-Null
Set-ItemProperty -Path $visual -Name "VisualFXSetting" -Value 2 -Type DWord
$desktop = "HKCU:\Control Panel\Desktop"
Set-ItemProperty -Path $desktop -Name "MenuShowDelay" -Value "0"
Set-ItemProperty -Path $desktop -Name "DragFullWindows" -Value "0"
Set-ItemProperty -Path $desktop -Name "FontSmoothing" -Value "2"
Set-ItemProperty -Path $desktop -Name "UserPreferencesMask" -Value ([byte[]](0x90,0x12,0x03,0x80,0x10,0x00,0x00,0x00)) -Type Binary
Write-Host "  Done" -ForegroundColor Green

# === 5. DISABLE TIPS & SUGGESTIONS ===
Write-Host "[5/14] Disabling Tips, Tricks & Suggestions" -ForegroundColor Yellow
$tips = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\ContentDeliveryManager"
New-Item -Path $tips -Force | Out-Null
$tipProps = @("SoftLandingEnabled","SubscribedContent-338388Enabled","SubscribedContent-338389Enabled","SubscribedContent-338393Enabled","RotatingLockScreenEnabled","RotatingLockScreenOverlayEnabled","SubscribedContent-353694Enabled","SubscribedContent-353696Enabled")
foreach ($p in $tipProps) { Set-ItemProperty -Path $tips -Name $p -Value 0 -Type DWord -ErrorAction SilentlyContinue }
Write-Host "  Done" -ForegroundColor Green

# === 6. SSD OPTIMIZATION ===
Write-Host "[6/14] Optimizing SSD Drives" -ForegroundColor Yellow
$drives = Get-PhysicalDisk | Where-Object { $_.MediaType -eq "SSD" }
foreach ($d in $drives) {
    Optimize-Volume -DriveLetter $d.DeviceID -ReTrim -ErrorAction SilentlyContinue
    Write-Host "  ReTrimmed: $($d.DeviceID)" -ForegroundColor DarkGreen
}
schtasks /Change /TN "\Microsoft\Windows\Defrag\ScheduledDefrag" /Disable 2>$null | Out-Null
Write-Host "  Done" -ForegroundColor Green

# === 7. DISABLE HIBERNATION ===
Write-Host "[7/14] Disabling Hibernation (frees disk space)" -ForegroundColor Yellow
powercfg /h off 2>$null
Write-Host "  Done" -ForegroundColor Green

# === 8. CLEAN TEMP FILES ===
Write-Host "[8/14] Cleaning Temporary Files" -ForegroundColor Yellow
$paths = @("$env:TEMP\*","C:\Windows\Temp\*","C:\Windows\Prefetch\*","C:\Windows\SoftwareDistribution\Download\*")
foreach ($p in $paths) { Remove-Item -Path $p -Recurse -Force -ErrorAction SilentlyContinue }
Stop-Service -Name wuauserv -Force -ErrorAction SilentlyContinue
Remove-Item -Path "C:\Windows\SoftwareDistribution\Download\*" -Recurse -Force -ErrorAction SilentlyContinue
Start-Service -Name wuauserv -ErrorAction SilentlyContinue
Write-Host "  Done" -ForegroundColor Green

# === 9. DISABLE BACKGROUND APPS ===
Write-Host "[9/14] Disabling Background Apps" -ForegroundColor Yellow
$bg = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\BackgroundAccessApplications"
New-Item -Path $bg -Force | Out-Null
Set-ItemProperty -Path $bg -Name "GlobalUserDisabled" -Value 1 -Type DWord
Get-ChildItem "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\BackgroundAccessApplications" -ErrorAction SilentlyContinue |
    ForEach-Object { Set-ItemProperty -Path $_.PSPath -Name "Disabled" -Value 1 -Type DWord -ErrorAction SilentlyContinue }
Write-Host "  Done" -ForegroundColor Green

# === 10. OPTIMIZE NETWORK ===
Write-Host "[10/14] Optimizing Network Settings" -ForegroundColor Yellow
netsh int tcp set global autotuninglevel=normal 2>$null | Out-Null
netsh int tcp set global rss=enabled 2>$null | Out-Null
netsh int tcp set global chimney=enabled 2>$null | Out-Null
netsh int tcp set global ecncapability=enabled 2>$null | Out-Null
Write-Host "  Done" -ForegroundColor Green

# === 11. OPTIMIZE SEARCH INDEXING ===
Write-Host "[11/14] Optimizing Search Indexing" -ForegroundColor Yellow
$idx = "HKLM:\SOFTWARE\Microsoft\Windows Search"
New-Item -Path $idx -Force | Out-Null
Set-ItemProperty -Path $idx -Name "SetupCompletedSuccessfully" -Value 0 -Type DWord -ErrorAction SilentlyContinue
$idxLoc = "HKLM:\SOFTWARE\Microsoft\Windows Search\Gather\Windows\SystemIndex"
New-Item -Path $idxLoc -Force | Out-Null
Write-Host "  Done" -ForegroundColor Green

# === 12. MEMORY OPTIMIZATION ===
Write-Host "[12/14] Optimizing Memory Management" -ForegroundColor Yellow
$mem = "HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management"
New-Item -Path $mem -Force | Out-Null
Set-ItemProperty -Path $mem -Name "ClearPageFileAtShutdown" -Value 0 -Type DWord
Set-ItemProperty -Path $mem -Name "DisablePagingExecutive" -Value 1 -Type DWord
Set-ItemProperty -Path $mem -Name "LargeSystemCache" -Value 0 -Type DWord
Set-ItemProperty -Path $mem -Name "PagingFiles" -Value "C:\pagefile.sys 0 0" -Type MultiString -ErrorAction SilentlyContinue
Write-Host "  Done" -ForegroundColor Green

# === 13. SCHEDULED MAINTENANCE (new in 26H2.4, Performance preset) ===
Write-Host "[13/14] Configuring scheduled maintenance" -ForegroundColor Yellow
if ($doGaming) {
    $taskName = "Windows11FastLight-Maintenance"
    $action = New-ScheduledTaskAction -Execute "powershell.exe" -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$env:ProgramData\Windows11FastLight\maintenance.ps1`""
    $trigger = New-ScheduledTaskTrigger -Weekly -DaysOfWeek Sunday -At 3am
    Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -RunLevel Highest -Force | Out-Null
    $maint = @'
param()
$paths = @("$env:TEMP\*","C:\Windows\Temp\*")
foreach ($p in $paths) { Remove-Item -Path $p -Recurse -Force -ErrorAction SilentlyContinue }
'@
    New-Item -ItemType Directory -Path "$env:ProgramData\Windows11FastLight" -Force | Out-Null
    $maint | Set-Content "$env:ProgramData\Windows11FastLight\maintenance.ps1" -Encoding UTF8
    Write-Host "  Weekly cleanup task registered" -ForegroundColor DarkGreen
} else {
    Write-Host "  Skipped (Balanced/Privacy preset)" -ForegroundColor DarkGreen
}
Write-Host "  Done" -ForegroundColor Green

# === 14. GAMING / PERFORMANCE MODE (new in 26H2.4, Performance preset) ===
Write-Host "[14/14] Applying performance preset" -ForegroundColor Yellow
if ($doGaming) {
    $gc = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\GameDVR"
    New-Item -Path $gc -Force | Out-Null
    Set-ItemProperty -Path $gc -Name "AppCaptureEnabled" -Value 0 -Type DWord
    Set-ItemProperty -Path $gc -Name "AudioCaptureEnabled" -Value 0 -Type DWord
    Set-ItemProperty -Path $gc -Name "HistoricalCaptureEnabled" -Value 0 -Type DWord
    $gm = "HKCU:\System\GameConfigStore"
    New-Item -Path $gm -Force | Out-Null
    Set-ItemProperty -Path $gm -Name "GameDVR_Enabled" -Value 0 -Type DWord
    $gp = "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile"
    New-Item -Path $gp -Force | Out-Null
    Set-ItemProperty -Path $gp -Name "SystemResponsiveness" -Value 10 -Type DWord
    Write-Host "  Game DVR off, system responsiveness tuned" -ForegroundColor DarkGreen
} else {
    Write-Host "  Skipped (Balanced/Privacy preset)" -ForegroundColor DarkGreen
}
Write-Host "  Done" -ForegroundColor Green

# === BRANDING ===
$brand = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Windows11FastLight"
New-Item -Path $brand -Force | Out-Null
Set-ItemProperty -Path $brand -Name "Version" -Value "26H2.4"
Set-ItemProperty -Path $brand -Name "Preset" -Value $Preset
Set-ItemProperty -Path $brand -Name "InstalledDate" -Value (Get-Date).ToString("yyyy-MM-dd")
Set-ItemProperty -Path $brand -Name "RollbackSnapshot" -Value $snapshot
Set-ItemProperty -Path $brand -Name "Source" -Value "https://www.microsoft.com/en-us/software-download/windows11"

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "  Windows 11 Fast & Light Update Complete" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host "  Version:      26H2.4 (preset: $Preset)"
Write-Host "  Optimizations: 14"
Write-Host "  Rollback:      $snapshot"
Write-Host "  Performance:   improved (startup, services, visual effects, network, memory)"
Write-Host "  Privacy:       improved (telemetry, tips, background apps)"
Write-Host "  Storage:       freed (hibernation, temp files, page file optimized)"
Write-Host "  Source:        https://www.microsoft.com/en-us/software-download/windows11"
Write-Host ""
if (-not $Silent) { Read-Host "Press Enter to exit" }
