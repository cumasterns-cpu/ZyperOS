/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * M3GProbe: a J2ME 3D frame, as a game draws one, through J2ME Loader's M3G
 * (Nokia's M3G core, OpenGL ES 1.1) on a desktop Linux JVM, headless.
 *
 * Each frame does what an M3G game's paint() does: the 2D picture first (two
 * colored halves, a game's backdrop), then Graphics3D.bindTarget on that
 * canvas, a clear of the depth buffer alone, a lit, textured cube in
 * immediate mode, and releaseTarget, which reads the GPU's picture back into the canvas. Then it
 * checks the canvas: the corners keep the 2D colors (the 2D picture went
 * under the 3D one and came back), the middle is the cube (lit, not either
 * half's color, not black). For each size it prints the time of a frame from
 * bindTarget to releaseTarget, the GPU's work and the read-back with it.
 *
 *   java -Djava.awt.headless=true -Djava.library.path=LIBDIR \
 *        -cp CLASSES M3GProbe OUT.png [FRAMES]
 *
 * Exit status 0 when every check passes. Apache-2.0, not the GPL: it runs in
 * one JVM with the M3G classes, which are EPL-1.0.
 */
import java.awt.image.BufferedImage;
import java.io.File;
import java.util.Arrays;

import javax.microedition.lcdui.Graphics;
import javax.microedition.m3g.Appearance;
import javax.microedition.m3g.Background;
import javax.microedition.m3g.Camera;
import javax.microedition.m3g.Graphics3D;
import javax.microedition.m3g.Image2D;
import javax.microedition.m3g.Light;
import javax.microedition.m3g.Material;
import javax.microedition.m3g.Mesh;
import javax.microedition.m3g.Texture2D;
import javax.microedition.m3g.Transform;
import javax.microedition.m3g.TriangleStripArray;
import javax.microedition.m3g.VertexArray;
import javax.microedition.m3g.VertexBuffer;

public class M3GProbe {
	static final int LEFT = 0xFF2050A0, RIGHT = 0xFFA05020;

	/* The GL strings of the context M3G draws with, while it is current */
	static native String glInfo();

	public static void main(String[] args) throws Exception {
		String out = args.length > 0 ? args[0] : "m3gprobe.png";
		int frames = args.length > 1 ? Integer.parseInt(args[1]) : 120;
		System.loadLibrary("j2me3dprobe");

		Mesh cube = cube();
		int[][] sizes = {{176, 208}, {240, 320}, {640, 360}};
		boolean ok = true;
		for (int[] s : sizes) {
			ok &= run(s[0], s[1], cube, frames, s[0] == 240 ? out : null);
		}
		System.out.println(ok ? "m3gprobe: PASS" : "m3gprobe: FAIL");
		System.exit(ok ? 0 : 1);
	}

	static boolean run(int w, int h, Mesh cube, int frames, String png) throws Exception {
		int[] canvas = new int[w * h];
		Graphics g = new Graphics(canvas, w, h);
		Graphics3D g3d = Graphics3D.getInstance();

		Camera cam = new Camera();
		cam.setPerspective(60f, (float) w / h, 1f, 100f);
		Transform camAt = new Transform();
		camAt.postTranslate(0f, 0f, 6f);
		Light ambient = new Light();
		ambient.setMode(Light.AMBIENT);
		ambient.setIntensity(0.35f);
		Light sun = new Light();
		sun.setMode(Light.DIRECTIONAL);
		Transform sunAt = new Transform();
		sunAt.postRotate(-35f, 1f, 1f, 0f);

		/* Clears the depth buffer only: the 2D picture stays under the cube,
		 * as M3G games keep their 2D backdrop */
		Background depthOnly = new Background();
		depthOnly.setColorClearEnable(false);

		long[] ns = new long[frames];
		for (int f = 0; f < frames; f++) {
			/* The game's 2D picture */
			g.setClip(0, 0, w, h);
			g.setColor(LEFT & 0xFFFFFF);
			g.fillRect(0, 0, w / 2, h);
			g.setColor(RIGHT & 0xFFFFFF);
			g.fillRect(w / 2, 0, w - w / 2, h);

			Transform spin = new Transform();
			spin.postRotate(30f + f * 3f, 1f, 1f, 0f);

			long t0 = System.nanoTime();
			g3d.bindTarget(g, true, 0);
			g3d.clear(depthOnly);
			g3d.setCamera(cam, camAt);
			g3d.resetLights();
			g3d.addLight(ambient, null);
			g3d.addLight(sun, sunAt);
			g3d.render(cube, spin);
			if (f == 0 && w == 176) {
				System.out.println("gl: " + glInfo());
			}
			g3d.releaseTarget();
			ns[f] = System.nanoTime() - t0;
		}

		long[] s = ns.clone();
		Arrays.sort(s);
		int warm = Math.min(10, frames / 4);
		long[] steady = Arrays.copyOfRange(ns, warm, frames);
		Arrays.sort(steady);
		System.out.printf("%dx%d: first %.2f ms, then median %.2f ms, p95 %.2f ms, max %.2f ms (%d frames)%n",
				w, h, ns[0] / 1e6, steady[steady.length / 2] / 1e6,
				steady[(int) (steady.length * 0.95)] / 1e6, steady[steady.length - 1] / 1e6, frames);

		int tl = canvas[2 * w + 2], br = canvas[(h - 3) * w + (w - 3)];
		int mid = canvas[(h / 2) * w + (w / 2)];
		boolean ok = true;
		ok &= check(w, h, "top left keeps the 2D picture", (tl | 0xFF000000) == LEFT, tl);
		ok &= check(w, h, "bottom right keeps the 2D picture", (br | 0xFF000000) == RIGHT, br);
		boolean lit = ((mid >> 16) & 0xFF) + ((mid >> 8) & 0xFF) + (mid & 0xFF) > 60;
		ok &= check(w, h, "the middle is the lit cube",
				(mid | 0xFF000000) != LEFT && (mid | 0xFF000000) != RIGHT && lit, mid);

		if (png != null) {
			BufferedImage b = new BufferedImage(w, h, BufferedImage.TYPE_INT_RGB);
			b.setRGB(0, 0, w, h, canvas, 0, w);
			javax.imageio.ImageIO.write(b, "png", new File(png));
			System.out.println("wrote " + png);
		}
		return ok;
	}

	static boolean check(int w, int h, String what, boolean ok, int px) {
		System.out.printf("  %s %dx%d: %s (0x%08X)%n", ok ? "ok  " : "FAIL", w, h, what, px);
		return ok;
	}

	/* A unit cube, four vertices a face in strip order, seen from outside:
	 * bottom left, bottom right, top left, top right (counter-clockwise), with
	 * its normal and an 8x8 checker texture */
	static Mesh cube() {
		short[] p = {
			-1, -1, 1, 1, -1, 1, -1, 1, 1, 1, 1, 1,         /* +Z */
			1, -1, -1, -1, -1, -1, 1, 1, -1, -1, 1, -1,     /* -Z */
			1, -1, 1, 1, -1, -1, 1, 1, 1, 1, 1, -1,         /* +X */
			-1, -1, -1, -1, -1, 1, -1, 1, -1, -1, 1, 1,     /* -X */
			-1, 1, 1, 1, 1, 1, -1, 1, -1, 1, 1, -1,         /* +Y */
			-1, -1, -1, 1, -1, -1, -1, -1, 1, 1, -1, 1,     /* -Y */
		};
		byte[][] faceN = {{0, 0, 127}, {0, 0, -127}, {127, 0, 0}, {-127, 0, 0}, {0, 127, 0}, {0, -127, 0}};
		byte[] n = new byte[72];
		short[] t = new short[48];
		for (int f = 0; f < 6; f++) {
			for (int v = 0; v < 4; v++) {
				System.arraycopy(faceN[f], 0, n, (f * 4 + v) * 3, 3);
				t[(f * 4 + v) * 2] = (short) (v & 1);
				t[(f * 4 + v) * 2 + 1] = (short) (1 - (v >> 1));
			}
		}
		VertexArray pos = new VertexArray(24, 3, 2);
		pos.set(0, 24, p);
		VertexArray nrm = new VertexArray(24, 3, 1);
		nrm.set(0, 24, n);
		VertexArray tex = new VertexArray(24, 2, 2);
		tex.set(0, 24, t);
		VertexBuffer vb = new VertexBuffer();
		vb.setPositions(pos, 1f, null);
		vb.setNormals(nrm);
		vb.setTexCoords(0, tex, 1f, null);
		TriangleStripArray strips = new TriangleStripArray(0, new int[] {4, 4, 4, 4, 4, 4});

		byte[] checker = new byte[8 * 8 * 3];
		for (int i = 0; i < 64; i++) {
			byte c = (byte) ((((i & 7) ^ (i >> 3)) & 1) != 0 ? 0xFF : 0x60);
			checker[i * 3] = c;
			checker[i * 3 + 1] = c;
			checker[i * 3 + 2] = (byte) 0xFF;
		}
		Texture2D texture = new Texture2D(new Image2D(Image2D.RGB, 8, 8, checker));
		texture.setFiltering(Texture2D.FILTER_NEAREST, Texture2D.FILTER_NEAREST);
		texture.setBlending(Texture2D.FUNC_MODULATE);

		Material m = new Material();
		m.setColor(Material.DIFFUSE, 0xFFE0E0E0);
		m.setColor(Material.AMBIENT, 0xFFE0E0E0);
		Appearance a = new Appearance();
		a.setMaterial(m);
		a.setTexture(0, texture);
		return new Mesh(vb, strips, a);
	}
}
