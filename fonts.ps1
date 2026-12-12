# Rasterize only the short lines in this scene. The generated table is linked
# into the library so the APK and both preview targets share the same letters.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$lines=@(
  '一  粒  沙',
  '潮 间  ·  一 粒 沙',
  '晶 峡  ·  毫 米',
  '浮 游  ·  微 米',
  '分 子  ·  纳 米',
  '原 子  ·  电 子 云',
  '量 子  ·  波 与 结',
  '星 系  ·  回 到 原 点',
  '双手捏合拉开，合拢返回',
  '低头对准箭头切换，中间暂停巡游'
)
$w=1024
$h=96*$lines.Count
$image=[Drawing.Bitmap]::new($w,$h)
$g=[Drawing.Graphics]::FromImage($image)
$font=[Drawing.Font]::new('Microsoft YaHei',49,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$title=[Drawing.Font]::new('SimSun',64,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$style=[Drawing.StringFormat]::new()
$style.Alignment=$style.LineAlignment=[Drawing.StringAlignment]::Center
$g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
try {
    $g.Clear([Drawing.Color]::Black)
    for($i=0;$i -lt $lines.Count;$i++){
        $face=if($i -eq 0){$title}else{$font}
        $g.DrawString($lines[$i],$face,[Drawing.Brushes]::White,[Drawing.PointF]::new(512,48+96*$i),$style)
    }
    $bits=$image.LockBits([Drawing.Rectangle]::new(0,0,$w,$h),'ReadOnly','Format32bppArgb')
    $raw=[byte[]]::new(4*$w*$h)
    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0,$raw,0,$raw.Length)
    $image.UnlockBits($bits)
    $list=[Collections.Generic.List[uint16]]::new()
    $run=0
    $prev=0
    for($i=0;$i -lt $raw.Length;$i+=4){
        if($prev -ne $raw[$i] -or $run -ge 255){
            $list.Add(256*$run+$prev)
            $run=0
            $prev=$raw[$i]
        }
        ++$run
    }
    $list.Add(256*$run+$prev)
    $null=New-Item -ItemType Directory -Force "$PSScriptRoot/build"
    $header="static constexpr unsigned short lettering[]={"+($list -join ',')+"};"
    [IO.File]::WriteAllText("$PSScriptRoot/build/lettering.h",$header)
} finally {
    $font.Dispose()
    $title.Dispose()
    $style.Dispose()
    $g.Dispose()
    $image.Dispose()
}
