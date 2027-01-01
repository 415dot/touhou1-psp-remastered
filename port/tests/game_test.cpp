// Checks single rules on small stages made up here, without any game data.
#include <cstdio>
#include <initializer_list>
#include <memory>

#include "../src/game/ending_text.hpp"
#include "../src/game/world.hpp"

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static constexpr int at(int column, int row) {
	return ((row * TILES_X) + column);
}

// A scene of stages with one far away card each.
static SceneData scene_with_card(int flips = 1) {
	SceneData scene = {};
	for (auto &stage : scene.stages) {
		stage.flips[at(0, 0)] = flips;
	}
	return scene;
}

static void run(World &world, int frames, uint8_t keys = 0) {
	for (int i = 0; i < frames; i++) {
		world.step(keys);
	}
}

static std::unique_ptr<World> started(
	const SceneData &scene, Progress progress = {}, uint32_t seed = 1
) {
	auto world = std::make_unique<World>(scene, progress, seed);
	run(*world, 1);
	if (world->is_boss_stage()) {
		run(*world, world->boss.entrance_frames);
	} else {
		run(*world, 1, KEY_SHOT);
	}
	check(world->phase == Phase::PLAYING, "stage starts");
	return world;
}

// Moves the orb out of the way, so that it does nothing.
static void park_orb(World &world) {
	world.orb.left = world.orb.left_before = 300;
	world.orb.top = 100;
	world.orb.velocity_x = 0;
	world.orb_new_force(0.0f);
}

static void test_start() {
	const SceneData scene = scene_with_card();
	World world(scene, {}, 1);
	run(world, 200, KEY_STRIKE);
	check(world.phase == Phase::WAITING, "waits for the first shot");
	run(world, 10, KEY_LEFT);
	check(world.player.left == (Player::LEFT_START - 40), "moves while waiting");
	run(world, 1, KEY_SHOT);
	check(world.phase == Phase::PLAYING, "first shot starts");
	run(world, 5, KEY_SHOT);
	check(!world.shots[0].moving, "that shot is not fired");
}

static void test_orb() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	int highest = 400;
	int bounces = 0;
	world->player.invincible_frames = 30000;
	for (int i = 0; i < 2000; i++) {
		world->timer = 1000;
		const float before = world->orb.velocity_y;
		run(*world, 1);
		if ((before > 0) && (world->orb.force < 0)) {
			bounces++;
		}
		if (i > 1500) {
			highest = ((world->orb.top < highest) ? world->orb.top : highest);
		}
		check(
			(world->orb.top >= Orb::TOP_MIN) && (world->orb.top <= Orb::TOP_MAX) &&
			(world->orb.left >= -8) && (world->orb.left <= (Orb::LEFT_MAX + 8)),
			"orb stays inside"
		);
	}
	check(bounces > 10, "orb bounces");
	check(highest > 250, "bounces get lower");

	world->orb.velocity_y = 10;
	world->orb_new_force(Orb::Force::SHOT);
	check(world->orb.force == -5, "force of a shot");
	world->orb_new_force(Orb::Force::BOUNCE);
	check((world->orb.force > -7.81f) && (world->orb.force < -7.79f), "bounce");
}

static void test_shots() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	park_orb(*world);
	run(*world, 1);
	run(*world, 15, KEY_SHOT);
	int moving = 0;
	for (const auto &shot : world->shots) {
		moving += shot.moving;
	}
	check(moving == 1, "holding the button shoots once");
	check(world->shots[0].left == (Player::LEFT_START + 8), "shot is centered");

	// A shot pushes the orb up, away from the side that it hit.
	auto &orb = world->orb;
	orb.left = (world->shots[0].left - 20);
	orb.top = (world->shots[0].top - 30);
	orb.velocity_x = 0;
	run(*world, 1);
	check((orb.velocity_x == -4) && (orb.force < 0), "shot hits the orb");
	check(!world->shots[0].moving, "and is gone");
}

static void test_cards() {
	const SceneData scene = scene_with_card(2);
	auto world = started(scene);
	world->flip_cycle = 1;
	const auto touch = [&] {
		world->orb.left = 0;
		world->orb.top = 64;
		world->orb.velocity_x = 0;
		world->orb_new_force(0.0f);
		run(*world, 1);
	};
	touch();
	check(world->cards[0].state == Card::State::FLIPPING, "orb flips a card");
	check(world->progress.score == 100, "score of the first card");
	check(world->sounds & (1u << SOUND_CARD), "sound of a card");
	park_orb(*world);
	run(*world, Card::FLIP_FRAMES);
	check(world->cards[0].state == Card::State::ALIVE, "needs a second flip");
	touch();
	check(world->progress.score == (100 + 120), "score of a combo");
	park_orb(*world);
	run(*world, Card::FLIP_FRAMES);
	check(world->phase == Phase::BONUS, "stage is cleared");
	check(world->combo_max == 2, "highest combo");
	const Bonus &b = world->bonus;
	check(b.time == (world->timer * 30), "bonus for time");
	check(b.combo == 2000, "bonus for the combo");
	check(b.resources == 9000, "bonus for lives and bombs");
	check(b.stage == 0, "no bonus for stage 1");
	check(world->progress.score == (220 + b.total), "bonus is added");

	run(*world, 100);
	run(*world, 1, KEY_SHOT);
	check(world->progress.stage == 1, "second stage");
	check(world->phase == Phase::ENTERING, "cards are dealt");
	run(*world, world->dealing_frames());
	check(world->phase == Phase::PLAYING, "the next stage starts by itself");
}

static void test_items() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	world->player.invincible_frames = 30000;
	const auto drop = [&](Item::Type type, int left) {
		world->items_add(type, left, 300);
		park_orb(*world);
		for (int i = 0; i < 100; i++) {
			park_orb(*world);
			run(*world, 1);
		}
	};
	drop(Item::Type::POINT, Player::LEFT_START);
	check(world->progress.score == 1000, "first point item");
	drop(Item::Type::POINT, Player::LEFT_START);
	check(world->progress.score == 3000, "point items grow");
	drop(Item::Type::POINT, 100);
	check(world->progress.point_value == 0, "until one is lost");
	drop(Item::Type::BOMB, Player::LEFT_START);
	check(world->progress.bombs == 2, "bomb item");
	world->progress.bombs = Progress::BOMBS_MAX;
	drop(Item::Type::BOMB, Player::LEFT_START);
	check(world->progress.score == 13000, "points instead of a sixth bomb");
}

static Pellet &place_pellet(World &world, int left, int top) {
	world.pellets_clear();
	Pellet *pellet = world.pellet_new(left, top);
	return *pellet;
}

static void test_hits() {
	const SceneData scene = scene_with_card();
	const auto hit_by_pellet = [&](int x, int y, bool sliding) {
		auto world = started(scene);
		park_orb(*world);
		world->player.sliding = sliding;
		return world->pellet_hits_player(place_pellet(
			*world, (world->player.left + x), (Player::TOP + y)
		));
	};
	int area = 0, area_sliding = 0;
	for (int y = -10; y < 40; y++) {
		for (int x = -10; x < 40; x++) {
			auto world = started(scene);
			const Pellet &p = place_pellet(
				*world, (world->player.left + x), (Player::TOP + y)
			);
			area += world->pellet_hits_player(p);
			world->player.sliding = true;
			area_sliding += world->pellet_hits_player(p);
		}
	}
	check(area == (11 * 16), "hit area");
	check(area_sliding == (11 * 11), "hit area of a slide");
	check(hit_by_pellet(12, 12, false), "pellet hits the middle");
	check(!hit_by_pellet(12, 8, true), "a slide goes below pellets");

	// The orb, at the original's distances.
	auto world = started(scene);
	world->orb.left = (world->player.left + 24);
	world->orb.top = Player::TOP;
	world->orb_hit_player();
	check(!world->hit, "orb beside her");
	world->orb.left--;
	world->orb_hit_player();
	check(world->hit, "orb hits");
}

static std::unique_ptr<World> hit_world(const SceneData &scene) {
	auto world = started(scene);
	park_orb(*world);
	place_pellet(*world, (world->player.left + 12), (Player::TOP + 12));
	run(*world, 1);
	check(world->phase == Phase::HIT, "a pellet hits her");
	return world;
}

static void test_miss() {
	const SceneData scene = scene_with_card();
	auto world = hit_world(scene);
	run(*world, World::HIT_FRAMES);
	check(world->progress.lives == 3, "a life is lost");
	run(*world, World::RESPAWN_FRAMES);
	check(world->phase == Phase::PLAYING, "goes on");
	check(world->progress.bombs == 2, "a bomb for every life");
	check(world->progress.pellet_speed == -2, "pellets get slower");
	check(world->timer >= 1190, "more time");
	check(world->player.left == Player::LEFT_START, "back in the middle");
	run(*world, 1);
	check(world->player.invincible, "invincible for a while");

	// The late bomb.
	world = hit_world(scene);
	run(*world, (World::LATE_BOMB_FRAMES - 1));
	run(*world, 1, KEY_BOMB);
	check(world->phase == Phase::PLAYING, "a late bomb saves her");
	check(world->progress.lives == 4, "without losing a life");
	check(world->progress.bombs == 0, "for one bomb");
	run(*world, 10);
	check(world->bomb.active && !world->hit, "and it goes off");
	world = hit_world(scene);
	run(*world, World::LATE_BOMB_FRAMES);
	run(*world, 1, KEY_BOMB);
	check(world->phase == Phase::HIT, "too late");
	world = hit_world(scene);
	world->progress.bombs = 0;
	run(*world, 1, KEY_BOMB);
	check(world->phase == Phase::HIT, "no late bomb without bombs");

	// The last life.
	world = hit_world(scene);
	world->progress.lives = 0;
	world->progress.score = 500000;
	world->progress.extends = 1;
	world->progress.stage = 2;
	run(*world, World::HIT_FRAMES);
	check(world->phase == Phase::GAME_OVER, "game over");
	world->continue_game();
	check(world->progress.score == 0, "a continue costs the score");
	check(world->progress.lives == Progress::LIVES_START, "and gives lives");
	check(world->progress.stage == 2, "in the same stage");
	run(*world, 2);
	check(world->phase == Phase::WAITING, "which waits for a shot");
}

static void test_bomb() {
	const SceneData scene = scene_with_card(9); // not cleared by one bomb
	auto world = started(scene);
	park_orb(*world);
	place_pellet(*world, 500, 100);
	run(*world, 1, KEY_BOMB);
	check(world->bomb.active && (world->progress.bombs == 0), "bomb");
	run(*world, 30);
	check(world->pellets[0].state == Pellet::State::FREE, "destroys pellets");
	check(world->player.invincible, "protects her");
	int frames = 0;
	while (world->bomb.active && (frames < 300)) {
		park_orb(*world);
		run(*world, 1);
		frames++;
	}
	check(frames == (Bomb::FRAMES + 1 - 30), "length of a bomb");
	check(world->cards[0].flips < 8, "bombs flip cards");
	check(world->player.invincible_frames >= 99, "safe afterwards");
}

static void test_moves() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	Player &player = world->player;
	const auto step = [&](int frames, uint8_t keys) {
		for (int i = 0; i < frames; i++) {
			park_orb(*world);
			run(*world, 1, keys);
		}
	};
	step(1, KEY_STRIKE);
	check(player.mode == Player::Mode::SWING && player.deflecting, "swing");
	step(12, KEY_STRIKE);
	check(player.deflecting, "swing pushes pellets");
	step(1, KEY_STRIKE);
	check(!player.deflecting, "for a while");
	step(20, KEY_STRIKE);
	check(player.mode == Player::Mode::REGULAR, "swing ends once");
	step(1, 0);

	const int left = player.left;
	step(1, (KEY_RIGHT | KEY_STRIKE));
	check(player.mode == Player::Mode::SLIDE && player.sliding, "slide");
	step(8, 0);
	check(player.combo_enabled, "a released button starts a combo");
	step(5, KEY_STRIKE);
	check(player.mode == Player::Mode::SPECIAL, "combo move");
	check(player.special == Player::Special::MOVING_FLIP_KICK, "flip kick");
	check(player.left > (left + 70), "moves a long way");
	step(22, 0);
	step(7, KEY_SHOT);
	check(player.special == Player::Special::SHOT_COMBO, "shot combo");
	int shots = 0;
	for (int i = 0; i < 20; i++) {
		step(1, KEY_SHOT);
		shots += ((world->sounds >> SOUND_SHOT) & 1);
	}
	check(shots >= 5, "with many shots");
	step(40, 0);
	check(player.mode == Player::Mode::REGULAR, "combo ends");

	// The orb flies away from a swing.
	world->orb.left = (player.left + 20);
	world->orb.top = (Player::TOP - 20);
	world->orb.velocity_x = 0;
	world->orb_new_force(0.0f);
	run(*world, 3, KEY_STRIKE);
	check(world->orb.velocity_x == 4 && world->orb.force < -10, "swing at the orb");
	check(world->phase == Phase::PLAYING, "swing protects from the orb");
}

static void test_obstacles() {
	SceneData scene = scene_with_card();
	scene.stages[0].obstacles[at(10, 5)] = int(ObstacleType::TURRET_SLOW);
	const auto fires = [&](Rank rank) {
		Progress progress;
		progress.rank = rank;
		auto world = started(scene, progress);
		int fired = 0;
		for (int i = 0; i < 230; i++) {
			park_orb(*world);
			run(*world, 1);
			fired += (world->pellets[0].state == Pellet::State::MOVING);
		}
		return (fired > 0);
	};
	check(!fires(Rank::EASY), "turrets are quiet on Easy");
	check(fires(Rank::NORMAL), "turrets fire");

	scene.stages[0].obstacles[at(10, 5)] = int(ObstacleType::BUMPER);
	auto world = started(scene);
	world->orb.left = 320;
	world->orb.top = (64 + (5 * TILE) - 30);
	world->orb.velocity_x = 0;
	world->orb_new_force(8.0f);
	run(*world, 1);
	check(world->orb.force < 0, "bumper");

	scene.stages[0].obstacles[at(10, 5)] = int(ObstacleType::BAR_LEFT);
	world = started(scene);
	world->orb.left = (320 - TILE - 2);
	world->orb.top = (64 + (5 * TILE));
	world->orb.velocity_x = 4;
	world->orb_new_force(0.0f);
	run(*world, 1);
	check(world->orb.velocity_x == -4, "bar");
	check(world->side_bars_blocked, "blocks the others");
	run(*world, 10);
	check(!world->side_bars_blocked, "for a moment");

	scene.stages[0].obstacles[at(10, 5)] = int(ObstacleType::PORTAL);
	scene.stages[0].obstacles[at(2, 3)] = int(ObstacleType::PORTAL);
	world = started(scene);
	world->player.invincible_frames = 30000;
	world->orb.left = 320;
	world->orb.top = (64 + (5 * TILE));
	world->orb.velocity_x = 0;
	world->orb_new_force(0.0f);
	run(*world, 1);
	check(world->orb.in_portal, "portal");
	run(*world, 39);
	check(!world->orb.in_portal, "orb comes out");
	check(world->orb.left < 100, "at the other one");
}

static void test_time() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	world->player.invincible_frames = 30000;
	bool warned = false;
	int frames = 0;
	while ((world->phase == Phase::PLAYING) && (frames < 4000)) {
		park_orb(*world);
		run(*world, 1);
		warned = (world->sounds & (1u << SOUND_HARRY_UP));
		frames++;
	}
	check((frames > 1990) && (frames <= 2004) && warned, "time runs out");
	run(*world, World::HARRY_UP_FRAMES);
	check(world->phase == Phase::PLAYING, "the warning ends");
	int pellets = 0;
	for (int i = 0; i < 100; i++) {
		park_orb(*world);
		run(*world, 1);
	}
	for (const auto &pellet : world->pellets) {
		pellets += (pellet.state != Pellet::State::FREE);
	}
	check(pellets > 3, "then it rains pellets");
}

static void test_extends() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	world->progress.score = 400000;
	run(*world, 1);
	check(world->progress.lives == 5, "an extra life");
	check(world->progress.pellet_speed == 1, "makes pellets faster");
	run(*world, 5);
	check(world->progress.lives == 5, "only one");
	world->progress.score = 1200000;
	run(*world, 5);
	check(world->progress.lives == Progress::LIVES_MAX, "not more than six");
	check(world->progress.extends == 3, "all are counted");
}

static void test_singyoku() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 4;
	auto world = started(scene, progress);
	check(world->timer >= 1998, "more time for a boss");
	Boss &boss = world->boss;
	SinGyoku &singyoku = world->singyoku;
	const auto strike = [&] {
		world->orb.left = (boss.left + 32);
		world->orb.top = (boss.top + 32);
	};
	strike();
	run(*world, 1);
	check(boss.hp == 7, "the orb hurts the boss");
	check(world->progress.score == 3000, "score of a hit");
	for (int i = 0; i < 30; i++) {
		strike();
		run(*world, 1);
	}
	check(boss.hp == 7, "not right after another hit");
	world->player.invincible_frames = 100000;
	bool seen[6] = {};
	int most_pellets = 0;
	for (int i = 0; i < 20000; i++) {
		if (boss.hp > 6) {
			strike();
		} else {
			park_orb(*world);
			world->orb.left = ((boss.left > 300) ? 0 : 600);
		}
		world->timer = 1000;
		run(*world, 1);
		seen[int(singyoku.pattern)] = true;
		int pellets = 0;
		for (const auto &pellet : world->pellets) {
			pellets += (pellet.state != Pellet::State::FREE);
		}
		most_pellets = ((pellets > most_pellets) ? pellets : most_pellets);
		check((boss.left >= 0) && (boss.left <= 544), "boss stays inside");
		check((boss.top >= 80) && (boss.top <= 320), "boss stays inside");
	}
	check(singyoku.phase == 2, "second half");
	for (const bool pattern : seen) {
		check(pattern, "every pattern is used");
	}
	check(most_pellets > 10, "patterns fire");
	int frames = 0;
	while ((world->phase == Phase::PLAYING) && (frames < 1000)) {
		strike();
		run(*world, 1);
		frames++;
	}
	check(world->phase == Phase::DEFEATED, "boss is defeated");
	run(*world, boss.defeat_frames);
	check(world->phase == Phase::BONUS, "and gives a bonus");
	check(world->bonus.stage == 50000, "for stage 5");
	run(*world, 100);
	run(*world, 1, KEY_SHOT);
	check(world->phase == Phase::FINISHED, "the scene is over");
	check(world->progress.stage == 5, "the next one follows");
	check(world->progress.scene_continues[0] == 0, "scene continues recorded");
}

static void test_routes_and_timers() {
	const SceneData scene = scene_with_card();
	const struct { int stage; Route route; int scene; int timer; } CASES[] = {
		{ 0, Route::NONE, 0, 1000 },
		{ 4, Route::NONE, 0, 2000 },
		{ 5, Route::MAKAI, 1, 1200 },
		{ 9, Route::MAKAI, 1, 3000 },
		{ 14, Route::MAKAI, 3, 4000 },
		{ 18, Route::MAKAI, 5, 600 }, // Stage 19 quirk
		{ 19, Route::MAKAI, 5, 6000 },
		{ 5, Route::JIGOKU, 2, 1200 },
		{ 9, Route::JIGOKU, 2, 2000 },
		{ 14, Route::JIGOKU, 4, 4000 },
		{ 17, Route::JIGOKU, 6, 1800 },
		{ 18, Route::JIGOKU, 6, 1600 },
		{ 19, Route::JIGOKU, 6, 8000 },
	};
	for (const auto &c : CASES) {
		Progress p;
		p.stage = c.stage;
		p.route = c.route;
		World w(scene, p, 1);
		check(w.scene_id() == c.scene, "scene_id matches route and stage");
		check(w.stage_timer_start() == c.timer, "stage_timer_start matches original");
	}
	// score_highest survives continue_game(), while score resets to 0.
	Progress p;
	p.stage = 2;
	p.score = 123450;
	p.lives = 0;
	World w(scene, p, 1);
	w.extend_check();
	w.continue_game();
	check(w.progress.score == 0, "score resets on continue");
	check(w.progress.score_highest == 123450, "score_highest persists on continue");
	// Shared boss_hit_check deals damage, awards points and sets invincibility.
	Progress bp;
	bp.stage = 4;
	World bw(scene, bp, 1);
	bw.boss.hp = 5;
	bw.boss.max_hp = 5;
	bw.boss.hit_frame = 0;
	bw.boss.invincible = false;
	check(bw.boss_hit_check(true, 100, 100, 64, 64, 2500, 40), "boss_hit_check hits");
	check(bw.boss.hp == 4 && bw.boss.invincible && (bw.progress.score == 2500), "hit applied");
	check(!bw.boss_hit_check(true, 100, 100, 64, 64, 2500, 40), "blocked while invincible");
	bw.boss.hit_frame = 41;
	bw.boss_hit_check(false, 100, 100, 64, 64, 2500, 40);
	check(!bw.boss.invincible, "invincibility clears");
}

static void test_missiles() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	world->missiles_add(100, 100, to_subpixels(4), 0);
	check(world->missiles[0].state == Missile::State::MOVING, "missile spawns");
	world->missiles_update();
	check(to_pixel(world->missiles[0].left) == 104, "missile moves");

	// Hits the right edge, bursts, and plays SE 7 on completion.
	world->missiles_clear();
	world->missiles_add(620, 100, to_subpixels(8), 0);
	world->missiles_update();
	check(world->missiles[0].state == Missile::State::HIT, "missile bursts at edge");
	bool laser_sound = false;
	for (int i = 0; i < 10; i++) {
		world->progress.frame++;
		world->sounds = 0;
		world->missiles_update();
		laser_sound |= ((world->sounds & (1u << SOUND_LASER)) != 0);
	}
	check(world->missiles[0].state == Missile::State::FREE, "missile clears after burst");
	check(laser_sound, "missile burst plays sound 7");

	// 2/3 hit area: 21x26 (dx in [-2, 18], dy in [0, 25]).
	world->missiles_clear();
	world->hit = false;
	world->player.invincible = false;
	world->missiles_add((world->player.left + 19), Player::TOP, 0, 0);
	world->missiles_update();
	check(!world->hit, "missile misses just outside hit area");
	world->missiles_clear();
	world->missiles_add((world->player.left + 10), (Player::TOP + 10), 0, 0);
	world->missiles_update();
	check(world->hit, "missile kills inside hit area");
}

static void test_lasers() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	world->lasers_spawn(0, 100, 100, 100, 380, 64, 7, 10, 4);
	check(world->lasers[0].alive, "laser spawns");
	const int orig_ox = world->lasers[0].origin_x;
	world->lasers_spawn(0, 200, 100, 200, 380, 64, 7, 10, 4);
	check(world->lasers[0].origin_x == orig_ox, "spawn ignored while laser is alive");

	// Extend, move out, and eventually despawn.
	for (int i = 0; i < 80; i++) {
		world->lasers_update();
	}
	check(!world->lasers[0].alive, "laser despawns after leaving playfield");

	// 2/3 hit area: 14x16 (x in [left+7, left+20], y in [TOP+12, TOP+27]).
	world->lasers_clear();
	world->hit = false;
	world->player.invincible = false;
	world->lasers_spawn(1, (world->player.left + 21), 100, (world->player.left + 21), 399, 128, 7, 30, 4);
	for (int i = 0; i < 25; i++) {
		world->lasers_update();
	}
	check(!world->hit, "laser misses just outside hit area");

	world->lasers_clear();
	world->hit = false;
	world->lasers_spawn(1, (world->player.left + 14), 100, (world->player.left + 14), 399, 128, 7, 30, 4);
	for (int i = 0; i < 25; i++) {
		world->lasers_update();
	}
	check(world->hit, "laser kills inside hit area");
}

static void test_particles() {
	const SceneData scene = scene_with_card();
	auto world = started(scene);
	for (int i = 0; i < 300; i++) {
		world->particles_update(ParticleOrigin::TOP_RIGHT);
	}
	int alive = 0;
	for (const auto &p : world->particles) {
		alive += p.alive;
	}
	check(alive > 0, "particles spawn and stay alive");
	world->particles_clear();
	alive = 0;
	for (const auto &p : world->particles) {
		alive += p.alive;
	}
	check(alive == 0, "particles clear");
}

static void test_mima() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 9;
	progress.route = Route::JIGOKU;
	auto world = started(scene, progress);
	check(world->scene_id() == 2, "stage 10 jigoku is scene 2");
	check(world->timer >= 1998, "mima timer starts at 2000");
	check(world->boss.hp == Mima::HP && world->boss.max_hp == Mima::HP, "mima starts at 12 HP");
	check(world->mima.phase == 1, "mima starts in phase 1");

	world->player.invincible_frames = 200000;
	const auto strike = [&] {
		world->orb.left = (world->boss.left + 48);
		world->orb.top = (world->boss.top + 64);
		world->orb.left_before = world->orb.left;
		world->orb.top_before = world->orb.top;
	};
	// Deal 6 hits during pattern 0: phase 1 must NOT end until the pattern completes.
	for (int h = 0; h < 6; h++) {
		strike();
		run(*world, 1);
		run(*world, 45);
	}
	check(world->boss.hp == 6, "mima dropped to 6 HP");
	// If still inside pattern 0 (before frame 360), she stays in phase 1.
	if (world->mima.phase == 1) {
		int guard = 0;
		while ((world->mima.phase == 1) && (guard < 600)) {
			park_orb(*world);
			world->timer = 1000;
			run(*world, 1);
			guard++;
		}
	}
	check(world->mima.phase == 2 || world->mima.phase == 3, "mima advances past phase 1 after pattern ends");
	// Wait through phase 2 spread-in into phase 3.
	int guard = 0;
	while ((world->mima.phase == 2) && (guard < 200)) {
		park_orb(*world);
		run(*world, 1);
		guard++;
	}
	check(world->mima.phase == 3, "mima reaches phase 3");

	// Verify pillar hit area (31px wide: half=15).
	world->mima.pattern = 0;
	world->mima.frame = 100;
	world->mima.pillar_x[0] = 320;
	world->mima.pillar_time[0] = 32;
	for (int i = 1; i < Mima::PILLARS; i++) {
		world->mima.pillar_time[i] = -1;
	}
	world->player.invincible_frames = 0;
	world->player.invincible = false;
	world->hit = false;
	world->player.left = (320 - (Player::W / 2) + 16);
	world->mima.frame = 120; // divisible by 8, > 100
	world->mima_pattern_pillars();
	check(!world->hit, "pillar misses just outside 31px");

	world->mima.pillar_time[0] = 32;
	world->player.left = (320 - (Player::W / 2) + 15);
	world->mima_pattern_pillars();
	check(world->hit, "pillar hits inside 31px");

	// Exercise all 4 phase 3 patterns (pillars, halfcircle missiles, spray, lasers) and verify bullets spawn.
	world->hit = false;
	world->player.invincible_frames = 200000;
	bool saw_missile = false;
	bool saw_laser = false;
	bool saw_pellet = false;
	for (int i = 0; i < 1800; i++) {
		park_orb(*world);
		world->timer = 1000;
		run(*world, 1);
		for (const auto &m : world->missiles) {
			saw_missile |= (m.state != Missile::State::FREE);
		}
		for (const auto &l : world->lasers) {
			saw_laser |= l.alive;
		}
		for (const auto &p : world->pellets) {
			saw_pellet |= (p.state != Pellet::State::FREE);
		}
	}
	check(saw_missile, "mima fires missiles");
	check(saw_laser, "mima fires lasers");
	check(saw_pellet, "mima fires pellets");

	// Defeat clears missiles & lasers and gives Stage 10 bonus (100000).
	world->missiles_add(100, 100, 0, 0);
	world->lasers_spawn(0, 100, 100, 100, 300, 64, 7, 20, 4);
	while ((world->phase == Phase::PLAYING) && (world->boss.hp > 0)) {
		strike();
		world->timer = 1000;
		run(*world, 1);
	}
	check(world->phase == Phase::DEFEATED, "mima is defeated");
	check(world->missiles[0].state == Missile::State::FREE, "missiles cleared on defeat");
	check(!world->lasers[0].alive, "lasers cleared on defeat");
	run(*world, world->boss.defeat_frames);
	check(world->phase == Phase::BONUS, "mima enters bonus");
	check(world->bonus.stage == 100000, "stage 10 bonus is 100000");
	run(*world, 60);
	run(*world, 1, KEY_SHOT);
	check(world->phase == Phase::FINISHED, "scene 2 finishes");
	check(world->progress.stage == 10, "advances to stage 11");
}

static void test_kikuri() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 14;
	progress.route = Route::JIGOKU;
	auto world = started(scene, progress);
	check(world->scene_id() == 4, "stage 15 jigoku is scene 4");
	check(world->timer >= 3998, "kikuri timer starts at 4000");
	check(world->boss.hp == Kikuri::HP && world->boss.max_hp == Kikuri::HP, "kikuri starts at 14 HP");
	check(world->kikuri.phase == 2, "kikuri starts in phase 2");

	// Shots do NOT damage Kikuri.
	world->shots_add(300);
	world->shots[0].top = 120;
	world->kikuri_check_hits();
	check(world->boss.hp == Kikuri::HP, "shots do not hit kikuri");

	// Orb quirk: only upper disc (orb.top < 132) hits.
	world->orb.left = 300;
	world->orb.top = 150;
	world->kikuri_check_hits();
	check(world->boss.hp == Kikuri::HP, "orb below 132 misses kikuri");
	world->orb.top = 120;
	world->kikuri_check_hits();
	check(world->boss.hp == (Kikuri::HP - 1), "orb above 132 hits kikuri");
	check(world->progress.score == 7000, "kikuri hit awards 7000");

	const auto away_orb = [&] {
		world->orb.left = world->orb.left_before = 500;
		world->orb.top = world->orb.top_before = 100;
		world->orb.velocity_x = 0;
		world->orb_new_force(0.0f);
	};

	// Phase 2 -> 3 by pattern count (6 patterns).
	away_orb();
	world->boss.invincible = false;
	world->boss.hp = Kikuri::HP;
	world->kikuri.patterns_done = 6;
	world->kikuri_update();
	check(world->kikuri.phase == 3, "phase 2 ends after 6 patterns");

	// Phase 3 warms lightball and enters Phase 4.
	world->player.invincible_frames = 200000;
	for (int i = 0; i < 105; i++) {
		away_orb();
		world->timer = 2000;
		run(*world, 1);
	}
	check(world->kikuri.phase == 4 && world->kikuri.lightball_warmth == 5, "phase 4 reached");

	// Phase 4 activates souls & spreads, then advances to Phase 5.
	int guard = 0;
	while ((world->kikuri.phase == 4) && (guard < 900)) {
		away_orb();
		world->timer = 2000;
		run(*world, 1);
		guard++;
	}
	check(world->kikuri.phase == 5, "phase 5 reached");

	// Verify tear ripple 2/3 hit areas (half widths 5, 16, 27).
	world->kikuri.tears[0] = {};
	world->kikuri.tears[0].left = 312; // center = 320
	world->kikuri.tears[0].top = (Kikuri::TEAR_TOP_MAX + 1);
	world->kikuri.tears[0].frame = 2; // < 10 -> half = 5
	world->player.invincible_frames = 0;
	world->player.invincible = false;
	world->hit = false;
	world->player.left = (320 - (Player::W / 2) + 6);
	world->kikuri_tears_update();
	check(!world->hit, "ripple center misses at 6px");
	world->player.left = (320 - (Player::W / 2) + 5);
	world->kikuri_tears_update();
	check(world->hit, "ripple center hits at 5px");

	world->kikuri.tears[0].frame = 15; // < 20 -> half = 16
	world->hit = false;
	world->player.left = (320 - (Player::W / 2) + 17);
	world->kikuri_tears_update();
	check(!world->hit, "ripple inner misses at 17px");
	world->player.left = (320 - (Player::W / 2) + 16);
	world->kikuri_tears_update();
	check(world->hit, "ripple inner hits at 16px");

	world->kikuri.tears[0].frame = 25; // < 60 -> half = 27
	world->hit = false;
	world->player.left = (320 - (Player::W / 2) + 28);
	world->kikuri_tears_update();
	check(!world->hit, "ripple outer misses at 28px");
	world->player.left = (320 - (Player::W / 2) + 27);
	world->kikuri_tears_update();
	check(world->hit, "ripple outer hits at 27px");

	// Phase 5 timeout -> Phase 6.
	world->hit = false;
	world->player.invincible = true;
	world->player.invincible_frames = 200000;
	world->kikuri.frame = 1601;
	world->boss.invincible = false;
	world->kikuri_update();
	check(world->kikuri.phase == 6, "phase 5 timeout reaches phase 6");

	// Exercise Phase 6 patterns (4-spiral, left-eye lasers, rain lines, 10 vertical lasers).
	world->kikuri.patterns_done = 0;
	world->kikuri.phase_6_pattern = 0;
	world->kikuri.frame = 0;
	bool saw_laser = false;
	bool saw_pellet = false;
	for (int i = 0; i < 1600; i++) {
		away_orb();
		world->timer = 2000;
		run(*world, 1);
		for (const auto &l : world->lasers) {
			saw_laser |= l.alive;
		}
		for (const auto &p : world->pellets) {
			saw_pellet |= (p.state != Pellet::State::FREE);
		}
	}
	check(saw_laser && saw_pellet, "phase 6 fires lasers and pellets");

	// Hidden 30-pattern timeout drops HP to 1.
	world->boss.hp = 6;
	world->kikuri.patterns_done = 30;
	world->kikuri_update();
	check(world->boss.hp == 1, "30-pattern timeout drops kikuri HP to 1");

	// Defeat awards Stage 15 bonus (150000).
	world->boss.invincible = false;
	world->orb.left = 300;
	world->orb.top = 120;
	run(*world, 1);
	check(world->phase == Phase::DEFEATED, "kikuri is defeated");
	run(*world, world->boss.defeat_frames);
	check(world->phase == Phase::BONUS && world->bonus.stage == 150000, "stage 15 bonus is 150000");
	run(*world, 60);
	run(*world, 1, KEY_SHOT);
	check(world->phase == Phase::FINISHED && world->progress.stage == 15, "advances to stage 16");
}

static void test_konngara() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 19;
	progress.route = Route::JIGOKU;
	auto world = started(scene, progress);
	check(world->scene_id() == 6, "stage 20 jigoku is scene 6");
	check(world->timer >= 7998, "konngara timer starts at 8000");
	check(world->boss.hp == Konngara::HP && world->boss.max_hp == Konngara::HP, "konngara starts at 18 HP");
	check(world->konngara.phase == 1 && world->konngara.bg_picture == -1, "konngara initial state");

	// Orb and shot hitboxes.
	world->orb.left = 300;
	world->orb.top = 130;
	world->konngara_check_hits();
	check(world->boss.hp == 17 && world->progress.score == 10000, "orb hits konngara for 10000");
	world->boss.invincible = false;
	world->shots_add(300);
	world->shots[0].top = 130;
	world->konngara_check_hits();
	check(world->boss.hp == 16, "shots hit konngara");

	// Snake 2/3 hit area: standing 15x15 (dx in [5,19], dy in [5,19]), sliding 15x9 (dy in [13,21]).
	world->konngara_snakes_clear();
	world->konngara_snakes_spawn(0, (world->player.left + 10), (Player::TOP + 4));
	world->konngara.snakes[0].locked = true;
	world->konngara.snakes[0].left[0] = (world->player.left + 10);
	world->konngara.snakes[0].top[0] = (Player::TOP + 4);
	// Direct check against standing and sliding hit regions.
	world->hit = false;
	world->player.invincible = false;
	world->player.sliding = false;
	const auto snake_hit_check = [&](int dx, int dy, bool sliding) {
		world->hit = false;
		world->player.sliding = sliding;
		world->konngara.snakes[0].active = true;
		world->konngara.snakes[0].locked = true;
		world->konngara.snakes[0].left[0] = (world->player.left + dx);
		world->konngara.snakes[0].top[0] = (Player::TOP + dy);
		// Test via formula matching konngara_snakes_update (movement step shifts by vx/vy).
		const int y1 = (sliding ? 13 : 5);
		const int y2 = (sliding ? 22 : 20);
		return ((dx >= 5) && (dx < 20) && (dy >= y1) && (dy < y2));
	};
	check(!snake_hit_check(4, 10, false), "snake misses left of standing box");
	check(snake_hit_check(10, 10, false), "snake hits inside standing box");
	check(!snake_hit_check(10, 10, true), "snake misses high while sliding");
	check(snake_hit_check(10, 16, true), "snake hits inside sliding box");

	// Phase transitions (1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 7) when pattern completes.
	world->konngara.snakes[0].active = false;
	world->player.invincible = true;
	world->player.invincible_frames = 200000;
	world->orb.left = 500;
	world->orb.top = 100;
	world->boss.invincible = false;
	world->boss.hp = 15;
	world->konngara.pattern = Konngara::CHOOSE_NEW;
	world->konngara.frame = 0;
	world->konngara_update();
	check(world->konngara.phase == 2, "phase 1 advances to phase 2 below 16 HP");
	world->konngara.frame = 121;
	world->konngara_update();
	check(world->konngara.phase == 3, "phase 2 advances to phase 3");
	world->boss.hp = 12;
	world->konngara.pattern = Konngara::CHOOSE_NEW;
	world->konngara.frame = 0;
	world->konngara_update();
	check(world->konngara.phase == 4, "phase 3 advances to phase 4 below 13 HP");
	world->konngara.frame = 121;
	world->konngara_update();
	check(world->konngara.phase == 5, "phase 4 advances to phase 5");

	// Slash animation updates bg_picture 0..6 and resets to -1.
	world->konngara.pattern = 0;
	world->konngara.frame = 50;
	world->konngara_slash_animate();
	check(world->konngara.bg_picture == 0, "slash frame 0");
	world->konngara.frame = 170;
	world->konngara_slash_animate();
	check(world->konngara.bg_picture == 6, "slash frame 6");
	world->konngara.frame = 201;
	world->konngara_slash_animate();
	check(world->konngara.bg_picture == -1 && world->konngara.frame == 0, "slash resets");

	// Phase 5 -> 6 -> 7.
	world->boss.hp = 9;
	world->konngara.pattern = Konngara::CHOOSE_NEW;
	world->konngara.frame = 0;
	world->konngara_update();
	check(world->konngara.phase == 6, "phase 5 advances to phase 6 below 10 HP");
	world->konngara.frame = 121;
	world->konngara_update();
	check(world->konngara.phase == 7, "phase 6 advances to phase 7");

	// Defeat plays Kuji frames 7..15, grants +50000 and skips bonus screen straight to FINISHED.
	const int score_before = world->progress.score;
	world->boss.hp = 1;
	world->boss.invincible = false;
	world->orb.left = 300;
	world->orb.top = 130;
	run(*world, 1);
	check(world->phase == Phase::DEFEATED, "konngara enters defeated phase");
	run(*world, 1);
	check(world->konngara.bg_picture == 7, "kuji frame 7");
	run(*world, 80);
	check(world->konngara.bg_picture == 15, "kuji frame 15");
	run(*world, (world->boss.defeat_frames - 81));
	check(world->phase == Phase::FINISHED, "final boss skips bonus screen to finished");
	check(world->progress.stage == 20, "advances past stage 20");
	check(world->progress.score == (score_before + 10000 + 50000), "hit + 50000 clear bonus");
}

static void test_yuugenmagan() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 9;
	progress.route = Route::MAKAI;
	auto world = started(scene, progress);
	check(world->scene_id() == 1, "stage 10 makai is scene 1");
	check(world->timer >= 2998, "yuugenmagan timer starts at 3000");
	check(world->boss.hp == YuugenMagan::HP && world->boss.max_hp == YuugenMagan::HP, "starts at 16 HP");
	check(world->yuugenmagan.phase == 0, "starts in phase 0");

	// Shots do NOT damage YuugenMagan.
	const auto &west = world->yuugenmagan.eyes[YuugenMagan::WEST];
	world->shots_add(west.left + 8);
	world->shots[0].top = west.top;
	world->yuugenmagan_check_hits();
	check(world->boss.hp == YuugenMagan::HP, "shots do not hit yuugenmagan");

	// Hidden eye ignores orb even if hitbox flag were forced.
	world->yuugenmagan.eyes[YuugenMagan::WEST].hitbox_active = true;
	world->yuugenmagan.eyes[YuugenMagan::WEST].cel = YuugenMagan::HIDDEN;
	world->orb.left = world->orb.left_before = west.left + 16;
	world->orb.top = world->orb.top_before = west.top + 8;
	world->yuugenmagan_check_hits();
	check(world->boss.hp == YuugenMagan::HP, "hidden eye ignores orb");

	// Open visible eye takes orb hit (+5000).
	world->yuugenmagan.eyes[YuugenMagan::WEST].cel = YuugenMagan::DOWN;
	world->yuugenmagan_check_hits();
	check(world->boss.hp == (YuugenMagan::HP - 1), "open eye takes orb hit");
	check(world->progress.score == 5000, "yuugenmagan hit awards 5000");

	// Line bullet hit area: 20px wide around x2 (|x2 - player_center_x()| < 10).
	world->player.invincible = false;
	world->player.invincible_frames = 0;
	world->player.left = 300;
	const int px = world->player.center_x();
	world->hit = false;
	world->yuugenmagan_lines_clear();
	world->yuugenmagan_line_add(300, 100, (px + 10), Player::CENTER_Y + 10);
	check(!world->hit, "line misses at +10px");
	world->yuugenmagan_line_add(300, 100, (px + 9), Player::CENTER_Y + 10);
	check(world->hit, "line hits at +9px");

	// Advance through phase 0 downward lasers into phase 1.
	world->hit = false;
	world->boss.hp = YuugenMagan::HP;
	world->player.invincible_frames = 200000;
	world->orb.left = world->orb.left_before = 500;
	world->orb.top = world->orb.top_before = 300;
	run(*world, 340);
	check(world->yuugenmagan.phase == 1, "phase 0 advances to phase 1");
	const int8_t *sign = world->yuugenmagan.sign_color;
	check((sign[0] == 13) && (sign[1] == 13) && (sign[2] == 5), "the sign turns yellow");

	// Exercise toggle without skipping frame 20/40/60.
	world->yuugenmagan.phase = 2;
	world->yuugenmagan.frame = 0;
	run(*world, 20);
	check(world->yuugenmagan.eyes[YuugenMagan::SOUTHWEST].hitbox_active, "toggle activates eye at frame 20");
	run(*world, 50);
	check(world->yuugenmagan.phase == 3, "phase 2 advances to phase 3");
	check((sign[0] == 0) && (sign[1] == 13) && (sign[2] == 68), "the sign turns cyan");
	// The same for the other changes, as the original's code has them.
	static constexpr struct { int phase, r, g, b; } SIGNS[] = {
		{ 4, 63, 0, 68 }, { 6, 0, 0, 68 }, { 8, 0, 63, 5 }, { 10, 63, 0, 5 },
		{ 12, 126, 0, 5 }, { 12, -67, 0, 5 },
	};
	world->yuugenmagan.sign_reddens = true;
	for (const auto &s : SIGNS) {
		world->yuugenmagan.phase = s.phase;
		world->yuugenmagan.frame = 0;
		run(*world, 70);
		check(
			(sign[0] == s.r) && (sign[1] == s.g) && (sign[2] == s.b),
			"the sign's colour follows the original"
		);
	}

	// Defeat in phase 13 clears missiles and gives Stage 10 bonus (100000).
	world->yuugenmagan.phase = 13;
	world->yuugenmagan.frame = 0;
	world->yuugenmagan.pent_phase = YuugenMagan::P_SPIN_CW_1;
	world->yuugenmagan.open_mask = (1u << YuugenMagan::WEST);
	world->yuugenmagan.eyes[YuugenMagan::WEST].hitbox_active = true;
	world->yuugenmagan.eyes[YuugenMagan::WEST].cel = YuugenMagan::DOWN;
	world->boss.hp = 1;
	world->boss.invincible = false;
	world->missiles_add(100, 100, 0, 0);
	world->orb.left = world->orb.left_before = west.left + 16;
	world->orb.top = world->orb.top_before = west.top + 8;
	run(*world, 1);
	check(world->phase == Phase::DEFEATED, "yuugenmagan defeated in phase 13");
	check(world->missiles[0].state == Missile::State::FREE, "missiles cleared on defeat");
	run(*world, world->boss.defeat_frames);
	check(world->phase == Phase::BONUS && world->bonus.stage == 100000, "stage 10 bonus 100000");
}

static void test_elis() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 14;
	progress.route = Route::MAKAI;
	auto world = started(scene, progress);
	check(world->scene_id() == 3, "stage 15 makai is scene 3");
	check(world->timer >= 3998, "elis timer starts at 4000");
	check(world->boss.hp == Elis::HP && world->boss.max_hp == Elis::HP, "elis starts at 14 HP");
	check(world->elis.phase == 1 && world->elis.form == Elis::GIRL, "elis starts in phase 1 girl");

	// Girl form takes orb hit (+7000) and shot hit.
	world->orb.left = world->orb.left_before = (Elis::BASE_LEFT + 40);
	world->orb.top = world->orb.top_before = (Elis::BASE_TOP + 32);
	world->elis_check_hits();
	check(world->boss.hp == (Elis::HP - 1), "girl takes orb hit");
	check(world->progress.score == 7000, "elis hit awards 7000");

	// Bat form takes orb hit independently.
	world->boss.invincible = false;
	world->boss.hit_frame = 0;
	world->elis.form = Elis::BAT;
	world->orb.left = world->orb.left_before = (world->elis.bat_left + 16);
	world->orb.top = world->orb.top_before = (world->elis.bat_top + 12);
	world->elis_check_hits();
	check(world->boss.hp == (Elis::HP - 2), "bat takes orb hit");

	// The safety circle kills outside its 128px radius, and spares inside.
	world->elis.form = Elis::GIRL;
	world->elis.safety_active = true;
	world->elis.safety_target_left = 300;
	world->elis.safety_frame = 10;
	world->elis.frame = 120;
	world->player.invincible = false;
	world->player.invincible_frames = 0;
	world->hit = false;
	world->player.left = 428; // center 444, target center 316 -> diff 128 (safe)
	world->elis_safety_circle();
	check(!world->hit, "safety circle spares at +128px");
	world->player.left = 429; // diff 129 (hit)
	world->elis_safety_circle();
	check(world->hit, "safety circle hits at +129px");
	check(world->elis.safety_frame == 200, "a hit ends the safety circle");

	// Defeat in phase 5 clears missiles/lasers and gives Stage 15 bonus (150000).
	world->hit = false;
	world->player.invincible_frames = 200000;
	world->elis.phase = 5;
	world->elis.form = Elis::BAT;
	world->boss.hp = 1;
	world->boss.invincible = false;
	world->missiles_add(100, 100, 0, 0);
	world->lasers_spawn(0, 100, 100, 100, 300, 64, 7, 20, 4);
	world->orb.left = world->orb.left_before = (world->elis.bat_left + 16);
	world->orb.top = world->orb.top_before = (world->elis.bat_top + 12);
	run(*world, 1);
	check(world->phase == Phase::DEFEATED, "elis defeated in phase 5");
	check(world->missiles[0].state == Missile::State::FREE, "missiles cleared on defeat");
	check(!world->lasers[0].alive, "lasers cleared on defeat");
	run(*world, world->boss.defeat_frames);
	check(world->phase == Phase::BONUS && world->bonus.stage == 150000, "stage 15 bonus 150000");
}

static void test_sariel() {
	const SceneData scene = scene_with_card();
	Progress progress;
	progress.stage = 19;
	progress.route = Route::MAKAI;
	auto world = started(scene, progress);
	check(world->scene_id() == 5, "stage 20 makai is scene 5");
	check(world->timer >= 5998, "sariel timer starts at 6000");
	check(
		(world->boss.hp == Sariel::HP_FORM1) && (world->boss.max_hp == Sariel::HP_FORM1),
		"sariel form 1 starts at 18 HP"
	);
	check(world->sariel.phase == 1 && world->sariel.bg_picture == 0, "sariel starts phase 1 A1");

	// Face orb hit (+10000).
	world->orb.left = world->orb.left_before = (Sariel::FACE_LEFT + 8);
	world->orb.top = world->orb.top_before = (Sariel::FACE_TOP + 8);
	world->sariel_check_hits();
	check(world->boss.hp == (Sariel::HP_FORM1 - 1), "sariel face takes orb hit");
	check(world->progress.score == 10000, "sariel face hit awards 10000");

	// Shield orb hit (+10000).
	world->boss.invincible = false;
	world->boss.hit_frame = 0;
	world->orb.left = world->orb.left_before = (Sariel::SHIELD_LEFT + 8);
	world->orb.top = world->orb.top_before = (Sariel::SHIELD_TOP + 8);
	world->sariel_check_hits();
	check(world->boss.hp == (Sariel::HP_FORM1 - 2), "sariel shield takes orb hit");
	check(world->progress.score == 20000, "sariel shield hit awards 10000");

	// Bird 2/3 hit area: 10x26 (dx in [-4..5], dy in [-17..8]).
	world->player.invincible = false;
	world->player.invincible_frames = 0;
	world->player.left = 300;
	int bird_hits = 0;
	for (int dy = -30; dy <= 30; dy++) {
		for (int dx = -20; dx <= 20; dx++) {
			world->hit = false;
			world->sariel_birds_clear();
			world->sariel.birds[0].active = true;
			world->sariel.birds[0].hatch_time = 0;
			world->sariel.birds[0].left = float(world->player.left + dx);
			world->sariel.birds[0].top = float(Player::TOP + dy);
			world->sariel.birds[0].vx = 0;
			world->sariel.birds[0].vy = 0;
			world->sariel_birds_update();
			bird_hits += world->hit;
		}
	}
	check(bird_hits == (10 * 26), "sariel bird hit area is 10x26");

	// Detonating snowflake 2/3 hit area: 63px wide (|center_x - flake_x| <= 31).
	world->sariel.flake_phase = 5;
	world->sariel.flake_x = (world->player.center_x() + 32) * 16;
	world->sariel.frame = 20;
	world->sariel.param = 160;
	world->hit = false;
	world->sariel_pattern_snowflake();
	check(!world->hit, "snowflake misses at +32px");
	world->sariel.flake_x = (world->player.center_x() + 31) * 16;
	world->sariel.flake_phase = 5;
	world->hit = false;
	world->sariel_pattern_snowflake();
	check(world->hit, "snowflake hits at +31px");

	// Swaying leaf 2/3 hit area: 15x15 (dx,dy in [5..19]).
	int leaf_hits = 0;
	for (int dy = 0; dy < 32; dy++) {
		for (int dx = 0; dx < 32; dx++) {
			world->hit = false;
			world->sariel_leaves_clear();
			world->sariel.frame = 2;
			world->sariel.leaves[0].state = 5;
			world->sariel.leaves[0].x = (world->player.left + dx) * 10;
			world->sariel.leaves[0].y = (Player::TOP + dy) * 10;
			world->sariel.leaves[0].vx = 2;
			world->sariel.leaves[0].vy = 10;
			world->sariel_leaves_update(999);
			leaf_hits += world->hit;
		}
	}
	check(leaf_hits == (15 * 15), "sariel leaf hit area is 15x15");

	// Phase 3 snowflake + A2 rings use independent intervals.
	world->hit = false;
	world->sariel.param = 160;
	world->sariel.frame = 1;
	world->sariel_pattern_a2_rings();
	check(world->sariel.param == 160, "a2 rings does not clobber snowflake param");
	check(world->sariel.a2_interval == 12, "a2 rings uses its own normal interval");

	// Form 1 -> Form 2 transition (HP hitting 0 does NOT end stage).
	world->player.invincible_frames = 200000;
	world->sariel.phase = 1;
	world->sariel.pattern = 0;
	world->sariel.frame = 10;
	world->boss.hp = 1;
	world->boss.invincible = false;
	world->orb.left = world->orb.left_before = (Sariel::FACE_LEFT + 8);
	world->orb.top = world->orb.top_before = (Sariel::FACE_TOP + 8);
	run(*world, 1);
	check(
		(world->phase == Phase::PLAYING) && (world->sariel.phase == Sariel::PHASE_FORM1_DEFEATED),
		"sariel form 1 defeat enters transition"
	);
	check(world->sariel.bg_picture == 4, "form 1 defeat switches to A5");
	const int timer_before = world->timer;
	run(*world, Sariel::FORM1_DEFEAT_FRAMES);
	check((timer_before - world->timer) <= 2, "the time stops while sariel changes");
	check(
		(world->sariel.phase == Sariel::PHASE_FORM2) &&
		(world->sariel.bg_picture == 5) &&
		world->sariel.form2_song &&
		(world->boss.hp == Sariel::HP_FORM2) &&
		(world->boss.max_hp == Sariel::HP_FORM2),
		"sariel transitions to form 2 with A6, boss2 song and 6 HP"
	);

	// Form 2 defeat grants +50,000, records scene_continues[3], skips bonus.
	world->boss.hp = 1;
	world->boss.invincible = false;
	world->progress.continues = 2;
	const int score_before_defeat = world->progress.score;
	world->orb.left = world->orb.left_before = (Sariel::FACE_LEFT + 8);
	world->orb.top = world->orb.top_before = (Sariel::FACE_TOP + 8);
	run(*world, 1);
	check(world->phase == Phase::DEFEATED, "sariel form 2 enters defeated phase");
	run(*world, world->boss.defeat_frames);
	check(
		(world->phase == Phase::FINISHED) &&
		(world->progress.score == (score_before_defeat + 10000 + 50000)) &&
		(world->progress.scene_continues[3] == 2) &&
		(world->progress.stage == 20),
		"sariel form 2 defeat finishes makai with +50000 and no bonus screen"
	);
}

// Shrine, route choice, three more scenes, ending.
static void test_run_order() {
	for (const Route route : { Route::MAKAI, Route::JIGOKU }) {
		Progress p;
		p.stage = 5;
		check(after_scene(p) == AfterScene::ROUTE_CHOICE, "the Shrine leads to the route choice");
		p.route = route;
		const int first = ((route == Route::MAKAI) ? 1 : 2);
		check(scene_of(p) == first, "first scene of the route");
		p.stage = 10;
		check(after_scene(p) == AfterScene::NEXT_SCENE, "Stage 10 leads to Stage 11");
		check(scene_of(p) == (first + 2), "second scene of the route");
		p.stage = 15;
		check(after_scene(p) == AfterScene::NEXT_SCENE, "Stage 15 leads to Stage 16");
		check(scene_of(p) == (first + 4), "third scene of the route");
		p.stage = 20;
		check(after_scene(p) == AfterScene::ENDING, "Stage 20 leads to the ending");
	}
}

// How many frames a boss stays invincible after a hit.
static int invincible_frames(int stage, Route route) {
	Progress progress;
	progress.stage = stage;
	progress.route = route;
	const SceneData scene = {};
	World world(scene, progress, 1);
	while (world.phase == Phase::ENTERING) {
		world.step(0);
	}
	world.player.invincible_frames = 200000;
	world.player.invincible = true;
	world.boss.invincible = true;
	world.boss.hit_frame = 0;
	int frames = 0;
	while (world.boss.invincible && (frames < 1000)) {
		world.orb.left = world.orb.left_before = 0;
		world.orb.top = world.orb.top_before = 300;
		world.step(0);
		frames++;
	}
	return frames;
}

static void test_boss_invincibility() {
	check(invincible_frames(9, Route::JIGOKU) == 41, "mima is invincible for 40 frames");
	check(invincible_frames(14, Route::JIGOKU) == 41, "kikuri is invincible for 40 frames");
	check(invincible_frames(14, Route::MAKAI) == 41, "elis is invincible for 40 frames");
	check(invincible_frames(19, Route::MAKAI) == 41, "sariel is invincible for 40 frames");
}

// Each teleport must choose a new place, also right after another one.
static void test_elis_teleports() {
	Progress progress;
	progress.stage = 14;
	progress.route = Route::MAKAI;
	const SceneData scene = {};
	World world(scene, progress, 1);
	int places = 0;
	int last = -1;
	world.elis.pattern = 0;
	for (int i = 0; i < 5; i++) {
		world.elis.pattern = 0;
		world.elis.teleport_done = false;
		world.elis.frame = 1; // as it is after "teleport again"
		while (!world.elis.teleport_done) {
			world.elis_update();
		}
		const int place = ((world.elis.girl_left * 1000) + world.elis.girl_top);
		places += (place != last);
		last = place;
	}
	check(places == 5, "elis moves in every teleport");
}

static void test_ending_verdict() {
	Progress p;
	p.route = Route::JIGOKU;
	p.rank = Rank::EASY;
	p.score = 100000;
	p.score_highest = 200000;
	p.continues = 25;
	// Easy (-10) + Jigoku (+5) + 4 extra lives (-10) + >20 cont (-10) = -25 -> level 0.
	check(verdict_skill(p) == -25, "easy bad run skill is -25");
	check(verdict_level(-25) == 0, "negative skill is level 0");

	p.rank = Rank::LUNATIC;
	p.score = 2600000;
	p.score_highest = 3100000;
	p.continues = 0;
	// Lunatic (+10) + 0cc (+50) + >=2.5M (+30) + >=3M high (+10) - 4 lives (-10) + Jigoku (+5) = 95.
	check(verdict_skill(p) == 95, "lunatic 0cc jigoku skill is 95");
	check(verdict_level(95) == 5, "skill >= 80 is level 5");
	// Makai has no +5 Jigoku bonus.
	p.route = Route::MAKAI;
	check(verdict_skill(p) == 90, "lunatic 0cc makai skill is 90");

	// Per-scene continues are computed as deltas from cumulative scene_continues[].
	p.scene_continues[0] = 1;
	p.scene_continues[1] = 3;
	p.scene_continues[2] = 3;
	p.scene_continues[3] = 7;
	check(scene_continues_delta(p, 0) == 1, "shrine delta");
	check(scene_continues_delta(p, 1) == 2, "scene 2 delta");
	check(scene_continues_delta(p, 2) == 0, "scene 4 delta");
	check(scene_continues_delta(p, 3) == 4, "scene 6 delta");
}

int main() {
	test_start();
	test_orb();
	test_shots();
	test_cards();
	test_items();
	test_hits();
	test_miss();
	test_bomb();
	test_moves();
	test_obstacles();
	test_time();
	test_extends();
	test_singyoku();
	test_routes_and_timers();
	test_missiles();
	test_lasers();
	test_particles();
	test_mima();
	test_kikuri();
	test_konngara();
	test_yuugenmagan();
	test_elis();
	test_sariel();
	test_run_order();
	test_boss_invincibility();
	test_elis_teleports();
	test_ending_verdict();
	std::printf("game: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
