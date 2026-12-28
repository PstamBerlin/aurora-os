// A 3DS program for the tests of our own player: two balls in the light of the 3DS's own lighting, which turns each
// pixel's normal by a quaternion the corners bring. Every other corner brings the negative one, the same turn with the
// other sign, as games do; where an emulator doesn't sort that out, the balls get black patches. The right ball has a
// normal map as well (the same slant everywhere), so its light also depends on which way round the surface lies.
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include "light_shbin.h"

#define ROUND 24
#define HIGH 12
typedef struct { float at[3], turn[4]; } Corner;

static Corner corner(int i, int j, bool other)
{
	const float a = i * 2 * M_PI / ROUND, b = j * (M_PI / 2) / HIGH; // from the ball's middle (b = 0) out to its edge
	const float x = sinf(b) * cosf(a), y = sinf(b) * sinf(a), z = cosf(b);
	// the shortest turn from (0, 0, 1) to the normal, which is (x, y, z) itself
	const float w = sqrtf((1 + z) / 2), s = other ? -1 : 1;
	return (Corner) { { x, y, z }, { -y / (2 * w) * s, x / (2 * w) * s, 0, w * s } };
}

int main(void)
{
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C3D_RenderTarget* top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
	DVLB_s* file = DVLB_ParseFile((u32*)light_shbin, light_shbin_size);
	shaderProgram_s program;
	shaderProgramInit(&program);
	shaderProgramSetVsh(&program, &file->DVLE[0]);
	const int uProjection = shaderInstanceGetUniformLocation(program.vertexShader, "projection");

	Corner* c = linearAlloc(ROUND * HIGH * 6 * sizeof(Corner));
	int n = 0;
	for (int i = 0; i < ROUND; i++)
		for (int j = 0; j < HIGH; j++)
		{
			const int k[6][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
			for (int v = 0; v < 6; v++) c[n++] = corner(i + k[v][0], j + k[v][1], (i + k[v][0] + j + k[v][1]) & 1);
		}
	GSPGPU_FlushDataCache(c, n * sizeof(Corner));
	C3D_Tex slant;
	C3D_TexInit(&slant, 8, 8, GPU_RGBA8);
	u32* texel = slant.data;
	for (int i = 0; i < 64; i++) texel[i] = 0xD980E0FF; // red, green, blue: the normal (.7, 0, .76) as a colour
	C3D_TexFlush(&slant);

	C3D_LightEnv env[2];
	C3D_Light light[2];
	C3D_LightLut shine;
	LightLut_Phong(&shine, 20);
	const C3D_Material material = { { .1f, .1f, .1f }, { .7f, .45f, .25f }, { .5f, .5f, .5f }, { 0 }, { 0 } };
	C3D_FVec from = FVec4_New(-3.f, 3.f, 4.f, 1.f);
	for (int i = 0; i < 2; i++)
	{
		C3D_LightEnvInit(&env[i]);
		C3D_LightEnvMaterial(&env[i], &material);
		C3D_LightEnvLut(&env[i], GPU_LUT_D0, GPU_LUTINPUT_NH, false, &shine);
		C3D_LightInit(&light[i], &env[i]);
		C3D_LightColor(&light[i], 1, 1, 1);
		C3D_LightPosition(&light[i], &from);
	}
	C3D_LightEnvBumpMode(&env[1], GPU_BUMP_AS_BUMP);
	C3D_LightEnvBumpSel(&env[1], 0);
	C3D_LightEnvBumpNormalZ(&env[1], true);

	while (aptMainLoop())
	{
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C3D_RenderTargetClear(top, C3D_CLEAR_ALL, 0x18142CFF, 0);
		C3D_FrameDrawOn(top);
		C3D_BindProgram(&program);
		C3D_AttrInfo* attr = C3D_GetAttrInfo();
		AttrInfo_Init(attr);
		AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 3);
		AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 4);
		C3D_BufInfo* buf = C3D_GetBufInfo();
		BufInfo_Init(buf);
		BufInfo_Add(buf, c, sizeof(Corner), 2, 0x10);
		C3D_CullFace(GPU_CULL_NONE);
		C3D_TexBind(0, &slant);
		C3D_TexEnv* te = C3D_GetTexEnv(0);
		C3D_TexEnvInit(te);
		C3D_TexEnvSrc(te, C3D_Both, GPU_FRAGMENT_PRIMARY_COLOR, GPU_FRAGMENT_SECONDARY_COLOR, 0);
		C3D_TexEnvFunc(te, C3D_Both, GPU_ADD);
		for (int i = 0; i < 2; i++)
		{
			C3D_Mtx p;
			const float x = i ? -1.1f : 1.1f; // (the screen is 4 wide and 2.4 high: a pixel is a hundredth)
			Mtx_OrthoTilt(&p, x - 2, x + 2, -1.2f, 1.2f, -4.f, 4.f, true);
			C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProjection, &p);
			C3D_LightEnvBind(&env[i]);
			C3D_DrawArrays(GPU_TRIANGLES, 0, n);
		}
		C3D_FrameEnd(0);
	}
	C3D_Fini();
	gfxExit();
	return 0;
}
