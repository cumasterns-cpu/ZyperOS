/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for the GCF's HttpConnection, only so Nokia's M3G
 * Loader compiles; the probe opens no connection.
 */
package javax.microedition.io;

import java.io.IOException;

public interface HttpConnection extends InputConnection {
	String getHeaderField(String name) throws IOException;
}
