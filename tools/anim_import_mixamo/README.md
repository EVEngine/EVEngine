# convert_mixamo

Offline helper: Assimp FBX → compact `*.anim.txt` fixtures for animation tests.

Build the engine first with `make build/win32-debug` (default SHARED linkage).
Then, from the repository root in PowerShell, link this helper against the same
engine and third-party build. It uses C++20 and the engine's real exception
implementation; no replacement exception source is needed.

```powershell
$cacheEntry = Select-String '^EVENGINE_THIRD_PARTY_BINARY_DIR:PATH=' build/win32-debug/CMakeCache.txt
$deps = $cacheEntry.Line.Split('=', 2)[1]
New-Item -ItemType Directory -Force build/mixamo-helper | Out-Null
.\cmake\with-msvc.cmd cl.exe /nologo /std:c++20 /EHsc /MDd /utf-8 /wd4251 `
  /DEVENGINE_MODULE_DLL /Isrc/engine /Isrc/modules `
  /Iexternal/zeroerr/include /Iexternal/zeroerr/third_party `
  /Ibuild/win32-debug/external/zeroerr "/I$deps/include" `
  tools/anim_import_mixamo/convert_mixamo.cpp /Fobuild/mixamo-helper/ `
  /Febuild/mixamo-helper/convert_mixamo.exe /link `
  /LIBPATH:build/win32-debug "/LIBPATH:$deps/lib" `
  EVWorld.lib EVDomains.lib EVFoundation.lib assimpmdd.lib zlibstaticd.lib
if ($LASTEXITCODE) { throw 'convert_mixamo build failed' }
$env:PATH = (Join-Path (Get-Location) 'build/win32-debug') + ';' + $env:PATH
build/mixamo-helper/convert_mixamo.exe test/assets/mixamo/Idle.fbx build/mixamo-helper/Idle.anim.txt Idle
```

This recipe is verified on Windows with the repository's Debug dependencies.
Other platforms must link their matching engine libraries, Assimp and zlib.
Output-open, write and close failures return a nonzero exit status.

See `test/assets/mixamo/README.md` for fixture provenance.
