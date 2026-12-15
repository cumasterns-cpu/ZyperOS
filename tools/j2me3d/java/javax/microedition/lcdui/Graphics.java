/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for a J2ME canvas's Graphics: an int[] of 0xAARRGGBB
 * pixels with a clip and a translation, and only what Nokia's M3G classes and
 * the probe ask of it. In a port this is the LCDUI's own Graphics, drawn with
 * Java2D. Apache-2.0, not the GPL, because it runs in one JVM with the M3G
 * classes, which are EPL-1.0.
 */
package javax.microedition.lcdui;

public class Graphics {
	private final int[] pixels;
	private final int width, height;
	private int clipX, clipY, clipW, clipH;
	private int tx, ty;
	private int color = 0xFF000000;

	public Graphics(int[] pixels, int width, int height) {
		this.pixels = pixels;
		this.width = width;
		this.height = height;
		setClip(0, 0, width, height);
	}

	public int[] getPixels() { return pixels; }
	public int getPixelsWidth() { return width; }
	public int getPixelsHeight() { return height; }

	public int getClipX() { return clipX - tx; }
	public int getClipY() { return clipY - ty; }
	public int getClipWidth() { return clipW; }
	public int getClipHeight() { return clipH; }
	public int getTranslateX() { return tx; }
	public int getTranslateY() { return ty; }

	public void translate(int x, int y) { tx += x; ty += y; }

	public void setClip(int x, int y, int w, int h) {
		int x0 = Math.max(0, x + tx), y0 = Math.max(0, y + ty);
		int x1 = Math.min(width, x + tx + w), y1 = Math.min(height, y + ty + h);
		clipX = x0;
		clipY = y0;
		clipW = Math.max(0, x1 - x0);
		clipH = Math.max(0, y1 - y0);
	}

	public void setColor(int rgb) { color = 0xFF000000 | rgb; }

	public void fillRect(int x, int y, int w, int h) {
		int x0 = Math.max(clipX, x + tx), y0 = Math.max(clipY, y + ty);
		int x1 = Math.min(clipX + clipW, x + tx + w), y1 = Math.min(clipY + clipH, y + ty + h);
		for (int j = y0; j < y1; j++)
			for (int i = x0; i < x1; i++)
				pixels[j * width + i] = color;
	}
}
