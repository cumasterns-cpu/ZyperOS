/* SPDX-License-Identifier: GPL-3.0-only */
/* A program that asks SDL for an OpenGL context, as PortMaster's ports that
 * draw with desktop OpenGL ask for one, draws one frame with it and says
 * what it got (make check-desktop-gl, tools/desktopgl-check.py, and on a
 * handheld over its own SDL and GL):
 *
 *   desktopgl-test [--ask gl|es] [--want gl|es] [--gl MAJOR.MINOR] [--core]
 *                  [--hold MS]
 *
 * --ask is the context asked of SDL: gl (desktop OpenGL, the default, 2.1
 * with no profile named, SDL2's own default and what MonoGame and most
 * ports ask; --gl and --core for another) or es (OpenGL ES 2.0). --want is
 * the GL the frame must be drawn with, the asked one unless named. It
 * prints the GL SDL loaded (the GL libraries in this process's map),
 * GL_VERSION, GL_RENDERER, GL_VENDOR and GL_SHADING_LANGUAGE_VERSION, then
 * draws one frame: a dark blue clear and a green-grey quad in the middle,
 * through shaders in the wanted GL's own language (GLSL 1.20, or 1.40 for a
 * core context, which OpenGL ES rejects; GLSL ES 1.00 for es), reads the
 * middle and a corner back before the swap and shows it (--hold keeps it
 * up that long, for an eye on the panel).
 *
 * Exits 0 when the context is the wanted GL (GL_VERSION starts "OpenGL ES"
 * for es and does not for gl), its shaders build and the two pixels read
 * back are the ones drawn; 1 otherwise, saying which, SDL's error first.
 * On a handheld whose SDL found no library for desktop GL (SDL loads
 * libGL.so.1, else libOpenGL.so.0), SDL2's KMSDRM made the window with
 * OpenGL ES 2.0 instead, and a desktop GL context asked for came out ES:
 * that fails here. GL's functions are SDL_GL_GetProcAddress's, so the
 * program links SDL alone and loads whatever GL SDL loads. */
#include <SDL.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* GL's own numbers, so no GL header is needed: the same program builds
 * against a system with OpenGL ES's headers alone */
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLubyte;
typedef char GLchar;
typedef long GLsizeiptr;
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_TRIANGLES 0x0004
#define GL_FLOAT 0x1406
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_PACK_ALIGNMENT 0x0D05

static struct {
	const GLubyte *(*GetString)(GLenum);
	GLenum (*GetError)(void);
	void (*Viewport)(GLint, GLint, GLsizei, GLsizei);
	void (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
	void (*Clear)(GLuint);
	GLuint (*CreateShader)(GLenum);
	void (*ShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
	void (*CompileShader)(GLuint);
	void (*GetShaderiv)(GLuint, GLenum, GLint *);
	void (*GetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
	GLuint (*CreateProgram)(void);
	void (*AttachShader)(GLuint, GLuint);
	void (*BindAttribLocation)(GLuint, GLuint, const GLchar *);
	void (*LinkProgram)(GLuint);
	void (*GetProgramiv)(GLuint, GLenum, GLint *);
	void (*GetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
	void (*UseProgram)(GLuint);
	void (*GenBuffers)(GLsizei, GLuint *);
	void (*BindBuffer)(GLenum, GLuint);
	void (*BufferData)(GLenum, GLsizeiptr, const void *, GLenum);
	void (*VertexAttribPointer)(GLuint, GLint, GLenum, unsigned char, GLsizei, const void *);
	void (*EnableVertexAttribArray)(GLuint);
	void (*DrawArrays)(GLenum, GLint, GLsizei);
	void (*PixelStorei)(GLenum, GLint);
	void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
	void (*Finish)(void);
	/* A core context draws only with a vertex array object bound */
	void (*GenVertexArrays)(GLsizei, GLuint *);
	void (*BindVertexArray)(GLuint);
} gl;

/* The quad's colour and the clear's, as the frame must hold them */
static const GLubyte QUAD[3] = { 64, 191, 128 }, CLEAR[3] = { 0, 0, 128 };

static bool load(bool core)
{
	struct {
		void **fn;
		const char *name;
	} fns[] = {
#define F(x) { (void **)&gl.x, "gl" #x }
		F(GetString), F(GetError), F(Viewport), F(ClearColor), F(Clear), F(CreateShader),
		F(ShaderSource), F(CompileShader), F(GetShaderiv), F(GetShaderInfoLog), F(CreateProgram),
		F(AttachShader), F(BindAttribLocation), F(LinkProgram), F(GetProgramiv),
		F(GetProgramInfoLog), F(UseProgram), F(GenBuffers), F(BindBuffer), F(BufferData),
		F(VertexAttribPointer), F(EnableVertexAttribArray), F(DrawArrays), F(PixelStorei),
		F(ReadPixels), F(Finish), F(GenVertexArrays), F(BindVertexArray),
#undef F
	};
	bool ok = true;

	for (size_t i = 0; i < sizeof fns / sizeof fns[0]; i++) {
		*fns[i].fn = SDL_GL_GetProcAddress(fns[i].name);
		if (!*fns[i].fn && (core || (fns[i].fn != (void **)&gl.GenVertexArrays &&
		                             fns[i].fn != (void **)&gl.BindVertexArray))) {
			printf("FAIL no %s in the GL SDL loaded\n", fns[i].name);
			ok = false;
		}
	}
	return ok;
}

/* The GL libraries this process has mapped: what SDL loaded for it */
static void loaded(void)
{
	FILE *f = fopen("/proc/self/maps", "r");
	char line[512], seen[2048] = "";

	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		const char *p = strrchr(line, '/');
		char name[128];

		if (!p) continue;
		snprintf(name, sizeof name, "%s", p + 1);
		name[strcspn(name, "\n")] = 0;
		if (strncmp(name, "libGL", 5) && strncmp(name, "libOpenGL", 9) && strncmp(name, "libEGL", 6))
			continue;
		if (strstr(seen, name)) continue;
		if (strlen(seen) + strlen(name) + 2 < sizeof seen) {
			strcat(seen, " ");
			strcat(seen, name);
		}
	}
	fclose(f);
	printf("GL libraries loaded:%s\n", seen[0] ? seen : " (none named libGL*, libOpenGL*, libEGL*)");
}

static GLuint shader(GLenum type, const char *src)
{
	GLuint s = gl.CreateShader(type);
	GLint ok = 0;
	char log[512] = "";

	gl.ShaderSource(s, 1, &src, NULL);
	gl.CompileShader(s);
	gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		gl.GetShaderInfoLog(s, sizeof log, NULL, log);
		printf("FAIL the %s shader did not compile: %s\n", type == GL_VERTEX_SHADER ? "vertex" : "fragment",
		       log);
		return 0;
	}
	return s;
}

static bool near(const GLubyte *got, const GLubyte *want)
{
	for (int i = 0; i < 3; i++)
		if (abs((int)got[i] - (int)want[i]) > 3) return false;
	return true;
}

int main(int argc, char **argv)
{
	bool ask_es = false, want_es = false, want_named = false, core = false;
	int major = 2, minor = 1, hold = 0, w, h, fails = 0;
	SDL_DisplayMode mode;
	SDL_Window *win;
	SDL_GLContext ctx;
	const char *version;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--ask") && i + 1 < argc) {
			ask_es = !strcmp(argv[++i], "es");
		} else if (!strcmp(argv[i], "--want") && i + 1 < argc) {
			want_es = !strcmp(argv[++i], "es");
			want_named = true;
		} else if (!strcmp(argv[i], "--gl") && i + 1 < argc) {
			if (sscanf(argv[++i], "%d.%d", &major, &minor) != 2) goto usage;
		} else if (!strcmp(argv[i], "--core")) {
			core = true;
		} else if (!strcmp(argv[i], "--hold") && i + 1 < argc) {
			hold = atoi(argv[++i]);
		} else {
		usage:
			fprintf(stderr, "usage: desktopgl-test [--ask gl|es] [--want gl|es] [--gl MAJOR.MINOR] "
			                "[--core] [--hold MS]\n");
			return 2;
		}
	}
	if (!want_named) want_es = ask_es;
	/* Each line out as it is said, so a crash in the GL leaves them */
	setvbuf(stdout, NULL, _IOLBF, 0);

	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		printf("FAIL SDL's video: %s\n", SDL_GetError());
		return 1;
	}
	if (ask_es) {
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	} else {
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, core ? SDL_GL_CONTEXT_PROFILE_CORE : 0);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
	}
	printf("SDL %s video, asked for %s\n", SDL_GetCurrentVideoDriver(),
	       ask_es ? "OpenGL ES 2.0" : core ? "a core OpenGL context" : "OpenGL with no profile named");
	if (!ask_es) printf("asked version: %d.%d\n", major, minor);
	if (SDL_GetDesktopDisplayMode(0, &mode) != 0) mode.w = 640, mode.h = 480;
	win = SDL_CreateWindow("desktopgl-test", 0, 0, mode.w, mode.h, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
	if (!win) {
		printf("FAIL the window: %s\n", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	ctx = SDL_GL_CreateContext(win);
	if (!ctx) {
		printf("FAIL the context: %s\n", SDL_GetError());
		loaded();
		SDL_Quit();
		return 1;
	}
	loaded();
	if (!load(core && !want_es)) {
		SDL_Quit();
		return 1;
	}
	version = (const char *)gl.GetString(GL_VERSION);
	printf("GL_VERSION: %s\n", version ? version : "(none)");
	printf("GL_RENDERER: %s\n", (const char *)gl.GetString(GL_RENDERER));
	printf("GL_VENDOR: %s\n", (const char *)gl.GetString(GL_VENDOR));
	printf("GL_SHADING_LANGUAGE_VERSION: %s\n", (const char *)gl.GetString(GL_SHADING_LANGUAGE_VERSION));
	if (!version) {
		SDL_Quit();
		return 1;
	}
	if ((strncmp(version, "OpenGL ES", 9) == 0) != want_es) {
		printf("FAIL the context is %s, and %s was wanted\n", want_es ? "desktop OpenGL" : "OpenGL ES",
		       want_es ? "OpenGL ES" : "desktop OpenGL");
		fails++;
	}

	/* One frame, in the wanted GL's own shading language */
	{
		const char *vs = want_es ? "#version 100\nattribute vec2 p;\nvoid main() { gl_Position = vec4(p, 0.0, 1.0); }\n"
		                 : core  ? "#version 140\nin vec2 p;\nvoid main() { gl_Position = vec4(p, 0.0, 1.0); }\n"
		                         : "#version 120\nattribute vec2 p;\nvoid main() { gl_Position = vec4(p, 0.0, 1.0); }\n";
		const char *fs = want_es ? "#version 100\nprecision mediump float;\n"
		                           "void main() { gl_FragColor = vec4(0.25, 0.75, 0.5, 1.0); }\n"
		                 : core  ? "#version 140\nout vec4 c;\nvoid main() { c = vec4(0.25, 0.75, 0.5, 1.0); }\n"
		                         : "#version 120\nvoid main() { gl_FragColor = vec4(0.25, 0.75, 0.5, 1.0); }\n";
		static const GLfloat quad[] = { -0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f,
		                                -0.5f, -0.5f, 0.5f, 0.5f,  -0.5f, 0.5f };
		GLuint v = shader(GL_VERTEX_SHADER, vs), f = shader(GL_FRAGMENT_SHADER, fs), prog, buf, vao;
		GLint linked = 0;
		GLubyte mid[4] = { 0 }, corner[4] = { 0 };

		SDL_GL_GetDrawableSize(win, &w, &h);
		gl.Viewport(0, 0, w, h);
		gl.ClearColor(CLEAR[0] / 255.0f, CLEAR[1] / 255.0f, CLEAR[2] / 255.0f, 1.0f);
		gl.Clear(GL_COLOR_BUFFER_BIT);
		if (!v || !f) {
			fails++;
		} else {
			prog = gl.CreateProgram();
			gl.AttachShader(prog, v);
			gl.AttachShader(prog, f);
			gl.BindAttribLocation(prog, 0, "p");
			gl.LinkProgram(prog);
			gl.GetProgramiv(prog, GL_LINK_STATUS, &linked);
			if (!linked) {
				char log[512] = "";

				gl.GetProgramInfoLog(prog, sizeof log, NULL, log);
				printf("FAIL the shaders did not link: %s\n", log);
				fails++;
			} else {
				if (core && !want_es) {
					gl.GenVertexArrays(1, &vao);
					gl.BindVertexArray(vao);
				}
				gl.UseProgram(prog);
				gl.GenBuffers(1, &buf);
				gl.BindBuffer(GL_ARRAY_BUFFER, buf);
				gl.BufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STATIC_DRAW);
				gl.VertexAttribPointer(0, 2, GL_FLOAT, 0, 0, NULL);
				gl.EnableVertexAttribArray(0);
				gl.DrawArrays(GL_TRIANGLES, 0, 6);
			}
		}
		gl.PixelStorei(GL_PACK_ALIGNMENT, 1);
		gl.ReadPixels(w / 2, h / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, mid);
		gl.ReadPixels(2, 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner);
		gl.Finish();
		printf("frame %dx%d: middle %d,%d,%d (drawn %d,%d,%d), corner %d,%d,%d (cleared %d,%d,%d), "
		       "GL error 0x%x\n",
		       w, h, mid[0], mid[1], mid[2], QUAD[0], QUAD[1], QUAD[2], corner[0], corner[1], corner[2],
		       CLEAR[0], CLEAR[1], CLEAR[2], gl.GetError());
		if (linked && !near(mid, QUAD)) {
			printf("FAIL the middle of the frame is not the quad drawn there\n");
			fails++;
		}
		if (!near(corner, CLEAR)) {
			printf("FAIL the corner of the frame is not the clear\n");
			fails++;
		}
		SDL_GL_SwapWindow(win);
		if (hold > 0) SDL_Delay((Uint32)hold);
	}
	SDL_GL_DeleteContext(ctx);
	SDL_DestroyWindow(win);
	SDL_Quit();
	if (fails) return 1;
	printf("ok: %s drew the frame\n", want_es ? "OpenGL ES" : "desktop OpenGL");
	return 0;
}
