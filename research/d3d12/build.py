from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[2]
out = root / "dump/analysis/d3d12-replay"
out.mkdir(parents=True, exist_ok=True)
nv = root / "vendor/xboxrecomp/src/nv2a"
source = (nv / "nv2a_pgraph_d3d11_projective.c").read_text()
start = source.index("static const char projective_shader[]")
end = source.index("static HRESULT read_surface", start)
(out / "projective_shader.inc").write_text(source[start:end])
dev = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat")
cpp = Path(__file__).with_name("replay.cpp").resolve()
cmd = f'call "{dev}" -arch=x64 -no_logo && cl /nologo /std:c++17 /EHsc /O2 /I. /I"{nv}" "{cpp}" d3d12.lib dxgi.lib d3dcompiler.lib'
subprocess.run(cmd, cwd=out, shell=True, check=True)
