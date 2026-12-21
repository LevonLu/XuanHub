# PortablePackageSafetyTest.ps1 — 验证便携包安全闸门：公开格式常量不放宽凭据检查，标准库 zip 逐条目校验
param([Parameter(Mandatory = $true)][string]$PackageScript)
$ErrorActionPreference = 'Stop'

# 单元场景复用打包脚本中的实际函数。末尾的 None 场景在独立测试目录执行打包流程。
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile(
    $PackageScript, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count) { throw '打包脚本解析失败' }
foreach ($name in @('Get-FileSha256', 'Get-PackageCredentialScanText', 'Get-PackageCredentialRules',
        'Get-PackageTextViolations', 'Get-PythonStdlibZipViolations', 'Assert-PythonStdlibZipResult',
        'Assert-PackageSafe')) {
    $function = $ast.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq $name
    }, $true)
    if (-not $function) { throw "缺少被测函数: $name" }
    . ([scriptblock]::Create($function.Extent.Text))
}

$knownPath = 'Lib/site-packages/cryptography/hazmat/primitives/serialization/ssh.py'
$header = '-----BEGIN OPENSSH PRIVATE KEY-----'
$constant = '_SK_START = b"' + $header + '"'
$privateBlock = $header + "`n" + ('A' * 64) + "`n-----END OPENSSH PRIVATE KEY-----"
# 同一虚构令牌在预编译前和归档后都要被拒绝，错误信息只标记类型和位置。
$dummyToken = 'ghp_' + ('a' * 36)
$encodedToken = [Text.Encoding]::ASCII.GetBytes($dummyToken)
$oddAlignedToken = [byte[]](@(0) + [Text.Encoding]::Unicode.GetBytes($dummyToken))
$relativeBytecode = [Text.Encoding]::ASCII.GetBytes('relative bytecode')
$embeddedUserDirectory = [Text.Encoding]::ASCII.GetBytes('C:\Users\someone\python\Lib\os.py')
$oddAlignedUserDirectory = [byte[]](@(0) + [Text.Encoding]::Unicode.GetBytes('D:\Users\someone\python\Lib\os.py'))
$cases = @(
    @{ Name = '公开常量'; Path = $knownPath; Content = $constant; Reject = $false },
    @{ Name = 'CRLF 与其他代码'; Path = $knownPath; Content = $constant + "`r`nvalue = 1`r`n"; Reject = $false },
    @{ Name = '其他路径'; Path = 'other.py'; Content = $constant; Reject = $true },
    @{ Name = '真实私钥'; Path = $knownPath; Content = $privateBlock; Reject = $true },
    @{ Name = '同文件追加私钥'; Path = $knownPath; Content = $constant + "`n" + $privateBlock; Reject = $true },
    @{ Name = '常量行额外内容'; Path = $knownPath; Content = $constant + ' + extra'; Reject = $true },
    @{ Name = '同文件其他令牌'; Path = $knownPath; Content = $constant + "`n" + $dummyToken; Reject = $true },
    @{ Name = '标准库源码令牌'; Path = 'Lib/example.py'; Content = "# $dummyToken"; Reject = $true },
    @{ Name = '标准库 zip 嵌入令牌'; Zip = @{ 'os.pyc' = $encodedToken }; Reject = $true },
    @{ Name = '标准库 zip UTF-16 错位嵌入令牌'; Zip = @{ 'os.pyc' = $oddAlignedToken }; Reject = $true },
    @{ Name = '标准库 zip 嵌入私钥头'; Zip = @{ 'os.pyc' = [Text.Encoding]::ASCII.GetBytes($header) }; Reject = $true },
    @{ Name = '标准库 zip 相对归档名'; Zip = @{ 'os.pyc' = $relativeBytecode }; Reject = $false },
    @{ Name = '标准库 zip 包内归档名'; Zip = @{ 'email/parser.pyc' = $relativeBytecode }; Reject = $false },
    @{ Name = '标准库 zip 嵌入用户目录'; Zip = @{ 'os.pyc' = $embeddedUserDirectory }; Reject = $true },
    @{ Name = '标准库 zip UTF-16 错位嵌入用户目录'; Zip = @{ 'os.pyc' = $oddAlignedUserDirectory }; Reject = $true },
    @{ Name = '标准库 zip 上级目录归档名'; Zip = @{ '../os.pyc' = $relativeBytecode }; Reject = $true },
    @{ Name = '标准库 zip 绝对归档名'; Zip = @{ 'C:/Users/someone/os.pyc' = $relativeBytecode }; Reject = $true },
    @{ Name = '标准库 zip 根路径'; Zip = @{ '/os.pyc' = $relativeBytecode }; Reject = $true },
    @{ Name = '标准库 zip 源码条目'; Zip = @{ 'os.py' = $relativeBytecode }; Reject = $true }
)

# 生成测试用标准库 zip：条目名 → 字节。
function New-TestZip {
    param([string]$Path, [hashtable]$Entries)
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $stream = [IO.File]::Open($Path, [IO.FileMode]::Create)
    try {
        $archive = New-Object IO.Compression.ZipArchive($stream, [IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($name in $Entries.Keys) {
                $output = $archive.CreateEntry($name).Open()
                try {
                    $bytes = [byte[]]$Entries[$name]
                    $output.Write($bytes, 0, $bytes.Length)
                } finally { $output.Dispose() }
            }
        } finally { $archive.Dispose() }
    } finally { $stream.Dispose() }
}
$tempBase = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\', '/') +
            [IO.Path]::DirectorySeparatorChar
$testRoot = Join-Path $tempBase ('XuanHubPortableGate-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testRoot | Out-Null
try {
    $defaultConfig = Join-Path $testRoot 'default.json'
    $licenseFile = Join-Path $testRoot 'license-source.txt'
    [IO.File]::WriteAllText($defaultConfig, '{}')
    [IO.File]::WriteAllText($licenseFile, 'test-license')
    $index = 0
    foreach ($case in $cases) {
        $package = Join-Path $testRoot ('package-' + $index++)
        New-Item -ItemType Directory -Path $package | Out-Null
        Copy-Item -LiteralPath $defaultConfig -Destination (Join-Path $package 'config.json')
        Copy-Item -LiteralPath $licenseFile -Destination (Join-Path $package 'LICENSE')
        if ($case.Zip) {
            $zipPath = Join-Path $package 'python313.zip'
            New-TestZip -Path $zipPath -Entries $case.Zip
            # 先单独校验 zip 检查本身，再走完整闸门。
            $zipViolations = @(Get-PythonStdlibZipViolations -ZipPath $zipPath)
            if (($zipViolations.Count -gt 0) -ne $case.Reject) { throw "标准库 zip 检查不符: $($case.Name)" }
        } else {
            $source = Join-Path $package $case.Path
            New-Item -ItemType Directory -Path (Split-Path $source -Parent) -Force | Out-Null
            [IO.File]::WriteAllText($source, $case.Content)
        }
        $rejected = $false
        try {
            Assert-PackageSafe -PackageDir $package -DefaultConfig $defaultConfig -LicenseFile $licenseFile
        } catch {
            if ($_.Exception.Message -notlike '*发布安全检查失败*') { throw }
            if ($_.Exception.Message.Contains($dummyToken)) { throw '检查错误信息泄露令牌' }
            $rejected = $true
        }
        if ($rejected -ne $case.Reject) { throw "安全边界不符: $($case.Name)" }
        Write-Host "PASS: $($case.Name)"
    }

    $lib = Join-Path $testRoot 'Lib'
    New-Item -ItemType Directory -Path $lib | Out-Null
    [IO.File]::WriteAllText((Join-Path $lib 'os.py'), '# test')
    $zip = Join-Path $testRoot 'python313.zip'
    Assert-PythonStdlibZipResult -ExitCode 1 -ZipPath $zip -LibDir $lib
    foreach ($test in @(
        @{ Code = 0; File = $null },
        @{ Code = 2; File = $null },
        @{ Code = 1; File = "$zip.partial" },
        @{ Code = 1; File = $zip },
        @{ Code = 3; File = $zip }
    )) {
        if ($test.File) { [IO.File]::WriteAllText($test.File, 'test') }
        try {
            Assert-PythonStdlibZipResult -ExitCode $test.Code -ZipPath $zip -LibDir $lib
            throw "打包未拒绝异常布局 (exit $($test.Code))"
        } catch {
            if ($_.Exception.Message -notlike '*停止打包*') { throw }
        }
        if ($test.File) { Remove-Item -LiteralPath $test.File }
    }
    Write-Host 'PASS: 只有源码完整且未发布归档的编译失败允许回退'

    # 用假的构建输出验证两件事：None 不带入旧标准库，原构建目录与插件自带归档不受影响。
    $fixture = Join-Path $testRoot 'project'
    $source = Join-Path $fixture 'build/default/dist/Release'
    $resources = Join-Path $fixture 'app/resources'
    New-Item -ItemType Directory -Path $source, $resources -Force | Out-Null
    Copy-Item -LiteralPath $defaultConfig -Destination (Join-Path $resources 'default_config.json')
    Copy-Item -LiteralPath $licenseFile -Destination (Join-Path $fixture 'LICENSE')
    [IO.File]::WriteAllText((Join-Path $fixture 'CMakeLists.txt'), 'project(XuanHub VERSION 0.0.1)')
    foreach ($name in @('XuanHub.exe', 'XuanHubUpdater.exe', 'Qt6Core.dll', 'barplugin.dll')) {
        [IO.File]::WriteAllText((Join-Path $source $name), 'fixture')
    }
    $stale = Join-Path $source 'python313.zip'
    New-TestZip -Path $stale -Entries @{ 'os.pyc' = $relativeBytecode }
    $plugin = Join-Path $source 'plugins_py/sample'
    New-Item -ItemType Directory -Path $plugin -Force | Out-Null
    Copy-Item -LiteralPath $stale -Destination $plugin
    & $PackageScript -ProjectRoot $fixture -PythonStrategy None -NoZip
    $stage = Join-Path $fixture 'dist/XuanHub-v0.0.1-portable-x64'
    $manifest = Get-Content -LiteralPath (Join-Path $stage 'update-manifest.json') -Raw | ConvertFrom-Json
    if ((Test-Path -LiteralPath (Join-Path $stage 'python313.zip')) -or
        $manifest.files.path -contains 'python313.zip' -or
        -not (Test-Path -LiteralPath $stale) -or
        -not (Test-Path -LiteralPath (Join-Path $stage 'plugins_py/sample/python313.zip'))) {
        throw 'None 策略清理旧标准库的范围错误'
    }
    Write-Host 'PASS: None 策略隔离构建目录残留的标准库归档'
} finally {
    # 只删除本测试刚创建、位于临时目录内且前缀固定的唯一目录。
    $resolved = [IO.Path]::GetFullPath($testRoot)
    if (-not $resolved.StartsWith($tempBase, [StringComparison]::OrdinalIgnoreCase) -or
        [IO.Path]::GetFileName($resolved) -notlike 'XuanHubPortableGate-*') {
        throw '拒绝清理越界测试目录'
    }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
