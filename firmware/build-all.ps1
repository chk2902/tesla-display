# Baut die Profile der Display-Firmware (demo, gateway, receiver, ...; Ordner build-<name>)
# und das CAN-Gateway (can, Ordner can-gateway\build; can-sim = Simulation, Ordner build-sim).
# Aufruf: powershell -ExecutionPolicy Bypass -File firmware\build-all.ps1          (alle)
#        & firmware\build-all.ps1 -Profiles receiver,can                        (einzelne, aus PowerShell)
param([string[]]$Profiles = @('demo', 'gateway', 'receiver', 'receiver-drive', 'receiver-power', 'demo-power', 'can'))

$ErrorActionPreference = 'Continue'
# eigene Quellen im Compilerprotokoll erkennen, egal wie der Ordner des Repos heißt
$repo = [regex]::Escape((Split-Path -Leaf (Split-Path -Parent $PSScriptRoot)))
try { . (Join-Path $PSScriptRoot '..\tools\umgebung.ps1') } catch { Write-Host "$_"; exit 1 }

$defaults = @{
    'demo'     = 'sdkconfig.defaults;profiles/gateway-drive.defaults;profiles/demo.defaults'
    'gateway'  = 'sdkconfig.defaults;profiles/gateway-drive.defaults'
    'receiver' = 'sdkconfig.defaults;profiles/receiver-trip.defaults'
    'receiver-drive' = 'sdkconfig.defaults;profiles/receiver-drive.defaults'
    'receiver-power' = 'sdkconfig.defaults;profiles/receiver-power.defaults'
    'demo-power' = 'sdkconfig.defaults;profiles/receiver-power.defaults;profiles/demo.defaults'
    'can'      = 'sdkconfig.defaults'
    'can-sim'  = 'sdkconfig.defaults;sdkconfig.sim'
}
$failed = @()
foreach ($p in $Profiles) {
    if (-not $defaults.ContainsKey($p)) { Write-Host "Unbekanntes Profil: $p"; $failed += $p; continue }
    if ($p -eq 'can' -or $p -eq 'can-sim') {
        Set-Location (Join-Path $PSScriptRoot '..\can-gateway')
        $b = if ($p -eq 'can') { 'build' } else { 'build-sim' }
    } else {
        Set-Location $PSScriptRoot
        $b = "build-$p"
    }
    Write-Host "===== $p"
    $defs = $defaults[$p]
    # OTA-Passwort, nicht im Repo; gilt für Gateway und Displays
    $local = (Join-Path $PSScriptRoot '..\can-gateway\sdkconfig.local')
    if (Test-Path $local) {
        $defs += ';' + ((Resolve-Path $local).Path -replace '\\', '/')
        # Werte aus sdkconfig.local sollen immer gelten: Steht ein Schlüssel schon in der sdkconfig
        # des Build-Ordners, schlägt der alte Wert sonst die Vorgabe (Hotspot ohne Adresse gebaut)
        $cfg = Join-Path $b 'sdkconfig'
        if (Test-Path $cfg) {
            $keys = @(Get-Content $local | ForEach-Object { if ($_ -match '^(CONFIG_\w+)=') { $Matches[1] } })
            $lines = @(Get-Content $cfg | Where-Object {
                $l = $_
                -not ($keys | Where-Object { $l.StartsWith("$_=") -or $l -eq "# $_ is not set" })
            })
            [IO.File]::WriteAllText((Resolve-Path $cfg).Path, ($lines -join "`n") + "`n")
        }
    }
    $out = idf.py -B $b -D "SDKCONFIG=$b/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defs" build 2>&1
    $ok = $LASTEXITCODE -eq 0
    # eigene Warnungen/Fehler zeigen, nicht die aus ESP-IDF und Fremdkomponenten
    $out | Select-String -Pattern '(error|warning):' |
        Where-Object { $_.Line -match "$repo[/\\](firmware[/\\]main|common|can-gateway[/\\]main)[/\\]" } |
        Select-Object -Unique -First 30 | ForEach-Object { $_.Line }
    $out | Select-String -Pattern 'binary size|free\)' | ForEach-Object { $_.Line }
    if (-not $ok) {
        $out | Select-String -Pattern 'error|FAILED' | Select-Object -First 15 | ForEach-Object { $_.Line }
    }
    if ($ok) { Write-Host "OK: $p" } else { Write-Host "FEHLER: $p"; $failed += $p }
}
if ($failed) { Write-Host "Fehlgeschlagen: $($failed -join ', ')"; exit 1 }
