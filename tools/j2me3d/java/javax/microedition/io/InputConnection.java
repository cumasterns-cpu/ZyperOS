/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for the GCF's InputConnection, only so Nokia's M3G
 * Loader compiles; the probe opens no connection. In a port, J2ME Loader's
 * own javax.microedition.io. Apache-2.0, as the probe's other Java.
 */
package javax.microedition.io;

import java.io.IOException;
import java.io.InputStream;

public interface InputConnection {
	InputStream openInputStream() throws IOException;

	void close() throws IOException;
}
