param([string]$Compiler = "$env:ProgramFiles\Inno Setup 7\ISIDE.exe")
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$work = Join-Path $root '.tmp\packaging'
$compilerPath = (Resolve-Path -LiteralPath $Compiler).Path
New-Item -ItemType Directory -Path $work -Force | Out-Null
$originalTemp = $env:TEMP
$originalTmp = $env:TMP
try {
    $env:TEMP = $work
    $env:TMP = $work
    & (Join-Path $root 'start.cmd') --build-only
    if ($LASTEXITCODE -ne 0) { throw 'Release build failed' }
    $version = (Get-Item -LiteralPath (Join-Path $root '.tmp\build\Release\DeskIsland.exe')).VersionInfo.ProductVersion
    if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Missing version on DeskIsland.exe' }
    $name = "DeskIsland-$version-Setup.exe"
    $dist = Join-Path $root 'dist'
    $output = Join-Path $dist $name
    if ((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath "$output.sha256")) {
        throw "Release already exists: $output"
    }
    $stage = Join-Path $work "output\$name"
    $arguments = @('"' + (Join-Path $PSScriptRoot 'setup.iss') + '"')
    if ((Split-Path -Leaf $compilerPath) -eq 'ISIDE.exe') { $arguments = @('-cc') + $arguments }
    $start = [DateTime]::UtcNow.AddSeconds(-2)
    $result = Start-Process -FilePath $compilerPath -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru
    if ($result.ExitCode -ne 0) { throw "Inno Setup failed: $($result.ExitCode)" }
    $artifact = Get-Item -LiteralPath $stage
    if ($artifact.LastWriteTimeUtc -lt $start -or $artifact.Length -eq 0 -or $artifact.VersionInfo.ProductVersion.Trim() -ne $version) {
        throw 'Installer is stale, empty or has an unexpected version'
    }
    New-Item -ItemType Directory -Path $dist -Force | Out-Null
    [IO.File]::Copy($stage, $output, $false)
    $hash = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash
    if ($hash -ne (Get-FileHash -LiteralPath $stage -Algorithm SHA256).Hash) { throw 'Copy verification failed' }
    Set-Content -LiteralPath "$output.sha256" -Encoding ascii -Value "$hash  $name"
    Write-Output "$hash  $output"
} finally {
    $env:TEMP = $originalTemp
    $env:TMP = $originalTmp
}
