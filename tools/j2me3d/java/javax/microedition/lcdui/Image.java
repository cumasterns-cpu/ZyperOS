/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for a J2ME Image: what Nokia's M3G classes ask of one
 * (Image2D reads its pixels, the M3G Loader makes one from a PNG in a .m3g
 * file). In a port this is the LCDUI's own Image. Apache-2.0, as Graphics.
 */
package javax.microedition.lcdui;

import java.awt.image.BufferedImage;
import java.io.IOException;
import java.io.InputStream;

public class Image {
	private final int[] pixels;
	private final int width, height;
	private final boolean mutable;

	private Image(int[] pixels, int width, int height, boolean mutable) {
		this.pixels = pixels;
		this.width = width;
		this.height = height;
		this.mutable = mutable;
	}

	public static Image createImage(int width, int height) {
		int[] p = new int[width * height];
		java.util.Arrays.fill(p, 0xFFFFFFFF);
		return new Image(p, width, height, true);
	}

	public static Image createImage(InputStream stream) throws IOException {
		BufferedImage b = javax.imageio.ImageIO.read(stream);
		if (b == null) throw new IOException("not an image");
		int w = b.getWidth(), h = b.getHeight();
		int[] p = new int[w * h];
		b.getRGB(0, 0, w, h, p, 0, w);
		return new Image(p, w, h, false);
	}

	public Graphics getGraphics() {
		if (!mutable) throw new IllegalStateException();
		return new Graphics(pixels, width, height);
	}

	public int getWidth() { return width; }
	public int getHeight() { return height; }
	public boolean isMutable() { return mutable; }

	public void getRGB(int[] rgbData, int offset, int scanlength, int x, int y, int width, int height) {
		for (int j = 0; j < height; j++)
			System.arraycopy(pixels, (y + j) * this.width + x, rgbData, offset + j * scanlength, width);
	}
}
