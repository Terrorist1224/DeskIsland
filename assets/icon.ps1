param([Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference = 'Stop'
# Wrap the original 32-bit RGBA PNG in a single-image ICO container without re-encoding it.
$png = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'DeskIsland.png'))
if ([BitConverter]::ToString($png, 16, 10) -ne '00-00-00-20-00-00-00-20-08-06') { throw 'Expected a 32x32 RGBA icon' }
$buffer = [IO.MemoryStream]::new()
$writer = [IO.BinaryWriter]::new($buffer)
try {
    $writer.Write([byte[]](0,0,1,0,1,0,32,32,0,0,1,0,32,0))
    $writer.Write([int]$png.Length)
    $writer.Write([int]22)
    $writer.Write($png)
    [IO.File]::WriteAllBytes($OutputPath, $buffer.ToArray())
} finally {
    $writer.Dispose()
}
