#!/usr/bin/python3
from pathlib import Path
import tempfile
import subprocess as sp
import os
import sys

root=Path(__file__).resolve().parents[1]
engine=Path(sys.argv[1]) if len(sys.argv)>1 else root/"build/lumen"
with tempfile.TemporaryDirectory() as d:
    env={**os.environ,"LUMEN_CONFIG":d,"SDL_VIDEODRIVER":"offscreen"}
    video=Path(d)/"test.mp4"
    sp.run(["ffmpeg","-v","error","-f","lavfi","-i","testsrc2=size=480x270:rate=15","-t","1",str(video)],check=True)
    pixels=set()
    for scene in ["wave","rain","orbit","landscape","art","lua","glsl","video","ascii-video","fjord","neon","singularity","metropolis","blossom","saturn","cat","dog"]:
        (Path(d)/"settings.ini").write_text(f"""[main]
scene=wave
lua={root}/examples/tide.lua
glsl={root}/examples/spiral.glsl
video={video}
[displays]
Test={scene}
""")
        (Path(d)/"art.txt").write_text("frame1\n\f\nframe2\n")
        data=sp.check_output([engine,"--snapshot","Test"],env=env,timeout=8)
        header,bits=data.split(b"255\n",1)
        assert header==b"P6\n960 540\n" and len(bits)==960*540*3
        assert bits not in pixels and len(set(bits))>5,scene
        pixels.add(bits)
        if scene in ("fjord","neon","singularity","metropolis","blossom","saturn","cat","dog"):
            def frame(options):
                (Path(d)/"settings.ini").write_text(f"[main]\nscene={scene}\n{options}")
                return sp.check_output([engine,"--snapshot","","540","960"],env=env,timeout=8)
            plain=frame("widgets=0\nsymbols=0")
            assert plain.startswith(b"P6\n540 960\n255\n")
            if scene == "dog":
                # Chestnut ears and a white blaze must survive both aspect ratios.
                for rgb,w,h in [(bits,960,540),(plain.split(b"255\n",1)[1],540,960)]:
                    cx,cy=w//2,round(.735*h)
                    coat=[]
                    for y in range(cy-34,cy+12):
                        for x in range(cx-40,cx+40):
                            i=(y*w+x)*3
                            coat.append(tuple(rgb[i:i+3]))
                    assert sum(r>155 and g<110 and b<65 for r,g,b in coat)>120, "missing chestnut"
                    assert sum(min(rgb)>215 for rgb in coat)>90, "missing white"
            if scene == "cat":
                # Both orientations have a short side of 540. The ginger fur
                # should cover the same compact area on either background.
                for rgb,w,h in [(bits,960,540),(plain.split(b"255\n",1)[1],540,960)]:
                    cx,cy=round(.47*w),round(.64*h)
                    fur=[]
                    for y in range(cy-60,cy+60):
                        for x in range(cx-80,cx+80):
                            i=(y*w+x)*3
                            r,g,b=rgb[i:i+3]
                            if r>225 and 145<g<195 and 65<b<110:
                                fur.append((x,y))
                    assert len(fur)>150, "missing kitten"
                    xs,ys=zip(*fur)
                    assert 40<max(xs)-min(xs)<75 and 30<max(ys)-min(ys)<55, "kitten size"
            assert plain!=frame("widgets=2\nsymbols=0")
            assert plain!=frame("widgets=0\nsymbols=100")
        print(scene,"OK")
