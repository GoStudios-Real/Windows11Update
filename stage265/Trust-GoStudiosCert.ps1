# Trust-GoStudiosCert.ps1
# Installs the GoStudios code-signing cert into LocalMachine\Root and TrustedPublisher
# so Windows (wusa.exe) accepts signed GoStudios updates.
# Run as Administrator.

param(
    [string]$CerPath = "C:\Updates\GoStudiosUpdate\GoStudios.cer"
)
$ErrorActionPreference = "Stop"

if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host "Run as Administrator." -ForegroundColor Red; exit 1
}
if (-not (Test-Path $CerPath)) { throw "Certificate not found: $CerPath" }

# Import into Trusted Root
Import-Certificate -FilePath $CerPath -CertStoreLocation "Cert:\LocalMachine\Root" | Out-Null
# Import into Trusted Publishers
Import-Certificate -FilePath $CerPath -CertStoreLocation "Cert:\LocalMachine\TrustedPublisher" | Out-Null

Write-Host "GoStudios certificate trusted in LocalMachine\Root and TrustedPublisher." -ForegroundColor Green

# Re-sign all GoStudios update payloads with the now-trusted cert
$cert = Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
        Where-Object { $_.Subject -eq "CN=GoStudios" } | Select-Object -First 1
if ($cert) {
    $targets = @(
        "C:\Updates\GoStudiosUpdate\GoStudiosPortableUSB.msu",
        "C:\Updates\GoStudiosUpdate\GoStudiosPortableUSB-Setup.ps1",
        "C:\GoStudiosUpdate\GoStudiosPortableUSB-Setup.ps1",
        "C:\Users\RhysC\Downloads\Android USB\GoStudiosLauncher-out\GoStudiosPortableUSB.exe"
    ) | Where-Object { Test-Path $_ }
    foreach ($f in $targets) {
        $sig = Set-AuthenticodeSignature -FilePath $f -Certificate $cert -TimestampServer "http://timestamp.digicert.com"
        Write-Host "  $($sig.Status)  <-  $f"
    }
} else {
    Write-Warning "No GoStudios cert in Cert:\CurrentUser\My - create one with New-SelfSignedCertificate first."
}

Write-Host ""
Write-Host "Now install the update:" -ForegroundColor Yellow
Write-Host '  wusa.exe "C:\Updates\GoStudiosUpdate\GoStudiosPortableUSB.msu" /quiet /norestart' -ForegroundColor Gray