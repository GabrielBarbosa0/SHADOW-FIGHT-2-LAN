param(
    [Parameter(Mandatory)] [string]$BaseApk,
    [Parameter(Mandatory)] [string]$WorkingDirectory,
    [Parameter(Mandatory)] [string]$OutputApk,
    [switch]$RebuildBridge,
    [switch]$AllowRemoteAiForDiagnostics,
    [switch]$TraceAllFighterFloats,
    [switch]$TraceActionPhase,
    [switch]$TraceSpatial,
    [switch]$TraceCombat,
    [switch]$ExperimentalHealthAuthority,
    [switch]$ExperimentalModelTranslation
)

$ErrorActionPreference = 'Stop'

$componentRoot = Split-Path -Parent $PSScriptRoot
$repoRoot = Split-Path -Parent $componentRoot
$basePath = (Resolve-Path -LiteralPath $BaseApk).Path
$baseHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $basePath).Hash
$currentDirectory = (Get-Location).Path
$workCandidate = if ([IO.Path]::IsPathRooted($WorkingDirectory)) { $WorkingDirectory } else { Join-Path $currentDirectory $WorkingDirectory }
$outputCandidate = if ([IO.Path]::IsPathRooted($OutputApk)) { $OutputApk } else { Join-Path $currentDirectory $OutputApk }
$workPath = [IO.Path]::GetFullPath([string]$workCandidate)
$outputPath = [IO.Path]::GetFullPath([string]$outputCandidate)
$volumeRoot = [IO.Path]::GetPathRoot($workPath).TrimEnd('\')
if ($workPath.TrimEnd('\') -eq $volumeRoot -or $workPath.TrimEnd('\') -eq $repoRoot.TrimEnd('\')) {
    throw "WorkingDirectory deve ser uma subpasta dedicada: $workPath"
}
if ($outputPath.StartsWith($workPath.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'OutputApk nao pode ficar dentro de WorkingDirectory.'
}
if (Test-Path -LiteralPath $workPath) {
    throw "A area de trabalho ja existe e nao sera substituida: $workPath"
}
if (Test-Path -LiteralPath $outputPath) {
    throw "O APK de saida ja existe e nao sera substituido: $outputPath"
}

$ndkClang = Join-Path $repoRoot '.tools\android-ndk-r30\toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android24-clang.cmd'
$keystore = Join-Path $repoRoot '.tools\shadow-fight-lan-debug.keystore'
$buildTools = Join-Path $env:LOCALAPPDATA 'Android\Sdk\build-tools\36.1.0'
$zipalign = Join-Path $buildTools 'zipalign.exe'
$apksigner = Join-Path $buildTools 'apksigner.bat'
$lobbyFont = Join-Path $repoRoot 'assets\fonts\sakkal-majalla-bold.ttf'
if ($RebuildBridge -and -not (Test-Path -LiteralPath $lobbyFont -PathType Leaf)) {
    throw "Fonte do lobby ausente: $lobbyFont"
}
foreach ($required in @($ndkClang, $keystore, $zipalign, $apksigner)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Dependencia de build ausente: $required"
    }
}

$stage = Join-Path $workPath 'stage'
$nativeDirectory = Join-Path $stage 'lib\arm64-v8a'
$nativeOutput = Join-Path $nativeDirectory 'libsf2lanhook.so'
$unsignedApk = Join-Path $workPath 'native-updated-unsigned.apk'
$alignedApk = Join-Path $workPath 'native-updated-aligned.apk'
$workCreated = $false
try {
    New-Item -ItemType Directory -Path $nativeDirectory | Out-Null
    $workCreated = $true

    Write-Output 'Compilando somente a instrumentacao ARM64 atualizada...'
$diagnosticDefines = @()
if ($ExperimentalHealthAuthority) {
    $diagnosticDefines += '-DSF2LAN_EXPERIMENT_HEALTH_AUTHORITY'
    Write-Warning 'Experimento de combate: HP por dono, epoca nativa e terminal canonico; validar KO/timeout antes de checkpoint.'
}
if ($TraceCombat) {
    $diagnosticDefines += '-DSF2LAN_TRACE_COMBAT'
    Write-Warning 'Diagnostico de combate: observa HP real; nao implementa autoridade de dano/round.'
}
if ($TraceSpatial) {
    $diagnosticDefines += '-DSF2LAN_TRACE_SPATIAL'
}
if ($ExperimentalModelTranslation) {
    $diagnosticDefines += '-DSF2LAN_EXPERIMENT_MODEL_TRANSLATION'
    Write-Warning 'Experimento espacial: translacao do esqueleto remoto completo apos FixedUpdate; nao validado para combate.'
}
if ($TraceActionPhase) {
    $diagnosticDefines += '-DSF2LAN_TRACE_ACTION_PHASE'
    Write-Warning 'Diagnostico de fase: leitura do frame real a cada seis ticks, sem correcao de estado.'
}
if ($AllowRemoteAiForDiagnostics) {
    $diagnosticDefines += '-DSF2_LAN_DIAGNOSTIC_ALLOW_REMOTE_AI=1'
    Write-Warning 'Build de diagnostico: a IA do adversario LAN ficara ativa.'
}
if ($TraceAllFighterFloats) {
    $diagnosticDefines += '-DSF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS=1'
    Write-Warning 'Build de diagnostico: os 16 getters float do lutador serao rastreados no logcat.'
}

    & $ndkClang -std=c11 -O2 -fPIC -shared -D_GNU_SOURCE @diagnosticDefines `
        '-Wl,--no-undefined' '-Wl,-z,max-page-size=16384' `
        -o $nativeOutput `
        (Join-Path $componentRoot 'lan_bridge\android\native\sf2_lan_hook.c') `
        -llog -ldl
    if ($LASTEXITCODE -ne 0) { throw 'A compilacao do hook ARM64 falhou.' }

    Write-Output 'Criando uma nova copia do APK-base e substituindo apenas libsf2lanhook.so...'
    Copy-Item -LiteralPath $basePath -Destination $unsignedApk
    & jar --update --file $unsignedApk -C $stage 'lib/arm64-v8a/libsf2lanhook.so'
    if ($LASTEXITCODE -ne 0) { throw 'A atualizacao incremental do APK falhou.' }

    if ($RebuildBridge) {
        # Only these known bases isolate com.sf2.lan in classes8.dex.
        if ($baseHash -notin @(
            'F1848F599F188984CBA9F0760CF91908DE54DAF631341EE9A76A145DCD140727',
            'C9C9C7AF1235BB5BF2B42A16B376946D75655016EE32DB53F7EBEE74594CEE5C',
            'A5255F6033FD5FF8B954A60B9D1684607F5F75E5CC4E2B9CD18230D1A86DEB75'
        )) { throw 'RebuildBridge exige base p141, p146 ou p151 verificada.' }
        $androidJar = Join-Path $env:LOCALAPPDATA 'Android\Sdk\platforms\android-36.1\android.jar'
        $classes = Join-Path $workPath 'classes'
        $dex = Join-Path $workPath 'dex'
        $bridgeJar = Join-Path $workPath 'bridge.jar'
        New-Item -ItemType Directory -Path $classes, $dex | Out-Null
        $sources = Get-ChildItem (Join-Path $componentRoot 'lan_bridge\android\src') -Recurse -Filter '*.java' |
            ForEach-Object FullName
        & javac --release 8 -encoding UTF-8 -classpath $androidJar -d $classes $sources
        if ($LASTEXITCODE -ne 0) { throw 'javac falhou.' }
        & jar --create --file $bridgeJar -C $classes .
        if ($LASTEXITCODE -ne 0) { throw 'jar falhou.' }
        & (Join-Path $buildTools 'd8.bat') --release --min-api 24 --lib $androidJar --output $dex $bridgeJar
        if ($LASTEXITCODE -ne 0) { throw 'd8 falhou.' }
        Copy-Item -LiteralPath (Join-Path $dex 'classes.dex') -Destination (Join-Path $stage 'classes8.dex')
        # Old bridge bases predate the themed lobby. Rebuilding Java must also
        # include its font instead of silently falling back to Android sans.
        $fontDirectory = Join-Path $stage 'assets\sf2lan\fonts'
        New-Item -ItemType Directory -Path $fontDirectory -Force | Out-Null
        Copy-Item -LiteralPath $lobbyFont -Destination (Join-Path $fontDirectory 'sakkal-majalla-bold.ttf')
        & jar --update --file $unsignedApk -C $stage classes8.dex -C $stage 'assets/sf2lan/fonts/sakkal-majalla-bold.ttf'
        if ($LASTEXITCODE -ne 0) { throw 'Atualizacao do bridge e fonte do lobby falhou.' }
    }

    & $zipalign -p -f 4 $unsignedApk $alignedApk
    if ($LASTEXITCODE -ne 0) { throw 'zipalign falhou.' }
    $outputParent = Split-Path -Parent $outputPath
    if ($outputParent) { New-Item -ItemType Directory -Path $outputParent -Force | Out-Null }
    & $apksigner sign --ks $keystore --ks-key-alias sf2lan --ks-pass pass:android --key-pass pass:android `
        --v4-signing-enabled false `
        --out $outputPath $alignedApk
    if ($LASTEXITCODE -ne 0) { throw 'apksigner falhou.' }
    & $apksigner verify --verbose $outputPath
    if ($LASTEXITCODE -ne 0) { throw 'A verificacao da assinatura falhou.' }

    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $basePath).Hash -ne $baseHash) {
        throw 'O APK-base foi alterado durante o processo incremental.'
    }
    $resultHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $outputPath).Hash
    Write-Output "APK incremental criado sem substituir o APK-base: $outputPath"
    Write-Output "SHA-256: $resultHash"
} finally {
    if ($workCreated -and (Test-Path -LiteralPath $workPath)) {
        Write-Output "Removendo intermediarios da build incremental: $workPath"
        Remove-Item -LiteralPath $workPath -Recurse -Force
    }
}
