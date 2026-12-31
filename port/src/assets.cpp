#include "assets.hpp"

#include <pspgu.h>
#include <pspkernel.h>

#define EMBED(name, file) \
	asm( \
		".section .rodata\n.balign 64\n.global asset_" name "\n" \
		"asset_" name ":\n.incbin \"" file "\"\n.balign 64\n.previous\n" \
	)

EMBED("effects", ASSETS_DIR "/effects.bin");
EMBED("fonts", ASSETS_DIR "/fonts.bin");
EMBED("icons", ASSETS_DIR "/icons.bin");
EMBED("bar", ASSETS_DIR "/bar.bin");

namespace {

unsigned int __attribute__((aligned(64))) levels_256[256];
unsigned int __attribute__((aligned(64))) levels_16[16];

}

void assets::init() {
	for (unsigned int i = 0; i < 256; i++) {
		levels_256[i] = ((i << 24) | 0xFFFFFF);
	}
	for (unsigned int i = 0; i < 16; i++) {
		levels_16[i] = (((i * 17) << 24) | 0xFFFFFF);
	}
	sceKernelDcacheWritebackAll();
}

void assets::use_effects() {
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((256 / 8), levels_256);
	sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
	sceGuTexImage(0, 512, 512, 512, EFFECTS);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
}

void assets::use_fonts() {
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), levels_16);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexImage(0, 512, 512, 512, FONTS);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
}
