param(
    [Parameter(Mandatory = $true)][string]$Port,
    [string]$Uuid   # Ordnername unter factory\fff2_8302\ ; Standard: neuester
)
# Schreibt die Factory-Partition (0x3E0000, Partition "fctry") auf den ESP32-H2.
$ErrorActionPreference = "Stop"
$base = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) "..\factory\fff2_8302"
if (-not $Uuid) {
    $Uuid = (Get-ChildItem $base -Directory | Where-Object { Test-Path "$($_.FullName)\$($_.Name)-partition.bin" } |
             Sort-Object LastWriteTime -Descending | Select-Object -First 1).Name
}
$bin = Join-Path $base "$Uuid\$Uuid-partition.bin"
Write-Host "Flashe $bin"
python -m esptool --chip esp32h2 -p $Port -b 460800 write_flash 0x3E0000 $bin
Get-Content "$base\$Uuid\$Uuid-onb_codes.csv"
Write-Host "QR-Bild: $base\$Uuid\$Uuid-qrcode.png"
