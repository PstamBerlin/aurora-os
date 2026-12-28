// A 3DS program for the tests of our own player (ui/src/play): it shows what reaches a game. Upper screen: a square per
// button, green while it is held (B Y Select Start Up Down Left Right A X L R ZL ZR), the two sticks, and a bar that
// grows by a pixel with every picture (a save loaded puts it back). Lower screen: a grid, and a dot under the finger.
// It also writes a file to its SD card and reads it at the next start: one more square, blue once it was there.
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>

int main(void)
{
	static const u32 keys[14] = { KEY_B, KEY_Y, KEY_SELECT, KEY_START, KEY_DUP, KEY_DDOWN, KEY_DLEFT, KEY_DRIGHT, KEY_A, KEY_X, KEY_L, KEY_R, KEY_ZL, KEY_ZR };
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();
	C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget* low = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	const u32 paper = C2D_Color32(24, 20, 44, 255), off = C2D_Color32(70, 62, 110, 255), on = C2D_Color32(60, 220, 110, 255);
	const u32 dot = C2D_Color32(255, 190, 60, 255), blue = C2D_Color32(80, 150, 255, 255), line = C2D_Color32(52, 45, 86, 255);
	bool before = false;
	FILE* f = fopen("sdmc:/aurora-test.txt", "r");
	if (f) { before = fgetc(f) == 'A'; fclose(f); }
	f = fopen("sdmc:/aurora-test.txt", "w");
	if (f) { fputc('A', f); fclose(f); }
	unsigned pictures = 0;
	irrstInit();
	while (aptMainLoop())
	{
		hidScanInput();
		irrstScanInput();
		const u32 held = hidKeysHeld() | irrstKeysHeld();
		circlePosition a, b;
		touchPosition t;
		hidCircleRead(&a);
		hidCstickRead(&b);
		hidTouchRead(&t);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(top, paper);
		C2D_SceneBegin(top);
		for (int i = 0; i < 14; i++) C2D_DrawRectSolid(20 + i % 7 * 52, 20 + i / 7 * 52, 0, 44, 44, held & keys[i] ? on : off);
		C2D_DrawCircleSolid(100, 170, 0, 40, off);
		C2D_DrawCircleSolid(300, 170, 0, 40, off);
		C2D_DrawCircleSolid(100 + a.dx * 30 / 155.f, 170 - a.dy * 30 / 155.f, 0, 12, dot);
		C2D_DrawCircleSolid(300 + b.dx * 30 / 155.f, 170 - b.dy * 30 / 155.f, 0, 12, dot);
		C2D_DrawRectSolid(180, 150, 0, 40, 40, before ? blue : off);
		C2D_DrawRectSolid(0, 226, 0, pictures++ % 400, 14, dot);
		C2D_TargetClear(low, paper);
		C2D_SceneBegin(low);
		for (int x = 0; x < 320; x += 40) C2D_DrawRectSolid(x, 0, 0, 2, 240, line);
		for (int y = 0; y < 240; y += 40) C2D_DrawRectSolid(0, y, 0, 320, 2, line);
		if (held & KEY_TOUCH) C2D_DrawCircleSolid(t.px, t.py, 0, 14, dot);
		C3D_FrameEnd(0);
	}
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
