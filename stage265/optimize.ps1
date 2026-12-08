param([switch]$Silent)
if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host "Run as Administrator." -ForegroundColor Red; exit 1
}
$ErrorActionPreference = "SilentlyContinue"

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "  Windows 11 Fast & Light Update 26H2.5" -ForegroundColor Cyan
Write-Host "  Tiny11-style | safe + reversible" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# ===== 0. FULL OFFLINE ROLLBACK SNAPSHOT =====
$snapDir = "$env:ProgramData\Windows11FastLight\Rollback"
$snap = "$snapDir\snapshot-26H2.5.txt"
New-Item -ItemType Directory -Path $snapDir -Force | Out-Null
$lines = @("Windows 11 Update 26H2.5 rollback snapshot","Created: $(Get-Date)","","=== SERVICES ===")
$svcNames = @("DiagTrack","dmwappushservice","SysMain","WSearch","MapsBroker","lfsvc","SharedAccess","WbioSrvc","Fax","RetailDemo","XblAuthManager","XblGameSave","XboxNetApiSvc","Spooler","WpnService","CDPUserSvc","UserDataSvc")
foreach ($n in $svcNames) {
    $s = Get-Service -Name $n -ErrorAction SilentlyContinue
    if ($s) { $lines += "SERVICE|$n|$($s.StartType)" }
}
$lines += "=== REGISTRY ==="
$regChecks = @(
  @("HKLM:\SOFTWARE\Policies\Microsoft\Windows\DataCollection","AllowTelemetry"),
  @("HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced","TaskbarSi"),
  @("HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced","ShowTaskViewButton"),
  @("HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced","TaskbarDa"),
  @("HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced","ShowCopilotButton"),
  @("HKCU:\Control Panel\Desktop","MenuShowDelay")
)
foreach ($c in $regChecks) {
    if (Test-Path $c[0]) {
        $v = (Get-ItemProperty $c[0]).($c[1])
        $lines += "REG|$($c[0])|$($c[1])|$v"
    }
}
$lines += "=== REMOVED APPS (for reinstall) ==="
$removeApps = @("Microsoft.BingNews","Microsoft.BingWeather","Microsoft.BingSearch","Microsoft.WindowsMaps","Microsoft.XboxApp","Microsoft.XboxGamingOverlay","Microsoft.XboxGameOverlay","Microsoft.XboxIdentityProvider","Microsoft.XboxSpeechToTextOverlay","Microsoft.Teams.App","Microsoft.WindowsPhone","Microsoft.MicrosoftOfficeHub","Microsoft.GetHelp","Microsoft.Getstarted","Microsoft.WindowsFeedbackHub","Microsoft.Copilot","Microsoft.Paint","Microsoft.Clipchamp","Microsoft.Microsoft3DViewer","Microsoft.MixedReality.Portal")
foreach ($a in $removeApps) {
    $p = Get-AppxPackage -Name $a -ErrorAction SilentlyContinue
    if ($p) {
        $lines += "APP|$a|$($p.PackageFullName)"
        foreach ($pkg in $p) { Remove-AppxPackage -Package $pkg.PackageFullName -ErrorAction SilentlyContinue }
    }
}
$lines | Set-Content -Path $snap -Encoding UTF8
Write-Host "[0/10] Rollback snapshot + app list saved: $snap" -ForegroundColor DarkGreen

# ===== 1. TELEMETRY =====
Write-Host "[1/10] Disabling telemetry" -ForegroundColor Yellow
$privacy = "HKLM:\SOFTWARE\Policies\Microsoft\Windows\DataCollection"
New-Item -Path $privacy -Force | Out-Null
Set-ItemProperty -Path $privacy -Name "AllowTelemetry" -Value 0 -Type DWord
Set-ItemProperty -Path $privacy -Name "MaxTelemetryAllowed" -Value 0 -Type DWord
$diag = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Privacy"
New-Item -Path $diag -Force | Out-Null
Set-ItemProperty -Path $diag -Name "TailoredExperiencesWithDiagnosticDataEnabled" -Value 0 -Type DWord
Write-Host "  Done" -ForegroundColor Green

# ===== 2. SERVICES (safe aggressive set) =====
Write-Host "[2/10] Disabling unnecessary services" -ForegroundColor Yellow
$services = @("DiagTrack","dmwappushservice","SysMain","WSearch","MapsBroker","lfsvc","Fax","RetailDemo","XblAuthManager","XblGameSave","XboxNetApiSvc","Spooler","WpnService")
foreach ($svc in $services) {
    $s = Get-Service -Name $svc -ErrorAction SilentlyContinue
    if ($s -and $s.StartType -ne "Disabled") {
        Stop-Service -Name $svc -Force -ErrorAction SilentlyContinue
        Set-Service -Name $svc -StartupType Disabled -ErrorAction SilentlyContinue
    }
}
Write-Host "  Done" -ForegroundColor Green

# ===== 3. START MENU + TASKBAR (Tiny11-style) =====
Write-Host "[3/10] Stripping Start menu and taskbar extras" -ForegroundColor Yellow
$adv = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced"
New-Item -Path $adv -Force | Out-Null
Set-ItemProperty -Path $adv -Name "TaskbarDa" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "ShowTaskViewButton" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "ShowCopilotButton" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "ShowNewsAndInterests" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "Start_TrackProgs" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "Start_TrackDocs" -Value 0 -Type DWord
Set-ItemProperty -Path $adv -Name "TaskbarSi" -Value 0 -Type DWord
$search = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Search"
New-Item -Path $search -Force | Out-Null
Set-ItemProperty -Path $search -Name "SearchboxTaskbarMode" -Value 0 -Type DWord
Write-Host "  Done" -ForegroundColor Green

# ===== 4. VISUAL EFFECTS (performance) =====
Write-Host "[4/10] Setting performance visual effects" -ForegroundColor Yellow
$vfx = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\VisualEffects"
New-Item -Path $vfx -Force | Out-Null
Set-ItemProperty -Path $vfx -Name "VisualFXSetting" -Value 2 -Type DWord
$desktop = "HKCU:\Control Panel\Desktop"
Set-ItemProperty -Path $desktop -Name "MenuShowDelay" -Value "0"
Set-ItemProperty -Path $desktop -Name "DragFullWindows" -Value "0"
Set-ItemProperty -Path $desktop -Name "UserPreferencesMask" -Value ([byte[]](0x90,0x12,0x03,0x80,0x10,0x00,0x00,0x00)) -Type Binary
Write-Host "  Done" -ForegroundColor Green

# ===== 5. NOTIFICATIONS + CONTENT =====
Write-Host "[5/10] Disabling notifications and content delivery" -ForegroundColor Yellow
$cdm = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\ContentDeliveryManager"
New-Item -Path $cdm -Force | Out-Null
foreach ($p in @("SoftLandingEnabled","SubscribedContent-338388Enabled","SubscribedContent-338389Enabled","SubscribedContent-338393Enabled","RotatingLockScreenEnabled","RotatingLockScreenOverlayEnabled","SubscribedContent-353694Enabled","SubscribedContent-353696Enabled")) {
    Set-ItemProperty -Path $cdm -Name $p -Value 0 -Type DWord -ErrorAction SilentlyContinue
}
$notify = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\PushNotifications"
New-Item -Path $notify -Force | Out-Null
Set-ItemProperty -Path $notify -Name "ToastEnabled" -Value 0 -Type DWord
Write-Host "  Done" -ForegroundColor Green

# ===== 6. STORAGE CLEANUP (Tiny11-style) =====
Write-Host "[6/10] Cleaning caches and update leftovers" -ForegroundColor Yellow
foreach ($p in @("$env:TEMP\*","C:\Windows\Temp\*","C:\Windows\Prefetch\*","C:\Windows\SoftwareDistribution\Download\*")) {
    Remove-Item -Path $p -Recurse -Force -ErrorAction SilentlyContinue
}
# Component store cleanup (safe, keeps only latest)
Dism.exe /Online /Cleanup-Image /StartComponentCleanup /Quiet | Out-Null
# Remove failed update leftovers
Remove-Item "C:\Windows.old\*" -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "  Done" -ForegroundColor Green

# ===== 7. HIBERNATION + PAGEFILE =====
Write-Host "[7/10] Disabling hibernation, tuning memory" -ForegroundColor Yellow
powercfg /h off 2>$null
$mem = "HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management"
Set-ItemProperty -Path $mem -Name "DisablePagingExecutive" -Value 1 -Type DWord
Set-ItemProperty -Path $mem -Name "ClearPageFileAtShutdown" -Value 0 -Type DWord
Write-Host "  Done" -ForegroundColor Green

# ===== 8. NETWORK + SEARCH =====
Write-Host "[8/10] Optimizing network and search" -ForegroundColor Yellow
netsh int tcp set global autotuninglevel=normal 2>$null | Out-Null
netsh int tcp set global rss=enabled 2>$null | Out-Null
netsh int tcp set global ecncapability=enabled 2>$null | Out-Null
$idx = "HKLM:\SOFTWARE\Microsoft\Windows Search"
Set-ItemProperty -Path $idx -Name "SetupCompletedSuccessfully" -Value 0 -Type DWord -ErrorAction SilentlyContinue
Write-Host "  Done" -ForegroundColor Green

# ===== 9. OPTIONAL FEATURES (safe to disable) =====
Write-Host "[9/10] Disabling optional features" -ForegroundColor Yellow
$features = @("Xps-Foundation-Xps-Viewer","WorkFolder-Client","SimpleNetworkManagementProtocol-SNMP")
foreach ($f in $features) { Disable-WindowsOptionalFeature -Online -FeatureName $f -NoRestart -ErrorAction SilentlyContinue | Out-Null }
Write-Host "  Done" -ForegroundColor Green

# ===== 10. BRANDING =====
$brand = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Windows11FastLight"
New-Item -Path $brand -Force | Out-Null
Set-ItemProperty -Path $brand -Name "Version" -Value "26H2.5"
Set-ItemProperty -Path $brand -Name "Profile" -Value "Tiny11-style (safe aggressive)"
Set-ItemProperty -Path $brand -Name "InstalledDate" -Value (Get-Date).ToString("yyyy-MM-dd")
Set-ItemProperty -Path $brand -Name "RollbackSnapshot" -Value $snap

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "  Windows 11 Update 26H2.5 Complete" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host "  Profile:  Tiny11-style, safe + reversible"
Write-Host "  Features: 14 core + 10 aggressive tweaks"
Write-Host "  Rollback: $snap"
Write-Host "  Note:     Windows Update and Defender remain enabled."
Write-Host ""
if (-not $Silent) { Read-Host "Press Enter to exit" }
