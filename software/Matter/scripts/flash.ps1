param(
    [Parameter(Mandatory = $true)][string]$Port,
    [string]$Out = ""
)
# Flasht die in WSL gebauten Binaries (software/Matter/out) per esptool von Windows aus.
# Offsets kommen aus flasher_args.json (vom Build erzeugt).
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Out) { $Out = Join-Path $root "..\out" }
$args_json = Get-Content (Join-Path $Out "flasher_args.json") -Raw | ConvertFrom-Json
$files = @()
foreach ($p in $args_json.flash_files.PSObject.Properties) {
    $files += $p.Name
    $files += (Join-Path $Out (Split-Path $p.Value -Leaf))
}
python -m esptool --chip esp32h2 -p $Port -b 460800 --before default_reset --after hard_reset write_flash `
    --flash_mode dio --flash_size 4MB --flash_freq 48m @files
