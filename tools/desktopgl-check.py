#!/usr/bin/env python3
"""A desktop OpenGL context through SDL, drawn and told apart from OpenGL ES
(make check-desktop-gl).

    python3 tools/desktopgl-check.py            on Linux with SDL2 and Mesa
    python3 tools/desktopgl-check.py --docker   anywhere with Docker: the same,
                                                in tools/p8fx-gl.Dockerfile's Linux

tools/desktopgl-test.c, the program a handheld runs to show the same over its
own SDL and GL, built here and run on SDL2's offscreen video and Mesa's
llvmpipe. PortMaster's ports that draw with desktop OpenGL ask SDL for an
OpenGL context; on a handheld with no library for desktop GL (SDL loads
libGL.so.1, else libOpenGL.so.0), SDL2's KMSDRM made the window with OpenGL
ES 2.0 instead and the port got ES. This fails when:
  - asked for OpenGL with no profile named (2.1, SDL2's default and
    MonoGame's), or for a 3.1 core context (Panfrost's desktop GL on the
    Mali-G31), the context is not desktop GL, its GLSL 1.20 (1.40) shaders do
    not build, or the frame read back is not the quad and the clear drawn;
  - asked for OpenGL ES 2.0, the same in GLSL ES 1.00 (the GLES path the
    launcher and the ports already take, unchanged);
  - given an OpenGL ES context where desktop GL is wanted, which is what a
    port got on those handhelds, the program does not fail and say so.
Each run with Mesa's shader cache off: Ubuntu 24.04's Mesa 25.2.8 crashed
compiling the GLSL 1.20 shader in an ES context once the same text was in
its cache from a desktop GL run.
Skips, saying so, where it cannot run: not Linux and no --docker, no SDL2 to
build with, no OpenGL ES context under SDL's offscreen video.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IMAGE = "zyperos-p8fx-gl"


def skip(why):
    print("skipped: " + why)
    return 0


def docker():
    if not shutil.which("docker"):
        return skip("no Docker for --docker")
    if subprocess.run(["docker", "image", "inspect", IMAGE], capture_output=True).returncode:
        print("desktopgl: building %s (tools/p8fx-gl.Dockerfile, once)" % IMAGE)
        if subprocess.run(["docker", "build", "-q", "-t", IMAGE, "-f",
                           str(ROOT / "tools/p8fx-gl.Dockerfile"), str(ROOT / "tools")]).returncode:
            return skip("could not build the %s image" % IMAGE)
    return subprocess.run(["docker", "run", "--rm", "-v", "%s:/z:ro" % ROOT, "-w", "/z", IMAGE,
                           "python3", "tools/desktopgl-check.py"]).returncode


def main():
    if sys.argv[1:] == ["--docker"]:
        return docker()
    if sys.platform != "linux":
        return skip("needs Linux (SDL's offscreen video on Mesa); python3 tools/desktopgl-check.py --docker")
    if subprocess.run("pkg-config --exists sdl2", shell=True).returncode:
        return skip("no SDL2 to build with")
    tmp = Path(tempfile.mkdtemp(prefix="desktopgl."))
    try:
        return run(os.environ.get("CC", "cc"), tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def run(cc, B):
    build = ("%s -std=gnu11 -O2 -Wall -Wextra -Werror -o %s/desktopgl-test tools/desktopgl-test.c "
             "$(pkg-config --cflags --libs sdl2)" % (cc, B))
    r = subprocess.run(build, shell=True, cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        print("FAIL could not build: %s\n%s" % (build, r.stderr))
        return 1
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen", MESA_SHADER_CACHE_DISABLE="true")

    def test(*args):
        p = subprocess.run([str(B / "desktopgl-test"), *args], env=env, capture_output=True, text=True,
                           timeout=60)
        return p.returncode, p.stdout + p.stderr

    def line(out, key):
        for ln in out.splitlines():
            if ln.startswith(key + ": "):
                return ln[len(key) + 2:]
        return "?"

    # OpenGL ES first: no ES context here, nothing here to try desktop GL on
    code, out = test("--ask", "es")
    if code and ("FAIL the window" in out or "FAIL the context" in out or "FAIL SDL's video" in out):
        return skip("no OpenGL ES context under SDL's offscreen video here (%s)" % out.strip().splitlines()[-1])

    fails = 0
    for args, want, what in (
        ((), 0, "OpenGL with no profile named (2.1): desktop GL, drawn"),
        (("--gl", "3.1", "--core"), 0, "a 3.1 core context: desktop GL, drawn"),
        (("--ask", "es"), 0, "OpenGL ES 2.0: ES, drawn"),
        (("--ask", "es", "--want", "gl"), 1, "an ES context where desktop GL is wanted (a port's on a "
                                              "handheld with no desktop GL): fails"),
    ):
        code, out = test(*args)
        ok = code == want
        if want == 0:
            ok = ok and "ok: " in out and (line(out, "GL_VERSION").startswith("OpenGL ES") == ("es" in args))
        else:
            ok = ok and "FAIL the context is OpenGL ES, and desktop OpenGL was wanted" in out
        if ok:
            print("  ok   %s [%s]" % (what, line(out, "GL_VERSION")))
        else:
            print("  FAIL %s: exit %d\n%s" % (what, code, "\n".join("       " + ln for ln in out.splitlines())))
            fails += 1
    print("%d case(s) failed" % fails if fails else "all passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
