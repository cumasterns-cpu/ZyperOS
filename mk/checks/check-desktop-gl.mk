CHECKS += check-desktop-gl
#| a desktop OpenGL context through SDL, as PortMaster's ports that draw with desktop GL ask for one
#| (Mesa's handhelds get it from libglvnd's libOpenGL.so.0 in front of Mesa, plastron's
#| `package/mesa3d-px2`): `tools/desktopgl-test.c`, the program a handheld runs to show it over its
#| own SDL and GL, built and run on SDL2's offscreen video and Mesa's llvmpipe; asked for OpenGL with
#| no profile named (2.1, SDL2's default and MonoGame's) and for a 3.1 core context it gets desktop
#| GL, its GLSL 1.20 and 1.40 shaders build and the frame read back is the quad and the clear drawn;
#| asked for OpenGL ES 2.0, the same in GLSL ES 1.00; and an ES context where desktop GL is wanted,
#| what SDL2's KMSDRM gave such a port where the system had no library for desktop GL, fails and says
#| so. Linux only; elsewhere it says it skipped, and `make check-desktop-gl DESKTOPGL_DOCKER=1` runs it
#| in `tools/p8fx-gl.Dockerfile`'s Ubuntu

check-desktop-gl:
	@python3 tools/desktopgl-check.py $(if $(DESKTOPGL_DOCKER),--docker)
