#include "picture.h"
#include <GLES3/gl31.h>
#include <algorithm>
#include <cstdio>
#include <vector>

namespace play {

// The core remembers what it last told OpenGL and doesn't tell it again, so everything changed here is put back.
struct AsItWas
{
	GLint program, vao, active, texture, sampler, buffer, draw, read, view[4], unpack, pack, unpackRow, packRow, align;
	GLboolean on[6], mask[4];
	const GLenum what[6] = { GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_DITHER };
	AsItWas()
	{
		glGetIntegerv(GL_CURRENT_PROGRAM, &program); glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
		glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture); glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
		glGetIntegerv(GL_RENDERBUFFER_BINDING, &buffer);
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw); glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
		glGetIntegerv(GL_VIEWPORT, view);
		glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack); glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
		glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpackRow); glGetIntegerv(GL_PACK_ROW_LENGTH, &packRow);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
		glGetBooleanv(GL_COLOR_WRITEMASK, mask);
		for (int i = 0; i < 6; i++) { on[i] = glIsEnabled(what[i]); glDisable(what[i]); }
		glColorMask(1, 1, 1, 1);
		glBindSampler(0, 0);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0); glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_PACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	}
	~AsItWas()
	{
		glUseProgram(program); glBindVertexArray(vao);
		glBindTexture(GL_TEXTURE_2D, texture); glBindSampler(0, sampler);
		glActiveTexture(active);
		glBindRenderbuffer(GL_RENDERBUFFER, buffer);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw); glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
		glViewport(view[0], view[1], view[2], view[3]);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpack); glBindBuffer(GL_PIXEL_PACK_BUFFER, pack);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, unpackRow); glPixelStorei(GL_PACK_ROW_LENGTH, packRow);
		glPixelStorei(GL_UNPACK_ALIGNMENT, align);
		glColorMask(mask[0], mask[1], mask[2], mask[3]);
		for (int i = 0; i < 6; i++) if (on[i]) glEnable(what[i]);
	}
};

static const char* const CORNERS = R"(#version 300 es
uniform vec4 from, to;
out vec2 at;
void main()
{
	vec2 c = vec2(gl_VertexID & 1, gl_VertexID >> 1);
	at = from.xy + c * from.zw;
	gl_Position = vec4(to.xy + c * to.zw, 0.0, 1.0);
})";
// Each of the game's pixels keeps sharp edges at any size: only the panel's pixels that lie across an edge are mixed
static const char* const PIXELS = R"(#version 300 es
precision highp float;
uniform sampler2D picture;
uniform vec4 size;	// the picture's, and how many panel pixels one of its pixels covers
uniform vec4 edges;	// the first and last place in it that is this screen's (the other one is right beside it)
in vec2 at;
out vec4 color;
void main()
{
	vec2 p = at * size.xy, whole = floor(p) + 0.5;
	vec2 near = clamp((p - whole) * size.zw, -0.5, 0.5);
	color = vec4(texture(picture, clamp((whole + near) / size.xy, edges.xy, edges.zw)).rgb, 1.0);
})";

static unsigned compiled(unsigned kind, const char* text, std::string& err)
{
	const unsigned s = glCreateShader(kind);
	glShaderSource(s, 1, &text, nullptr);
	glCompileShader(s);
	int ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (ok) return s;
	char log[500] = "";
	glGetShaderInfoLog(s, sizeof log, nullptr, log);
	err = log;
	glDeleteShader(s);
	return 0;
}

bool Picture::open(std::string& err)
{
	const unsigned v = compiled(GL_VERTEX_SHADER, CORNERS, err), f = v ? compiled(GL_FRAGMENT_SHADER, PIXELS, err) : 0;
	if (!f) return false;
	program = glCreateProgram();
	glAttachShader(program, v); glAttachShader(program, f);
	glLinkProgram(program);
	glDeleteShader(v); glDeleteShader(f);
	int ok = 0;
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok) { err = "the picture's shader doesn't link"; return false; }
	uFrom = glGetUniformLocation(program, "from"); uTo = glGetUniformLocation(program, "to"); uSize = glGetUniformLocation(program, "size"); uEdges = glGetUniformLocation(program, "edges");
	glGenVertexArrays(1, &corners);	// (no arrays in it: the four corners come from their numbers)
	return true;
}

void Picture::close()
{
	if (frame) glDeleteFramebuffers(1, &frame);
	if (depth) glDeleteRenderbuffers(1, &depth);
	if (texture) glDeleteTextures(1, &texture);
	if (page[0]) glDeleteTextures(2, page);
	if (corners) glDeleteVertexArrays(1, &corners);
	if (program) glDeleteProgram(program);
	frame = depth = texture = page[0] = page[1] = corners = program = 0;
	W = H = pageW = pageH = 0;
}

static void plainTexture()
{
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void Picture::size(int w, int h)
{
	if (w == W && h == H) return;
	AsItWas state;
	if (!frame) { glGenFramebuffers(1, &frame); glGenRenderbuffers(1, &depth); }
	if (texture) glDeleteTextures(1, &texture);
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
	plainTexture();
	glBindRenderbuffer(GL_RENDERBUFFER, depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
	glBindFramebuffer(GL_FRAMEBUFFER, frame);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "aurora-play: no frame buffer of %d x %d\n", w, h);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	W = w; H = h;
}

// (OpenGL counts from the bottom: a page's first row is its top one, the core's picture has its bottom one first)
void Picture::draw(unsigned tex, const Spot& a, const Spot& b, int w, int h, bool upsideDown, int tw, int th)
{
	glUseProgram(program);
	glBindVertexArray(corners);
	glBindTexture(GL_TEXTURE_2D, tex);
	if (upsideDown) glUniform4f(uFrom, a.x, a.y + a.h, a.w, -a.h);
	else glUniform4f(uFrom, a.x, 1 - a.y - a.h, a.w, a.h);
	glUniform4f(uTo, b.x / w * 2 - 1, 1 - (b.y + b.h) / h * 2, b.w / w * 2, b.h / h * 2);
	glUniform4f(uSize, (float)tw, (float)th, std::max(1.f, b.w / (a.w * tw)), std::max(1.f, b.h / (a.h * th)));
	const float half = .5f / tw, tall = .5f / th, y = upsideDown ? a.y : 1 - a.y - a.h;
	glUniform4f(uEdges, a.x + half, y + tall, a.x + a.w - half, y + a.h - tall);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void Picture::game(Screens& s, bool fill)
{
	if (!texture) return;
	AsItWas state;
	for (int i = 0; i < 2; i++)
	{
		s.to(i);
		glViewport(0, 0, s.w, s.h);
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		Spot a;
		const Spot b = onto(i, s.w, s.h, fill, a);
		draw(texture, a, b, s.w, s.h, false, W, H);
	}
	s.flip();
}

void Picture::pages(Screens& s, const aurora::Canvas* const pages[2])
{
	AsItWas state;
	if (!page[0] || pageW != pages[0]->w || pageH != pages[0]->h)
	{
		if (page[0]) glDeleteTextures(2, page);
		glGenTextures(2, page);
		pageW = pages[0]->w; pageH = pages[0]->h;
		for (unsigned t : page)
		{
			glBindTexture(GL_TEXTURE_2D, t);
			glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, pageW, pageH);
			plainTexture();
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_BLUE);	// (a canvas has blue first)
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
		}
	}
	for (int i = 0; i < 2; i++)
	{
		glBindTexture(GL_TEXTURE_2D, page[i]);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, pageW, pageH, GL_RGBA, GL_UNSIGNED_BYTE, pages[i]->px.data());
		s.to(i);
		glViewport(0, 0, s.w, s.h);
		draw(page[i], { 0, 0, 1, 1 }, { 0, 0, (float)s.w, (float)s.h }, s.w, s.h, true, pageW, pageH);
	}
	s.flip();
}

void Picture::grab(int screen, aurora::Canvas& out)
{
	if (!frame) return;
	AsItWas state;
	const Spot a = from(screen);
	const int x = (int)(a.x * W), w = (int)(a.w * W), h = (int)(a.h * H), y = H - (int)(a.y * H) - h;
	std::vector<uint32_t> px((size_t)w * h);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, frame);
	glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	for (int v = 0; v < out.h; v++)
		for (int u = 0; u < out.w; u++)
		{
			const uint32_t p = px[(size_t)(h - 1 - v * h / out.h) * w + u * w / out.w];
			out.px[(size_t)v * out.w + u] = 0xff000000u | (p & 255) << 16 | (p & 0xff00) | (p >> 16 & 255);
		}
}

}
