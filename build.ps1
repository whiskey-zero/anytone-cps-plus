$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = Join-Path $root 'build'

# The toolchain is installed but not on this session's PATH.
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH

$cmake = 'C:\Program Files\CMake\bin\cmake.exe'

& $cmake -S $root -B $build -G Ninja -DANYTONE_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\codeplug-diff.exe') --self-test
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\poweron-display-test.exe')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\optional-offsets-test.exe')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\offset-symmetry-test.exe')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\nearby-repeaters-test.exe')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $build 'tests\settings-test.exe')
exit $LASTEXITCODE
