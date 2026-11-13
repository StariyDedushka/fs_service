# Capture a real FARMSIBSD card dump as a regression sample.
# Close FS Service first; Windows may lock the file while the app is reading it.
param(
    [string]$Drive = "G:",
    [string]$Destination = "tests\data\sd",
    [switch]$Force
)
$ErrorActionPreference = "Stop"
$source = Join-Path $Drive "TH_Data.bin"
if (-not (Test-Path $source)) { throw "TH_Data.bin not found on $Drive" }
New-Item -ItemType Directory -Force $Destination | Out-Null
$target = Join-Path $Destination "TH_Data.bin"
if ((Test-Path $target) -and -not $Force) {
    throw "$target already exists; pass -Force to replace the committed sample"
}
Copy-Item $source $target -Force
$hash = (Get-FileHash $target -Algorithm SHA256).Hash
Write-Host "Saved $target"
Write-Host "SHA256: $hash"
Write-Host "Update expected.json (sha256, devices, block expectations) and run:"
Write-Host "  ctest --test-dir build-windows-release -C Release -L realdata"
