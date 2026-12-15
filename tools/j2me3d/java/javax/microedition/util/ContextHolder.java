/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The probe's stand-in for J2ME Loader's ContextHolder, of which Nokia's M3G
 * Loader uses one call: a resource of the game's jar, here of the class path.
 */
package javax.microedition.util;

import java.io.InputStream;

public class ContextHolder {
	public static InputStream getResourceAsStream(Class<?> resClass, String resName) {
		String n = resName.startsWith("/") ? resName.substring(1) : resName;
		return ContextHolder.class.getClassLoader().getResourceAsStream(n);
	}
}
