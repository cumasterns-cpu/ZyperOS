/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for the GCF's Connector, only so Nokia's M3G Loader
 * compiles: the probe opens no connection, so any URL is refused.
 */
package javax.microedition.io;

import java.io.IOException;

public class Connector {
	public static Object open(String name) throws IOException {
		throw new IOException("the probe opens no connection: " + name);
	}
}
