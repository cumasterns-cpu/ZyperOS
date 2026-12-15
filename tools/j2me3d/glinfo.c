/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * M3GProbe.glInfo(): the EGL and GL strings of the context M3G draws with,
 * asked while M3G has it current (between bindTarget and releaseTarget), so
 * the probe's output says which driver and which OpenGL ES drew the frame.
 * Apache-2.0, as the probe's Java, since it loads into the same JVM.
 */
#include <jni.h>
#include <stdio.h>
#include <EGL/egl.h>
#include <GLES/gl.h>

static const char *str(const char *s)
{
	return s ? s : "?";
}

JNIEXPORT jstring JNICALL Java_M3GProbe_glInfo(JNIEnv *env, jclass cls)
{
	char buf[1024];
	EGLDisplay dpy = eglGetCurrentDisplay();

	(void) cls;
	if (eglGetCurrentContext() == EGL_NO_CONTEXT) {
		return (*env)->NewStringUTF(env, "no current context");
	}
	snprintf(buf, sizeof buf, "EGL %s (%s), APIs %s; GL %s, %s, %s",
	         str(eglQueryString(dpy, EGL_VERSION)), str(eglQueryString(dpy, EGL_VENDOR)),
	         str(eglQueryString(dpy, EGL_CLIENT_APIS)),
	         str((const char *) glGetString(GL_VERSION)),
	         str((const char *) glGetString(GL_VENDOR)),
	         str((const char *) glGetString(GL_RENDERER)));
	return (*env)->NewStringUTF(env, buf);
}
