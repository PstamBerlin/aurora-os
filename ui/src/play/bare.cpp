// Two screens of memory and nothing else (EGL without a display): how a game is tested on a PC.
#include "picture.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>

namespace play {

class Bare : public Screens
{
public:
	Bare(int W, int H) { w = W; h = H; }
	~Bare() override { close(); }
	bool open(std::string& err) override
	{
		auto getDisplay = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
		display = getDisplay ? getDisplay(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr) : EGL_NO_DISPLAY;
		if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) { err = "no EGL without a display"; return false; }
		eglBindAPI(EGL_OPENGL_ES_API);
		const EGLint want[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_NONE };
		const EGLint version[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE };
		EGLConfig config;
		EGLint n = 0;
		if (!eglChooseConfig(display, want, &config, 1, &n) || !n) { err = "no EGL configuration"; return false; }
		context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
		if (context == EGL_NO_CONTEXT || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) { err = "no OpenGL ES 3.1"; return false; }
		glGenFramebuffers(2, frame); glGenTextures(2, texture);
		for (int i = 0; i < 2; i++)
		{
			glBindTexture(GL_TEXTURE_2D, texture[i]);
			glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
			glBindFramebuffer(GL_FRAMEBUFFER, frame[i]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture[i], 0);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, 0); glBindTexture(GL_TEXTURE_2D, 0);
		return true;
	}
	void to(int i) override { glBindFramebuffer(GL_FRAMEBUFFER, frame[i]); }
	void flip() override { glFlush(); }
	bool read(int i, aurora::Canvas& out) override
	{
		std::vector<uint32_t> px((size_t)w * h);
		GLint was = 0;
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &was);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, frame[i]);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
		glBindFramebuffer(GL_READ_FRAMEBUFFER, was);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const uint32_t p = px[(size_t)(h - 1 - y) * w + x];
				out.px[(size_t)y * w + x] = 0xff000000u | (p & 255) << 16 | (p & 0xff00) | (p >> 16 & 255);
			}
		return true;
	}
	void close() override
	{
		if (display == EGL_NO_DISPLAY) return;
		eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
		eglTerminate(display);
		context = EGL_NO_CONTEXT; display = EGL_NO_DISPLAY;
	}
private:
	EGLDisplay display = EGL_NO_DISPLAY;
	EGLContext context = EGL_NO_CONTEXT;
	unsigned frame[2] = { 0, 0 }, texture[2] = { 0, 0 };
};

Screens* bareScreens(int w, int h) { return new Bare(w, h); }

}
