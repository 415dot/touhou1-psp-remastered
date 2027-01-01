#include "world.hpp"

namespace {

constexpr int SCORE_PER_EXTEND = 400000;
constexpr int PELLET_SPEED_MIN = -15;
constexpr int PELLET_SPEED_MAX = 20;
constexpr int INVINCIBLE_AFTER_MISS = 150;

constexpr int TIMER_STEP = 2;
constexpr int TIMER_SHRINE[STAGES_PER_SCENE] = { 1000, 1000, 1000, 1000, 2000 };
constexpr int TIMER_MAKAI[15] = {
	1200, 1200, 1200, 1200, 3000,
	1400, 1400, 1400, 1400, 4000,
	1600, 1600, 1600,  600, 6000, // Quirk: Stage 19 starts at 600 in the original.
};
constexpr int TIMER_JIGOKU[15] = {
	1200, 1200, 1200, 1200, 2000,
	1400, 1400, 1400, 1400, 4000,
	1600, 1800, 1800, 1600, 8000,
};

constexpr int DEALT_CELS = 3; // edge, half and front
constexpr int MOVE_OUT_FRAMES = 10; // after a miss
constexpr int BONUS_FRAMES_MIN = 30;

int limit(int value, int max) {
	return ((value > max) ? max : value);
}

void update_highest(Progress &progress) {
	if (progress.score > progress.score_highest) {
		progress.score_highest = progress.score;
	}
}

}

World::World(const SceneData &scene, const Progress &progress, uint32_t seed)
	: scene(scene), random(seed), progress(progress)
{
	random.fill_ring();
	scene_start();
}

void World::scene_start() {
	flip_cycle = (random.next15() % 60);
	first_stage = true;
	stage_start();
}

int scene_of(const Progress &progress) {
	if (progress.stage < STAGES_PER_SCENE) {
		return 0;
	}
	const int n = (progress.stage / STAGES_PER_SCENE);
	return ((progress.route == Route::JIGOKU) ? (2 * n) : ((2 * n) - 1));
}

AfterScene after_scene(const Progress &progress) {
	if (progress.route == Route::NONE) {
		return AfterScene::ROUTE_CHOICE;
	}
	return ((progress.stage < (STAGES_PER_SCENE * Progress::SCENES_IN_RUN))
		? AfterScene::NEXT_SCENE
		: AfterScene::ENDING
	);
}

int World::scene_id() const {
	return scene_of(progress);
}

int World::stage_timer_start() const {
	if (progress.stage < STAGES_PER_SCENE) {
		return TIMER_SHRINE[progress.stage];
	}
	const int offset = (progress.stage - STAGES_PER_SCENE);
	const int index = ((offset < 0) ? 0 : ((offset > 14) ? 14 : offset));
	return ((progress.route == Route::JIGOKU) ? TIMER_JIGOKU[index] : TIMER_MAKAI[index]);
}

void World::stage_start() {
	cards_init();
	obstacles_init();
	shots_clear();
	pellets_clear();
	missiles_clear();
	lasers_clear();
	particles_clear();
	orb = {};
	boss = {};
	bonus = {};
	if (is_boss_stage()) {
		boss_start();
	}
	timer = stage_timer_start();
	ticks_since_harry_up = 0;
	combo = combo_max = 0;
	player.invincible = false;
	player.invincible_frames = 0;
	if (first_stage || is_boss_stage()) {
		// Otherwise she stays where she was, and items keep falling.
		player.left = Player::LEFT_START;
		progress.continue_bombs = progress.bombs;
		items_clear();
	}
	life_reset();
	phase = Phase::ENTERING;
	phase_frame = 0;
}

void World::life_reset() {
	player_reset();
	obstacles_reset();
	hit = false;
}

int World::dealing_frames() const {
	if (is_boss_stage()) {
		return boss.entrance_frames;
	}
	return (first_stage
		? 1
		: (card_count + (DEALT_CELS * Card::FRAMES_PER_CEL))
	);
}

void World::pellet_speed_raise(int delta) {
	progress.pellet_speed = limit((progress.pellet_speed + delta), PELLET_SPEED_MAX);
}

void World::pellet_speed_lower(int max, int delta) {
	int32_t &speed = progress.pellet_speed;
	speed = ((speed > max) ? max : (speed - delta));
	speed = ((speed < PELLET_SPEED_MIN) ? PELLET_SPEED_MIN : speed);
}

void World::extend_check() {
	update_highest(progress);
	if (progress.score < ((progress.extends + 1) * SCORE_PER_EXTEND)) {
		return;
	}
	progress.extends++;
	if (progress.lives < Progress::LIVES_MAX) {
		progress.lives++;
		play_sound(SOUND_ITEM);
		pellet_speed_raise(1);
	}
}

void World::timer_tick() {
	if (timer > 0) {
		timer -= TIMER_STEP;
		if (timer == 0) {
			pellet_speed_raise(2);
			play_sound(SOUND_HARRY_UP);
			phase = Phase::HARRY_UP;
			phase_frame = 0;
		}
		return;
	}
	// Time is over: it rains pellets, more and more of them.
	const int ticks = ++ticks_since_harry_up;
	const int interval = ((ticks < 200)
		? 5
		: ((ticks < 300) ? 4 : ((ticks < 400) ? 3 : ((ticks < 500) ? 2 : 1)))
	);
	if ((++harry_up_cycle % interval) == 0) {
		for (int i = 0; i <= int(progress.rank); i++) {
			pellets_add_group(
				(random.next15() % PLAYFIELD_W), PLAYFIELD_TOP,
				PelletGroup::RANDOM_WIDE_1, 48
			);
		}
	}
}

void World::play_frame(uint8_t keys) {
	progress.frame++;
	// The better she is doing, the sooner pellets get faster.
	const int cycle = (1800 - (progress.lives * 200) - (progress.bombs * 50));
	if ((progress.frame % cycle) == 0) {
		pellet_speed_raise(1);
	}
	keys_update(keys);
	if (player.invincible_frames > 1) {
		player.invincible_frames--;
		player.invincible = true;
	} else if (player.invincible_frames == 1) {
		player.invincible_frames = 0;
		player.invincible = false;
	}
	orb.left_before = orb.left;
	orb.top_before = orb.top;
	player_update();
	items_update();
	orb.force_frame++;
	// The original stops everything else while Sariel changes her form.
	const bool transforming = (
		is_boss_stage() && (scene_id() == 5) &&
		(sariel.phase == Sariel::PHASE_FORM1_DEFEATED)
	);
	if (((progress.frame & 3) == 0) && !transforming) {
		timer_tick();
	}
	if (is_boss_stage()) {
		boss_update();
	}
	lasers_update();
	orb_update();
	pellets_update();
	bool cleared = false;
	if (is_boss_stage()) {
		orb_hit_player();
		cleared = boss.defeated;
	} else {
		cards_hit();
		obstacles_update();
		orb_hit_player();
		cleared = cards_update();
	}
	extend_check();

	if (cleared) {
		phase_frame = 0;
		pellets_clear();
		missiles_clear();
		lasers_clear();
		shots_clear();
		if (is_boss_stage()) {
			play_sound(SOUND_MISS);
			phase = Phase::DEFEATED;
		} else {
			bonus_start();
		}
	} else if (hit) {
		phase = Phase::HIT;
		phase_frame = 0;
		play_sound(SOUND_MISS);
	}
}

void World::hit_update() {
	phase_frame++;
	// Modern change: a late bomb still saves her.
	if (bomb.requested && progress.bombs && (phase_frame <= LATE_BOMB_FRAMES)) {
		hit = false;
		player_stop();
		pellet_speed_raise(1);
		bomb_start();
		player.invincible = true;
		phase = Phase::PLAYING;
		return;
	}
	if (phase_frame < HIT_FRAMES) {
		return;
	}
	phase_frame = 0;
	shots_clear();
	if (progress.lives <= 0) {
		pellets_clear();
		missiles_clear();
		lasers_clear();
		items_clear();
		phase = Phase::GAME_OVER;
		return;
	}
	progress.lives--;
	pellets_decay();
	life_reset();
	phase = Phase::RESPAWNING;
}

// She leaves to the right and comes back to the middle.
void World::respawn_update() {
	constexpr int OUT_SPEED = (PLAYFIELD_W / 4 / MOVE_OUT_FRAMES);
	player.left_before = player.left;
	phase_frame++;
	if (phase_frame <= MOVE_OUT_FRAMES) {
		player_move(OUT_SPEED);
	} else {
		const int frames_left = (RESPAWN_FRAMES - phase_frame + 1);
		player_move((Player::LEFT_START - player.left) / frames_left);
	}
	if (phase_frame < RESPAWN_FRAMES) {
		return;
	}
	progress.bombs = limit((progress.bombs + 1), Progress::BOMBS_MAX);
	timer += (timer ? 200 : 1000);
	ticks_since_harry_up = 0;
	pellet_speed_lower(0, 2);
	player.invincible_frames = INVINCIBLE_AFTER_MISS;
	player.invincible = true;
	phase = Phase::PLAYING;
	phase_frame = 0;
}

void World::bonus_start() {
	constexpr int MAX = 6553;
	const bool boss_stage = is_boss_stage();
	const int number = (progress.stage + 1);
	const int resources = (boss_stage
		? ((progress.lives * 500) + (progress.bombs * 200))
		: ((progress.lives * 200) + (progress.bombs * 100))
	);
	bonus = {};
	bonus.time = (limit((timer * (boss_stage ? 5 : 3)), MAX) * 10);
	bonus.combo = (limit((combo_max * (boss_stage ? 200 : 100)), MAX) * 10);
	bonus.resources = (limit(resources, MAX) * 10);
	bonus.stage = (boss_stage ? (number * 10000) : ((number - 1) * 2000));
	bonus.total = (bonus.time + bonus.combo + bonus.resources + bonus.stage);
	progress.score += bonus.total;
	update_highest(progress);
	extend_check();
	phase = Phase::BONUS;
	phase_frame = 0;
}

void World::bonus_update(uint8_t keys) {
	bonus.frame++;
	const bool pressed = (keys & (KEY_SHOT | KEY_STRIKE));
	if (!pressed) {
		bonus.released = true;
	}
	if (!pressed || !bonus.released || (bonus.frame < BONUS_FRAMES_MIN)) {
		return;
	}
	const bool scene_done = is_boss_stage();
	if (scene_done) {
		const int slot = (progress.stage / STAGES_PER_SCENE);
		if ((slot >= 0) && (slot < Progress::SCENES_IN_RUN)) {
			progress.scene_continues[slot] = progress.continues;
		}
	}
	progress.stage++;
	progress.pellet_speed = ((progress.pellet_speed < 0) ? 0 : progress.pellet_speed);
	if (scene_done) {
		phase = Phase::FINISHED;
	} else {
		first_stage = false;
		stage_start();
	}
}

void World::step(uint8_t keys) {
	sounds = 0;
	switch (phase) {
	case Phase::ENTERING:
		keys_update(keys);
		if (++phase_frame >= dealing_frames()) {
			// Keys from before don't count.
			shot_pressed = strike_pressed = false;
			bomb.requested = false;
			phase = ((first_stage && !is_boss_stage()) ? Phase::WAITING : Phase::PLAYING);
			phase_frame = 0;
		} else if (is_boss_stage()) {
			boss_enter_step();
		}
		break;
	case Phase::WAITING:
		keys_update(keys & (KEY_LEFT | KEY_RIGHT | KEY_SHOT));
		if (shot_pressed) {
			shot_pressed = false;
			phase = Phase::PLAYING;
			phase_frame = 0;
		} else {
			player_update();
		}
		break;
	case Phase::PLAYING:
		play_frame(keys);
		break;
	case Phase::HARRY_UP:
		keys_update(keys);
		if (++phase_frame >= HARRY_UP_FRAMES) {
			phase = Phase::PLAYING;
			phase_frame = 0;
		}
		break;
	case Phase::HIT:
		keys_update(keys);
		hit_update();
		break;
	case Phase::RESPAWNING:
		respawn_update();
		break;
	case Phase::DEFEATED:
		boss_defeat_step();
		if (++phase_frame >= boss.defeat_frames) {
			if (is_final_boss()) {
				progress.score += 50000;
				extend_check();
				progress.scene_continues[Progress::SCENES_IN_RUN - 1] = progress.continues;
				progress.stage++;
				progress.pellet_speed = ((progress.pellet_speed < 0) ? 0 : progress.pellet_speed);
				phase = Phase::FINISHED;
			} else {
				bonus_start();
			}
		}
		break;
	case Phase::BONUS:
		bonus_update(keys);
		break;
	case Phase::GAME_OVER:
	case Phase::FINISHED:
		break;
	}
}

void World::continue_game() {
	update_highest(progress);
	progress.lives = Progress::LIVES_START;
	progress.bombs = progress.continue_bombs;
	progress.score = 0;
	progress.extends = 0;
	pellet_speed_lower(-2, 5);
	progress.point_value = 0;
	progress.continues++;
	scene_start();
}
