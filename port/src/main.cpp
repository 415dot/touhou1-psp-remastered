// Title screen, then the stages.
#include <cstdio>
#include <memory>
#include <utility>

#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>

#include "assets.hpp"
#include "audio.hpp"
#include "button_gate.hpp"
#include "data_file.hpp"
#include "frame_pacer.hpp"
#include "gu_text.hpp"
#include "hud.hpp"
#include "input.hpp"
#include "layout.hpp"
#include "paint.hpp"
#include "save.hpp"
#include "stage_view.hpp"
#include "title.hpp"
#ifdef SCRIPTED_INPUT
#include "../tests/bot.hpp"
#endif

PSP_MODULE_INFO("TH01_PSP", PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// Leave 4 MB outside the heap for thread stacks and file buffers. Newer SDKs
// only honour the threshold; older ones only honour the negative size.
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

namespace {

constexpr int BUILD = 1;
constexpr int BUFFER_W = 512;
constexpr unsigned int WHITE = 0xFFFFFFFF;
constexpr unsigned int RED = 0xFF4040FF;

constexpr const char *SAVE_FILE = "TH01.SAV";

constexpr int SCENES = 1; // of 5 stages each, more are not finished yet

enum class Scene { TITLE, STAGE, DATA_ERROR };

// Things that stop the stage and wait for the player.
struct Menu {
	bool paused = false;
	int game_over_frames = 0;
	int selection = 0;
};

// Measures how many pictures appear each second, and the work for one.
struct Meter {
	static constexpr int REFRESHES = 60;

	int refreshes = 0;
	int pictures = 0;
	float work_ms = 0; // the longest so far
	float shown_fps = 0;
	float shown_ms = 0;
	int bad_seconds = 0;

	// Returns true after three seconds in a row with missing pictures.
	bool picture(int refreshes_passed, float ms) {
		refreshes += refreshes_passed;
		pictures++;
		work_ms = ((ms > work_ms) ? ms : work_ms);
		if (refreshes < REFRESHES) {
			return false;
		}
		shown_fps = ((pictures * 59.94f) / refreshes);
		shown_ms = work_ms;
		bad_seconds = ((pictures < (refreshes - 4)) ? (bad_seconds + 1) : 0);
		refreshes = pictures = 0;
		work_ms = 0;
		return (bad_seconds >= 3);
	}
};

volatile bool running = true;
unsigned int __attribute__((aligned(16))) display_list[65536];

int on_exit(int, int, void *) {
	running = false;
	return 0;
}

int callback_thread(SceSize, void *) {
	sceKernelRegisterExitCallback(
		sceKernelCreateCallback("exit", on_exit, nullptr)
	);
	sceKernelSleepThreadCB();
	return 0;
}

void graphics_init() {
	const int frame_bytes = (BUFFER_W * layout::SCREEN_H * 4);
	sceGuInit();
	sceGuStart(GU_DIRECT, display_list);
	sceGuDrawBuffer(GU_PSM_8888, nullptr, BUFFER_W);
	sceGuDispBuffer(
		layout::SCREEN_W, layout::SCREEN_H,
		reinterpret_cast<void *>(frame_bytes), BUFFER_W
	);
	sceGuOffset(2048 - (layout::SCREEN_W / 2), 2048 - (layout::SCREEN_H / 2));
	sceGuViewport(2048, 2048, layout::SCREEN_W, layout::SCREEN_H);
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
	sceGuEnable(GU_SCISSOR_TEST);
	sceGuDisable(GU_DEPTH_TEST);
	sceGuDisable(GU_TEXTURE_2D);
	sceGuFinish();
	sceGuSync(0, 0);
	sceDisplayWaitVblankStart();
	sceGuDisplay(GU_TRUE);
}

// Everything that can be heard.
struct Sounds {
	const clip::Clip *title = nullptr;
	const clip::Clip *stage = nullptr;
	const clip::Clip *boss = nullptr;
	static constexpr int EFFECTS = 18; // numbered from 1
	const clip::Clip *effects[EFFECTS] = {};

	bool load() {
		title = data_file::clip("song.title");
		bool complete = (title != nullptr);
		for (int i = 1; i < EFFECTS; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "effect%d", i);
			effects[i] = data_file::clip(name);
			complete = (complete && effects[i]);
		}
		return complete;
	}

	// Only one can be heard at a time, so the most important one is.
	void play(uint32_t started) const {
		static constexpr Sound ORDER[] = {
			SOUND_HARRY_UP, SOUND_MISS, SOUND_BOSS_HIT, SOUND_ITEM, SOUND_BOMB_SIGNS,
			SOUND_BOMB, SOUND_CARD, SOUND_SLIDE, SOUND_PELLET_SHOT, SOUND_SHOT
		};
		for (const Sound sound : ORDER) {
			if (started & (1u << sound)) {
				audio::mixer.effect(effects[sound]);
				return;
			}
		}
	}

	// Without its songs, a scene is played in silence.
	void load_scene(int number) {
		stage = boss = nullptr;
		audio::mixer.song(nullptr);
		// Without sound output, nobody ever takes the request.
		for (int i = 0; (i < 10) && !audio::mixer.song_changed(); i++) {
			sceDisplayWaitVblankStart();
		}
		if (data_file::load_songs(number)) {
			char name[24];
			std::snprintf(name, sizeof(name), "song%d.stage", number);
			stage = data_file::clip(name);
			std::snprintf(name, sizeof(name), "song%d.boss", number);
			boss = data_file::clip(name);
		}
	}
};

save::Score score_of(const World &world) {
	save::Score score = {};
	const bool finished = (world.phase == Phase::FINISHED);
	score.score = world.progress.score;
	score.continues = world.progress.continues;
	score.cleared = finished;
	// Already counts the next stage after the scene.
	score.stage = (world.progress.stage - finished);
	ScePspDateTime now;
	if (sceRtcGetCurrentClockLocalTime(&now) >= 0) {
		score.year = now.year;
		score.month = now.month;
		score.day = now.day;
	}
	return score;
}

#ifdef SCRIPTED_INPUT
// Test builds: 1 plays the stages by itself, faster, and never loses its last life.
// 2 shows the menus and runs into the orb with its last life.
constexpr int STEPS_PER_FRAME = ((SCRIPTED_INPUT == 2) ? 1 : 3);
constexpr bool SPEED_ALWAYS_SHOWN = true;
uint8_t stage_keys(World &world, uint32_t buttons) {
	static unsigned int frames = 0;
	frames++;
	if (SCRIPTED_INPUT == 2) {
		world.progress.lives = ((frames > 300) ? 0 : world.progress.lives);
		if ((frames > 300) && (world.phase == Phase::PLAYING)) {
			return ((world.orb.left < world.player.left) ? KEY_LEFT : KEY_RIGHT);
		}
		return input_keys(buttons);
	}
	if (world.phase == Phase::BONUS) {
		return (((frames % 512) > 500) ? KEY_SHOT : 0); // leaves time for a picture
	}
	if (world.phase != Phase::PLAYING) {
		return ((frames & 32) ? KEY_SHOT : 0);
	}
	world.progress.lives = ((world.progress.lives < 3) ? 3 : world.progress.lives);
	return (bot(world) | (((frames % 2500) == 2000) ? KEY_BOMB : 0));
}
#else
constexpr int STEPS_PER_FRAME = 1;
constexpr bool SPEED_ALWAYS_SHOWN = false;
uint8_t stage_keys(World &, uint32_t buttons) {
	return input_keys(buttons);
}
#endif

void data_error_draw(data_file::Status status) {
	gu_text::print(13, 14, RED, (status == data_file::Status::MISSING)
		? "TH01.DAT is missing."
		: "TH01.DAT is damaged or from another version."
	);
	gu_text::print(13, 16, WHITE, "Run the converter again and copy the");
	gu_text::print(13, 17, WHITE, "new file next to EBOOT.PBP.");
}

}

int main() {
	const int thread = sceKernelCreateThread(
		"callbacks", callback_thread, 0x11, 0xFA0, 0, nullptr
	);
	if (thread >= 0) {
		sceKernelStartThread(thread, 0, nullptr);
	}
	scePowerSetClockFrequency(333, 333, 166);
	sceCtrlSetSamplingCycle(0);
	sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
	gu_text::init();
	assets::init();
	graphics_init();

	data_file::Status status = data_file::load("TH01.DAT");
	const auto *picture = data_file::picture("title");
	const auto *game_over_picture = data_file::picture("gameover");
	const SceneData *scenes[SCENES] = {};
	Sounds sounds;
	StageView view;
	Scene scene = Scene::TITLE;
	bool complete = (picture && game_over_picture && sounds.load() && view.init());
	for (int i = 0; i < SCENES; i++) {
		scenes[i] = data_file::scene(i);
		complete = (complete && scenes[i]);
	}
	if (!complete) {
		scene = Scene::DATA_ERROR;
		if (status == data_file::Status::OK) {
			status = data_file::Status::DAMAGED;
		}
	}

	save::Data saved;
	save::load(saved, SAVE_FILE);
	bool unsaved = false;
	const save::Settings &settings = saved.settings;
	const auto apply_volume = [&] {
		audio::mixer.volumes(settings.music_volume, settings.sound_volume);
	};
	const auto write_save = [&] {
		if (unsaved) {
			save::store(saved, SAVE_FILE);
			unsaved = false;
		}
	};

	apply_volume();
	audio::init();
	if (scene == Scene::TITLE) {
		audio::mixer.song(sounds.title);
	}

	Title title(saved);
	std::unique_ptr<World> world;
	const auto art = std::make_unique<StageArt>();
	Menu menu;
	float passed = 1; // of the time until the game's next frame
	bool too_slow = false;
	unsigned int loops = 0;
	uint32_t buttons_before = 0;
	ButtonGate gate;
	FramePacer pacer;
	Meter meter;
	unsigned int refresh_before = sceDisplayGetVcount();
	const float ticks_per_second = sceRtcGetTickResolution();

	// What was heard last, and the stage that Resume knows about.
	bool boss_song = false;
	int stage_shown = 0;

	// Starts a scene of five stages.
	const auto enter_scene = [&](const Progress &progress) {
		const int number = (progress.stage / STAGES_PER_SCENE);
		// The original seeds its random numbers from a running counter, too.
		world = std::make_unique<World>(*scenes[number], progress, loops);
		menu = {};
		audio::mixer.pause(false);
		// The screen is black at this point of the original, too.
		sceGuStart(GU_DIRECT, display_list);
		sceGuClearColor(0xFF000000);
		sceGuClear(GU_COLOR_BUFFER_BIT);
		paint::outlined(
			FONT_SMALL, (layout::SCREEN_W - 16), 248, paint::DIM, "Loading...",
			paint::Align::RIGHT
		);
		sceGuFinish();
		sceGuSync(0, 0);
		sceDisplayWaitVblankStart();
		sceGuSwapBuffers();
		sounds.load_scene(number);
		refresh_before = sceDisplayGetVcount();
		boss_song = world->is_boss_stage();
		stage_shown = progress.stage;
		view.set_scene(number, boss_song);
		art->start(*world);
		scene = Scene::STAGE;
		audio::mixer.effect(nullptr);
		audio::mixer.song(boss_song ? sounds.boss : sounds.stage);
	};
	const auto start_run = [&] {
		Progress progress;
		progress.rank = Rank(settings.rank);
		enter_scene(progress);
	};
	// Every run counts, also one that goes on after a game over.
	const auto keep_score = [&] {
		const int place = save::add(
			saved, int(world->progress.rank), score_of(*world)
		);
		unsaved |= (place >= 0);
		return place;
	};
	const auto forget_resume = [&] {
		unsaved |= (saved.settings.resumable != 0);
		saved.settings.resumable = 0;
	};
	const auto leave_stage = [&] {
		write_save();
		scene = Scene::TITLE;
		audio::mixer.pause(false);
		audio::mixer.effect(nullptr);
		audio::mixer.song(sounds.title);
	};
	const auto game_frame = [&](uint32_t buttons) {
		for (int i = 0; i < STEPS_PER_FRAME; i++) {
			const Phase before = world->phase;
			world->step(stage_keys(*world, buttons));
			art->update(*world);
			sounds.play(world->sounds);
			if ((world->phase == Phase::DEFEATED) && (before != Phase::DEFEATED)) {
				audio::mixer.song(nullptr);
			}
			if (world->phase == Phase::FINISHED) {
				return;
			}
			if (world->progress.stage != stage_shown) {
				stage_shown = world->progress.stage;
				if (world->is_boss_stage() && !boss_song) {
					boss_song = true;
					view.set_scene((stage_shown / STAGES_PER_SCENE), true);
					audio::mixer.song(sounds.boss);
				}
				saved.resume = world->progress;
				saved.settings.resumable = 1;
				unsaved = true;
				write_save();
				refresh_before = sceDisplayGetVcount();
			}
		}
	};

	while (running) {
		u64 work_start, now;
		sceRtcGetCurrentTick(&work_start);

		// If pictures take too long, the game itself still keeps its speed.
		const unsigned int refresh = sceDisplayGetVcount();
		int refreshes = (refresh - refresh_before);
		refresh_before = refresh;
		refreshes = ((refreshes < 1) ? 1 : ((refreshes > 3) ? 3 : refreshes));
		int frames_due = 0;
		for (int i = 0; i < refreshes; i++) {
			frames_due += pacer.advance_on_vblank();
		}

		loops++;
		const uint32_t buttons = input_read();
		const uint32_t pressed = (buttons & ~buttons_before);
		buttons_before = buttons;
		const uint32_t game_buttons = gate.pass(buttons);
		// Closing a menu must not fire a shot or a bomb. Moving may go on.
		const auto back_to_game = [&] {
			gate.block(buttons & (PSP_CTRL_CIRCLE | PSP_CTRL_CROSS));
		};
		const bool confirmed = (pressed & (PSP_CTRL_START | PSP_CTRL_CIRCLE));
		const int moved = (
			((pressed & PSP_CTRL_DOWN) != 0) - ((pressed & PSP_CTRL_UP) != 0)
		);
		const auto choose = [&](int count) {
			menu.selection = ((menu.selection + moved + count) % count);
		};

		if (scene == Scene::TITLE) {
			switch (title.update(pressed)) {
			case Title::Action::NONE:
				break;
			case Title::Action::CHANGED:
				unsaved = true;
				apply_volume();
				audio::mixer.effect(sounds.effects[SOUND_ITEM]);
				break;
			case Title::Action::MOVED:
				write_save();
				audio::mixer.effect(sounds.effects[SOUND_ITEM]);
				break;
			case Title::Action::STARTED:
				unsaved = true;
				write_save();
				start_run();
				break;
			case Title::Action::RESUMED: {
				// Used up, until the next stage begins.
				const Progress progress = saved.resume;
				forget_resume();
				write_save();
				enter_scene(progress);
				break;
			}
			case Title::Action::QUIT:
				running = false;
				break;
			}
		} else if (scene == Scene::STAGE) {
			if (menu.paused) {
				choose(hud::PAUSE_ITEMS);
				if (
					(pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) ||
					(confirmed && !menu.selection)
				) {
					menu.paused = false;
					back_to_game();
					audio::mixer.pause(false);
				} else if (confirmed && (menu.selection == 1)) {
					keep_score();
					saved.settings.rank = int(world->progress.rank);
					start_run();
				} else if (confirmed) {
					keep_score();
					title.open();
					leave_stage();
				}
			} else if (world->phase == Phase::GAME_OVER) {
				constexpr int FRAMES_BEFORE_PROMPT = 60;
				if (menu.game_over_frames < FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames++;
				} else if (menu.game_over_frames == FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames += (pressed != 0);
				} else if (confirmed && menu.selection) {
					forget_resume();
					title.open_scores(world->progress.rank, keep_score());
					leave_stage();
				} else if (confirmed) {
					keep_score();
					menu = {};
					world->continue_game();
					art->start(*world);
					// Quitting now must not take the continue back.
					saved.resume = world->progress;
					saved.settings.resumable = 1;
					unsaved = true;
					write_save();
					back_to_game();
				} else {
					choose(2);
				}
			} else if (world->phase == Phase::FINISHED) {
				if (confirmed) {
					forget_resume();
					title.open_scores(world->progress.rank, keep_score());
					leave_stage();
				}
			} else if (
				(pressed & PSP_CTRL_START) && (world->phase != Phase::BONUS)
			) {
				menu = {};
				menu.paused = true;
				audio::mixer.pause(true);
			} else {
				art->effects.reduced = (
					(settings.effects == save::EffectLevel::REDUCED) ||
					((settings.effects == save::EffectLevel::AUTOMATIC) && too_slow)
				);
				for (int i = 0; (i < frames_due) && (world->phase != Phase::FINISHED); i++) {
					game_frame(game_buttons);
				}
				passed = pacer.passed();
			}
		}

		sceGuStart(GU_DIRECT, display_list);
		if (scene == Scene::STAGE) {
			const float shake = (
				(settings.shake && !menu.paused) ? (art->shake * layout::SCALE) : 0
			);
			const uint8_t angle = (art->frame * 90);
			view.draw(
				art->draw, passed, ((shake * cos256(angle)) / 256),
				((shake * sin256(angle)) / 256)
			);
			hud::draw_bar(*world);
			const int32_t score = world->progress.score;
			if (menu.paused) {
				const int32_t best = saved.scores[int(world->progress.rank)][0].score;
				hud::draw_pause(*world, ((score > best) ? score : best), menu.selection);
			} else if (world->phase == Phase::GAME_OVER) {
				hud::draw_game_over(
					*game_over_picture, menu.game_over_frames,
					(menu.game_over_frames > 60), menu.selection
				);
			} else if (world->phase == Phase::FINISHED) {
				hud::draw_finished(*world, score);
			} else {
				hud::draw_messages(*world, *art);
			}
			if (settings.speed_shown || SPEED_ALWAYS_SHOWN) {
				hud::draw_speed(meter.shown_fps, meter.shown_ms);
			}
		} else {
			sceGuClearColor(0xFF000000);
			sceGuClear(GU_COLOR_BUFFER_BIT);
			if (scene == Scene::TITLE) {
				title.draw(*picture);
				paint::number(
					FONT_SMALL, (layout::SCREEN_W - 6), 259, 0x80FFFFFF, BUILD
				);
			} else {
				data_error_draw(status);
			}
		}
		sceGuFinish();
		sceGuSync(0, 0);

		sceRtcGetCurrentTick(&now);
		const float work_ms = ((now - work_start) * 1000.0f / ticks_per_second);
		too_slow |= meter.picture(refreshes, work_ms);

		sceDisplayWaitVblankStart();
		sceGuSwapBuffers();
	}

	sceGuTerm();
	sceKernelExitGame();
	return 0;
}
