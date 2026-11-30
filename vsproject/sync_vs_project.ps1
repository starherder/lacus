<#
.SYNOPSIS
    将 lacus.vcxproj / lacus.vcxproj.filters 中的源文件列表与磁盘实际文件同步。

.DESCRIPTION
    Visual Studio 工程把每个源文件都写死在工程文件里，新增、删除或移动文件后
    必须手工在 VS 里同步，否则会出现 C1083（找不到源文件），或者新文件根本
    没有参与编译。本脚本以磁盘为准重建 ClCompile / ClInclude 条目：

        * src\**\*.cpp|*.c|*.h            自动收集
        * ext 中参与编译的库（imgui / lua / tinyxml2）按固定规则收集
        * 其余内容（编译选项、链接选项、None/Xml 资源条目）原样保留

    已有条目的顺序保持不变，只删除磁盘上已不存在的文件、追加新增的文件，
    因此重复运行产生的 diff 很小。

.PARAMETER Check
    只检查工程是否与磁盘同步，不写文件。退出码 1 表示存在差异。

.PARAMETER ProjectDir
    工程目录，默认是本脚本所在目录。

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File vsproject\sync_vs_project.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File vsproject\sync_vs_project.ps1 -Check
#>
[CmdletBinding()]
param(
    [string]$ProjectDir = $PSScriptRoot,
    [switch]$Check
)

$ErrorActionPreference = 'Stop'

$root       = Split-Path -Parent $ProjectDir
$vcxproj    = Join-Path $ProjectDir 'lacus.vcxproj'
$filtersXml = Join-Path $ProjectDir 'lacus.vcxproj.filters'

if (-not (Test-Path -LiteralPath $vcxproj))    { throw "找不到工程文件: $vcxproj" }
if (-not (Test-Path -LiteralPath $filtersXml)) { throw "找不到筛选器文件: $filtersXml" }

# ---------------------------------------------------------------------------
# 路径 / 筛选器规则
# ---------------------------------------------------------------------------

# 把绝对路径转成工程内使用的相对路径（工程文件位于 <root>\vsproject）
function ConvertTo-ProjectPath([string]$FullPath) {
    $rel = $FullPath.Substring($root.Length).TrimStart('\', '/')
    return '..\' + ($rel -replace '/', '\')
}

# 源文件 -> 解决方案资源管理器中的筛选器
$filterRules = @(
    @{ Pattern = '^src\\engine\\';                 Filter = 'engine'              }
    @{ Pattern = '^src\\effect\\';                 Filter = 'game\effect'         }
    @{ Pattern = '^src\\game\\behavior\\';         Filter = 'game\behavior'       }
    @{ Pattern = '^src\\game\\ecs\\';              Filter = 'game\ecs'            }
    @{ Pattern = '^src\\game\\logic\\';            Filter = 'game\logic'          }
    @{ Pattern = '^src\\game\\scene\\';            Filter = 'game\scene'          }
    @{ Pattern = '^src\\game\\ui\\';               Filter = 'game\ui'             }
    @{ Pattern = '^src\\game\\';                   Filter = 'game'                }
    @{ Pattern = '^src\\ui\\';                     Filter = 'gui'                 }
    @{ Pattern = '^src\\samples\\tmxmap\\';        Filter = 'samples\tmxmap'      }
    @{ Pattern = '^src\\samples\\';                Filter = 'samples'             }
    @{ Pattern = '^src\\bevtree\\';                Filter = 'bevtree'             }
    @{ Pattern = '^src\\particle\\';               Filter = 'particle'            }
    @{ Pattern = '^src\\tilemap\\';                Filter = 'tilemap'             }
    @{ Pattern = '^src\\imform\\';                 Filter = 'imform'              }
    @{ Pattern = '^src\\utility\\';                Filter = 'utility'             }
    @{ Pattern = '^ext\\imgui\\backends\\';        Filter = 'ext\imgui\backends'  }
    @{ Pattern = '^ext\\imgui\\';                  Filter = 'ext\imgui'           }
    @{ Pattern = '^ext\\lua\\';                    Filter = 'ext\lua'             }
    @{ Pattern = '^ext\\tinyxml2\\';               Filter = 'ext\tinyxml2'        }
)

# 新增条目时的插入顺序（按筛选器分组）
$filterOrder = @(
    'bevtree', 'doc', 'engine', 'game', 'game\behavior', 'game\ecs', 'game\effect',
    'game\logic', 'game\scene', 'game\ui', 'gui', 'imform', 'particle',
    'samples', 'samples\tmxmap', 'tilemap', 'utility',
    'ext\imgui', 'ext\imgui\backends', 'ext\lua', 'ext\tinyxml2', ''
)

function Get-FilterName([string]$projectPath) {
    # 工程内路径形如 ..\src\engine\xxx.cpp，规则按 src\ 开头匹配，先去掉 ..\ 前缀
    $path = $projectPath -replace '^\.\.\\', ''

    foreach ($rule in $filterRules) {
        if ($path -match $rule.Pattern) { return $rule.Filter }
    }
    return ''
}

function Get-FilterRank([string]$filterName) {
    $idx = [Array]::IndexOf($filterOrder, $filterName)
    if ($idx -lt 0) { return $filterOrder.Count }
    return $idx
}

# 读取工程文件里已有的条目顺序，用于最小化 diff
function Get-ExistingOrder([string]$text, [string]$itemName) {
    $order = New-Object System.Collections.Generic.List[string]
    $pattern = '<' + $itemName + ' Include="([^"]+)"'
    foreach ($m in [regex]::Matches($text, $pattern)) { $order.Add($m.Groups[1].Value) }
    return $order
}

# 先把已有的条目按原顺序排好，再把新文件按筛选器分组追加到末尾
function Merge-ItemOrder($items, $existingOrder) {
    $remaining = @{}
    foreach ($item in $items) { $remaining[$item.Path] = $item }

    $result = New-Object System.Collections.Generic.List[object]
    foreach ($path in $existingOrder) {
        if ($remaining.ContainsKey($path)) {
            $result.Add($remaining[$path])
            $remaining.Remove($path)
        }
    }
    foreach ($item in ($remaining.Values | Sort-Object Rank, Path)) { $result.Add($item) }
    return ,$result
}

# ---------------------------------------------------------------------------
# 收集实际参与编译的文件
# ---------------------------------------------------------------------------

$compileFiles = New-Object System.Collections.Generic.List[string]
$includeFiles = New-Object System.Collections.Generic.List[string]

# 1) 游戏 / 引擎源码：递归收集 src 下的所有 cpp / c / h
Get-ChildItem -LiteralPath (Join-Path $root 'src') -Recurse -File |
    Where-Object { $_.Extension -in '.cpp', '.c', '.h' } |
    ForEach-Object { ConvertTo-ProjectPath $_.FullName } |
    ForEach-Object { if ($_ -match '\.(cpp|c)$') { $compileFiles.Add($_) } else { $includeFiles.Add($_) } }

# 2) Dear ImGui：核心文件 + SDL3 后端
Get-ChildItem -LiteralPath (Join-Path $root 'ext\imgui') -File -Filter '*.cpp' |
    ForEach-Object { $compileFiles.Add((ConvertTo-ProjectPath $_.FullName)) }
Get-ChildItem -LiteralPath (Join-Path $root 'ext\imgui') -File -Filter '*.h' |
    ForEach-Object { $includeFiles.Add((ConvertTo-ProjectPath $_.FullName)) }
foreach ($name in 'imgui_impl_sdl3', 'imgui_impl_sdlrenderer3') {
    foreach ($ext in '.cpp', '.h') {
        $full = Join-Path $root "ext\imgui\backends\$name$ext"
        if (-not (Test-Path -LiteralPath $full)) { throw "缺少 ImGui 后端文件: $full" }
        if ($ext -eq '.cpp') { $compileFiles.Add((ConvertTo-ProjectPath $full)) }
        else                 { $includeFiles.Add((ConvertTo-ProjectPath $full)) }
    }
}

# 3) Lua：编译运行库，排除命令行解释器 lua.c / 编译器 luac.c
Get-ChildItem -LiteralPath (Join-Path $root 'ext\lua\src') -File |
    Where-Object { $_.Name -notin 'lua.c', 'luac.c' } |
    ForEach-Object { ConvertTo-ProjectPath $_.FullName } |
    ForEach-Object { if ($_ -match '\.(cpp|c)$') { $compileFiles.Add($_) } else { $includeFiles.Add($_) } }

# 4) tinyxml2
foreach ($ext in '.cpp', '.h') {
    $full = Join-Path $root "ext\tinyxml2\tinyxml2$ext"
    if (-not (Test-Path -LiteralPath $full)) { throw "缺少 tinyxml2 文件: $full" }
    if ($ext -eq '.cpp') { $compileFiles.Add((ConvertTo-ProjectPath $full)) }
    else                 { $includeFiles.Add((ConvertTo-ProjectPath $full)) }
}

function New-ProjectItems($files) {
    $seen = @{}
    $items = New-Object System.Collections.Generic.List[object]
    foreach ($path in $files) {
        if ($seen.ContainsKey($path)) { continue }
        $seen[$path] = $true
        $filter = Get-FilterName $path
        $items.Add([pscustomobject]@{
            Path   = $path
            Filter = $filter
            Rank   = (Get-FilterRank $filter)
        })
    }
    return ,$items
}

$compileItemsMaster = New-ProjectItems $compileFiles
$includeItemsMaster = New-ProjectItems $includeFiles

# ---------------------------------------------------------------------------
# 生成 XML 片段
# ---------------------------------------------------------------------------

$indent = '  '

function New-VcxprojBlock($items, [string]$itemName) {
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.Append($indent + '<ItemGroup>' + "`n")
    foreach ($item in $items) {
        [void]$sb.Append($indent + $indent + '<' + $itemName + ' Include="' + $item.Path + '" />' + "`n")
    }
    [void]$sb.Append($indent + '</ItemGroup>')
    return $sb.ToString()
}

function New-FiltersBlock($items, [string]$itemName) {
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.Append($indent + '<ItemGroup>' + "`n")
    foreach ($item in $items) {
        if ([string]::IsNullOrEmpty($item.Filter)) {
            [void]$sb.Append($indent + $indent + '<' + $itemName + ' Include="' + $item.Path + '" />' + "`n")
        } else {
            [void]$sb.Append($indent + $indent + '<' + $itemName + ' Include="' + $item.Path + '">' + "`n")
            [void]$sb.Append($indent + $indent + $indent + '<Filter>' + $item.Filter + '</Filter>' + "`n")
            [void]$sb.Append($indent + $indent + '</' + $itemName + '>' + "`n")
        }
    }
    [void]$sb.Append($indent + '</ItemGroup>')
    return $sb.ToString()
}

# 由筛选器名生成稳定的 GUID，保证重复运行时输出不变
function Get-StableGuid([string]$name) {
    $md5 = [System.Security.Cryptography.MD5]::Create()
    try { $hash = $md5.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($name)) }
    finally { $md5.Dispose() }
    return ([System.Guid]::new([byte[]]$hash)).ToString('B').ToUpper()
}

# 保持文件原有的 BOM 状态和换行风格，避免无意义的整文件变更
function Get-Utf8Encoding([string]$path) {
    $bytes = [System.IO.File]::ReadAllBytes($path)
    $hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
    return (New-Object System.Text.UTF8Encoding $hasBom)
}

# ---------------------------------------------------------------------------
# 更新 vcxproj
# ---------------------------------------------------------------------------

$vcxText = [System.IO.File]::ReadAllText($vcxproj)
$newline = if ($vcxText -match "`r`n") { "`r`n" } else { "`n" }

$compileItems = Merge-ItemOrder $compileItemsMaster (Get-ExistingOrder $vcxText 'ClCompile')
$includeItems = Merge-ItemOrder $includeItemsMaster (Get-ExistingOrder $vcxText 'ClInclude')

function ConvertTo-Newline([string]$block, [string]$newline) {
    return ($block -replace "`r`n", "`n" -replace "`n", $newline)
}

foreach ($pair in @(
        @{ Name = 'ClCompile'; Items = $compileItems; Probe = '<ClCompile\s+Include="[^"]+"\s*/>' }
        @{ Name = 'ClInclude'; Items = $includeItems; Probe = '<ClInclude\s+Include="[^"]+"\s*/>' })) {
    $regex = '(?ms)^[ \t]*<ItemGroup>\s*' + $pair.Probe + '.*?</ItemGroup>'
    $match = [regex]::Match($vcxText, $regex)
    if (-not $match.Success) { throw "lacus.vcxproj 中找不到 $($pair.Name) 的 ItemGroup，无法同步。" }
    $block = ConvertTo-Newline (New-VcxprojBlock $pair.Items $pair.Name) $newline
    $vcxText = $vcxText.Substring(0, $match.Index) + $block + $vcxText.Substring($match.Index + $match.Length)
}

# ---------------------------------------------------------------------------
# 更新 filters
# ---------------------------------------------------------------------------

$filtersText = [System.IO.File]::ReadAllText($filtersXml)

# 1) 补齐缺失的筛选器定义
$definedFilters = @{}
foreach ($m in [regex]::Matches($filtersText, '<Filter Include="([^"]+)">')) {
    $definedFilters[$m.Groups[1].Value] = $true
}
$neededFilters = @($compileItemsMaster + $includeItemsMaster |
    ForEach-Object { $_.Filter } | Where-Object { $_ } | Sort-Object -Unique)
$missingFilters = @($neededFilters | Where-Object { -not $definedFilters.ContainsKey($_) })

if ($missingFilters.Count -gt 0) {
    $defs = New-Object System.Text.StringBuilder
    foreach ($filter in $missingFilters) {
        [void]$defs.Append($indent + $indent + '<Filter Include="' + $filter + '">' + $newline)
        [void]$defs.Append($indent + $indent + $indent + '<UniqueIdentifier>{' + (Get-StableGuid $filter) + '}</UniqueIdentifier>' + $newline)
        [void]$defs.Append($indent + $indent + '</Filter>' + $newline)
    }
    $filterGroupRegex = '(?ms)^[ \t]*<ItemGroup>\s*<Filter Include="[^"]+">.*?</ItemGroup>'
    $match = [regex]::Match($filtersText, $filterGroupRegex)
    if (-not $match.Success) { throw "lacus.vcxproj.filters 中找不到 Filter 定义块。" }
    $body = $match.Value.TrimEnd("`r", "`n")
    $body = ($body -replace '(</ItemGroup>\s*)$', '') + $defs.ToString().TrimEnd("`r", "`n") + $newline + $indent + '</ItemGroup>'
    $filtersText = $filtersText.Substring(0, $match.Index) + $body + $filtersText.Substring($match.Index + $match.Length)
}

# 2) 重建 ClCompile / ClInclude 条目（沿用 filters 中已有的顺序）
$filtersCompileItems = Merge-ItemOrder $compileItemsMaster (Get-ExistingOrder $filtersText 'ClCompile')
$filtersIncludeItems = Merge-ItemOrder $includeItemsMaster (Get-ExistingOrder $filtersText 'ClInclude')

foreach ($pair in @(
        @{ Name = 'ClCompile'; Items = $filtersCompileItems; Probe = '<ClCompile\s+Include=' }
        @{ Name = 'ClInclude'; Items = $filtersIncludeItems; Probe = '<ClInclude\s+Include=' })) {
    $regex = '(?ms)^[ \t]*<ItemGroup>\s*' + $pair.Probe + '.*?</ItemGroup>'
    $match = [regex]::Match($filtersText, $regex)
    if (-not $match.Success) { throw "lacus.vcxproj.filters 中找不到 $($pair.Name) 的 ItemGroup，无法同步。" }
    $block = ConvertTo-Newline (New-FiltersBlock $pair.Items $pair.Name) $newline
    $filtersText = $filtersText.Substring(0, $match.Index) + $block + $filtersText.Substring($match.Index + $match.Length)
}

# ---------------------------------------------------------------------------
# 写入 / 检查
# ---------------------------------------------------------------------------

$oldVcxText     = [System.IO.File]::ReadAllText($vcxproj)
$oldFiltersText = [System.IO.File]::ReadAllText($filtersXml)
$vcxChanged     = $vcxText     -ne $oldVcxText
$filtersChanged = $filtersText -ne $oldFiltersText

if ($Check) {
    if ($vcxChanged)     { Write-Host "[OUT-OF-SYNC] lacus.vcxproj" }
    if ($filtersChanged) { Write-Host "[OUT-OF-SYNC] lacus.vcxproj.filters" }
    if ($vcxChanged -or $filtersChanged) {
        Write-Host "工程文件与磁盘源码不同步，请运行: powershell -ExecutionPolicy Bypass -File `"$PSCommandPath`""
        exit 1
    }
    Write-Host "[OK] VS 工程源文件列表与磁盘一致。"
    exit 0
}

if ($vcxChanged)     { [System.IO.File]::WriteAllText($vcxproj, $vcxText, (Get-Utf8Encoding $vcxproj)) }
if ($filtersChanged) { [System.IO.File]::WriteAllText($filtersXml, $filtersText, (Get-Utf8Encoding $filtersXml)) }

Write-Host ("[OK] 已同步 VS 工程: {0} 个编译单元, {1} 个头文件。" -f $compileItems.Count, $includeItems.Count)
if (-not ($vcxChanged -or $filtersChanged)) { Write-Host "     工程文件原本就是最新的，无需改动。" }
