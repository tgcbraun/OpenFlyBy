# Render the filled paths from the SVG master with Windows Presentation Foundation.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore, WindowsBase
[xml]$svg = Get-Content -Raw -LiteralPath "$PSScriptRoot\OpenFlyBy.svg"
$sizes = 16,20,24,32,40,48,64,128,256
$stream = [IO.MemoryStream]::new()
$ico = [IO.BinaryWriter]::new($stream)
$ico.Write([uint16]0)
$ico.Write([uint16]1)
$ico.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
$frames = @()
foreach ($px in $sizes) {
    $canvas = [Windows.Media.DrawingVisual]::new()
    $dc = $canvas.RenderOpen()
    $dc.PushTransform([Windows.Media.ScaleTransform]::new($px/256,$px/256))
    foreach ($shape in $svg.svg.path) {
        $brush = [Windows.Media.BrushConverter]::new().ConvertFromString($shape.fill)
        $dc.DrawGeometry($brush, $null, [Windows.Media.Geometry]::Parse($shape.d))
    }
    $dc.Pop()
    $dc.Close()
    $bmp = [Windows.Media.Imaging.RenderTargetBitmap]::new($px,$px,96,96,[Windows.Media.PixelFormats]::Pbgra32)
    $bmp.Render($canvas)
    $encoder = [Windows.Media.Imaging.PngBitmapEncoder]::new()
    $encoder.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($bmp))
    $png = [IO.MemoryStream]::new()
    $encoder.Save($png)
    $frames += ,$png.ToArray()
    $ico.Write([byte]($px % 256))
    $ico.Write([byte]($px % 256))
    $ico.Write([uint16]0)
    $ico.Write([uint16]1)
    $ico.Write([uint16]32)
    $ico.Write([uint32]$png.Length)
    $ico.Write([uint32]$offset)
    $offset += $png.Length
    $png.Dispose()
}
foreach ($frame in $frames) { $ico.Write([byte[]]$frame) }
[IO.File]::WriteAllBytes("$PSScriptRoot\OpenFlyBy.ico", $stream.ToArray())
$ico.Dispose()
