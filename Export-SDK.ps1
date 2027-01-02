#requires -Version 7.0
$ErrorActionPreference='Stop'
$stage=New-Item -Type Directory -Force "$PSScriptRoot/build/sdk-$([guid]::NewGuid())/Musubi-SDK-2.6.5"
$files=@(
    'docs/MissingCores.md','docs/DATABASES.md','docs/ACTORGROUPS.md','docs/MAPUPDATE.md','examples/MapUpdate/MapClient.hpp','examples/MapUpdate/Test.cpp','examples/MapUpdate/CMakeLists.txt',
    'docs/LOOSE.md','examples/Loose/LoosePair.hpp','examples/Loose/resources/archives.tsv',
    'Build-NativeDll.ps1','examples/LICENSE',
    'sdk/Hybrid.h','sdk/NativeRules.h','sdk/HybridEventsV1.hpp','sdk/LICENSE',
    'docs/ARCHIVES.md','docs/README.md','docs/TUTORIAL.md','docs/SDK.md','docs/API.md','docs/API.csv','docs/TYPES.md',
    'tools/musubi.py','docs/TOOLS.md','examples/Effects/Arrival.hpp','examples/Effects/CMakeLists.txt','examples/Effects/Test.cpp',
    'examples/Hello/HelloTest.cpp'
)
foreach($name in 'Hello','AsyncHello'){
    foreach($file in "$name.cpp","$name.musubi.ini",'Build.ps1','CMakeLists.txt'){
        $files+="examples/$name/$file"
    }
}
foreach($file in $files){
    $dest=Join-Path $stage $file
    New-Item -Type Directory -Force (Split-Path $dest)|Out-Null
    Copy-Item -LiteralPath "$PSScriptRoot/$file" -Destination $dest
}
$pages=[ordered]@{README='起点';MissingCores='缺失魂核';DATABASES='数据库注册';ACTORGROUPS='角色资源组';MAPUPDATE='大地图更新';TUTORIAL='开发教程';SDK='接入规范';API='API 参考';TYPES='类型定义';ARCHIVES='资源包';LOOSE='散文件';TOOLS='离线工具'}
foreach($page in $pages.Keys){
 $body=(ConvertFrom-Markdown -InputObject (Get-Content "$stage/docs/$page.md" -Raw)).Html
 $body=$body -replace '<p><a id="([a-z0-9]+)"></a></p>\s*<h([23]) id="[^"]+">','<h$2 id="$1">'
 $menu=''
 foreach($key in $pages.Keys){
  $path=if($key -eq 'README'){'index.html'}else{"$key.html"}
  $body=$body.Replace("href=`"$key.md","href=`"$path")
  $menu+="<a href='$path'>$($pages[$key])</a>"
 }
 $toc=''
 foreach($match in [regex]::Matches($body,'<h[23] id="([^"]+)">([^<]+)</h[23]>')){
  $toc+="<a href='#$($match.Groups[1].Value)'>$($match.Groups[2].Value)</a>"
 }
 $out=if($page -eq 'README'){'index.html'}else{"$page.html"}
 @"
<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Musubi · $($pages[$page])</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#192e36;background:#fcfcf9;font:16px/1.8 "Microsoft YaHei",sans-serif}header{background:#153b3d;color:white;padding:14px 4%;display:flex;align-items:center;gap:24px;flex-wrap:wrap}header a{color:#e8fcf0}b{letter-spacing:2px}a{color:#056d6a;text-underline-offset:4px}main{display:grid;grid-template-columns:245px minmax(0,1fr);gap:42px;max-width:1370px;margin:auto;padding:2% 4% 8%}aside{position:sticky;top:12px;max-height:95vh;overflow:auto;align-self:start}aside a{display:block;text-decoration:none;font:14px/1.5 "Microsoft YaHei",sans-serif;padding:6px 4px;overflow-wrap:anywhere}aside a:hover{background:#deeee8}h1,h2,h3{line-height:1.4;scroll-margin-top:16px}h1{font-size:32px}h2{border-top:1px solid #cddbd7;padding-top:20px;margin-top:40px;font-size:23px}h3{font-size:19px}article{min-width:0;overflow-wrap:anywhere}table{width:100%;border-collapse:collapse;font-size:15px}td,th{border-bottom:1px solid #d9e4e0;padding:10px;text-align:left;vertical-align:top}th{background:#e4efeb}td:first-child{min-width:125px}td:nth-child(2){min-width:70px}code{font:14px/1.65 Consolas,monospace;color:#8a401d}pre{overflow:auto;padding:18px;background:#143338;border-radius:7px}pre code{color:#e2f5ed}li{margin:6px 0}:target{background:#fff1c8}@media(max-width:850px){main{display:block}aside{position:static;max-height:180px}header{gap:12px}table{display:block;overflow:auto}td:last-child{min-width:235px}}@media print{header,aside{display:none}main{display:block}pre{white-space:pre-wrap}tr{break-inside:avoid}}
</style>
<header><b>MUSUBI　/　2.6.5</b>$menu</header><main><aside>$toc</aside><article>$body</article></main></html>
"@|Set-Content "$stage/docs/$out"
}
$zip="$PSScriptRoot/build/Musubi-SDK-2.6.5.zip"
Compress-Archive -LiteralPath $stage.FullName -DestinationPath $zip -Force
Get-FileHash $zip
