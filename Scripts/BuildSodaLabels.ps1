
param([string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
$ErrorActionPreference='Stop'
function C([string]$hex) { [Drawing.ColorTranslator]::FromHtml($hex) }
function B($color) { [Drawing.SolidBrush]::new((C $color)) }
function Fill($g,$hex,$x,$y,$w,$h) {
 $b=B $hex; $g.FillRectangle($b,[single]$x,[single]$y,[single]$w,[single]$h);$b.Dispose()
}
function Ell($g,$hex,$x,$y,$w,$h) {
 $b=B $hex; $g.FillEllipse($b,[single]$x,[single]$y,[single]$w,[single]$h);$b.Dispose()
}
function Ink($g,[string]$text,$hex,[float]$size,[float]$x,[float]$y,[bool]$bold=$false,[bool]$center=$false,[bool]$italic=$false) {
 $style=[Drawing.FontStyle]::Regular
 if($bold){$style=$style -bor [Drawing.FontStyle]::Bold}
 if($italic){$style=$style -bor [Drawing.FontStyle]::Italic}
 $f=[Drawing.Font]::new('Arial',$size,[Drawing.FontStyle]$style,[Drawing.GraphicsUnit]::Pixel); $br=B $hex
 $fmt=[Drawing.StringFormat]::new()
 if($center){$fmt.Alignment=[Drawing.StringAlignment]::Center}
 $g.DrawString($text,$f,$br,[Drawing.PointF]::new($x,$y),$fmt)
 $fmt.Dispose();$f.Dispose();$br.Dispose()
}
function Slice($g,$x,$y,$diameter,$ring,$pulp,$pulpB,$seed) {
 Ell $g '#152820' ($x+8) ($y+14) $diameter $diameter
 Ell $g $ring $x $y $diameter $diameter
 Ell $g '#FFF1B5' ($x+9) ($y+9) ($diameter-18) ($diameter-18)
 for($i=0;$i -lt 10;$i++){
  $b=B $(if($i%2){$pulp}else{$pulpB})
  $g.FillPie($b,[single]($x+15),[single]($y+15),[single]($diameter-30),[single]($diameter-30),[single]($i*36+2),[single]32)
  $b.Dispose()
 }
 $rng=[Random]::new($seed)
 for($i=0;$i -lt 230;$i++){
  $a=$rng.NextDouble()*[Math]::PI*2;$rad=[Math]::Sqrt($rng.NextDouble())*($diameter*.39)
  $px=$x+$diameter*.5+[Math]::Cos($a)*$rad;$py=$y+$diameter*.5+[Math]::Sin($a)*$rad
  $b=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(85,255,255,220))
  $g.FillEllipse($b,[single]$px,[single]$py,[single]2,[single]4);$b.Dispose()
 }
 Ell $g '#FFF4C7' ($x+$diameter*.5-5) ($y+$diameter*.5-5) 10 10
}
function Leaf($g,$x,$y,$w,$h,$angle,$color) {
 $state=$g.Save(); $g.TranslateTransform([single]$x,[single]$y);$g.RotateTransform([single]$angle)
 Ell $g $color (-$w/2) (-$h/2) $w $h
 $pn=[Drawing.Pen]::new((C '#B1BD52'),[single]2)
 $g.DrawLine($pn,[single](-$w*.36),[single]0,[single]($w*.38),[single]0);$pn.Dispose()
 $g.Restore($state)
}
New-Item -ItemType Directory -Force $Out | Out-Null
foreach($flavour in @('Orange','CitronVert')){
 $orange=$flavour -eq 'Orange'
 $dark=if($orange){'#9A260B'}else{'#063921'}
 $bright=if($orange){'#FF9018'}else{'#2C7B30'}
 $front=if($orange){'#E8550C'}else{'#0B5C31'}
 $accent=if($orange){'#FFD35F'}else{'#CCE54F'}
 $band=if($orange){'#093B36'}else{'#073F27'}
 $white='#FFF8E8'
 $bm=[Drawing.Bitmap]::new(2048,1024,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
 $g=[Drawing.Graphics]::FromImage($bm)
 $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
 $g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
 $grad=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,2048,1024),(C $dark),(C $bright),[Drawing.Drawing2D.LinearGradientMode]::Vertical)
 $g.FillRectangle($grad,0,0,2048,1024); $grad.Dispose()
 foreach($edge in @(0,768,1792)) {
  for($x=0;$x -lt 11;$x++){
   for($y=0;$y -lt 32;$y++){
    $rad=3+($x%6)*1.25
    $b=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb((32+($x%7)*13),(C $accent)))
    $g.FillEllipse($b,[single]($edge+$x*24),[single](27+$y*31),[single]$rad,[single]$rad)
    $b.Dispose()
   }
  }
 }
 Fill $g $dark 0 0 2048 16
 Fill $g $dark 0 1008 2048 16
 Ink $g 'MARKET EMPIRE' $white 45 512 108 $true $true
 Fill $g $white 337 188 350 3
 Ell $g $accent 505 183 14 14
 if($orange) {
  Ink $g 'ORANGE' $white 137 512 255 $true $true $true
  Fill $g $band 275 427 474 56
  Ink $g "SODA À L'ORANGE" $white 30 512 435 $true $true
  Leaf $g 466 594 122 42 -35 '#28682F'
  Leaf $g 568 586 107 34 29 '#46953B'
  Slice $g 415 577 185 '#FB8824' '#F6AE23' '#FFCC46' 731
  Slice $g 550 649 121 '#EE7E20' '#FFC353' '#FFD260' 732
 }else{
  Ink $g 'CITRON' $white 121 512 223 $true $true $true
  Ink $g 'CITRON VERT' $white 76 512 350 $true $true $true
  Fill $g $band 305 456 414 47
  Ink $g 'SODA AUX AGRUMES' $white 27 512 461 $true $true
  Leaf $g 453 615 128 41 -25 '#357E29'
  Leaf $g 616 603 111 42 21 '#71A42D'
  Slice $g 399 577 177 '#FCD33B' '#F5DC42' '#FFE966' 931
  Slice $g 539 628 143 '#79A928' '#A8C638' '#D1D645' 932
 }
 Fill $g $band 245 823 534 86
 Ink $g '50 cl' $white 47 512 833 $true $true
 Fill $g $accent 245 912 534 4
 Fill $g $front 1144 82 772 840
 Fill $g $accent 1144 82 5 840
 Ink $g 'INGRÉDIENTS' $white 40 1172 103 $true
 Ink $g 'Eau gazéifiée, sucre,' $white 31 1172 164
 Ink $g $(if($orange){"jus d'orange, arômes."}else{'arômes de citron et de citron vert.'}) $white 31 1172 204
 Fill $g $band 1172 281 714 47
 Ink $g 'VALEURS MOYENNES · POUR 100 ml' $white 30 1190 286 $true
 $names=@('Énergie','Matières grasses','dont acides gras saturés','Glucides','dont sucres','Protéines','Sel')
 $values=if($orange){@('184 kJ / 43 kcal','0 g','0 g','10,6 g','10,6 g','0 g','0 g')}else{@('170 kJ / 40 kcal','0 g','0 g','10,0 g','10,0 g','0 g','0 g')}
 for($i=0;$i -lt $names.Count;$i++){
  $y=335+$i*39
  Fill $g $accent 1172 ($y+36) 714 1
  Ink $g $names[$i] $white 28 1180 $y
  Ink $g $values[$i] $white 26 1770 $y $false $true
 }
 Ink $g 'Servir frais. Produit fictif Market Empire.' $white 27 1172 634
 Ink $g $(if($orange){'Les bulles ont pris le buff orange.'}else{'+2 en fraîcheur. Aucun lag garanti.'}) $white 27 1172 679 $true
 Ink $g 'Bouteille et bouchon : bac de tri' $white 24 1172 735
 Fill $g '#FFF8E8' 1481 775 404 107
 $rng=[Random]::new($(if($orange){192}else{347}))
 $x=1504
 while($x -lt 1860){
  $bar=$rng.Next(2,8)
  Fill $g '#151815' $x 787 $bar 63
  $x+=$bar+$rng.Next(2,7)
 }
 Ink $g $(if($orange){'LOT ORG-050 / ME'}else{'LOT LME-050 / ME'}) '#151815' 19 1682 854 $true $true
 $path=Join-Path $Out ("ME_"+$flavour+"_BaseColor.png")
 $bm.Save($path,[Drawing.Imaging.ImageFormat]::Png)
 $g.Dispose();$bm.Dispose()
 Write-Output $path
}
