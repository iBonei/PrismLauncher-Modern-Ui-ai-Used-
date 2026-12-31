# Render the bundled Grove tree mark into a Windows icon before CMake stages resources.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$img = [Drawing.Bitmap]::new(256,256)
$g = [Drawing.Graphics]::FromImage($img)
$g.SmoothingMode = 'AntiAlias'
$bg = [Drawing.Drawing2D.GraphicsPath]::new()
$bg.AddArc(0,0,136,136,180,90)
$bg.AddArc(119,0,136,136,270,90)
$bg.AddArc(119,119,136,136,0,90)
$bg.AddArc(0,119,136,136,90,90)
$bg.CloseFigure()
$g.FillPath([Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#bbf57d')), $bg)
$points = [Drawing.Point[]]@(
    [Drawing.Point]::new(128,32),[Drawing.Point]::new(48,140),[Drawing.Point]::new(80,140),
    [Drawing.Point]::new(32,200),[Drawing.Point]::new(112,200),[Drawing.Point]::new(112,148),
    [Drawing.Point]::new(144,148),[Drawing.Point]::new(144,200),[Drawing.Point]::new(224,200),
    [Drawing.Point]::new(176,140),[Drawing.Point]::new(208,140)
)
$g.FillPolygon([Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#18261a')), $points)
$g.Dispose()
$buf = [IO.MemoryStream]::new()
$img.Save($buf, [Drawing.Imaging.ImageFormat]::Png)
$writer = [IO.BinaryWriter]::new([IO.File]::Create((Resolve-Path 'program_info/prismlauncher.ico').Path))
$writer.Write([byte[]](0,0,1,0,1,0,0,0,0,0,1,0,32,0))
$writer.Write([int]$buf.Length)
$writer.Write([int]22)
$writer.Write($buf.ToArray())
$writer.Dispose()
$img.Dispose()
