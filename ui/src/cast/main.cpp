// Aurora OS's "Show on TV" (on trial): the top screen as a web page on the home network. The console has no video
// output, so a TV (or a computer) opens http://<the console>:8585 in its browser; the page fetches one picture after
// another. Picture only, no sound. A picture is taken only when a browser asks, so it costs nothing unwatched.
// Anyone on the same network can open it while it is on, which is why it is off after every start of the console.
//   aurora-cast [port]        CAST_TEST builds make a moving test picture instead of reading the screen (any PC)
#include <arpa/inet.h>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <vector>
#include <jpeglib.h>
#ifndef CAST_TEST
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <dirent.h>
#include <drm_fourcc.h>
#include <fcntl.h>
#include <gbm.h>
#include <sys/mman.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#endif

static const int W = 640, H = 480;	// what is sent, whatever the panel's size

#ifdef CAST_TEST

static bool capture(std::vector<uint8_t>& rgb)
{
	static int step = 0;
	step += 8;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
		{
			uint8_t* p = &rgb[(y * W + x) * 3];
			p[0] = x * 255 / W; p[1] = y * 255 / H; p[2] = ((x + step) / 40) & 1 ? 220 : 40;
		}
	return true;
}

#else

static int card = -1;
static std::string panel = "DSI-2";

// the card with the top panel on it. Never as its master: that is the menu's or the game's
static bool openCard()
{
	DIR* d = opendir("/dev/dri");
	if (!d) return false;
	while (dirent* e = readdir(d))
	{
		if (strncmp(e->d_name, "card", 4)) continue;
		const int f = open((std::string("/dev/dri/") + e->d_name).c_str(), O_RDWR | O_CLOEXEC);
		if (f < 0) continue;
		drmDropMaster(f);
		drmModeRes* res = drmModeGetResources(f);
		if (res) { drmModeFreeResources(res); card = f; drmSetClientCap(f, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1); break; }
		close(f);
	}
	closedir(d);
	return card >= 0;
}

static uint32_t topCrtc()
{
	drmModeRes* res = drmModeGetResources(card);
	if (!res) return 0;
	uint32_t crtc = 0;
	for (int i = 0; i < res->count_connectors && !crtc; i++)
	{
		drmModeConnector* c = drmModeGetConnectorCurrent(card, res->connectors[i]);
		if (!c) continue;
		const char* kind = drmModeGetConnectorTypeName(c->connector_type);
		if (kind && std::string(kind) + "-" + std::to_string(c->connector_type_id) == panel && c->encoder_id)
			if (drmModeEncoder* enc = drmModeGetEncoder(card, c->encoder_id)) { crtc = enc->crtc_id; drmModeFreeEncoder(enc); }
		drmModeFreeConnector(c);
	}
	drmModeFreeResources(res);
	return crtc;
}

// the largest picture on the top panel's planes
static uint32_t shownFb()
{
	const uint32_t crtc = topCrtc();
	drmModePlaneRes* planes = crtc ? drmModeGetPlaneResources(card) : nullptr;
	if (!planes) return 0;
	uint32_t best = 0;
	uint64_t size = 0;
	for (uint32_t i = 0; i < planes->count_planes; i++)
	{
		drmModePlane* p = drmModeGetPlane(card, planes->planes[i]);
		if (!p) continue;
		if (p->crtc_id == crtc && p->fb_id)
			if (drmModeFB2* fb = drmModeGetFB2(card, p->fb_id))
			{
				if ((uint64_t)fb->width * fb->height > size) { size = (uint64_t)fb->width * fb->height; best = p->fb_id; }
				for (int k = 0; k < 4; k++)
					if (fb->handles[k] && (k == 0 || fb->handles[k] != fb->handles[0]))
					{
						drm_gem_close gone = { fb->handles[k], 0 };
						drmIoctl(card, DRM_IOCTL_GEM_CLOSE, &gone);
					}
				drmModeFreeFB2(fb);
			}
		drmModeFreePlane(p);
	}
	drmModeFreePlaneResources(planes);
	return best;
}

// a plain picture in rows (the menu's): read as it lies in memory
static bool readPlain(int fd, const drmModeFB2* fb, std::vector<uint8_t>& rgb)
{
	const bool wide = fb->pixel_format == DRM_FORMAT_XRGB8888 || fb->pixel_format == DRM_FORMAT_ARGB8888;
	const bool swapped = fb->pixel_format == DRM_FORMAT_XBGR8888 || fb->pixel_format == DRM_FORMAT_ABGR8888;
	if (!wide && !swapped && fb->pixel_format != DRM_FORMAT_RGB565) return false;
	const size_t length = (size_t)fb->pitches[0] * fb->height + fb->offsets[0];
	void* map = mmap(nullptr, length, PROT_READ, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) return false;
	const uint8_t* at = (const uint8_t*)map + fb->offsets[0];
	for (int y = 0; y < H; y++)
	{
		const uint8_t* row = at + (size_t)(y * fb->height / H) * fb->pitches[0];
		for (int x = 0; x < W; x++)
		{
			const uint32_t sx = x * fb->width / W;
			uint8_t* out = &rgb[(y * W + x) * 3];
			if (wide || swapped)
			{
				const uint8_t* p = row + sx * 4;
				out[0] = p[wide ? 2 : 0]; out[1] = p[1]; out[2] = p[wide ? 0 : 2];
			}
			else
			{
				const uint16_t v = ((const uint16_t*)row)[sx];
				out[0] = (v >> 11) << 3; out[1] = ((v >> 5) & 63) << 2; out[2] = (v & 31) << 3;
			}
		}
	}
	munmap(map, length);
	return true;
}

// a tiled or compressed picture (a game's): the graphics chip reads it and scales it down
static bool readWithGpu(int fd, const drmModeFB2* fb, std::vector<uint8_t>& rgb)
{
	static EGLDisplay display = EGL_NO_DISPLAY;
	static GLuint from = 0, to = 0, small = 0;
	static PFNEGLCREATEIMAGEKHRPROC createImage;
	static PFNEGLDESTROYIMAGEKHRPROC destroyImage;
	static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC targetTexture;
	if (display == EGL_NO_DISPLAY)
	{
		const int node = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
		gbm_device* gbm = node >= 0 ? gbm_create_device(node) : nullptr;
		auto platform = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
		EGLDisplay d = gbm && platform ? platform(EGL_PLATFORM_GBM_KHR, gbm, nullptr) : EGL_NO_DISPLAY;
		if (d == EGL_NO_DISPLAY || !eglInitialize(d, nullptr, nullptr)) return false;
		eglBindAPI(EGL_OPENGL_ES_API);
		const EGLint es[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
		EGLContext context = eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, es);
		if (context == EGL_NO_CONTEXT || !eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) return false;
		createImage = (PFNEGLCREATEIMAGEKHRPROC)eglGetProcAddress("eglCreateImageKHR");
		destroyImage = (PFNEGLDESTROYIMAGEKHRPROC)eglGetProcAddress("eglDestroyImageKHR");
		targetTexture = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
		if (!createImage || !destroyImage || !targetTexture) return false;
		glGenFramebuffers(1, &from);
		glGenFramebuffers(1, &to);
		glGenRenderbuffers(1, &small);
		glBindRenderbuffer(GL_RENDERBUFFER, small);
		glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
		glBindFramebuffer(GL_FRAMEBUFFER, to);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, small);
		display = d;
	}
	std::vector<EGLint> a = { EGL_WIDTH, (EGLint)fb->width, EGL_HEIGHT, (EGLint)fb->height,
		EGL_LINUX_DRM_FOURCC_EXT, (EGLint)fb->pixel_format, EGL_DMA_BUF_PLANE0_FD_EXT, fd,
		EGL_DMA_BUF_PLANE0_OFFSET_EXT, (EGLint)fb->offsets[0], EGL_DMA_BUF_PLANE0_PITCH_EXT, (EGLint)fb->pitches[0] };
	if (fb->flags & DRM_MODE_FB_MODIFIERS)
		a.insert(a.end(), { EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, (EGLint)(fb->modifier & 0xffffffff),
			EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, (EGLint)(fb->modifier >> 32) });
	a.push_back(EGL_NONE);
	EGLImageKHR image = createImage(display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, a.data());
	if (image == EGL_NO_IMAGE_KHR) return false;
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	targetTexture(GL_TEXTURE_2D, image);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
	glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	const bool readable = glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (readable)
	{
		static std::vector<uint8_t> rgba(W * H * 4);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
		glBlitFramebuffer(0, 0, fb->width, fb->height, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_LINEAR);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, to);
		glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		for (size_t i = 0; i < (size_t)W * H; i++) memcpy(&rgb[i * 3], &rgba[i * 4], 3);
	}
	glDeleteTextures(1, &tex);
	destroyImage(display, image);
	return readable;
}

static bool capture(std::vector<uint8_t>& rgb)
{
	if (card < 0 && !openCard()) return false;
	const uint32_t id = shownFb();
	drmModeFB2* fb = id ? drmModeGetFB2(card, id) : nullptr;
	if (!fb) return false;
	bool ok = false;
	int fd = -1;
	if (fb->handles[0] && drmPrimeHandleToFD(card, fb->handles[0], DRM_CLOEXEC, &fd) == 0)
	{
		const bool plain = !(fb->flags & DRM_MODE_FB_MODIFIERS) || fb->modifier == DRM_FORMAT_MOD_LINEAR;
		ok = (plain && readPlain(fd, fb, rgb)) || readWithGpu(fd, fb, rgb);
		close(fd);
	}
	for (int k = 0; k < 4; k++)
		if (fb->handles[k] && (k == 0 || fb->handles[k] != fb->handles[0]))
		{
			drm_gem_close gone = { fb->handles[k], 0 };
			drmIoctl(card, DRM_IOCTL_GEM_CLOSE, &gone);
		}
	drmModeFreeFB2(fb);
	return ok;
}

#endif

static std::string jpeg(const std::vector<uint8_t>& rgb)
{
	jpeg_compress_struct c;
	jpeg_error_mgr error;
	c.err = jpeg_std_error(&error);
	jpeg_create_compress(&c);
	unsigned char* out = nullptr;
	unsigned long size = 0;
	jpeg_mem_dest(&c, &out, &size);
	c.image_width = W;
	c.image_height = H;
	c.input_components = 3;
	c.in_color_space = JCS_RGB;
	jpeg_set_defaults(&c);
	jpeg_set_quality(&c, 70, TRUE);
	c.dct_method = JDCT_IFAST;
	jpeg_start_compress(&c, TRUE);
	while (c.next_scanline < c.image_height)
	{
		JSAMPROW row = const_cast<uint8_t*>(&rgb[(size_t)c.next_scanline * W * 3]);
		jpeg_write_scanlines(&c, &row, 1);
	}
	jpeg_finish_compress(&c);
	std::string result((const char*)out, size);
	jpeg_destroy_compress(&c);
	free(out);
	return result;
}

static const char PAGE[] =
	"<!doctype html><meta charset=utf-8><title>Aurora OS on TV</title>"
	"<style>html,body{margin:0;height:100%;background:#000;color:#ccc;font:20px sans-serif}"
	"img{width:100%;height:100%;object-fit:contain}p{position:fixed;left:16px;bottom:8px}</style>"
	"<img id=i alt=''><p id=t>Waiting for the console...</p>"
	"<script>var i=document.getElementById('i'),t=document.getElementById('t'),n=0;"
	"function next(){i.src='/frame.jpg?'+(n++)}"
	"i.onload=function(){t.style.display='none';setTimeout(next,30)};"
	"i.onerror=function(){t.style.display='';setTimeout(next,1000)};next()</script>";

static void sendAll(int fd, const std::string& data)
{
	size_t done = 0;
	while (done < data.size())
	{
		const ssize_t n = send(fd, data.data() + done, data.size() - done, 0);
		if (n <= 0) return;
		done += n;
	}
}

static std::string reply(const char* status, const char* type, const std::string& body)
{
	return std::string("HTTP/1.1 ") + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) +
		"\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
}

int main(int argc, char** argv)
{
	const int port = argc > 1 ? atoi(argv[1]) : 8585;
	signal(SIGPIPE, SIG_IGN);
#ifndef CAST_TEST
	if (const char* top = getenv("BANANA_TOP")) if (*top) panel = top;
#endif
	const int server = socket(AF_INET, SOCK_STREAM, 0);
	const int yes = 1;
	setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_ANY);
	address.sin_port = htons(port);
	if (server < 0 || bind(server, (sockaddr*)&address, sizeof address) != 0 || listen(server, 4) != 0)
	{ perror("aurora-cast"); return 1; }
	std::vector<uint8_t> rgb(W * H * 3);
	for (;;)
	{
		const int fd = accept(server, nullptr, nullptr);
		if (fd < 0) continue;
		const timeval patience = { 2, 0 };
		setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof patience);
		setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &patience, sizeof patience);
		char request[2048];
		const ssize_t n = recv(fd, request, sizeof request - 1, 0);
		request[n > 0 ? n : 0] = 0;
		if (!strncmp(request, "GET /frame.jpg", 14))
			sendAll(fd, capture(rgb) ? reply("200 OK", "image/jpeg", jpeg(rgb)) : reply("503 Service Unavailable", "text/plain", "no picture"));
		else if (!strncmp(request, "GET / ", 6)) sendAll(fd, reply("200 OK", "text/html", PAGE));
		else sendAll(fd, reply("404 Not Found", "text/plain", "not here"));
		close(fd);
	}
}
