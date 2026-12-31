// Checks single rules on small stages made up here, without any game data.
#include <cstdio>
#include <memory>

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
		run(*world, World::BOSS_ENTRANCE_FRAMES);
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
	SinGyoku &boss = world->boss;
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
		seen[int(boss.pattern)] = true;
		int pellets = 0;
		for (const auto &pellet : world->pellets) {
			pellets += (pellet.state != Pellet::State::FREE);
		}
		most_pellets = ((pellets > most_pellets) ? pellets : most_pellets);
		check((boss.left >= 0) && (boss.left <= 544), "boss stays inside");
		check((boss.top >= 80) && (boss.top <= 320), "boss stays inside");
	}
	check(boss.phase == 2, "second half");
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
	run(*world, World::DEFEAT_FRAMES);
	check(world->phase == Phase::BONUS, "and gives a bonus");
	check(world->bonus.stage == 50000, "for stage 5");
	run(*world, 100);
	run(*world, 1, KEY_SHOT);
	check(world->phase == Phase::FINISHED, "the scene is over");
	check(world->progress.stage == 5, "the next one follows");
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
	std::printf("game: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
